#include "Gangwar/HVEncounterManager.h"

#include "AI/HVNPCCharacter.h"
#include "AI/HVNPCRouteComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Combat/HVWeaponData.h" // HVWeaponIds::Pistol
#include "Components/BillboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Core/HVPlayerController.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gangwar/HVAmmoDropSubsystem.h"
#include "Gangwar/HVGangAIController.h"
#include "Gangwar/HVGangTuning.h"
#include "Gangwar/HVGetawayVan.h"
#include "Gangwar/HVRaidCopAIController.h"
#include "Gangwar/HVRaidTuning.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Phase1/HVMarkerPointComponent.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVPhoneBooth.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "TimerManager.h"
#include "UI/HVHUDWidget.h"

namespace
{
	constexpr float GWatchInterval = 0.5f;   // 2 Hz is plenty for "is the ally reloading / is Bhai near the van"
	constexpr float GCopSpawnLift = 60.f;    // markers sit 50 cm above the ground; spawn a little higher, let him drop

	/** "zone:2" -> 2 on a marker's tags (0 = none). */
	int32 ZoneOf(const AActor* Actor)
	{
		for (const FName& Tag : Actor->Tags)
		{
			FString S = Tag.ToString();
			if (S.RemoveFromStart(TEXT("zone:")))
			{
				return FCString::Atoi(*S);
			}
		}
		return 0;
	}
}

AHVEncounterManager::AHVEncounterManager()
{
	PrimaryActorTick.bCanEverTick = false; // timers only
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(RootComponent);
	}
#endif
}

AHVPlayerCharacter* AHVEncounterManager::GetPlayer() const
{
	return Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); // BP: Get Player Pawn + Cast
}

UHVMissionSubsystem* AHVEncounterManager::GetMission() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
}

void AHVEncounterManager::BeginPlay()
{
	Super::BeginPlay();
	RestartMode = GetTuning()->RestartMode;
	if (UHVMissionSubsystem* Mission = GetMission())
	{
		// BP equivalent: Bind Event to On Event Posted / On Mission Failed.
		Mission->OnEventPosted.AddDynamic(this, &AHVEncounterManager::HandleMissionEvent);
		Mission->OnMissionFailed.AddDynamic(this, &AHVEncounterManager::HandleMissionFailed);
	}
	RegisterDevMenu();
}

void AHVEncounterManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WatchTimer);
		World->GetTimerManager().ClearTimer(ReinforceTimer);
		World->GetTimerManager().ClearTimer(RestartTimer);
		if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
		{
			Mission->OnEventPosted.RemoveAll(this);
			Mission->OnMissionFailed.RemoveAll(this);
			if (bRaidActive)
			{
				Mission->ClearRestartOverride();
			}
		}
		if (UHVDevMenuSubsystem* Menu = World->GetSubsystem<UHVDevMenuSubsystem>())
		{
			Menu->RemoveEntriesFor(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AHVEncounterManager::HandleMissionEvent(FName EventName)
{
	if (bStartOnRaidStartEvent && EventName == HVMissionEvents::RaidStart())
	{
		StartRaid();
	}
}

// ------------------------------------------------------------------ A: start + world switch

void AHVEncounterManager::StartRaid()
{
	if (bRaidStarted)
	{
		return;
	}
	bRaidStarted = true;
	UE_LOG(LogTemp, Log, TEXT("HVRaid: raid starts"));

	CollectMarkers();
	// Bhai + the ally are picked BEFORE the world switch removes every other NPC.
	for (TActorIterator<AHVNPCCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GangRole == EHVGangRole::Boss && !It->IsDead())
		{
			Bhai = *It;
			break;
		}
	}
	SetupAlly();
	SetupWorldForRaid();
	SetupBhai();

	if (const AHVPlayerCharacter* Player = GetPlayer())
	{
		RaidStartPlayerTransform = Player->GetActorTransform();
	}
	if (UHVMissionSubsystem* Mission = GetMission())
	{
		// The end screen's Restart now restarts the raid in place. BP equivalent: none (C++ delegate).
		Mission->SetRestartOverride(FHVRestartOverride::CreateUObject(this, &AHVEncounterManager::RestartRaid));
	}
	bRaidActive = true;
	RaidStartTime = GetWorld()->GetTimeSeconds();
	CopsDown = 0;
	if (UHVAmmoDropSubsystem* Drops = GetWorld()->GetSubsystem<UHVAmmoDropSubsystem>())
	{
		Drops->Prewarm(); // spawn the few ammo boxes now (hidden), never mid-fight
	}
	ActivateZone(1); // cops are already on the street when the player comes down
	// BP equivalent: Set Timer by Event (looping 0.5 s).
	GetWorldTimerManager().SetTimer(WatchTimer, this, &AHVEncounterManager::WatchTick, GWatchInterval, true);
}

void AHVEncounterManager::CollectMarkers()
{
	// L_Basti markers are TargetPoints tagged "<Type>" + "zone:N" (+ "tier:x"), made by build_basti.py.
	const UHVRaidEncounterTuning* T = GetTuning();
	Zones.SetNum(FMath::Max(1, T->ZoneCount));
	const FName SpawnTag(TEXT("Spawn.Police"));
	const FName CheckpointTag(TEXT("Checkpoint"));
	const FName TierTag(*FString::Printf(TEXT("tier:%s"), *T->SpawnTier.ToString()));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const AActor* Marker = *It;
		const int32 Zone = ZoneOf(Marker);
		if (!Zones.IsValidIndex(Zone - 1))
		{
			continue;
		}
		if (Marker->ActorHasTag(SpawnTag) && Marker->ActorHasTag(TierTag))
		{
			Zones[Zone - 1].Spawns.Add(Marker->GetActorTransform());
		}
		else if (Marker->ActorHasTag(CheckpointTag))
		{
			Zones[Zone - 1].Checkpoint = Marker->GetActorTransform();
			Zones[Zone - 1].bHasCheckpoint = true;
		}
	}
	for (int32 i = 0; i < Zones.Num(); ++i)
	{
		UE_LOG(LogTemp, Log, TEXT("HVRaid: zone %d - %d cop spawns, checkpoint %s"), i + 1, Zones[i].Spawns.Num(), Zones[i].bHasCheckpoint ? TEXT("yes") : TEXT("MISSING"));
	}
}

