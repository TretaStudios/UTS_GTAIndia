#include "Cover/HVPlayerCoverComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Character/ALSBaseCharacter.h"
#include "Core/HVCharacterBase.h"
#include "Cover/HVCoverPoint.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Cover/HVCoverUserComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Player/HVPlayerCharacter.h"
#include "TimerManager.h"

UHVPlayerCoverComponent::UHVPlayerCoverComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // after input arrived this frame (see ConsumeMoveInput)
}

UHVCoverUserComponent* UHVPlayerCoverComponent::GetUser() const
{
	const AHVCharacterBase* Owner = Cast<AHVCharacterBase>(GetOwner());
	return Owner ? Owner->CoverComponent.Get() : nullptr;
}

const UHVCoverTuning* UHVPlayerCoverComponent::GetTuning() const
{
	const UHVCoverSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr;
	return Subsystem ? Subsystem->GetTuning() : GetDefault<UHVCoverTuning>();
}

void UHVPlayerCoverComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UHVCoverUserComponent* User = GetUser())
	{
		User->SetPoseDriven(GetTuning()->bPlayerCoverPose); // the player gets the cover pose, the slide and the high-cover step
	}
	if (AHVPlayerCharacter* Player = Cast<AHVPlayerCharacter>(GetOwner()))
	{
		Player->OnAimChanged.AddDynamic(this, &UHVPlayerCoverComponent::HandleAimChanged); // BP: "Bind Event to On Aim Changed"
	}
}

void UHVPlayerCoverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ApproachPath.Reset();
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FirePeekTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool UHVPlayerCoverComponent::IsInCover() const
{
	const UHVCoverUserComponent* User = GetUser();
	return User && User->IsInCover();
}

bool UHVPlayerCoverComponent::IsCoverButtonActive() const
{
	return IsInCover() || IsApproaching() || NearbyPoint.IsValid();
}

// ------------------------------------------------------------------ button

void UHVPlayerCoverComponent::PressCover()
{
	if (IsInCover())
	{
		LeaveCover();
		return;
	}
	if (IsApproaching())
	{
		CancelApproach();
		return;
	}
	if (AHVCoverPoint* Point = NearbyPoint.Get())
	{
		StartApproach(Point);
	}
}

void UHVPlayerCoverComponent::StartApproach(AHVCoverPoint* Point)
{
	UHVCoverSubsystem* Subsystem = GetWorld()->GetSubsystem<UHVCoverSubsystem>();
	AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(GetOwner());
	if (!Subsystem || !Character || !Subsystem->ReservePoint(Point, Character))
	{
		return; // somebody took it a moment ago
	}
	const UHVCoverTuning* T = GetTuning();
	const FVector Goal = Point->GetActorLocation();

	// Path on the NavMesh (around crates and walls). No NavMesh = straight at it. BP: "Find Path to Location Synchronously".
	TArray<FVector> Path;
	if (const UNavigationPath* NavPath = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Character->GetActorLocation(), Goal, Character))
	{
		if (NavPath->IsValid() && NavPath->PathPoints.Num() > 1)
		{
			Path = NavPath->PathPoints;
			Path.RemoveAt(0); // the first point is where he stands
		}
	}
	if (Path.Num() == 0)
	{
		Path.Add(Goal);
	}
	ApproachPath = MoveTemp(Path);

	ApproachPoint = Point;
	ApproachStart = GetWorld()->GetTimeSeconds();
	GaitBeforeApproach = Character->GetDesiredGait();
	const bool bRun = FVector::Dist2D(Character->GetActorLocation(), Goal) > T->RunToCoverDistance;
	Character->SetDesiredGait(bRun ? EALSGait::Running : EALSGait::Walking);
}

void UHVPlayerCoverComponent::CancelApproach()
{
	AHVCoverPoint* Point = ApproachPoint.Get();
	ApproachPoint.Reset();
	ApproachPath.Reset();
	AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(GetOwner());
	if (Character)
	{
		Character->SetDesiredGait(GaitBeforeApproach);
	}
	UHVCoverUserComponent* User = GetUser();
	if (Point && (!User || User->GetCover() != Point))
	{
		if (UHVCoverSubsystem* Subsystem = GetWorld()->GetSubsystem<UHVCoverSubsystem>())
		{
			Subsystem->ReleasePoint(Point, Character); // we reserved it in StartApproach
		}
	}
}

void UHVPlayerCoverComponent::ArriveAtCover()
{
	AHVCoverPoint* Point = ApproachPoint.Get();
	UHVCoverUserComponent* User = GetUser();
	ApproachPoint.Reset();
	ApproachPath.Reset();
	if (AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(GetOwner()))
	{
		Character->SetDesiredGait(GaitBeforeApproach);
	}
	if (Point && User && User->EnterCover(Point)) // pose, crouch and facing happen in the cover component
	{
		AwayTime = 0.f;
		UpdatePeek(); // AIM already held on arrival = peek at once
	}
}

void UHVPlayerCoverComponent::LeaveCover()
{
	bFirePeek = false;
	GetWorld()->GetTimerManager().ClearTimer(FirePeekTimer);
	if (UHVCoverUserComponent* User = GetUser())
	{
		User->LeaveCover();
	}
}

// ------------------------------------------------------------------ input

