#include "Police/HVWitnessComponent.h"

#include "AIController.h"
#include "AI/HVNPCAIController.h"
#include "Character/ALSBaseCharacter.h"
#include "Combat/HVHealthComponent.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Player/HVPlayerCharacter.h"
#include "Police/HVPhoneBooth.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "Police/HVPoliceTuning.h"
#include "TimerManager.h"

UHVWitnessComponent::UHVWitnessComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // timers only, and only during an incident
}

void UHVWitnessComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->RegisterWitness(this);
	}
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		// NavMesh path following drives acceleration so ALS animates the walk/run (same as Gupta's walk home).
		// BP equivalent: Character Movement > "Use Acceleration for Paths" + "Can Crouch".
		Char->GetCharacterMovement()->GetNavMovementProperties()->bUseAccelerationForPaths = true;
		Char->GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	}
	// Killed mid-call = the call fails at once (Police v2). BP equivalent: "Bind Event to On Died".
	if (UHVHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UHVHealthComponent>() : nullptr)
	{
		Health->OnDied.AddUniqueDynamic(this, &UHVWitnessComponent::HandleOwnerDied);
	}
}

void UHVWitnessComponent::HandleOwnerDied(AActor* Victim, AActor* Killer)
{
	const bool bWasCaller = IsRunner() || (State == EHVWitnessState::Holding && bHoldWasRunner);
	StopTimer();
	bScaredForGood = true;
	SetState(EHVWitnessState::Idle);
	if (bWasCaller)
	{
		UE_LOG(LogTemp, Log, TEXT("HVWitness %s: killed during the call - the call fails"), *GetNameSafe(GetOwner()));
		LoseCall();
	}
}

void UHVWitnessComponent::LoseCall()
{
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->HandleRunnerLost(this);
	}
}

bool UHVWitnessComponent::CanRetryCall() const
{
	return !bScaredForGood && !IsOwnerDead() && !IsRunner() && !IsScared();
}

void UHVWitnessComponent::StartAsRetryRunner(const FHVSuspectProfile& Snapshot)
{
	PendingReport = Snapshot;
	bHeardOnly = !Snapshot.bShirtKnown;
	StopMove();
	StartTimer();
	BeginRunToPhone();
	Bark(RetryLine); // after the runner line, so this one shows
}

void UHVWitnessComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopTimer();
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->UnregisterWitness(this);
	}
	Super::EndPlay(EndPlayReason);
}

const UHVPoliceTuning* UHVWitnessComponent::GetTuning() const
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	return Police ? Police->GetTuning() : GetDefault<UHVPoliceTuning>();
}

APawn* UHVWitnessComponent::GetPlayer() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

bool UHVWitnessComponent::IsOwnerDead() const
{
	const UHVHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UHVHealthComponent>() : nullptr;
	return !GetOwner() || (Health && Health->IsDead());
}

// ------------------------------------------------------------------ perception

bool UHVWitnessComponent::CanTakeIncident() const
{
	return !bScaredForGood && !IsOwnerDead()
		&& (State == EHVWitnessState::Idle || State == EHVWitnessState::Reported || State == EHVWitnessState::Fleeing);
}

bool UHVWitnessComponent::PerceiveCrime(AActor* Criminal, FVector Location, EHVCrimeType Type, float& OutDistance, bool& bOutSaw) const
{
	const AActor* Me = GetOwner();
	const UHVPoliceTuning* T = GetTuning();
	if (!Me || !Criminal || Criminal == Me)
	{
		return false;
	}
	const FVector Eyes = Me->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	const FVector Target = Criminal->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	OutDistance = FVector::Dist(Eyes, Target);

	// Sight: in range, inside the view cone, and a clear line (one trace). BP equivalent: "Line Trace By Channel".
	bOutSaw = false;
	if (OutDistance <= T->WitnessSightRange)
	{
		const FVector Dir = (Target - Eyes).GetSafeNormal();
		const float CosHalf = FMath::Cos(FMath::DegreesToRadians(T->WitnessSightHalfAngle));
		if (FVector::DotProduct(Me->GetActorForwardVector(), Dir) >= CosHalf)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(HVWitnessSight), false, Me);
			Params.AddIgnoredActor(Criminal);
			FHitResult Hit;
			bOutSaw = !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Target, ECC_Visibility, Params);
		}
	}
	if (bOutSaw)
	{
		return true;
	}
	// A gunshot is heard all around within the hear radius, with a random chance (user decision 2026-11-27).
	if (Type == EHVCrimeType::Gunshot && FVector::Dist(Me->GetActorLocation(), Location) <= T->GunshotHearRadius)
	{
		return FMath::FRand() < T->GunshotNoticeChance;
	}
	return false;
}