void AHVEncounterManager::SetupWorldForRaid()
{
	UWorld* World = GetWorld();
	// 1b police off: no crime ladder, no witnesses calling, no backup havaldars. Raid cops have their own brain.
	UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (Police)
	{
		Police->bIgnorePlayer = true;
		Police->bCrimesSuspended = true;
		Police->ResetCrimeLevel();
	}

	// Every Phase 1 NPC goes (cops + BT_Cop brains, witnesses, wander civilians, shopkeeper, other gang members).
	// Removing them is the cheapest "disable" on mobile: no mesh, no AI, no timers. BP equivalent: Destroy Actor.
	TArray<AHVNPCCharacter*> ToRemove;
	for (TActorIterator<AHVNPCCharacter> It(World); It; ++It)
	{
		if (*It != Bhai.Get() && *It != Ally.Get())
		{
			ToRemove.Add(*It);
		}
	}
	for (AHVNPCCharacter* NPC : ToRemove)
	{
		if (AController* Ctrl = NPC->GetController())
		{
			Ctrl->UnPossess();
			Ctrl->Destroy();
		}
		NPC->Destroy();
	}
	// The phone booth is scenery now (no witness can use it).
	for (TActorIterator<AHVPhoneBooth> It(World); It; ++It)
	{
		It->SetActorHiddenInGame(true);
		It->SetActorEnableCollision(false);
		It->SetActorTickEnabled(false);
	}
	if (Police)
	{
		Police->RecomputeWantedState(); // the removed cops no longer count
	}
	UE_LOG(LogTemp, Log, TEXT("HVRaid: removed %d Phase 1 NPCs; Bhai %s, ally %s"), ToRemove.Num(),
		Bhai.IsValid() ? *Bhai->GetName() : TEXT("MISSING"), Ally.IsValid() ? *Ally->GetName() : TEXT("MISSING"));
}

void AHVEncounterManager::SetupAlly()
{
	// D1: the guard closest to Bhai becomes the Follower ally; the other guard is removed with the Phase 1 NPCs.
	const FVector Anchor = Bhai.IsValid() ? Bhai->GetActorLocation() : (GetPlayer() ? GetPlayer()->GetActorLocation() : GetActorLocation());
	AHVNPCCharacter* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<AHVNPCCharacter> It(GetWorld()); It; ++It)
	{
		AHVNPCCharacter* NPC = *It;
		if (NPC->IsDead() || (NPC->GangRole != EHVGangRole::Guard && NPC->GangRole != EHVGangRole::Follower))
		{
			continue;
		}
		const AHVGangAIController* AI = Cast<AHVGangAIController>(NPC->GetController());
		if (AI && AI->IsHunting())
		{
			continue; // angry with the player: not the man to fight beside him
		}
		const float DistSq = FVector::DistSquared(NPC->GetActorLocation(), Anchor);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = NPC;
		}
	}
	Ally = Best;
	if (!Best)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVRaid: no gang guard found - the raid runs without an ally."));
		return;
	}
	Best->GangRole = EHVGangRole::Follower;
	// Possess again so the gang brain applies the follower set-up (down/respawn, FollowerDamageScale).
	AController* Old = Best->GetController();
	AHVGangAIController* AI = Cast<AHVGangAIController>(Old);
	if (AI)
	{
		AI->UnPossess();
	}
	else
	{
		if (Old)
		{
			Old->UnPossess();
			Old->Destroy();
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AI = GetWorld()->SpawnActor<AHVGangAIController>(AHVGangAIController::StaticClass(), Best->GetActorTransform(), Params);
	}
	if (AI)
	{
		AI->Possess(Best); // BP equivalent: Possess
	}
	Best->HealthComponent->ResetHealth();
	Best->AimSpreadScale *= GetTuning()->GangRaidSpreadScale; // misses noticeably more than the player
}

// ------------------------------------------------------------------ B: Bhai as a raid fighter

