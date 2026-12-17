#include "Gangwar/HVGangAIController.h"

#include "AI/HVNPCCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVGunData.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVInventoryComponent.h"
#include "Combat/HVWeaponBase.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Cover/HVPlayerCoverComponent.h"
#include "Cover/HVShooterBrainComponent.h"
#include "Cover/HVSquadSubsystem.h"
#include "AI/HVNPCRouteComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gangwar/HVGangTuning.h"
#include "Gangwar/HVRaidCopAIController.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVCop.h"
#include "Police/HVCopAIController.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "TimerManager.h"

namespace
{
	constexpr float GGangThinkInterval = 0.1f; // 10 Hz like every NPC brain (plan section 5)
	constexpr float GPunchRange = 170.f;   // same reach as the civilian self-defense swing

	float GangRandIn(const FVector2D& Range)
	{
		return FMath::FRandRange(Range.X, FMath::Max(Range.X, Range.Y));
	}
}

AHVGangAIController::AHVGangAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) // passes the crowd path-following component up (AHVNPCAIController)
{
}

const UHVGangTuning* AHVGangAIController::GetTuning() const
{
	return UHVGangTuning::Get(GetWorld());
}

AHVPlayerCharacter* AHVGangAIController::GetPlayer() const
{
	return Cast<AHVPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); // BP: "Get Player Pawn" + Cast
}

EHVGangRole AHVGangAIController::GetRole() const
{
	// No role set (older BP_Gang_Ally) = a follower, which is what this controller did before step F.
	const AHVNPCCharacter* Me = GetNPC();
	const EHVGangRole MyRole = Me ? Me->GangRole : EHVGangRole::None;
	return MyRole == EHVGangRole::None ? EHVGangRole::Follower : MyRole;
}

void AHVGangAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// The post = where he was placed, facing the way he was placed (guards come back here).
	PostLocation = InPawn->GetActorLocation();
	PostRotation = InPawn->GetActorRotation();
	if (GetRole() == EHVGangRole::Guard)
	{
		GangState = EHVGangState::Guard;
	}
	else
	{
		// Bhai in the raid (bRaidEscortee) joins at once; normal followers may wait for the player (RecruitRadius).
		GangState = (GetTuning()->RecruitRadius > 0.f && !bRaidEscortee) ? EHVGangState::Idle : EHVGangState::Follow;
	}
	// M5 gaps: followers go down instead of dying and deal reduced damage. Guards stay mortal.
	if (AHVNPCCharacter* Me = GetNPC())
	{
		if (GetRole() == EHVGangRole::Follower)
		{
			const UHVGangTuning* T = GetTuning();
			Me->HealthComponent->bCanBeDowned = T->bFollowersCanBeDowned;
			Me->OutgoingDamageScale = T->FollowerDamageScale;
			// BP equivalent: Bind Event to On Downed / On Revived.
			Me->HealthComponent->OnDowned.AddUniqueDynamic(this, &AHVGangAIController::HandleDowned);
			Me->HealthComponent->OnRevived.AddUniqueDynamic(this, &AHVGangAIController::HandleRevived);
		}
	}
	// BP equivalent: "Set Timer by Event" (looping) -> Think.
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &AHVGangAIController::Think, GGangThinkInterval, true, FMath::FRandRange(0.f, GGangThinkInterval));
}

void AHVGangAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	GetWorldTimerManager().ClearTimer(ReviveTimer);
	if (const AHVNPCCharacter* Me = GetNPC())
	{
		Me->HealthComponent->OnDowned.RemoveDynamic(this, &AHVGangAIController::HandleDowned);
		Me->HealthComponent->OnRevived.RemoveDynamic(this, &AHVGangAIController::HandleRevived);
	}
	ShooterBrain->StopFight();
	Super::OnUnPossess();
}

void AHVGangAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThinkTimer);
		World->GetTimerManager().ClearTimer(ReviveTimer);
	}
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------------ down / revive (M5 gaps)

void AHVGangAIController::ApplyDamageScale()
{
	AHVNPCCharacter* Me = GetNPC();
	if (!Me || GetRole() != EHVGangRole::Follower)
	{
		return; // guards keep their normal damage
	}
	const UHVGangTuning* T = GetTuning();
	Me->OutgoingDamageScale = (GrudgeTarget.IsValid() && T->bGrudgeFullDamage) ? 1.f : T->FollowerDamageScale;
}

void AHVGangAIController::HandleDowned(AActor* Victim, AActor* Causer)
{
	// BP equivalent: Event "On Downed" -> stop fighting -> Set Timer (Revive Time) -> Revive.
	ShooterBrain->StopFight(); // frees the cover point and the peek token
	ShooterHoldFire();
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	FightTarget.Reset();
	GrudgeTarget.Reset();
	bWar = false;
	ApplyDamageScale();
	SetGangState(EHVGangState::Down);
	GetWorldTimerManager().SetTimer(ReviveTimer, this, &AHVGangAIController::ReviveNow, FMath::Max(1.f, GetTuning()->ReviveTime), false);
}

void AHVGangAIController::HandleRevived(AActor* Victim)
{
	GetWorldTimerManager().ClearTimer(ReviveTimer);
	if (GangState == EHVGangState::Down)
	{
		SetGangState(EHVGangState::Follow);
	}
	NextTargetCheck = 0.f; // look for cops again at once
}

