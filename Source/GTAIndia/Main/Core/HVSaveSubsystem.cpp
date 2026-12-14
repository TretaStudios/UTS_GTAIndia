#include "Core/HVSaveSubsystem.h"

#include "Combat/HVInventoryComponent.h"
#include "Core/HVCheckpoint.h"
#include "Core/HVGameMode.h"
#include "Core/HVMissionSubsystem.h"
#include "Core/HVSaveGame.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Phase1/HVShopkeeper.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "TimerManager.h"

const FString UHVSaveSubsystem::SlotName = TEXT("HV_Checkpoint");

static FString HVShortMapName(const UWorld* World)
{
	return UGameplayStatics::GetCurrentLevelName(World, true);
}

// ------------------------------------------------------------------ level start

bool UHVSaveSubsystem::HandleLevelStarted(AHVGameMode* GameMode)
{
	UWorld* World = GameMode ? GameMode->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	const bool bLaunch = !bAnyLevelStarted;
	bAnyLevelStarted = true;
	BoundWorld = World;
	BoundGameMode = GameMode;
	PendingCheckpoint = NAME_None;

	// Listen for checkpoint events in this world. BP equivalent: "Bind Event to On Event Posted".
	if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
	{
		Mission->OnEventPosted.AddUniqueDynamic(this, &UHVSaveSubsystem::HandleMissionEvent);
	}
	World->GetTimerManager().SetTimer(PendingTimer, FTimerDelegate::CreateUObject(this, &UHVSaveSubsystem::TryWritePending), 0.5f, true);

	if (!GameMode->bEnableCheckpoints)
	{
		return false;
	}

	// Load what is on disk (small file: synchronous is fine). BP equivalent: "Load Game from Slot".
	UHVSaveGame* Loaded = Cast<UHVSaveGame>(UGameplayStatics::DoesSaveGameExist(SlotName, 0) ? UGameplayStatics::LoadGameFromSlot(SlotName, 0) : nullptr);
	bool bUse = Loaded && Loaded->SaveVersion == HV_SAVE_VERSION && Loaded->MapName == HVShortMapName(World);
	if (bUse && bLaunch && World->IsPlayInEditor() && !GameMode->bContinueFromSaveInEditor)
	{
		bUse = false; // a new PIE session starts clean (Restart inside the session still loads the checkpoint)
	}
	if (!bUse)
	{
		if (Loaded)
		{
			UE_LOG(LogTemp, Log, TEXT("HVSave: ignoring the saved checkpoint (version/map/new session) and deleting it."));
		}
		ClearSave(); // fresh run: an old checkpoint must never come back on a later Restart
		return false;
	}
	CurrentSave = Loaded;
	// Not right now: this runs inside the GameMode's BeginPlay, BEFORE the player's own BeginPlay. The inventory resets
	// itself to "fists only" in its BeginPlay, and it needs its mesh / anim ready to equip a gun, so restoring the weapons
	// here equipped a half-built character (a crash on the phone, where the order is less forgiving than in PIE).
	// Next tick everything has begun play. BP equivalent: "Delay (0.0)" before the restore.
	const TWeakObjectPtr<UHVSaveSubsystem> WeakThis(this);
	const TWeakObjectPtr<UWorld> WeakWorld(World);
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakThis, WeakWorld]()
	{
		if (WeakThis.IsValid() && WeakWorld.IsValid() && WeakThis->CurrentSave)
		{
			WeakThis->ApplySave(WeakWorld.Get(), WeakThis->CurrentSave);
		}
	}));
	return true;
}

void UHVSaveSubsystem::ApplySave(UWorld* World, const UHVSaveGame* Save)
{
	UE_LOG(LogTemp, Log, TEXT("HVSave: restoring checkpoint %s (step %s, money %d)"), *Save->CheckpointId.ToString(),
		*Save->StepId.ToString(), Save->Money);

	if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
	{
		Mission->JumpToStep(Save->StepId); // no rewards are posted: the money is restored below
	}
	if (AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)))
	{
		Player->RestoreFromCheckpoint(Save->Money, Save->Appearance, Save->OwnedWeaponIds, Save->EquippedWeaponId, Save->bHasPistol);
		const AHVCheckpoint* Spot = AHVCheckpoint::Find(World, Save->CheckpointId);
		const FTransform Where = Spot ? Spot->GetActorTransform() : Save->PlayerTransform;
		Player->TeleportTo(Where.GetLocation(), Where.Rotator());
		if (AController* PC = Player->GetController())
		{
			PC->SetControlRotation(Where.Rotator());
		}
	}
	if (Save->bShopkeeperPaid)
	{
		for (TActorIterator<AHVShopkeeper> It(World); It; ++It)
		{
			It->RestorePaid();
		}
	}
	if (UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->RestoreState(Save->bPoliceHasReport, Save->PoliceProfile, Save->PoliceHeat);
	}
}

// ------------------------------------------------------------------ writing