void AHVEncounterManager::SetupBhai()
{
	AHVNPCCharacter* Me = Bhai.Get();
	if (!Me)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVRaid: no Bhai (GangRole Boss) in the level - the raid runs without him."));
		return;
	}
	const UHVRaidEncounterTuning* T = GetTuning();
	if (UHVNPCRouteComponent* Route = Me->FindComponentByClass<UHVNPCRouteComponent>())
	{
		Route->CancelRoute(); // still walking up to 3F? He fights from where he is.
	}
	// Swap his story controller for the gang brain (he never needs the story one again: the mission ends at the van).
	AController* Old = Me->GetController();
	AHVGangAIController* AI = Cast<AHVGangAIController>(Old);
	if (AI)
	{
		AI->UnPossess();
	}
	else
	{
		if (Old)
		{
			Old->UnPossess();
			Old->Destroy();
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AI = GetWorld()->SpawnActor<AHVGangAIController>(AHVGangAIController::StaticClass(), Me->GetActorTransform(), Params);
	}
	if (!AI)
	{
		return;
	}
	AI->bRaidEscortee = true;
	AI->FollowDistanceOverride = T->BhaiFollowDistance;
	AI->Possess(Me);

	// A pistol: his own, else the tuning's, else the ally's.
	if (!Me->GunData)
	{
		Me->GunData = T->BhaiGunData ? T->BhaiGunData.Get() : (Ally.IsValid() ? Ally->GunData.Get() : nullptr);
	}
	Me->bSelfDefense = false;
	Me->OutgoingDamageScale = T->BhaiDamageScale;
	BhaiBaseSpread = Me->AimSpreadScale;
	Me->AimSpreadScale = BhaiBaseSpread * T->GangRaidSpreadScale;

	// Health: his raid number. "Death" = the downed state (ragdoll like a kill, no revive timer: only HandleBhaiDowned
	// listens), so a restart can stand the same actor up again (AHVNPCCharacter::RespawnAt + Revive).
	UHVHealthComponent* Health = Me->HealthComponent;
	Health->MaxHealth = T->BhaiRaidHealth;
	Health->bCanBeDowned = true;
	Health->ResetHealth();
	// BP equivalent: Bind Event to On Downed / On Health Changed.
	Health->OnDowned.AddUniqueDynamic(this, &AHVEncounterManager::HandleBhaiDowned);
	Health->OnHealthChanged.AddUniqueDynamic(this, &AHVEncounterManager::HandleBhaiHealthChanged);
}

void AHVEncounterManager::HandleBhaiDowned(AActor* Victim, AActor* Causer)
{
	UHVMissionSubsystem* Mission = GetMission();
	if (bRaidActive && !bRestarting && Mission && !Mission->IsFailed())
	{
		UE_LOG(LogTemp, Log, TEXT("HVRaid: Bhai is down - mission failed"));
		Mission->FailMissionWithReason(HVMissionFail::BhaiDied());
	}
}

void AHVEncounterManager::HandleBhaiHealthChanged(float NewHealth, float Delta, AActor* DamageCauser)
{
	const AHVNPCCharacter* Me = Bhai.Get();
	if (!bRaidActive || Delta >= 0.f || !Me || Me->IsDowned())
	{
		return;
	}
	const UHVGangTuning* G = UHVGangTuning::Get(GetWorld());
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bBhaiLowBarked && Me->HealthComponent->GetHealthFraction() <= GetTuning()->BhaiLowHealthFraction)
	{
		bBhaiLowBarked = true;
		Bark(const_cast<AHVNPCCharacter*>(Me), G->BarkBhaiLowHealth, true); // important: ignores the shared cooldown
		return;
	}
	if (Now - LastBhaiHitBark >= G->BhaiHitBarkCooldown && Bark(const_cast<AHVNPCCharacter*>(Me), G->BarkBhaiHit))
	{
		LastBhaiHitBark = Now;
	}
}

// ------------------------------------------------------------------ C: zones + cops

void AHVEncounterManager::HandleZoneTriggered(int32 ZoneIndex)
{
	if (bRaidActive && !bRestarting)
	{
		ActivateZone(ZoneIndex);
	}
}

void AHVEncounterManager::ActivateZone(int32 ZoneIndex)
{
	if (!bRaidActive || ZoneIndex <= HighestZone || !Zones.IsValidIndex(ZoneIndex - 1))
	{
		return;
	}
	for (int32 Zone = HighestZone + 1; Zone <= ZoneIndex; ++Zone)
	{
		FZoneRuntime& Z = Zones[Zone - 1];
		Z.bActivated = true;
		for (const FTransform& Spawn : Z.Spawns)
		{
			Queue.Add({ Zone, Spawn });
			++Z.Pending;
		}
		UE_LOG(LogTemp, Log, TEXT("HVRaid: zone %d active (%d cops)"), Zone, Z.Spawns.Num());
		OnZoneActivated.Broadcast(Zone); // BP equivalent: Call "On Zone Activated"
	}
	HighestZone = ZoneIndex;
	PumpQueue(false);
	for (int32 Zone = 1; Zone <= HighestZone; ++Zone)
	{
		CheckZoneCleared(Zone); // a zone without spawn markers is clear at once
	}
}

int32 AHVEncounterManager::GetAliveCopCount() const
{
	int32 Count = 0;
	for (const FSpawnedCop& Cop : Cops)
	{
		Count += (!Cop.bDead && Cop.Pawn.IsValid()) ? 1 : 0;
	}
	return Count;
}

void AHVEncounterManager::PumpQueue(bool bReinforcement)
{
	// Mobile cap: never more than MaxAliveCops animated cops. The queue is first in, first out.
	const int32 MaxAlive = GetTuning()->MaxAliveCops;
	bool bSpawnedAny = false;
	while (Queue.Num() > 0 && GetAliveCopCount() < MaxAlive)
	{
		const FQueuedCop Next = Queue[0];
		Queue.RemoveAt(0);
		if (Zones.IsValidIndex(Next.Zone - 1))
		{
			--Zones[Next.Zone - 1].Pending;
		}
		SpawnCop(Next.Zone, Next.Spawn);
		bSpawnedAny = true;
	}
	if (bReinforcement && bSpawnedAny)
	{
		Bark(GetAllySpeaker(), UHVGangTuning::Get(GetWorld())->BarkReinforcements); // "Aur aa rahe hain!"
	}
}