FHVSuspectProfile UHVWitnessComponent::BuildSnapshot(AActor* Criminal, FVector Location, float Distance, bool bSaw) const
{
	const UHVPoliceTuning* T = GetTuning();
	FHVSuspectProfile Snap;
	Snap.LastSeenLocation = Criminal ? Criminal->GetActorLocation() : Location;
	Snap.ReportTime = GetWorld()->GetTimeSeconds();
	if (const AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(Criminal))
	{
		Snap.Seen = Player->GetAppearance();
	}
	if (bSaw)
	{
		// Plan 6.10 distance table: < Close = shirt + headgear + face, < Mid = shirt + headgear, else shirt only.
		Snap.bShirtKnown = true;
		Snap.bHeadgearKnown = Distance < T->MidRange;
		Snap.bFaceKnown = Distance < T->CloseRange;
	}
	return Snap;
}

// ------------------------------------------------------------------ incident start

void UHVWitnessComponent::StartAsRunner(const FHVSuspectProfile& Snapshot, bool bFirstToNotice)
{
	PendingReport = Snapshot;
	bHeardOnly = !Snapshot.bShirtKnown;
	StopMove();
	SetCowering(true);
	SetState(EHVWitnessState::Witnessed);
	Bark(bHeardOnly ? GunshotLine : SawLine);
	StartTimer();
}

void UHVWitnessComponent::StartAsBystander(bool bShout)
{
	StopMove();
	SetCowering(true);
	SetState(EHVWitnessState::Cowering);
	if (bShout)
	{
		Bark(CowerLine);
	}
	else
	{
		bShoutPending = true; // shout a moment later, so two lines don't land on the same frame
	}
	StartTimer();
}

void UHVWitnessComponent::HandleThreat(FVector Location)
{
	if (State != EHVWitnessState::Witnessed && State != EHVWitnessState::RunningToPhone && State != EHVWitnessState::Calling)
	{
		return;
	}
	if (GetOwner() && FVector::Dist(GetOwner()->GetActorLocation(), Location) <= GetTuning()->ScareRadius)
	{
		Silence(true);
	}
}

void UHVWitnessComponent::ForceSilence()
{
	if (IsRunner())
	{
		Silence(false);
	}
}

// ------------------------------------------------------------------ 10 Hz brain

void UHVWitnessComponent::StartTimer()
{
	StateStartTime = GetWorld()->GetTimeSeconds();
	// BP equivalent: "Set Timer by Event" (looping) at the AI rate.
	GetWorld()->GetTimerManager().SetTimer(ThinkTimer, this, &UHVWitnessComponent::Think, GetTuning()->AITickInterval, true);
}

void UHVWitnessComponent::StopTimer()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ThinkTimer);
	}
}

void UHVWitnessComponent::SetState(EHVWitnessState NewState)
{
	State = NewState;
	StateStartTime = GetWorld()->GetTimeSeconds();
	OnStateChanged.Broadcast(this, State);
}

