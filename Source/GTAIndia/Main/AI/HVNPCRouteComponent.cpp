#include "AI/HVNPCRouteComponent.h"

#include "AIController.h"
#include "AI/HVNPCCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"

UHVNPCRouteComponent::UHVNPCRouteComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // a 4 Hz timer only while a route is active
}

float UHVNPCRouteComponent::FeetOffset() const
{
	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	return Char ? Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
}

void UHVNPCRouteComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StepTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UHVNPCRouteComponent::StartRoute(const TArray<FVector>& Waypoints, const FVector& InDestination, const FRotator& InFinalFacing)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return;
	}
	Points = Waypoints;
	Points.Add(InDestination);
	// Snap every point onto the NavMesh floor (a marker point may float a little above / below it).
	// BP equivalent: "Project Point to Navigation".
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		for (FVector& P : Points)
		{
			FNavLocation NavLoc;
			if (Nav->ProjectPointToNavigation(P, NavLoc, FVector(100.f, 100.f, 250.f)))
			{
				P = NavLoc.Location;
			}
		}
	}
	Destination = Points.Last();
	FinalFacing = InFinalFacing;
	Index = 0;
	bActive = true;
	bPlacedBySafety = false;
	RepathCount = 0;
	ProgressLocation = Owner->GetActorLocation();
	LastProgressTime = GetWorld()->GetTimeSeconds();
	LastMoveRequestTime = -1000.f;

	// ALS: walk, face where he goes. Same two calls the NPC controller's "moving style" makes.
	if (AHVNPCCharacter* NPC = Cast<AHVNPCCharacter>(GetOwner()))
	{
		NPC->SetDesiredGait(Gait);
		NPC->SetDesiredRotationMode(EALSRotationMode::VelocityDirection);
		NPC->SetRotationMode(EALSRotationMode::VelocityDirection);
	}
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
		{
			AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
	// BP equivalent: "Set Timer by Event" (looping).
	GetWorld()->GetTimerManager().SetTimer(StepTimer, this, &UHVNPCRouteComponent::Step, TickInterval, true);
	RequestMove();
}

void UHVNPCRouteComponent::CancelRoute()
{
	bActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StepTimer);
	}
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
		{
			AI->StopMovement();
		}
	}
}

void UHVNPCRouteComponent::RequestMove()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!AI || !Points.IsValidIndex(Index))
	{
		return;
	}
	LastMoveRequestTime = GetWorld()->GetTimeSeconds();
	// Marker points are at the feet; AI MoveTo wants where the pawn's centre goes... MoveToLocation projects to the NavMesh itself.
	AI->MoveToLocation(Points[Index], AcceptanceRadius * 0.5f, true, true, false, true); // BP equivalent: "AI MoveTo"
}

void UHVNPCRouteComponent::Step()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!bActive || !Owner || !World || !Points.IsValidIndex(Index))
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const FVector Feet = Owner->GetActorLocation() - FVector(0.f, 0.f, FeetOffset());

	// Arrived at the current point?
	const FVector& Goal = Points[Index];
	if (FVector::Dist2D(Feet, Goal) <= AcceptanceRadius && FMath::Abs(Feet.Z - Goal.Z) <= HeightTolerance)
	{
		++Index;
		RepathCount = 0;
		ProgressLocation = Owner->GetActorLocation();
		LastProgressTime = Now;
		if (!Points.IsValidIndex(Index))
		{
			Finish(false);
			return;
		}
		RequestMove();
		return;
	}

	// Progress watch (stuck safety).
	if (FVector::Dist(Owner->GetActorLocation(), ProgressLocation) >= StuckMinProgress)
	{
		ProgressLocation = Owner->GetActorLocation();
		LastProgressTime = Now;
		RepathCount = 0;
	}
	const float Idle = Now - LastProgressTime;
	if (GiveUpTime > 0.f && Idle >= GiveUpTime)
	{
		UE_LOG(LogTemp, Warning, TEXT("HVNPCRoute: %s has made no progress for %.0f s - placing him at the destination."), *Owner->GetName(), Idle);
		Finish(true);
		return;
	}
	if (Idle >= StuckTime * (RepathCount + 1))
	{
		++RepathCount; // stuck: stop and path again (maybe a door opened / a crowd cleared)
		if (const APawn* Pawn = Cast<APawn>(Owner))
		{
			if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
			{
				AI->StopMovement();
			}
		}
		RequestMove();
		return;
	}

	// Not moving but not there yet (path finished early, move aborted by a crowd bump ...): ask again, at most once a second.
	const APawn* Pawn = Cast<APawn>(Owner);
	const AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (AI && AI->GetMoveStatus() != EPathFollowingStatus::Moving && Now - LastMoveRequestTime >= 1.f)
	{
		RequestMove();
	}
}

void UHVNPCRouteComponent::Finish(bool bBySafety)
{
	bActive = false;
	bPlacedBySafety = bBySafety;
	AActor* Owner = GetOwner();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StepTimer);
	}
	if (Owner)
	{
		APawn* Pawn = Cast<APawn>(Owner);
		if (AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr)
		{
			AI->StopMovement();
		}
		if (bBySafety)
		{
			Owner->SetActorLocation(Destination + FVector(0.f, 0.f, FeetOffset() + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		// Face the way the destination point faces. Same as a guard at his post: looking-direction mode + a focal point.
		if (AHVNPCCharacter* NPC = Cast<AHVNPCCharacter>(Owner))
		{
			NPC->SetDesiredRotationMode(EALSRotationMode::LookingDirection);
			NPC->SetRotationMode(EALSRotationMode::LookingDirection);
		}
		if (AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr)
		{
			AI->SetFocalPoint(Destination + FVector(0.f, 0.f, FeetOffset()) + FRotator(0.f, FinalFacing.Yaw, 0.f).Vector() * 1000.f, EAIFocusPriority::Gameplay);
		}
		else
		{
			Owner->SetActorRotation(FRotator(0.f, FinalFacing.Yaw, 0.f));
		}
	}
	OnRouteFinished.Broadcast();
}