void AHVEncounterManager::SpawnCop(int32 Zone, const FTransform& Spawn)
{
	UWorld* World = GetWorld();
	const UHVRaidEncounterTuning* T = GetTuning();
	// Small class assets: a sync load on first use is fine. BP equivalent: Load Class Asset Blocking.
	UClass* CopClass = T->RaidCopClass.LoadSynchronous();
	if (!CopClass)
	{
		CopClass = UHVRaidTuning::Get(World)->RaidCopClass.LoadSynchronous();
	}
	if (!CopClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVRaid: no raid cop class (DA_RaidEncounter / DA_RaidTuning -> Raid Cop Class)."));
		CheckZoneCleared(Zone);
		return;
	}
	FTransform At = Spawn;
	At.AddToTranslation(FVector(0.f, 0.f, GCopSpawnLift));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	APawn* Pawn = World->SpawnActor<APawn>(CopClass, At, Params); // BP equivalent: Spawn Actor from Class
	if (!Pawn)
	{
		CheckZoneCleared(Zone);
		return;
	}
	if (!Pawn->GetController())
	{
		Pawn->SpawnDefaultController(); // the Blueprint's AI Controller Class (HVRaidCopAIController)
	}
	if (AHVNPCCharacter* NPC = Cast<AHVNPCCharacter>(Pawn))
	{
		NPC->CorpseLifeSeconds = T->DeadCopLifeSeconds; // the body goes after a while (frees the slot)
		NPC->HealthComponent->OnDied.AddDynamic(this, &AHVEncounterManager::HandleCopDied);
	}
	if (AHVRaidCopAIController* AI = Cast<AHVRaidCopAIController>(Pawn->GetController()))
	{
		AI->Activate(); // heads for the player, fights whatever he sees
	}
	Cops.Add({ Pawn, Zone, false });
	if (Zones.IsValidIndex(Zone - 1))
	{
		++Zones[Zone - 1].Alive;
	}
}

void AHVEncounterManager::HandleCopDied(AActor* Victim, AActor* Killer)
{
	int32 Zone = 0;
	for (FSpawnedCop& Cop : Cops)
	{
		if (!Cop.bDead && Cop.Pawn.Get() == Victim)
		{
			Cop.bDead = true;
			Zone = Cop.Zone;
			break;
		}
	}
	if (Zone == 0)
	{
		return; // not one of ours (or already counted)
	}
	if (Zones.IsValidIndex(Zone - 1))
	{
		Zones[Zone - 1].Alive = FMath::Max(0, Zones[Zone - 1].Alive - 1);
	}
	++CopsDown;
	if (!bRaidActive)
	{
		return;
	}
	Bark(GetAllySpeaker(), UHVGangTuning::Get(GetWorld())->BarkCopDown); // "Ek gaya!"
	if (!bRestarting)
	{
		if (UHVAmmoDropSubsystem* Drops = GetWorld()->GetSubsystem<UHVAmmoDropSubsystem>())
		{
			Drops->TryDropForKill(Victim); // DA_AmmoDrops: chance, pity, low-ammo boost, pooled box
		}
	}
	CheckZoneCleared(Zone);
	if (Queue.Num() > 0 && !GetWorldTimerManager().IsTimerActive(ReinforceTimer))
	{
		// BP equivalent: Set Timer by Event (once) -> spawn from the queue.
		GetWorldTimerManager().SetTimer(ReinforceTimer, this, &AHVEncounterManager::PumpReinforcements, FMath::Max(0.05f, GetTuning()->ReinforcementDelay), false);
	}
}

void AHVEncounterManager::CheckZoneCleared(int32 Zone)
{
	if (!Zones.IsValidIndex(Zone - 1))
	{
		return;
	}
	FZoneRuntime& Z = Zones[Zone - 1];
	if (!Z.bActivated || Z.bCleared || Z.Pending > 0 || Z.Alive > 0)
	{
		return;
	}
	Z.bCleared = true;
	UE_LOG(LogTemp, Log, TEXT("HVRaid: zone %d cleared"), Zone);
	OnZoneCleared.Broadcast(Zone);
	if (!bRaidActive || bRestarting || Z.Spawns.Num() == 0)
	{
		return; // empty zones / restarts stay silent
	}
	const UHVRaidEncounterTuning* T = GetTuning();
	const AHVPlayerController* PC = Cast<AHVPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	if (PC && PC->GetHUDWidget() && !T->ZoneClearedText.IsEmpty())
	{
		PC->GetHUDWidget()->ShowToast(T->ZoneClearedText, T->ZoneClearedToastSeconds); // "Aage badho!"
	}
	Bark(GetAllySpeaker(), UHVGangTuning::Get(GetWorld())->BarkZoneClear, true);
}

void AHVEncounterManager::DeactivateCops()
{
	for (const FSpawnedCop& Cop : Cops)
	{
		if (AHVRaidCopAIController* AI = Cop.Pawn.IsValid() ? Cast<AHVRaidCopAIController>(Cop.Pawn->GetController()) : nullptr)
		{
			AI->Deactivate();
		}
	}
}

void AHVEncounterManager::DestroyAllCops()
{
	for (const FSpawnedCop& Cop : Cops)
	{
		if (APawn* Pawn = Cop.Pawn.Get())
		{
			if (AController* Ctrl = Pawn->GetController())
			{
				Ctrl->UnPossess();
				Ctrl->Destroy();
			}
			Pawn->Destroy();
		}
	}
	Cops.Reset();
	Queue.Reset();
}