bool UHVPlayerCoverComponent::ConsumeMoveInput(const FVector& WorldInput)
{
	if (IsApproaching())
	{
		if (WorldInput.SizeSquared2D() > FMath::Square(0.3f))
		{
			CancelApproach(); // the player took over: normal walking again
		}
		return false;
	}
	UHVCoverUserComponent* User = GetUser();
	if (!User || !User->IsInCover())
	{
		return false;
	}
	PendingInput += FVector(WorldInput.X, WorldInput.Y, 0.f);
	User->AddCoverMoveInput(WorldInput); // the slide along the cover
	return true;
}

void UHVPlayerCoverComponent::HandleAimChanged(bool bAiming)
{
	bAimHeld = bAiming;
	if (bAiming)
	{
		bFirePeek = false; // AIM takes over from the FIRE pop-out
		GetWorld()->GetTimerManager().ClearTimer(FirePeekTimer);
	}
	UpdatePeek();
}

void UHVPlayerCoverComponent::NotifyFirePressed()
{
	if (!IsInCover() || bAimHeld)
	{
		return;
	}
	bFirePeek = true;
	GetWorld()->GetTimerManager().ClearTimer(FirePeekTimer);
	UpdatePeek();
}

void UHVPlayerCoverComponent::NotifyFireReleased()
{
	if (bFirePeek)
	{
		// BP equivalent: "Set Timer by Event" -> duck back.
		GetWorld()->GetTimerManager().SetTimer(FirePeekTimer, this, &UHVPlayerCoverComponent::EndFirePeek,
			FMath::Max(0.01f, GetTuning()->FirePeekReturnDelay), false);
	}
}

void UHVPlayerCoverComponent::EndFirePeek()
{
	bFirePeek = false;
	UpdatePeek();
}

bool UHVPlayerCoverComponent::WantsPeek() const
{
	return bAimHeld || bFirePeek;
}

void UHVPlayerCoverComponent::UpdatePeek()
{
	UHVCoverUserComponent* User = GetUser();
	if (User && User->IsInCover())
	{
		User->SetPeeking(WantsPeek(), User->IsPeekingRight()); // lean out of the end he faces
	}
}

// ------------------------------------------------------------------ tick

void UHVPlayerCoverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UWorld* World = GetWorld();
	AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(GetOwner());
	UHVCoverSubsystem* Subsystem = World ? World->GetSubsystem<UHVCoverSubsystem>() : nullptr;
	UHVCoverUserComponent* User = GetUser();
	if (!Character || !Subsystem || !User)
	{
		return;
	}
	const UHVCoverTuning* T = Subsystem->GetTuning();
	const float Now = World->GetTimeSeconds();

	// 1) The COVER button: a few times a second, not every frame (a grid lookup + a few distance checks).
	if (!User->IsInCover() && !IsApproaching() && Now >= NextButtonCheck)
	{
		NextButtonCheck = Now + T->ButtonCheckInterval;
		FVector Facing = Character->GetActorForwardVector();
		if (const APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			if (PC->PlayerCameraManager)
			{
				Facing = PC->PlayerCameraManager->GetCameraRotation().Vector(); // cover in front of the camera
			}
		}
		NearbyPoint = Subsystem->FindNearestCover(Character->GetActorLocation(), Facing, T->PlayerCoverRadius, Character);
	}
	else if (User->IsInCover())
	{
		NearbyPoint.Reset();
	}

	// 2) Walking / running to the cover along the path.
	if (AHVCoverPoint* Point = ApproachPoint.Get())
	{
		const bool bTaken = Point->GetHolder() && Point->GetHolder() != Character;
		if (bTaken || !Point->bEnabled || Now - ApproachStart > T->PlayerApproachTimeout)
		{
			CancelApproach(); // blocked, too slow, or the point is gone
		}
		else if (FVector::Dist2D(Character->GetActorLocation(), Point->GetActorLocation()) <= T->ArriveRadius)
		{
			ArriveAtCover();
		}
		else if (TArray<FVector>* Path = ApproachPath.Num() > 0 ? &ApproachPath : nullptr)
		{
			while (Path->Num() > 1 && FVector::Dist2D(Character->GetActorLocation(), (*Path)[0]) < 50.f)
			{
				Path->RemoveAt(0); // reached a corner of the path: head for the next one
			}
			const FVector Dir = ((*Path)[0] - Character->GetActorLocation()).GetSafeNormal2D();
			Character->AddMovementInput(Dir, 1.f); // BP equivalent: "Add Movement Input"
		}
	}
	else if (ApproachPoint.IsStale())
	{
		CancelApproach();
	}

	// 3) In cover: stick pushed away from the cover for a moment = leave.
	if (AHVCoverPoint* Point = User->GetCover())
	{
		const FVector Away = -Point->GetCoverDirection().GetSafeNormal2D();
		const bool bPushingAway = PendingInput.Size2D() > 0.5f
			&& FVector::DotProduct(PendingInput.GetSafeNormal2D(), Away) >= T->LeaveInputDot;
		AwayTime = bPushingAway ? AwayTime + DeltaTime : 0.f;
		if (AwayTime >= T->LeaveInputTime && !User->IsPeeking())
		{
			LeaveCover();
		}
	}
	PendingInput = FVector::ZeroVector;
}
