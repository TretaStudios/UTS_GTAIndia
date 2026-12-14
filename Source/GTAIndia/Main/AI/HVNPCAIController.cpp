#include "AI/HVNPCAIController.h"

#include "AI/HVNPCCharacter.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVHealthComponent.h"
#include "Cover/HVShooterBrainComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Police/HVPoliceActors.h"
#include "Police/HVWitnessComponent.h"
#include "TimerManager.h"

namespace HVSelfDefense
{
	constexpr float TickInterval = 0.1f;   // 10 Hz, only while reacting
	constexpr float CowerTime = 0.8f;
	constexpr float SwingRange = 170.f;
	constexpr float MaxFleeTime = 15.f;
}

AHVNPCAIController::AHVNPCAIController(const FObjectInitializer& ObjectInitializer)
	// Swap the default path-following component for the crowd one: every NPC controller (gang, raid cop, Phase 1b cop,
	// civilians, Bhai) then steers around its neighbours. BP equivalent: parent class "DetourCrowdAIController".
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
{
	PrimaryActorTick.bCanEverTick = true; // AAIController ticks path following; our logic runs on timers
	ShooterBrain = CreateDefaultSubobject<UHVShooterBrainComponent>(TEXT("ShooterBrain")); // no tick of its own
}

void AHVNPCAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	ApplyCrowdSettings();
}

void AHVNPCAIController::ApplyCrowdSettings()
{
	UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent());
	if (!Crowd)
	{
		return; // a Blueprint child may have swapped the component back: nothing to tune
	}
	if (!bUseCrowdAvoidance)
	{
		Crowd->SetCrowdSimulationState(ECrowdSimulationState::Disabled); // falls back to plain path following
		return;
	}
	const AHVNPCCharacter* Me = GetNPC();
	const bool bGuard = Me && Me->GangRole == EHVGangRole::Guard;
	const int32 MyGroup = bGuard ? GuardAvoidanceGroup : AvoidanceGroup;
	int32 Ignore = GroupsToIgnoreMask;
	if (bBossIgnoresGuards && Me && Me->GangRole == EHVGangRole::Boss)
	{
		Ignore |= (1 << GuardAvoidanceGroup);
	}
	Crowd->SetCrowdSimulationState(ECrowdSimulationState::Enabled);
	Crowd->SetCrowdAvoidanceQuality(static_cast<ECrowdAvoidanceQuality::Type>(AvoidanceQuality));
	Crowd->SetCrowdSeparation(SeparationWeight > 0.f);
	Crowd->SetCrowdSeparationWeight(SeparationWeight);
	Crowd->SetAvoidanceGroup(1 << MyGroup);
	Crowd->SetGroupsToAvoid(0xFFFFFFFF & ~Ignore);
	Crowd->SetGroupsToIgnore(Ignore);
}

void AHVNPCAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(DefenseTimer);
	Super::OnUnPossess();
}

void AHVNPCAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DefenseTimer);
	}
	Super::EndPlay(EndPlayReason);
}

AHVNPCCharacter* AHVNPCAIController::GetNPC() const
{
	return Cast<AHVNPCCharacter>(GetPawn());
}

// ------------------------------------------------------------------ self-defense

bool AHVNPCAIController::CanFightBack() const
{
	const AHVNPCCharacter* NPC = GetNPC();
	return NPC && NPC->CombatComponent && NPC->CombatComponent->MeleeData != nullptr; // no fight data = can only run
}

void AHVNPCAIController::HandlePawnDamaged(AActor* InAttacker, float Damage)
{
	AHVNPCCharacter* NPC = GetNPC();
	if (!NPC || NPC->IsDead() || !NPC->bSelfDefense || !InAttacker || InAttacker == NPC)
	{
		return;
	}
	// A witness in the middle of an incident (calling, frozen, running scared) follows his own witness logic.
	if (const UHVWitnessComponent* Witness = NPC->FindComponentByClass<UHVWitnessComponent>())
	{
		if (Witness->IsBusy() || Witness->IsScared())
		{
			return;
		}
	}
	Attacker = InAttacker;
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (DefenseState != EHVSelfDefenseState::None)
	{
		return; // already fighting or running: the tick re-decides
	}
	// Bravery roll (user decision 2026-11-27: random run away or fight against the player).
	const bool bHealthy = NPC->HealthComponent->GetHealthFraction() > NPC->FleeHealthFraction;
	if (CanFightBack() && bHealthy && FMath::FRand() < NPC->GetRolledBravery())
	{
		NextCourageCheck = LastHitTime + NPC->CourageCheckInterval;
		LastSwingTime = LastHitTime - NPC->FightAttackInterval * 0.5f; // first swing soon, not instantly
		SetDefenseState(EHVSelfDefenseState::Fight);
	}
	else
	{
		StopMovement();
		SetCrouched(true);
		SetDefenseState(EHVSelfDefenseState::Cower);
	}
	// BP equivalent: "Set Timer by Event" (looping 0.1 s).
	GetWorldTimerManager().SetTimer(DefenseTimer, this, &AHVNPCAIController::DefenseTick, HVSelfDefense::TickInterval, true);
}