// ------------------------------------------------------------------ D: fail + in-place restart

void AHVEncounterManager::HandleMissionFailed()
{
	if (!bRaidActive)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ReinforceTimer);
	DeactivateCops(); // nobody keeps shooting behind the end screen
}

bool AHVEncounterManager::RestartRaid()
{
	if (!bRaidActive)
	{
		return false;
	}
	if (bRestarting)
	{
		return true;
	}
	bRestarting = true;
	const float Fade = GetTuning()->RestartFadeTime;
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC && PC->PlayerCameraManager)
	{
		// BP equivalent: Start Camera Fade (0 -> 1, black, hold when finished).
		PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, Fade, FLinearColor::Black, false, true);
	}
	GetWorldTimerManager().SetTimer(RestartTimer, this, &AHVEncounterManager::DoRestart, FMath::Max(0.05f, Fade + 0.05f), false);
	return true;
}

void AHVEncounterManager::DoRestart()
{
	const UHVRaidEncounterTuning* T = GetTuning();
	GetWorldTimerManager().ClearTimer(ReinforceTimer);
	DestroyAllCops();
	if (UHVAmmoDropSubsystem* Drops = GetWorld()->GetSubsystem<UHVAmmoDropSubsystem>())
	{
		Drops->ClearAll(); // old boxes go back into the pool
	}
	for (FZoneRuntime& Z : Zones)
	{
		Z.bActivated = false;
		Z.bCleared = false;
		Z.Pending = 0;
		Z.Alive = 0;
	}

	// Where: the adda 3F (RaidStart) or the checkpoint of the zone the player had reached (ZoneStart).
	const int32 Zone = RestartMode == EHVRaidRestartMode::ZoneStart ? FMath::Clamp(HighestZone, 1, Zones.Num()) : 1;
	FTransform PlayerSpot = RaidStartPlayerTransform;
	if (RestartMode == EHVRaidRestartMode::ZoneStart && Zones.IsValidIndex(Zone - 1) && Zones[Zone - 1].bHasCheckpoint)
	{
		PlayerSpot = Zones[Zone - 1].Checkpoint;
	}
	else if (RestartMode == EHVRaidRestartMode::RaidStart && !FindMarker(T->RestartMarkerId, PlayerSpot))
	{
		UE_LOG(LogTemp, Warning, TEXT("HVRaid: no '%s' marker - restarting where the raid began."), *T->RestartMarkerId.ToString());
	}

	AHVPlayerCharacter* Player = GetPlayer();
	if (Player)
	{
		const float Half = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Player->ReviveAt(PlayerSpot.GetLocation() + FVector(0.f, 0.f, Half + 5.f), FRotator(0.f, PlayerSpot.Rotator().Yaw, 0.f));
		if (Player->InventoryComponent && T->RestartAmmoTopUp > 0)
		{
			Player->InventoryComponent->AddAmmo(HVWeaponIds::Pistol(), T->RestartAmmoTopUp); // at least a magazine
		}
	}

	// Bhai: his 3F spot (RaidStart) or beside the player. Ally: beside the player.
	if (Player)
	{
		FTransform BhaiSpot;
		const bool bAtAdda = RestartMode == EHVRaidRestartMode::RaidStart && FindMarker(T->BhaiRestartMarkerId, BhaiSpot);
		const FVector BhaiFeet = bAtAdda ? BhaiSpot.GetLocation() : BesidePlayer(Player, 1.f);
		const FRotator Facing(0.f, Player->GetActorRotation().Yaw, 0.f);
		RestoreCompanion(Bhai.Get(), BhaiFeet, bAtAdda ? FRotator(0.f, BhaiSpot.Rotator().Yaw, 0.f) : Facing);
		RestoreCompanion(Ally.Get(), BesidePlayer(Player, -1.f), Facing);
	}
	bBhaiLowBarked = false;
	bBhaiNearVanBarked = false;
	bAllyWasReloading = false;

	// Mission: clear the failure, back to the escort step (the end screen hides on OnMissionResumed).
	if (UHVMissionSubsystem* Mission = GetMission())
	{
		Mission->ResumeStep(T->EscortStepId);
	}

	// Zones before the restart zone count as done; the restart zone starts again (cops on the street).
	for (int32 i = 0; i < Zone - 1 && i < Zones.Num(); ++i)
	{
		Zones[i].bActivated = true;
		Zones[i].bCleared = true;
	}
	HighestZone = Zone - 1;
	ActivateZone(Zone);

	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, T->RestartFadeTime, FLinearColor::Black, false, false);
	}
	bRestarting = false;
	UE_LOG(LogTemp, Log, TEXT("HVRaid: restarted in place (%s, zone %d)"), RestartMode == EHVRaidRestartMode::ZoneStart ? TEXT("ZoneStart") : TEXT("RaidStart"), Zone);
}

void AHVEncounterManager::RestoreCompanion(AHVNPCCharacter* NPC, const FVector& FeetLocation, const FRotator& Rotation)
{
	if (!NPC)
	{
		return;
	}
	if (NPC->IsDead())
	{
		UE_LOG(LogTemp, Warning, TEXT("HVRaid: %s is dead (not downed) and can't be restored in place."), *NPC->GetName());
		return;
	}
	const FVector Location = FeetLocation + FVector(0.f, 0.f, NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f);
	if (NPC->IsDowned())
	{
		// Same path as the ally's respawn: ragdoll off, body back on the capsule, then Revive (sight, collision, gun).
		NPC->RespawnAt(Location, Rotation);
		NPC->HealthComponent->Revive(1.f);
	}
	else
	{
		NPC->TeleportTo(Location, Rotation, false, true);
	}
	NPC->HealthComponent->ResetHealth();
	if (AHVGangAIController* AI = Cast<AHVGangAIController>(NPC->GetController()))
	{
		AI->ResetForRestart();
		AI->SetControlRotation(Rotation);
	}
}