void UHVWitnessComponent::Think()
{
	if (IsOwnerDead())
	{
		StopMove();
		StopTimer();
		State = EHVWitnessState::Idle;
		bScaredForGood = true;
		return;
	}
	const UHVPoliceTuning* T = GetTuning();
	const float Elapsed = GetWorld()->GetTimeSeconds() - StateStartTime;
	const APawn* Player = GetPlayer();
	const float PlayerDist = Player ? FVector::Dist2D(Player->GetActorLocation(), GetOwner()->GetActorLocation()) : BIG_NUMBER;

	// Reached: the player got to the runner before the call ended, or to a scared bystander (Police v2: freeze 2 s first).
	const bool bAlert = IsRunner() || State == EHVWitnessState::Cowering || State == EHVWitnessState::Fleeing;
	if (bAlert && PlayerDist <= T->InterceptRadius)
	{
		BeginHold(IsRunner());
		return;
	}

	switch (State)
	{
	case EHVWitnessState::Witnessed:
		if (Elapsed >= T->CowerTime)
		{
			BeginRunToPhone();
		}
		break;

	case EHVWitnessState::RunningToPhone:
	{
		const float ToBooth = FVector::Dist2D(GetOwner()->GetActorLocation(), CallPoint);
		const AAIController* AI = Cast<AAIController>(Cast<APawn>(GetOwner())->GetController());
		const bool bStopped = !AI || AI->GetMoveStatus() != EPathFollowingStatus::Moving;
		if (ToBooth <= T->BoothReachRadius || (bStopped && Elapsed > 0.5f) || Elapsed > T->RunToPhoneTimeout)
		{
			BeginCall(); // at the booth (or stuck: he calls from where he is)
		}
		break;
	}

	case EHVWitnessState::Calling:
		if (Elapsed >= T->PhoneCallDuration)
		{
			FinishCall();
		}
		break;

	case EHVWitnessState::Cowering:
		if (bShoutPending && Elapsed >= 0.6f)
		{
			bShoutPending = false;
			Bark(CowerLine);
		}
		if (Elapsed >= T->BystanderCowerTime)
		{
			BeginFlee();
		}
		break;

	case EHVWitnessState::Fleeing:
	{
		const AAIController* AI = Cast<AAIController>(Cast<APawn>(GetOwner())->GetController());
		if (!AI || AI->GetMoveStatus() != EPathFollowingStatus::Moving || Elapsed > 15.f)
		{
			GoIdle();
		}
		break;
	}

	case EHVWitnessState::Holding:
		// Frozen, facing the player, begging. BP equivalent: "Find Look at Rotation" -> "Set Actor Rotation".
		if (Player)
		{
			FVector ToPlayer = Player->GetActorLocation() - GetOwner()->GetActorLocation();
			ToPlayer.Z = 0.f;
			if (!ToPlayer.IsNearlyZero())
			{
				GetOwner()->SetActorRotation(ToPlayer.Rotation());
			}
		}
		if (Elapsed >= T->WitnessHoldTime)
		{
			if (bHoldWasRunner)
			{
				Silence(false); // too scared to call any more -> scared run
			}
			else
			{
				BeginScaredRun(true);
			}
		}
		break;

	case EHVWitnessState::ScaredRun:
	{
		if (!bReachedSafeSpot)
		{
			const AAIController* AI = Cast<AAIController>(Cast<APawn>(GetOwner())->GetController());
			const bool bStopped = !AI || AI->GetMoveStatus() != EPathFollowingStatus::Moving;
			const bool bArrived = FVector::Dist2D(GetOwner()->GetActorLocation(), ScaredGoal) <= 150.f;
			if (bArrived || (bStopped && Elapsed > 0.5f) || Elapsed > T->ScaredRunMaxTime)
			{
				// Safe (enough): cower here for a while. The timer restarts for the cower time.
				bReachedSafeSpot = true;
				StopMove();
				SetCowering(true);
				StateStartTime = GetWorld()->GetTimeSeconds();
			}
		}
		else if (Elapsed >= T->SafeSpotCowerTime)
		{
			GoIdle();
		}
		break;
	}

	case EHVWitnessState::Silenced:
	case EHVWitnessState::Reported:
		if (Elapsed >= 3.f)
		{
			GoIdle();
		}
		break;

	default:
		StopTimer();
		break;
	}

#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS // not on phones, see HVWeaponBase.cpp
	if (GetTuning() && GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>()->bDebugDraw && IsRunner())
	{
		DrawDebugCircle(GetWorld(), GetOwner()->GetActorLocation(), T->InterceptRadius, 24, FColor::Yellow, false,
			T->AITickInterval * 1.5f, 0, 2.f, FVector::ForwardVector, FVector::RightVector, false);
	}
#endif
}