void AHVNPCAIController::SetDefenseState(EHVSelfDefenseState NewState)
{
	DefenseState = NewState;
	StateStartTime = GetWorld()->GetTimeSeconds();
	OnSelfDefenseChanged.Broadcast(NewState);
}

void AHVNPCAIController::StopSelfDefense()
{
	GetWorldTimerManager().ClearTimer(DefenseTimer);
	if (DefenseState == EHVSelfDefenseState::None)
	{
		return;
	}
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	SetCrouched(false);
	if (AHVNPCCharacter* NPC = GetNPC())
	{
		NPC->SetDesiredGait(EALSGait::Walking);
	}
	Attacker.Reset();
	SetDefenseState(EHVSelfDefenseState::None);
}

void AHVNPCAIController::StartFleeing()
{
	AHVNPCCharacter* NPC = GetNPC();
	const AActor* Threat = Attacker.Get();
	SetCrouched(false);
	FleeGoal = FindFleePoint(GetWorld(), NPC->GetActorLocation(), Threat ? Threat->GetActorLocation() : NPC->GetActorLocation(), NPC->FleeDistance);
	UseMovingStyle(EALSGait::Running);
	LastMoveRequestTime = -1000.f; // move now
	MoveToPointThrottled(FleeGoal, 80.f);
	SetDefenseState(EHVSelfDefenseState::Flee);
}

void AHVNPCAIController::DefenseTick()
{
	AHVNPCCharacter* NPC = GetNPC();
	if (!NPC || NPC->IsDead())
	{
		GetWorldTimerManager().ClearTimer(DefenseTimer);
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Elapsed = Now - StateStartTime;
	AActor* Threat = Attacker.Get();
	const AHVCharacterBase* ThreatChar = Cast<AHVCharacterBase>(Threat);
	if (!Threat || (ThreatChar && ThreatChar->IsDead()))
	{
		StopSelfDefense();
		return;
	}
	const float Dist = FVector::Dist2D(Threat->GetActorLocation(), NPC->GetActorLocation());

	switch (DefenseState)
	{
	case EHVSelfDefenseState::Cower:
		if (Elapsed >= HVSelfDefense::CowerTime)
		{
			StartFleeing();
		}
		break;

	case EHVSelfDefenseState::Fight:
	{
		if (Dist > NPC->FightLeashDistance || (Now - LastHitTime > NPC->FightCalmTime && Dist > 400.f))
		{
			StopSelfDefense(); // he walked away: calm down
			return;
		}
		// Hurt, or loses his nerve at a random moment (braver = less likely).
		bool bBreak = NPC->HealthComponent->GetHealthFraction() < NPC->FleeHealthFraction;
		if (!bBreak && Now >= NextCourageCheck)
		{
			NextCourageCheck = Now + NPC->CourageCheckInterval;
			bBreak = FMath::FRand() < (1.f - NPC->GetRolledBravery()) * 0.35f;
		}
		if (bBreak)
		{
			StartFleeing();
			return;
		}
		UHVCombatComponent* Combat = NPC->CombatComponent;
		if (Dist <= HVSelfDefense::SwingRange)
		{
			StopMovement();
			UseFacingStyle(Threat);
			if (!Combat->IsAttacking() && !Combat->IsStaggered() && Now - LastSwingTime >= NPC->FightAttackInterval)
			{
				LastSwingTime = Now;
				Combat->RequestAttack(); // same punch combo as everyone (his MeleeData)
			}
		}
		else if (!Combat->IsAttacking())
		{
			UseMovingStyle(EALSGait::Running);
			MoveToActorThrottled(Threat, 100.f);
		}
		break;
	}

	case EHVSelfDefenseState::Flee:
	{
		const bool bStopped = GetMoveStatus() != EPathFollowingStatus::Moving;
		if ((bStopped && Elapsed > 0.5f) || Elapsed > HVSelfDefense::MaxFleeTime)
		{
			StopSelfDefense();
		}
		break;
	}

	default:
		GetWorldTimerManager().ClearTimer(DefenseTimer);
		break;
	}
}

FVector AHVNPCAIController::FindFleePoint(UWorld* World, const FVector& From, const FVector& Threat, float Distance)
{
	if (const AHVSafeSpot* Spot = AHVSafeSpot::FindBest(World, From, Threat, Distance * 4.f))
	{
		return Spot->GetActorLocation();
	}
	FVector Away = From - Threat;
	Away.Z = 0.f;
	if (Away.IsNearlyZero())
	{
		Away = FVector(1.f, 0.f, 0.f);
	}
	FVector Goal = From + Away.GetSafeNormal() * Distance;
	// Snap onto the NavMesh. BP equivalent: "Project Point to Navigation" / "Get Random Reachable Point in Radius".
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation Projected;
		if (Nav->ProjectPointToNavigation(Goal, Projected, FVector(500.f, 500.f, 300.f)))
		{
			return Projected.Location;
		}
		if (Nav->GetRandomReachablePointInRadius(From, Distance, Projected))
		{
			return Projected.Location;
		}
	}
	return Goal;
}