FVector AHVEncounterManager::BesidePlayer(const AHVPlayerCharacter* Player, float Side) const
{
	// Behind and to one side of the player, on the NavMesh. BP equivalent: Project Point to Navigation.
	const float Offset = GetTuning()->RestartCompanionOffset;
	const FVector Forward = Player->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector(-Forward.Y, Forward.X, 0.f);
	const float Half = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Feet = Player->GetActorLocation() - FVector(0.f, 0.f, Half) - Forward * Offset + Right * (Side * Offset * 0.7f);
	if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation NavLoc;
		if (Nav->ProjectPointToNavigation(Feet, NavLoc, FVector(200.f, 200.f, 300.f)))
		{
			Feet = NavLoc.Location;
		}
	}
	return Feet;
}

bool AHVEncounterManager::FindMarker(FName Id, FTransform& OutTransform) const
{
	if (Id.IsNone())
	{
		return false;
	}
	// 1) an HVMarkerPointComponent with this TargetId (its own transform = feet), 2) an actor tagged with it.
	// Only on a restart, so a world scan is fine. BP equivalent: Get All Actors + Get Components by Class.
	const AActor* Tagged = nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<UHVMarkerPointComponent*> Points;
		It->GetComponents<UHVMarkerPointComponent>(Points);
		for (const UHVMarkerPointComponent* Point : Points)
		{
			if (Point->TargetId == Id && !It->IsA<APawn>())
			{
				OutTransform = Point->GetComponentTransform();
				return true;
			}
		}
		if (!Tagged && It->ActorHasTag(Id))
		{
			Tagged = *It;
		}
	}
	if (Tagged)
	{
		OutTransform = Tagged->GetActorTransform();
		return true;
	}
	return false;
}

// ------------------------------------------------------------------ E: van

bool AHVEncounterManager::IsVanUnlocked() const
{
	return bRaidActive && !bRestarting && (bVanForceUnlocked || HighestZone >= GetTuning()->VanUnlockZone);
}

void AHVEncounterManager::HandleVanReached()
{
	UHVMissionSubsystem* Mission = GetMission();
	if (!bRaidActive || bCompleted || !Mission || Mission->IsFailed())
	{
		return;
	}
	bCompleted = true;
	RaidEndTime = GetWorld()->GetTimeSeconds();
	// Numbers for the card's {Cops} / {Time} tokens (the words stay in DA_Mission_GangWar).
	const int32 Seconds = FMath::FloorToInt(GetElapsedTime());
	FFormatNamedArguments Args;
	Args.Add(TEXT("Cops"), CopsDown);
	Args.Add(TEXT("Time"), FText::AsCultureInvariant(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60)));
	Mission->SetCardFormatArgs(Args);

	GetWorldTimerManager().ClearTimer(WatchTimer);
	GetWorldTimerManager().ClearTimer(ReinforceTimer);
	DeactivateCops();
	Queue.Reset();
	if (UHVAmmoDropSubsystem* Drops = GetWorld()->GetSubsystem<UHVAmmoDropSubsystem>())
	{
		Drops->ClearAll();
	}
	Mission->ClearRestartOverride();
	bRaidActive = false;
	UE_LOG(LogTemp, Log, TEXT("HVRaid: van reached - %d cops down, %d s"), CopsDown, Seconds);
	OnEncounterComplete.Broadcast();
	Mission->PostEvent(HVMissionEvents::RaidVanReached()); // -> RaidComplete step -> MISSION PASSED card
}

float AHVEncounterManager::GetElapsedTime() const
{
	if (!bRaidStarted)
	{
		return 0.f;
	}
	const float End = RaidEndTime >= 0.f ? RaidEndTime : GetWorld()->GetTimeSeconds();
	return FMath::Max(0.f, End - RaidStartTime);
}

// ------------------------------------------------------------------ F: barks

AActor* AHVEncounterManager::GetAllySpeaker() const
{
	const AHVNPCCharacter* A = Ally.Get();
	if (A && !A->IsDead() && !A->IsDowned())
	{
		return const_cast<AHVNPCCharacter*>(A);
	}
	const AHVNPCCharacter* B = Bhai.Get();
	return (B && !B->IsDead() && !B->IsDowned()) ? const_cast<AHVNPCCharacter*>(B) : nullptr;
}

bool AHVEncounterManager::Bark(AActor* Speaker, FName Row, bool bIgnoreCooldown)
{
	// One shared cooldown for every raid line: the ally and Bhai never talk over each other.
	const UHVGangTuning* G = UHVGangTuning::Get(GetWorld());
	UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Speaker || Row.IsNone() || !G->BarkTable || !Dialogue || Dialogue->IsDialogueActive())
	{
		return false;
	}
	if (!bIgnoreCooldown && Now - LastRaidBark < G->RaidBarkCooldown)
	{
		return false;
	}
	if (!Dialogue->PlayBark(G->BarkTable, Row, Speaker)) // subtitle + the row's Voice, if it has one
	{
		return false;
	}
	LastRaidBark = Now;
	return true;
}