void UHVWitnessComponent::BeginRunToPhone()
{
	SetCowering(false);
	AHVPhoneBooth* Booth = FindNearestBooth();
	TargetBooth = Booth;
	CallPoint = Booth ? Booth->GetCallLocation() : GetOwner()->GetActorLocation();
	SetState(EHVWitnessState::RunningToPhone);
	Bark(RunnerLine);
	if (AALSBaseCharacter* ALS = Cast<AALSBaseCharacter>(GetOwner()))
	{
		ALS->SetDesiredGait(EALSGait::Running);
		ALS->SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		ALS->SetRotationMode(EALSRotationMode::VelocityDirection);
	}
	if (!Booth || !MoveTo(CallPoint, GetTuning()->BoothReachRadius * 0.5f))
	{
		BeginCall();
	}
}

void UHVWitnessComponent::BeginCall()
{
	StopMove();
	if (TargetBooth.IsValid())
	{
		// Face the booth. BP equivalent: "Find Look at Rotation" -> "Set Actor Rotation".
		FVector ToBooth = TargetBooth->GetActorLocation() - GetOwner()->GetActorLocation();
		ToBooth.Z = 0.f;
		if (!ToBooth.IsNearlyZero())
		{
			GetOwner()->SetActorRotation(ToBooth.Rotation());
		}
	}
	SetState(EHVWitnessState::Calling);
	Bark(CallingLine);
}

void UHVWitnessComponent::FinishCall()
{
	SetState(EHVWitnessState::Reported);
	Bark(ReportedLine);
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		PendingReport.ReportTime = GetWorld()->GetTimeSeconds();
		Police->ReportCrime(PendingReport, true); // true = a real phone call: may show the "police alerted" toast
		// Police v2: the nearest free havaldar (or a backup from the chowki) comes to where the call came from.
		Police->DispatchTo(TargetBooth.IsValid() ? TargetBooth->GetActorLocation() : GetOwner()->GetActorLocation());
	}
}

void UHVWitnessComponent::Silence(bool bScared)
{
	StopMove();
	bScaredForGood = true;
	SetState(EHVWitnessState::Silenced);
	Bark(bScared ? ScaredLine : CaughtLine);
	if (UHVPoliceMemorySubsystem* Police = GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>())
	{
		Police->BroadcastSilenced(this);
	}
	LoseCall();             // another witness who saw it may call instead
	BeginScaredRun(false);  // and he runs off (his line already played)
}

void UHVWitnessComponent::BeginHold(bool bWasRunner)
{
	// Police v2: freeze in front of the player (hands-up placeholder = standing still, facing him), then run.
	bHoldWasRunner = bWasRunner;
	StopMove();
	SetCowering(false);
	if (AALSBaseCharacter* ALS = Cast<AALSBaseCharacter>(GetOwner()))
	{
		ALS->SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
	}
	SetState(EHVWitnessState::Holding);
	Bark(BegLine);
	if (!GetWorld()->GetTimerManager().IsTimerActive(ThinkTimer))
	{
		StartTimer();
	}
}

void UHVWitnessComponent::BeginScaredRun(bool bBark)
{
	SetCowering(false);
	const APawn* Player = GetPlayer();
	const FVector Me = GetOwner()->GetActorLocation();
	ScaredGoal = AHVNPCAIController::FindFleePoint(GetWorld(), Me, Player ? Player->GetActorLocation() : Me, GetTuning()->FleeDistance);
	bReachedSafeSpot = false;
	if (AALSBaseCharacter* ALS = Cast<AALSBaseCharacter>(GetOwner()))
	{
		// Scared = flat-out sprint. BP equivalent: "Set Desired Gait" (Sprinting).
		ALS->SetDesiredGait(EALSGait::Sprinting);
		ALS->SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		ALS->SetRotationMode(EALSRotationMode::VelocityDirection);
	}
	SetState(EHVWitnessState::ScaredRun);
	if (bBark)
	{
		Bark(RunAwayLine);
	}
	if (!GetWorld()->GetTimerManager().IsTimerActive(ThinkTimer))
	{
		StartTimer();
	}
	if (!MoveTo(ScaredGoal, 100.f))
	{
		bReachedSafeSpot = true; // nowhere to go: cower where he is
		SetCowering(true);
	}
}