// ------------------------------------------------------------------ movement helpers

void AHVNPCAIController::MoveToPointThrottled(const FVector& Location, float Acceptance, float RepathInterval)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (GetMoveStatus() == EPathFollowingStatus::Moving && Now - LastMoveRequestTime < RepathInterval)
	{
		return; // already on the way
	}
	LastMoveRequestTime = Now;
	MoveToLocation(Location, Acceptance, true, true, false, true); // BP equivalent: "AI MoveTo" (Location)
}

void AHVNPCAIController::MoveToActorThrottled(AActor* Target, float Acceptance, float RepathInterval)
{
	if (!Target)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (GetMoveStatus() == EPathFollowingStatus::Moving && Now - LastMoveRequestTime < RepathInterval)
	{
		return;
	}
	LastMoveRequestTime = Now;
	MoveToActor(Target, Acceptance, true, true, false); // BP equivalent: "AI MoveTo" (Target Actor)
}

void AHVNPCAIController::UseMovingStyle(EALSGait Gait)
{
	AHVNPCCharacter* NPC = GetNPC();
	if (!NPC)
	{
		return;
	}
	ClearFocus(EAIFocusPriority::Gameplay);
	// ALS: face where he walks. Set the LIVE rotation mode too (SetDesired* only stores a wish - see AHVShopkeeper).
	NPC->SetDesiredGait(Gait);
	if (NPC->GetRotationMode() != EALSRotationMode::VelocityDirection)
	{
		NPC->SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		NPC->SetRotationMode(EALSRotationMode::VelocityDirection);
	}
}

void AHVNPCAIController::UseFacingStyle(AActor* Target)
{
	AHVNPCCharacter* NPC = GetNPC();
	if (!NPC)
	{
		return;
	}
	if (Target)
	{
		SetFocus(Target); // control rotation turns to the target; LookingDirection turns the body with it
	}
	if (NPC->GetRotationMode() != EALSRotationMode::LookingDirection)
	{
		NPC->SetDesiredRotationMode(EALSRotationMode::LookingDirection);
		NPC->SetRotationMode(EALSRotationMode::LookingDirection);
	}
}

void AHVNPCAIController::UseAimingStyle(AActor* Target)
{
	AHVNPCCharacter* NPC = GetNPC();
	if (!NPC)
	{
		return;
	}
	if (Target)
	{
		SetFocus(Target); // control rotation (yaw + pitch) follows the target = ALS aim offset points the gun at it
	}
	// BP equivalent: "Set Rotation Mode" (Aiming). Live mode too: SetDesired* alone only stores a wish.
	if (NPC->GetRotationMode() != EALSRotationMode::Aiming)
	{
		NPC->SetDesiredRotationMode(EALSRotationMode::Aiming);
		NPC->SetRotationMode(EALSRotationMode::Aiming);
	}
}

void AHVNPCAIController::SetCrouched(bool bCrouch)
{
	AHVNPCCharacter* NPC = GetNPC();
	if (!NPC)
	{
		return;
	}
	// Placeholder cower = ALS crouch. BP equivalent: "Crouch" / "Un Crouch".
	NPC->GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	NPC->SetDesiredStance(bCrouch ? EALSStance::Crouching : EALSStance::Standing);
	if (bCrouch)
	{
		NPC->Crouch();
	}
	else
	{
		NPC->UnCrouch();
	}
}