void AHVGangAIController::ReviveNow()
{
	AHVNPCCharacter* Me = GetNPC();
	if (Me && Me->HealthComponent && Me->HealthComponent->IsDowned())
	{
		const UHVGangTuning* T = GetTuning();
		const bool bRespawn = Me->IsBodyRagdolledDown(); // Respawn style: the same actor reappears behind the player
		if (bRespawn)
		{
			FVector Loc;
			FRotator Rot;
			FindRespawnPoint(Loc, Rot); // falls back to his original spot inside
			Me->RespawnAt(Loc, Rot);
		}
		// Fires OnRevived -> HandleRevived (state Follow) + AHVNPCCharacter::ExitDowned (sight, collision, gun).
		Me->HealthComponent->Revive(bRespawn ? T->RespawnHealthFraction : T->ReviveHealthFraction);
	}
}

bool AHVGangAIController::FindRespawnPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	const AHVNPCCharacter* Me = GetNPC();
	const AHVPlayerCharacter* Player = GetPlayer();
	const UHVGangTuning* T = GetTuning();
	OutLocation = PostLocation; // fallback: where he was placed
	OutRotation = PostRotation;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Me || !Player || !Nav)
	{
		return false;
	}

	// Camera (where the player looks): behind = opposite its yaw. BP equivalent: Get Player Camera Manager.
	FVector CamLoc = Player->GetActorLocation();
	FVector CamForward = Player->GetActorForwardVector();
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			CamLoc = PC->PlayerCameraManager->GetCameraLocation();
			CamForward = PC->PlayerCameraManager->GetCameraRotation().Vector();
		}
	}
	const FVector Back = FVector(-CamForward.X, -CamForward.Y, 0.f).GetSafeNormal();
	const float HalfHeight = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GangRespawnView), false);
	Params.AddIgnoredActor(Player);
	Params.AddIgnoredActor(Me);

	for (int32 Try = 0; Try < FMath::Max(1, T->RespawnTries); ++Try)
	{
		const float Dist = GangRandIn(T->RespawnDistance);
		const FVector Dir = Back.RotateAngleAxis(FMath::FRandRange(-60.f, 60.f), FVector::UpVector);
		FNavLocation NavLoc;
		if (!Nav->ProjectPointToNavigation(Player->GetActorLocation() + Dir * Dist, NavLoc, FVector(300.f, 300.f, 500.f)))
		{
			continue;
		}
		// Off camera: outside the view cone, or something solid between the camera and the spot.
		const bool bOutsideView = FVector::DotProduct((NavLoc.Location - CamLoc).GetSafeNormal(), CamForward) < 0.2f;
		FHitResult Hit;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, CamLoc, NavLoc.Location + FVector(0.f, 0.f, 90.f), ECC_Visibility, Params);
		if (!bOutsideView && !bBlocked)
		{
			continue;
		}
		OutLocation = NavLoc.Location + FVector(0.f, 0.f, HalfHeight + 2.f);
		OutRotation = FRotator(0.f, (Player->GetActorLocation() - OutLocation).Rotation().Yaw, 0.f); // facing the player
		return true;
	}
	return false;
}

float AHVGangAIController::GetReviveTimeLeft() const
{
	return GetWorldTimerManager().IsTimerActive(ReviveTimer) ? GetWorldTimerManager().GetTimerRemaining(ReviveTimer) : 0.f;
}

void AHVGangAIController::SetGangState(EHVGangState NewState)
{
	if (GangState == NewState)
	{
		return;
	}
	if (GangState == EHVGangState::Fight || GangState == EHVGangState::Hunt)
	{
		ShooterBrain->StopFight(); // free the cover point and tokens
		ShooterHoldFire();
		ClearFocus(EAIFocusPriority::Gameplay);
	}
	GangState = NewState;
}

bool AHVGangAIController::IsHostileFighter(const AHVCharacterBase* Other)
{
	// Only cops who are actually fighting (chasing or in combat). A cop on patrol or taking a bribe is left alone.
	if (!Other || Other->IsDead() || Other->IsDowned())
	{
		return false; // dead or downed: never a target (M5 gaps)
	}
	// Phase 2 raid cops (not an AHVCop): fighting = Fight state of their own brain.
	if (const AHVRaidCopAIController* Raid = Cast<AHVRaidCopAIController>(Other->GetController()))
	{
		return Raid->GetRaidState() == EHVRaidCopState::Fight;
	}
	const AHVCop* Cop = Cast<AHVCop>(Other);
	if (!Cop)
	{
		return false;
	}
	const AHVCopAIController* CopAI = Cast<AHVCopAIController>(Cop->GetController());
	return CopAI && (CopAI->GetCopState() == EHVCopState::Combat || CopAI->GetCopState() == EHVCopState::Chase);
}

void AHVGangAIController::HandlePawnDamaged(AActor* InAttacker, float Damage)
{
	// No civilian self-defense (fists / running away). A cop who hurts him becomes his target.
	// The PLAYER's hits arrive through ReportPlayerAttack instead (step F grudge).
	const AHVCharacterBase* Hitter = Cast<AHVCharacterBase>(InAttacker);
	const AHVNPCCharacter* Me = GetNPC();
	if (Me && !Me->IsDead() && !Me->IsDowned() && Hitter && Hitter->Team == EHVTeam::Police && !Hitter->IsDead() && !IsHunting())
	{
		FightTarget = InAttacker;
		if (GangState != EHVGangState::Idle)
		{
			SetGangState(EHVGangState::Fight);
		}
	}
}