void UHVWitnessComponent::BeginFlee()
{
	SetCowering(false);
	SetState(EHVWitnessState::Fleeing);
	const APawn* Player = GetPlayer();
	const FVector Me = GetOwner()->GetActorLocation();
	FVector Away = Player ? (Me - Player->GetActorLocation()) : GetOwner()->GetActorForwardVector();
	Away.Z = 0.f;
	FVector Goal = Me + Away.GetSafeNormal() * GetTuning()->FleeDistance;
	// Snap the goal onto the NavMesh. BP equivalent: "Project Point to Navigation".
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Projected;
		if (Nav->ProjectPointToNavigation(Goal, Projected, FVector(500.f, 500.f, 300.f)))
		{
			Goal = Projected.Location;
		}
		else if (Nav->GetRandomReachablePointInRadius(Me, GetTuning()->FleeDistance, Projected))
		{
			Goal = Projected.Location;
		}
	}
	if (AALSBaseCharacter* ALS = Cast<AALSBaseCharacter>(GetOwner()))
	{
		ALS->SetDesiredGait(EALSGait::Running);
		ALS->SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		ALS->SetRotationMode(EALSRotationMode::VelocityDirection);
	}
	if (!MoveTo(Goal, 80.f))
	{
		GoIdle();
	}
}

void UHVWitnessComponent::GoIdle()
{
	StopMove();
	SetCowering(false);
	if (AALSBaseCharacter* ALS = Cast<AALSBaseCharacter>(GetOwner()))
	{
		ALS->SetDesiredGait(EALSGait::Walking);
	}
	StopTimer();
	SetState(EHVWitnessState::Idle);
}

void UHVWitnessComponent::SetCowering(bool bCower)
{
	// Placeholder cower = ALS crouch (no extra animation needed). BP equivalent: "Crouch" / "Un Crouch".
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char)
	{
		return;
	}
	if (AALSBaseCharacter* ALS = Cast<AALSBaseCharacter>(Char))
	{
		ALS->SetDesiredStance(bCower ? EALSStance::Crouching : EALSStance::Standing);
	}
	if (bCower)
	{
		Char->Crouch();
	}
	else
	{
		Char->UnCrouch();
	}
}

void UHVWitnessComponent::Bark(FName Key) const
{
	const UHVPoliceTuning* T = GetTuning();
	UHVDialogueSubsystem* Dialogue = GetWorld()->GetSubsystem<UHVDialogueSubsystem>();
	if (Dialogue && T->BarkTable && !Key.IsNone())
	{
		Dialogue->PlayBark(T->BarkTable, T->GetBarkRow(Key), GetOwner());
	}
}

AHVPhoneBooth* UHVWitnessComponent::FindNearestBooth() const
{
	AHVPhoneBooth* Best = nullptr;
	float BestDist = BIG_NUMBER;
	// BP equivalent: "Get All Actors Of Class" + a min-distance loop. Only runs once per incident.
	for (TActorIterator<AHVPhoneBooth> It(GetWorld()); It; ++It)
	{
		const float D = FVector::DistSquared(It->GetActorLocation(), GetOwner()->GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Best = *It;
		}
	}
	return Best;
}

bool UHVWitnessComponent::MoveTo(const FVector& Location, float Acceptance)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!AI)
	{
		return false;
	}
	// BP equivalent: "AI MoveTo" (Location).
	return AI->MoveToLocation(Location, Acceptance, true, true, false, true) != EPathFollowingRequestResult::Failed;
}

void UHVWitnessComponent::StopMove()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr)
	{
		AI->StopMovement();
	}
}

float UHVWitnessComponent::GetCallProgress() const
{
	if (State != EHVWitnessState::Calling || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - StateStartTime) / FMath::Max(GetTuning()->PhoneCallDuration, 0.1f), 0.f, 1.f);
}