void AHVEncounterManager::WatchTick()
{
	if (!bRaidActive || bRestarting)
	{
		return;
	}
	const UHVGangTuning* G = UHVGangTuning::Get(GetWorld());
	// Ally starts a reload -> "Goli bhar raha hoon, cover de!" (edge only).
	if (AHVNPCCharacter* A = Ally.Get())
	{
		const AHVWeaponBase* Gun = A->GetGun();
		const bool bReloading = Gun && Gun->IsReloading() && !A->IsDowned();
		if (bReloading && !bAllyWasReloading)
		{
			Bark(A, G->BarkReloading);
		}
		bAllyWasReloading = bReloading;
	}
	// Bhai close to the van once it is open -> "Van aa gayi, chal baith!" (once per run).
	if (!bBhaiNearVanBarked && IsVanUnlocked() && Bhai.IsValid() && !Bhai->IsDowned())
	{
		if (!Van.IsValid())
		{
			for (TActorIterator<AHVGetawayVan> It(GetWorld()); It; ++It)
			{
				Van = *It;
				break;
			}
		}
		if (Van.IsValid() && FVector::Dist2D(Van->GetActorLocation(), Bhai->GetActorLocation()) <= GetTuning()->BhaiNearVanBarkRadius)
		{
			bBhaiNearVanBarked = Bark(Bhai.Get(), G->BarkBhaiNearVan, true);
		}
	}
}

// ------------------------------------------------------------------ dev helpers

void AHVEncounterManager::DevJumpToZone(int32 ZoneIndex)
{
	if (!bRaidActive || !Zones.IsValidIndex(ZoneIndex - 1))
	{
		return;
	}
	AHVPlayerCharacter* Player = GetPlayer();
	if (Player && Zones[ZoneIndex - 1].bHasCheckpoint)
	{
		const FTransform& CP = Zones[ZoneIndex - 1].Checkpoint;
		const float Half = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Player->TeleportTo(CP.GetLocation() + FVector(0.f, 0.f, Half + 5.f), FRotator(0.f, CP.Rotator().Yaw, 0.f), false, true);
		RestoreCompanion(Bhai.Get(), BesidePlayer(Player, 1.f), Player->GetActorRotation());
		RestoreCompanion(Ally.Get(), BesidePlayer(Player, -1.f), Player->GetActorRotation());
	}
	ActivateZone(ZoneIndex);
}

void AHVEncounterManager::DevKillAliveCops()
{
	for (const FSpawnedCop& Cop : Cops)
	{
		const AHVNPCCharacter* NPC = Cast<AHVNPCCharacter>(Cop.Pawn.Get());
		if (NPC && !Cop.bDead)
		{
			NPC->HealthComponent->Kill(GetPlayer());
		}
	}
}

void AHVEncounterManager::DevHealBhai()
{
	if (AHVNPCCharacter* Me = Bhai.Get(); Me && !Me->IsDowned())
	{
		Me->HealthComponent->ResetHealth();
		bBhaiLowBarked = false;
	}
}

void AHVEncounterManager::DevKillBhai()
{
	if (AHVNPCCharacter* Me = Bhai.Get())
	{
		Me->HealthComponent->ForceDown(nullptr); // his raid "death" -> HandleBhaiDowned -> BhaiDied
	}
}

// ------------------------------------------------------------------ H: dev menu Raid tab