void AHVGangAIController::ResetForRestart()
{
	// BP equivalent: Stop Movement + Clear Focus + reset the state variables.
	ShooterBrain->StopFight();
	ShooterHoldFire();
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	FightTarget.Reset();
	GrudgeTarget.Reset();
	bWar = false;
	bEscortActive = false;
	ApplyDamageScale();
	GangState = GetRole() == EHVGangRole::Guard ? EHVGangState::Guard : EHVGangState::Follow;
	NextTargetCheck = 0.f;
	if (AHVNPCCharacter* Me = GetNPC())
	{
		PostLocation = Me->GetActorLocation();
		PostRotation = Me->GetActorRotation();
		Me->ResetFriendlyFireState(); // A5: hit count + bark cooldown + bPlayerFriendlyFire back to the tuning value
	}
}

// ------------------------------------------------------------------ grudge (step F)

void AHVGangAIController::ReportPlayerAttack(AHVNPCCharacter* Victim, AActor* Player)
{
	if (!Victim || !Player || !Victim->GetWorld())
	{
		return;
	}
	if (Victim->GangRole == EHVGangRole::Boss)
	{
		// "Bhai pe haath?!" - every living gang member hunts the player. The first one says the line.
		// BP equivalent: "Get All Actors Of Class" (NPC) -> filter by Gang Role -> call Start Grudge.
		bool bBarked = false;
		for (TActorIterator<AHVNPCCharacter> It(Victim->GetWorld()); It; ++It)
		{
			AHVNPCCharacter* Member = *It;
			AHVGangAIController* AI = Member ? Cast<AHVGangAIController>(Member->GetController()) : nullptr;
			if (AI && Member != Victim && !Member->IsDead() && Member->GangRole != EHVGangRole::Boss)
			{
				AI->StartGrudge(Player, true, !bBarked);
				bBarked = true;
			}
		}
		return;
	}
	if (AHVGangAIController* AI = Cast<AHVGangAIController>(Victim->GetController()))
	{
		AI->StartGrudge(Player, false, true); // only the one you hit
	}
}

void AHVGangAIController::HandleFriendlyFire(AHVNPCCharacter* Victim, AActor* Player)
{
	UWorld* World = Victim ? Victim->GetWorld() : nullptr;
	if (!World || !Player || Victim->IsDead() || Victim->IsDowned())
	{
		return;
	}
	// Already after the player (grudge / war): keep the old behaviour, no complaining.
	if (Victim->IsHuntingActor(Player))
	{
		ReportPlayerAttack(Victim, Player);
		return;
	}
	const UHVGangTuning* T = UHVGangTuning::Get(World);
	const float Now = World->GetTimeSeconds();
	UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	// Subtitle bark with the per-NPC cooldown. BP equivalent: Branch (time since last > cooldown) -> Play Bark.
	auto Say = [&](FName Row, bool bIgnoreCooldown)
	{
		if (Row.IsNone() || !Dialogue || !T->BarkTable)
		{
			return;
		}
		if (!bIgnoreCooldown && Now - Victim->LastFriendlyFireBarkTime < T->FriendlyFireBarkCooldown)
		{
			return;
		}
		Victim->LastFriendlyFireBarkTime = Now;
		Dialogue->PlayBark(T->BarkTable, Row, Victim);
	};

	if (Victim->GangRole == EHVGangRole::Boss)
	{
		// Count hits inside the window. BP equivalent: an array of times, "Remove If older than window", Length.
		Victim->FriendlyFireHitTimes.RemoveAll([Now, T](float Time) { return Now - Time > T->BhaiWarHitWindow; });
		Victim->FriendlyFireHitTimes.Add(Now);
		const int32 Hits = Victim->FriendlyFireHitTimes.Num();
		const int32 WarAt = FMath::Max(1, T->BhaiWarHitCount);
		if (Hits >= WarAt)
		{
			Victim->FriendlyFireHitTimes.Reset();
			ReportPlayerAttack(Victim, Player); // the existing Bhai war (the whole gang hunts you)
		}
		else if (Hits == WarAt - 1)
		{
			Say(T->BhaiWarningBarkRow, true); // the last warning always plays
		}
		else
		{
			Say(T->BhaiFriendlyFireBarkRow, false);
		}
		return;
	}

	if (T->FriendlyFireBarkRows.Num() > 0)
	{
		Say(T->FriendlyFireBarkRows[FMath::RandRange(0, T->FriendlyFireBarkRows.Num() - 1)], false);
	}
	if (T->bPersonalGrudgeOnFriendlyFire)
	{
		ReportPlayerAttack(Victim, Player); // only the one you hit
	}
}