void UHVSaveSubsystem::HandleMissionEvent(FName EventName)
{
	const AHVGameMode* GM = BoundGameMode.Get();
	if (!GM || !GM->bEnableCheckpoints)
	{
		return;
	}
	if (const FName* Id = GM->CheckpointEvents.Find(EventName))
	{
		PendingCheckpoint = *Id; // written once the scene is calm (TryWritePending)
	}
}

void UHVSaveSubsystem::TryWritePending()
{
	UWorld* World = BoundWorld.Get();
	if (PendingCheckpoint.IsNone() || !World)
	{
		return;
	}
	const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>();
	const UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	const UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>();
	const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
	if (!Player || Player->IsDead() || (Mission && Mission->IsFailed()))
	{
		return;
	}
	// Wait for: the surrender / reward dialogue to close, and no witness mid-incident (cowering, running, calling).
	if ((Dialogue && Dialogue->IsDialogueActive()) || (Police && !Police->IsIncidentSettled()))
	{
		return;
	}
	const FName Id = PendingCheckpoint;
	PendingCheckpoint = NAME_None;
	WriteSave(World, Id);
}

void UHVSaveSubsystem::SaveCheckpointNow(UObject* WorldContext, FName CheckpointId)
{
	if (UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr)
	{
		WriteSave(World, CheckpointId.IsNone() ? FName(TEXT("Debug")) : CheckpointId);
	}
}

void UHVSaveSubsystem::WriteSave(UWorld* World, FName CheckpointId)
{
	UHVSaveGame* Save = Cast<UHVSaveGame>(UGameplayStatics::CreateSaveGameObject(UHVSaveGame::StaticClass()));
	Save->SaveVersion = HV_SAVE_VERSION;
	Save->MapName = HVShortMapName(World);
	Save->CheckpointId = CheckpointId;
	Save->SavedAt = FDateTime::Now();

	if (const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
	{
		Save->StepId = Mission->GetCurrentStepId();
	}
	for (TActorIterator<AHVShopkeeper> It(World); It; ++It)
	{
		Save->bShopkeeperPaid |= It->GetState() == EHVShopkeeperState::Paid || It->GetState() == EHVShopkeeperState::Surrendered;
	}
	if (const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)))
	{
		Save->Money = Player->GetMoney();
		Save->Appearance = Player->GetAppearance();
		Save->bHasPistol = Player->HasPistol();
		Save->OwnedWeaponIds = Player->InventoryComponent->GetOwnedIdsInWheelOrder();
		Save->EquippedWeaponId = Player->InventoryComponent->GetEquippedId();
		Save->PlayerTransform = Player->GetActorTransform();
	}
	if (const UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Save->bPoliceHasReport = Police->HasReport();
		Save->PoliceProfile = Police->GetProfile();
		Save->PoliceHeat = Police->GetHeat();
	}
	CurrentSave = Save;
	FlushToDisk();
	UE_LOG(LogTemp, Log, TEXT("HVSave: checkpoint %s written (step %s, money %d, report %d)"), *CheckpointId.ToString(),
		*Save->StepId.ToString(), Save->Money, Save->bPoliceHasReport ? 1 : 0);
	OnCheckpointSaved.Broadcast(CheckpointId);
}

void UHVSaveSubsystem::RefreshPoliceState(UWorld* World)
{
	if (!CurrentSave || !World)
	{
		return;
	}
	if (const UHVPoliceMemorySubsystem* Police = World->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		CurrentSave->bPoliceHasReport = Police->HasReport();
		CurrentSave->PoliceProfile = Police->GetProfile();
		CurrentSave->PoliceHeat = Police->GetHeat();
		FlushToDisk();
	}
}

void UHVSaveSubsystem::FlushToDisk()
{
	if (CurrentSave)
	{
		// Async: no hitch on the phone. BP equivalent: "Async Save Game to Slot".
		UGameplayStatics::AsyncSaveGameToSlot(CurrentSave, SlotName, 0);
	}
}

void UHVSaveSubsystem::ClearSave()
{
	CurrentSave = nullptr;
	PendingCheckpoint = NAME_None;
	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		UGameplayStatics::DeleteGameInSlot(SlotName, 0); // BP equivalent: "Delete Game in Slot"
	}
}

void UHVSaveSubsystem::ClearSaveAndRestart(UObject* WorldContext)
{
	ClearSave();
	if (UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr)
	{
		if (UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>())
		{
			Mission->RestartLevel();
		}
	}
}

FName UHVSaveSubsystem::GetCheckpointId() const
{
	return CurrentSave ? CurrentSave->CheckpointId : NAME_None;
}

FString UHVSaveSubsystem::DescribeSave() const
{
	if (!CurrentSave)
	{
		return PendingCheckpoint.IsNone() ? FString(TEXT("none")) : FString::Printf(TEXT("none (pending %s)"), *PendingCheckpoint.ToString());
	}
	return FString::Printf(TEXT("%s, step %s @ %s%s"), *CurrentSave->CheckpointId.ToString(), *CurrentSave->StepId.ToString(),
		*CurrentSave->SavedAt.ToString(TEXT("%H:%M:%S")),
		PendingCheckpoint.IsNone() ? TEXT("") : *FString::Printf(TEXT(" (pending %s)"), *PendingCheckpoint.ToString()));
}