void AHVEncounterManager::RegisterDevMenu()
{
	UHVDevMenuSubsystem* Menu = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	// Weak pointer only: rows never keep the manager alive. BP equivalent: none (C++ lambdas).
	TWeakObjectPtr<AHVEncounterManager> Weak(this);
	const FString Tab = TEXT("Raid");

	FString Section = TEXT("State");
	Menu->AddInfo(this, Tab, Section, TEXT("Raid"), [Weak]()
	{
		if (!Weak.IsValid()) { return FString(); }
		return Weak->bCompleted ? FString(TEXT("complete")) : (Weak->bRaidActive ? FString(TEXT("ACTIVE")) : FString(TEXT("not started")));
	});
	Menu->AddInfo(this, Tab, Section, TEXT("Zone (highest started)"), [Weak]() { return Weak.IsValid() ? FString::FromInt(Weak->HighestZone) : FString(); });
	Menu->AddInfo(this, Tab, Section, TEXT("Cops alive / queued / down"), [Weak]()
	{
		return Weak.IsValid() ? FString::Printf(TEXT("%d / %d / %d"), Weak->GetAliveCopCount(), Weak->Queue.Num(), Weak->CopsDown) : FString();
	});
	Menu->AddInfo(this, Tab, Section, TEXT("Bhai HP"), [Weak]()
	{
		const AHVNPCCharacter* B = Weak.IsValid() ? Weak->Bhai.Get() : nullptr;
		if (!B) { return FString(TEXT("-")); }
		return B->IsDowned() ? FString(TEXT("DOWN (dead)")) : FString::Printf(TEXT("%.0f / %.0f"), B->HealthComponent->GetHealth(), B->HealthComponent->MaxHealth);
	});
	Menu->AddInfo(this, Tab, Section, TEXT("Ally"), [Weak]()
	{
		const AHVNPCCharacter* A = Weak.IsValid() ? Weak->Ally.Get() : nullptr;
		if (!A) { return FString(TEXT("-")); }
		const AHVGangAIController* AI = Cast<AHVGangAIController>(A->GetController());
		if (A->IsDowned())
		{
			return FString::Printf(TEXT("DOWN (back in %.0f s)"), AI ? AI->GetReviveTimeLeft() : 0.f);
		}
		const UEnum* StateEnum = StaticEnum<EHVGangState>();
		return FString::Printf(TEXT("%s, %.0f HP"), AI && StateEnum ? *StateEnum->GetNameStringByValue(int64(AI->GetGangState())) : TEXT("?"), A->HealthComponent->GetHealth());
	});
	Menu->AddInfo(this, Tab, Section, TEXT("Elapsed"), [Weak]()
	{
		const int32 S = Weak.IsValid() ? FMath::FloorToInt(Weak->GetElapsedTime()) : 0;
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	});

	Section = TEXT("Flow");
	Menu->AddButton(this, Tab, Section, TEXT("Start the raid now (posts Raid_Start)"), TEXT("Start"), [Weak]()
	{
		if (!Weak.IsValid()) { return; }
		if (UHVMissionSubsystem* M = Weak->GetMission())
		{
			M->PostEvent(HVMissionEvents::RaidStart()); // completes GoToAdda when it is the current step
		}
		Weak->StartRaid(); // no-op if the event already started it
	});
	Menu->AddCycle(this, Tab, Section, TEXT("Restart mode"),
		[Weak]() { return Weak.IsValid() && Weak->RestartMode == EHVRaidRestartMode::ZoneStart ? FString(TEXT("ZoneStart")) : FString(TEXT("RaidStart (adda)")); },
		[Weak](int32) { if (Weak.IsValid()) { Weak->RestartMode = Weak->RestartMode == EHVRaidRestartMode::ZoneStart ? EHVRaidRestartMode::RaidStart : EHVRaidRestartMode::ZoneStart; } });
	Menu->AddButton(this, Tab, Section, TEXT("Restart the raid now (in place)"), TEXT("Restart"), [Weak]() { if (Weak.IsValid()) { Weak->RestartRaid(); } });
	for (int32 Zone = 1; Zone <= 3; ++Zone)
	{
		Menu->AddButton(this, Tab, Section, FString::Printf(TEXT("Jump to zone %d (checkpoint)"), Zone), TEXT("Jump"),
			[Weak, Zone]() { if (Weak.IsValid()) { Weak->DevJumpToZone(Zone); } });
	}
	Menu->AddButton(this, Tab, Section, TEXT("Unlock the van"), TEXT("Unlock"), [Weak]() { if (Weak.IsValid()) { Weak->DevUnlockVan(); } },
		[Weak]() { return Weak.IsValid() && Weak->IsVanUnlocked() ? FString(TEXT("open")) : FString(TEXT("locked")); });

	Section = TEXT("Cheats");
	Menu->AddButton(this, Tab, Section, TEXT("Kill all alive raid cops"), TEXT("Kill"), [Weak]() { if (Weak.IsValid()) { Weak->DevKillAliveCops(); } });
	Menu->AddButton(this, Tab, Section, TEXT("Heal Bhai"), TEXT("Heal"), [Weak]() { if (Weak.IsValid()) { Weak->DevHealBhai(); } });
	Menu->AddButton(this, Tab, Section, TEXT("Kill Bhai (fails the mission)"), TEXT("Kill"), [Weak]() { if (Weak.IsValid()) { Weak->DevKillBhai(); } });

	// Ammo drops (UHVAmmoDropSubsystem, DA_AmmoDrops).
	Section = TEXT("Ammo drops");
	auto GetDrops = [Weak]() -> UHVAmmoDropSubsystem*
	{
		return Weak.IsValid() && Weak->GetWorld() ? Weak->GetWorld()->GetSubsystem<UHVAmmoDropSubsystem>() : nullptr;
	};
	Menu->AddInfo(this, Tab, Section, TEXT("On floor / pool / drops / kills rolled / miss streak"), [GetDrops]()
	{
		const UHVAmmoDropSubsystem* D = GetDrops();
		return D ? FString::Printf(TEXT("%d / %d / %d / %d / %d"), D->GetActiveCount(), D->GetPoolSize(), D->GetTotalDrops(), D->GetTotalRolls(), D->GetMissStreak()) : FString();
	});
	Menu->AddCycle(this, Tab, Section, TEXT("Drop mode"),
		[GetDrops]()
		{
			const UHVAmmoDropSubsystem* D = GetDrops();
			if (!D) { return FString(); }
			return D->DevMode == EHVAmmoDropDevMode::Always ? FString(TEXT("Always")) : (D->DevMode == EHVAmmoDropDevMode::Off ? FString(TEXT("Off")) : FString(TEXT("Normal (DA_AmmoDrops)")));
		},
		[GetDrops](int32)
		{
			if (UHVAmmoDropSubsystem* D = GetDrops())
			{
				D->DevMode = D->DevMode == EHVAmmoDropDevMode::Normal ? EHVAmmoDropDevMode::Always
					: (D->DevMode == EHVAmmoDropDevMode::Always ? EHVAmmoDropDevMode::Off : EHVAmmoDropDevMode::Normal);
			}
		});
	Menu->AddButton(this, Tab, Section, TEXT("Drop a box 3 m in front of the player"), TEXT("Drop"), [Weak, GetDrops]()
	{
		UHVAmmoDropSubsystem* D = GetDrops();
		const AHVPlayerCharacter* P = Weak.IsValid() ? Weak->GetPlayer() : nullptr;
		if (D && P)
		{
			D->ForceDropAt(P->GetActorLocation() + P->GetActorForwardVector().GetSafeNormal2D() * 300.f);
		}
	});
	Menu->AddButton(this, Tab, Section, TEXT("Clear all boxes"), TEXT("Clear"), [GetDrops]() { if (UHVAmmoDropSubsystem* D = GetDrops()) { D->ClearAll(); } });
}