void AHVGangAIController::StartGrudge(AActor* Player, bool bBhaiWar, bool bBark)
{
	const AHVNPCCharacter* Me = GetNPC();
	if (!Player || !Me || Me->IsDead())
	{
		return;
	}
	const bool bNew = !GrudgeTarget.IsValid() || (bBhaiWar && !bWar);
	GrudgeTarget = Player;
	LastGrudgeHit = GetWorld()->GetTimeSeconds();
	bWar = bWar || bBhaiWar;
	ApplyDamageScale(); // a hunter hurts the player for real
	if (bNew)
	{
		FightTarget.Reset(); // the cops can wait
		if (bBark)
		{
			Bark(bBhaiWar ? GetTuning()->BarkBhaiAttacked : GetTuning()->BarkGrudge, true);
		}
	}
}

void AHVGangAIController::EndGrudge(bool bBark)
{
	if (!GrudgeTarget.IsValid() && !bWar)
	{
		return;
	}
	if (bBark)
	{
		Bark(GetTuning()->BarkForget, true); // "Chal nikal..."
	}
	GrudgeTarget.Reset();
	bWar = false;
	ApplyDamageScale(); // back to the follower scale
	StopMovement();
	if (AHVNPCCharacter* Me = GetNPC())
	{
		Me->HolsterGun();
	}
	SetGangState(GetRole() == EHVGangRole::Guard ? EHVGangState::Return : EHVGangState::Follow);
}

bool AHVGangAIController::UsesFistsInGrudge() const
{
	// War = guns for everyone. A follower's own grudge = fists (user's pick), unless the tuning says otherwise.
	return !bWar && GetRole() == EHVGangRole::Follower && GetTuning()->bFollowerGrudgeUsesFists;
}

// ------------------------------------------------------------------ think

void AHVGangAIController::Think()
{
	AHVNPCCharacter* Me = GetNPC();
	if (!Me || Me->IsDead())
	{
		SetGangState(EHVGangState::Idle);
		return;
	}
	const UHVGangTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();

	// Downed: do nothing until the revive timer (or ReviveNow) gets him up.
	if (Me->IsDowned())
	{
		return;
	}

	// Grudge first: he is after the player.
	if (const AActor* Grudge = GrudgeTarget.Get())
	{
		const AHVCharacterBase* GrudgeChar = Cast<AHVCharacterBase>(Grudge);
		const float Dist = FVector::Dist2D(Me->GetActorLocation(), Grudge->GetActorLocation());
		const bool bTargetGone = GrudgeChar && GrudgeChar->IsDead();
		const bool bForget = bWar
			? (T->BhaiWarForgetTime > 0.f && Now - LastGrudgeHit > T->BhaiWarForgetTime)
			: (Now - LastGrudgeHit > T->GrudgeForgetTime || Dist > T->GrudgeBreakDistance);
		if (bTargetGone || bForget)
		{
			EndGrudge(!bTargetGone);
		}
		else
		{
			SetGangState(EHVGangState::Hunt);
			TickHunt(GGangThinkInterval);
			return;
		}
	}
	else if (bWar || GangState == EHVGangState::Hunt)
	{
		EndGrudge(false); // the player actor is gone (respawn / level change)
	}

	if (GetRole() == EHVGangRole::Guard)
	{
		ThinkGuard(Now);
	}
	else
	{
		ThinkFollower(Now);
	}
}

void AHVGangAIController::ThinkFollower(float Now)
{
	AHVNPCCharacter* Me = GetNPC();
	AHVPlayerCharacter* Player = GetPlayer();
	const UHVGangTuning* T = GetTuning();
	if (!Player || Player->IsDead())
	{
		SetGangState(EHVGangState::Follow);
		StopMovement();
		return;
	}
	const float PlayerDist = FVector::Dist2D(Me->GetActorLocation(), Player->GetActorLocation());

	if (GangState == EHVGangState::Idle)
	{
		if (T->RecruitRadius <= 0.f || PlayerDist <= T->RecruitRadius)
		{
			SetGangState(EHVGangState::Follow); // joins you
		}
		return;
	}

	if (Now >= NextTargetCheck)
	{
		NextTargetCheck = Now + T->TargetRecheckInterval;
		PickTarget(Me->GetActorLocation(), T->EngageRange);
	}
	const bool bWantFight = FightTarget.IsValid() && PlayerDist <= T->FollowLeash;
	SetGangState(bWantFight ? EHVGangState::Fight : EHVGangState::Follow);

	if (GangState == EHVGangState::Fight)
	{
		// Cover fight with cover searched around the PLAYER (allies stay at your side).
		ShooterBrain->SetSearchAnchor(Player, T->CoverNearPlayerRadius);
		TickGunFight(GGangThinkInterval, FightTarget.Get());
		WatchPlayerForCoverFire();
	}
	else
	{
		TickFollow(GGangThinkInterval);
	}
}

void AHVGangAIController::ThinkGuard(float Now)
{
	// Bhai's bodyguard: cops fighting near his post -> fight them from cover near the post; else back to the post.
	AHVNPCCharacter* Me = GetNPC();
	const UHVGangTuning* T = GetTuning();
	// While escorting, "near the post" means near where he is now (the post is far away or not chosen yet).
	const FVector Anchor = bEscortActive ? Me->GetActorLocation() : PostLocation;
	if (Now >= NextTargetCheck)
	{
		NextTargetCheck = Now + T->TargetRecheckInterval;
		PickTarget(Anchor, T->GuardEngageRange);
	}
	if (AActor* Target = FightTarget.Get())
	{
		SetGangState(EHVGangState::Fight);
		ShooterBrain->SetSearchAnchorPoint(Anchor, T->GuardCoverRadius);
		TickGunFight(GGangThinkInterval, Target);
		return;
	}
	if (GangState == EHVGangState::Fight)
	{
		Me->HolsterGun(); // fight over
		SetGangState(EHVGangState::Return);
	}
	if (bEscortActive)
	{
		TickEscort(Now); // a fight only paused the escort: carry on behind the leader
		return;
	}
	TickGuardPost();
}

// ------------------------------------------------------------------ escort (Mission 1 end)

void AHVGangAIController::SetPost(const FVector& Location, const FRotator& Rotation)
{
	PostLocation = Location;
	PostRotation = Rotation;
}

void AHVGangAIController::BeginEscort(AActor* Leader, int32 Index, int32 Count)
{
	if (!Leader || GetRole() != EHVGangRole::Guard)
	{
		return;
	}
	const UHVGangTuning* T = GetTuning();
	EscortLeader = Leader;
	EscortIndex = Index;
	EscortCount = FMath::Max(1, Count);
	EscortSideSign = (Index % 2 == 0) ? -1.f : 1.f; // guards alternate left / right of Bhai
	EscortStartTime = GetWorld()->GetTimeSeconds() + (Index + 1) * GangRandIn(T->EscortStagger); // staggered: nobody in front of him
	bEscortActive = true;
	bPostFromEscort = false;
	// Not hunting the player: the caller filters those. A fight already running keeps going (ThinkGuard resumes the escort after).
	if (GangState != EHVGangState::Fight && GangState != EHVGangState::Hunt)
	{
		SetGangState(EHVGangState::Escort);
	}
}

void AHVGangAIController::TickEscort(float Now)
{
	AHVNPCCharacter* Me = GetNPC();
	const UHVGangTuning* T = GetTuning();
	const AActor* Leader = EscortLeader.Get();
	const UHVNPCRouteComponent* Route = Leader ? Leader->FindComponentByClass<UHVNPCRouteComponent>() : nullptr;
	if (!Leader || !Route || !Route->IsRouteActive())
	{
		FinishEscort(Leader); // leader arrived (or is gone): take a spot around his destination
		return;
	}
	SetGangState(EHVGangState::Escort);
	if (Now < EscortStartTime)
	{
		return; // staggered start: wait a moment
	}

	// Slot: BEHIND and beside the leader (his facing is the way he walks), never in his lane.
	const FVector LeaderLoc = Leader->GetActorLocation();
	FVector Forward = Leader->GetVelocity().GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		Forward = Leader->GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Right = FVector(-Forward.Y, Forward.X, 0.f);
	const float Spread = EscortCount > 1 ? float(EscortIndex) / float(EscortCount - 1) : 0.f;
	const float Back = FMath::Lerp(T->EscortSlotDistance.X, T->EscortSlotDistance.Y, Spread);
	const float Side = EscortSideSign * FMath::Max(T->EscortSlotSide * (1.f + (EscortIndex / 2)), T->EscortLaneHalfWidth + 40.f); // lane: never closer than this to his line
	FVector Slot = LeaderLoc - Forward * Back + Right * Side;

	// On the NavMesh (BP equivalent: "Project Point to Navigation").
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation NavLoc;
		if (Nav->ProjectPointToNavigation(Slot, NavLoc, FVector(150.f, 150.f, 300.f)))
		{
			Slot = NavLoc.Location;
		}
		else
		{
			Slot = LeaderLoc; // no mesh there: follow him directly
		}
	}
	const float Dist = FVector::Dist2D(Me->GetActorLocation(), Slot);
	if (Dist > T->EscortSlotAcceptance)
	{
		UseMovingStyle(Dist > T->EscortRunDistance ? EALSGait::Running : EALSGait::Walking);
		MoveToPointThrottled(Slot, T->EscortSlotAcceptance * 0.5f, 0.5f);
	}
	else if (GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		StopMovement();
	}
}

void AHVGangAIController::FinishEscort(const AActor* Leader)
{
	bEscortActive = false;
	AHVNPCCharacter* Me = GetNPC();
	FVector SpotLoc = PostLocation;
	FRotator SpotRot = PostRotation;
	if (Me && Leader && FindEscortFitPoint(Leader, SpotLoc, SpotRot))
	{
		SetPost(SpotLoc, SpotRot); // the new post: after a fight he walks back HERE
		bPostFromEscort = true;
	}
	SetGangState(EHVGangState::Return); // TickGuardPost walks to the post, then stands facing PostRotation
}

bool AHVGangAIController::FindEscortFitPoint(const AActor* Leader, FVector& OutLocation, FRotator& OutRotation) const
{
	const AHVNPCCharacter* Me = GetNPC();
	const UHVNPCRouteComponent* Route = Leader->FindComponentByClass<UHVNPCRouteComponent>();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Me || !Nav)
	{
		return false;
	}
	const UHVGangTuning* T = GetTuning();
	// Destination = feet position where the leader stopped; his facing = the way he looks (the "door" side).
	const float HalfHeight = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Dest = Route ? Route->GetDestination() + FVector(0.f, 0.f, HalfHeight) : Leader->GetActorLocation();
	const FRotator Facing = Route ? FRotator(0.f, Route->GetFinalFacing().Yaw, 0.f) : Leader->GetActorRotation();
	const FVector DoorDir = Facing.Vector();

	// Other guards' spots (their chosen post when an escort already placed them, else where they stand) + the leader.
	TArray<FVector> Taken;
	Taken.Add(Leader->GetActorLocation());
	for (TActorIterator<AHVGangAIController> It(GetWorld()); It; ++It)
	{
		const AHVGangAIController* Other = *It;
		if (Other != this && Other->GetPawn() && Other->GetRole() == EHVGangRole::Guard)
		{
			Taken.Add(Other->bPostFromEscort ? Other->PostLocation : Other->GetPawn()->GetActorLocation());
		}
	}

	auto IsFree = [&](const FVector& P)
	{
		for (const FVector& Other : Taken)
		{
			if (FVector::Dist2D(P, Other) < T->EscortFitSpacing)
			{
				return false;
			}
		}
		return true;
	};
	auto OnDoorLine = [&](const FVector& P)
	{
		const FVector ToP = (P - Dest).GetSafeNormal2D();
		return !ToP.IsNearlyZero() && FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ToP, DoorDir), -1.f, 1.f))) < T->EscortDoorwayHalfAngle;
	};

	FNavLocation Best;
	bool bFound = false;
	for (int32 Try = 0; Try < FMath::Max(1, T->EscortFitTries) && !bFound; ++Try)
	{
		// BP equivalent: "Get Random Reachable Point In Radius" (from the destination, then filtered).
		FNavLocation Cand;
		if (!Nav->GetRandomReachablePointInRadius(Dest, T->EscortFitRadius.Y, Cand))
		{
			continue;
		}
		const float D = FVector::Dist2D(Cand.Location, Dest);
		if (D < T->EscortFitRadius.X || FMath::Abs(Cand.Location.Z - (Dest.Z - HalfHeight)) > T->EscortFitHeightTolerance)
		{
			continue;
		}
		if (OnDoorLine(Cand.Location) || !IsFree(Cand.Location))
		{
			continue;
		}
		Best = Cand;
		bFound = true;
	}
	if (!bFound)
	{
		// Fallback: the nearest reachable point to the destination (may be crowded, never nowhere).
		bFound = Nav->ProjectPointToNavigation(Dest, Best, FVector(300.f, 300.f, 300.f));
	}
	if (!bFound)
	{
		return false;
	}
	OutLocation = Best.Location + FVector(0.f, 0.f, HalfHeight + 2.f);
	OutRotation = Facing; // faces the way the leader faces (toward the door side)
	return true;
}

void AHVGangAIController::TickGuardPost()
{
	AHVNPCCharacter* Me = GetNPC();
	const UHVGangTuning* T = GetTuning();
	if (FVector::Dist2D(Me->GetActorLocation(), PostLocation) > T->GuardPostAcceptance)
	{
		// BP equivalent: AI MoveTo (Location = post).
		SetGangState(EHVGangState::Return);
		UseMovingStyle(EALSGait::Walking);
		MoveToPointThrottled(PostLocation, T->GuardPostAcceptance * 0.5f, 1.f);
		return;
	}
	if (GangState != EHVGangState::Guard)
	{
		// Arrived: stand still, facing the way he was placed. BP: Stop Movement + Set Focal Point.
		StopMovement();
		SetGangState(EHVGangState::Guard);
		UseFacingStyle(nullptr);
		SetFocalPoint(PostLocation + PostRotation.Vector() * 1000.f, EAIFocusPriority::Gameplay);
	}
}

void AHVGangAIController::PickTarget(const FVector& Centre, float Range)
{
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	// Keep the current target while he is still a valid fighter in range (no flip-flopping between two cops).
	const AHVCharacterBase* Current = Cast<AHVCharacterBase>(FightTarget.Get());
	if (IsHostileFighter(Current) && FVector::Dist2D(Current->GetActorLocation(), Centre) <= Range)
	{
		return;
	}
	AHVCharacterBase* Best = nullptr;
	float BestDistSq = FMath::Square(Range);
	auto Consider = [&](AHVCharacterBase* Candidate)
	{
		if (!IsHostileFighter(Candidate))
		{
			return;
		}
		const float DistSq = FVector::DistSquared2D(Candidate->GetActorLocation(), Centre);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	};
	if (Police)
	{
		for (AHVCop* Cop : Police->GetCops())
		{
			Consider(Cop);
		}
	}
	// Phase 2 raid cops are plain NPCs, not AHVCop: found through their own controllers (a handful, twice a second).
	for (TActorIterator<AHVRaidCopAIController> It(GetWorld()); It; ++It)
	{
		Consider(Cast<AHVCharacterBase>(It->GetPawn()));
	}
	FightTarget = Best;
}

void AHVGangAIController::TickFollow(float Dt)
{
	AHVNPCCharacter* Me = GetNPC();
	AHVPlayerCharacter* Player = GetPlayer();
	const UHVGangTuning* T = GetTuning();
	const float Dist = FVector::Dist2D(Me->GetActorLocation(), Player->GetActorLocation());
	const float FollowDist = FollowDistanceOverride > 0.f ? FollowDistanceOverride : T->FollowDistance; // Bhai: his own
	if (Dist > FollowDist)
	{
		// BP equivalent: AI MoveTo (Target Actor = player), run when far behind.
		UseMovingStyle(Dist > T->FollowRunDistance ? EALSGait::Running : EALSGait::Walking);
		MoveToActorThrottled(Player, FollowDist * 0.7f, 0.5f);
	}
	else if (GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		StopMovement();
	}
}

void AHVGangAIController::TickHunt(float Dt)
{
	AActor* Target = GrudgeTarget.Get();
	if (!Target)
	{
		return;
	}
	if (UsesFistsInGrudge())
	{
		TickFistHunt(Target);
		return;
	}
	ShooterBrain->ClearSearchAnchor(); // cover around the player he hunts (the normal search)
	TickGunFight(Dt, Target);
}

void AHVGangAIController::TickFistHunt(AActor* Target)
{
	// Same steps as the civilian fist fight (AHVNPCAIController::DefenseTick), without the bravery / running away.
	AHVNPCCharacter* Me = GetNPC();
	UHVCombatComponent* Combat = Me->CombatComponent;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Me->GetGun())
	{
		Me->HolsterGun();
	}
	const float Dist = FVector::Dist2D(Target->GetActorLocation(), Me->GetActorLocation());
	if (Dist <= GPunchRange)
	{
		StopMovement();
		UseFacingStyle(Target);
		if (Combat && !Combat->IsAttacking() && !Combat->IsStaggered() && Now - LastPunchTime >= GetTuning()->GrudgePunchInterval)
		{
			LastPunchTime = Now;
			Combat->RequestAttack(); // his MeleeData combo. BP equivalent: call the attack event.
		}
	}
	else if (!Combat || !Combat->IsAttacking())
	{
		UseMovingStyle(EALSGait::Running);
		MoveToActorThrottled(Target, 100.f);
	}
}

void AHVGangAIController::TickGunFight(float Dt, AActor* Target)
{
	AHVNPCCharacter* Me = GetNPC();
	const UHVGangTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Target)
	{
		return;
	}
	if (!Me->GetGun() && Me->DrawGun())
	{
		NextShotTime = FMath::Max(NextShotTime, Now + T->FirstShotDelay);
	}
	bSeesTarget = LineOfSightTo(Target); // one visibility trace at 10 Hz. BP: "Line of Sight To"

	if (Me->GetGun() && ShooterBrain->TickFight(Dt, Target, bSeesTarget))
	{
		if (ShooterBrain->ConsumeStartedCoverFire())
		{
			Bark(T->BarkCoverFire); // "Cover de raha hoon!"
		}
		return;
	}

	// No usable cover: shoot from the open, keeping a distance band from the target.
	const float Dist = FVector::Dist2D(Me->GetActorLocation(), Target->GetActorLocation());
	if (!bSeesTarget || Dist > T->OpenFightDistance.Y)
	{
		ShooterHoldFire();
		UseMovingStyle(EALSGait::Running);
		MoveToActorThrottled(Target, T->OpenFightDistance.X, 1.f);
		return;
	}
	StopMovement();
	UseAimingStyle(Target);
	ShooterFire(Now);
}

void AHVGangAIController::WatchPlayerForCoverFire()
{
	// Covering fire for YOU: on the moment you start a reload or a run to cover, or while you are low on health.
	const UHVGangTuning* T = GetTuning();
	const UHVCoverTuning* CoverT = GetWorld()->GetSubsystem<UHVCoverSubsystem>()->GetTuning();
	AHVPlayerCharacter* Player = GetPlayer();
	UHVSquadSubsystem* Squad = GetWorld()->GetSubsystem<UHVSquadSubsystem>();
	if (!T->bCoverThePlayer || !CoverT->bCoveringFire || !Player || !Squad)
	{
		return;
	}
	const AHVWeaponBase* Gun = Player->InventoryComponent ? Player->InventoryComponent->GetEquippedWeapon() : nullptr;
	const bool bReloading = Gun && Gun->IsReloading();
	const bool bApproaching = Player->PlayerCoverComponent && Player->PlayerCoverComponent->IsApproaching();
	const bool bLowHealth = Player->HealthComponent && Player->HealthComponent->GetHealthFraction() <= T->PlayerLowHealth;
	const bool bTrigger = (bReloading && !bPlayerWasReloading) || (bApproaching && !bPlayerWasApproaching) || bLowHealth;
	bPlayerWasReloading = bReloading;
	bPlayerWasApproaching = bApproaching;
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bTrigger || Now - LastPlayerCoverOrder < T->PlayerCoverFireCooldown)
	{
		return;
	}

	// Fire at "what you were shooting at": the fighting cop closest to where your camera points.
	AActor* Aim = FightTarget.Get();
	const APlayerController* PC = Cast<APlayerController>(Player->GetController());
	const UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>();
	if (PC && PC->PlayerCameraManager && Police)
	{
		const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
		const FVector CamDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
		float BestDot = 0.8f; // within ~37 degrees of the screen centre
		for (AHVCop* Cop : Police->GetCops())
		{
			if (IsHostileFighter(Cop))
			{
				const float Dot = FVector::DotProduct((Cop->GetActorLocation() - CamLoc).GetSafeNormal(), CamDir);
				if (Dot > BestDot)
				{
					BestDot = Dot;
					Aim = Cop;
				}
			}
		}
	}
	if (Aim && Squad->RequestCoverFire(EHVTeam::Gang, Player, Aim, T->PlayerCoverFireDuration))
	{
		LastPlayerCoverOrder = Now;
	}
}

// ------------------------------------------------------------------ gun

void AHVGangAIController::TryShoot(float Now, bool bIgnoreSight)
{
	AHVNPCCharacter* Me = GetNPC();
	AHVWeaponBase* Gun = Me ? Me->GetGun() : nullptr;
	const UHVGangTuning* T = GetTuning();
	if (!Gun || Now < NextShotTime || Gun->IsReloading())
	{
		return;
	}
	const FHVWeaponState& Ammo = Gun->GetState();
	if (Ammo.AmmoInMag <= 0)
	{
		if (Ammo.AmmoReserve <= 0)
		{
			Gun->AddReserveAmmo(999); // allies never run dry; they still reload
		}
		Gun->Reload();
		return;
	}
	const AActor* Aim = GetFocusActor();
	if ((!bSeesTarget && !bIgnoreSight) || !HasClearLineOfFire(Aim))
	{
		return;
	}
	// One trigger pull (the gun's fire rate / montage / damage). BP equivalent: Start Fire -> Stop Fire.
	Gun->StartFire();
	Gun->StopFire();
	const float FireInterval = Gun->GetGunData() ? Gun->GetGunData()->FireInterval : 0.3f;
	if (--BurstLeft <= 0)
	{
		BurstLeft = FMath::RandRange(T->BurstShots.X, FMath::Max(T->BurstShots.X, T->BurstShots.Y));
		NextShotTime = Now + GangRandIn(T->BurstPause);
	}
	else
	{
		NextShotTime = Now + FMath::Max(FireInterval, 0.25f) * FMath::FRandRange(1.f, 1.3f);
	}
}

bool AHVGangAIController::HasClearLineOfFire(const AActor* Target) const
{
	// Never shoot through a friend: is the player (unless he IS the target) or a living gang member close to the line
	// from me to the target? Pure math, no trace; only runs when he is about to pull the trigger.
	const AHVNPCCharacter* Me = GetNPC();
	if (!Me || !Target)
	{
		return true;
	}
	const FVector From = Me->GetActorLocation();
	const FVector To = Target->GetActorLocation();
	const float Radius = GetTuning()->LineOfFireRadius;
	auto Blocks = [&](const AActor* Friend)
	{
		if (!Friend || Friend == Me || Friend == Target)
		{
			return false;
		}
		const FVector P = Friend->GetActorLocation();
		return FVector::Dist2D(FMath::ClosestPointOnSegment(P, From, To), P) < Radius;
	};
	if (Blocks(GetPlayer()))
	{
		return false;
	}
	for (TActorIterator<AHVNPCCharacter> It(GetWorld()); It; ++It) // BP: Get All Actors Of Class (a handful of NPCs)
	{
		const AHVNPCCharacter* Other = *It;
		if (Other->Team == Me->Team && !Other->IsDead() && Blocks(Other))
		{
			return false;
		}
	}
	return true;
}

void AHVGangAIController::ShooterFire(float Now)
{
	if (AHVNPCCharacter* Me = GetNPC())
	{
		Me->ExtraSpreadScale = 1.f;
	}
	TryShoot(Now, false);
}

void AHVGangAIController::ShooterSuppress(float Now, AActor* Target)
{
	if (AHVNPCCharacter* Me = GetNPC())
	{
		const UHVCoverSubsystem* Cover = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
		Me->ExtraSpreadScale = Cover ? Cover->GetTuning()->CoverFireSpreadScale : 2.f; // reset by the next aimed shot
	}
	TryShoot(Now, true);
}

void AHVGangAIController::ShooterHoldFire()
{
	AHVNPCCharacter* Me = GetNPC();
	if (AHVWeaponBase* Gun = Me ? Me->GetGun() : nullptr)
	{
		Gun->StopFire();
	}
}

void AHVGangAIController::ShooterReload(float BelowFraction)
{
	AHVNPCCharacter* Me = GetNPC();
	AHVWeaponBase* Gun = Me ? Me->GetGun() : nullptr;
	if (!Gun || Gun->IsReloading() || !Gun->GetGunData())
	{
		return;
	}
	const FHVWeaponState& Ammo = Gun->GetState();
	if (Ammo.AmmoInMag < FMath::CeilToInt(Gun->GetGunData()->MagazineSize * BelowFraction))
	{
		if (Ammo.AmmoReserve <= 0)
		{
			Gun->AddReserveAmmo(999);
		}
		Gun->Reload();
	}
}

void AHVGangAIController::Bark(FName Row, bool bForce)
{
	const UHVGangTuning* T = GetTuning();
	const float Now = GetWorld()->GetTimeSeconds();
	UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	if (!Dialogue || !T->BarkTable || Row.IsNone() || (!bForce && Now - LastBarkTime < T->BarkCooldown))
	{
		return;
	}
	LastBarkTime = Now;
	Dialogue->PlayBark(T->BarkTable, Row, GetPawn()); // subtitle + the row's Voice, if it has one
}
