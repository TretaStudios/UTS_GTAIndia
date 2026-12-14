#include "Cover/HVCoverUserComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Character/ALSBaseCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Cover/HVCoverPoint.h"
#include "Cover/HVCoverSubsystem.h"
#include "Cover/HVCoverTuning.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

UHVCoverUserComponent::UHVCoverUserComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // only while in cover in pose mode (UpdateTickState)
	// After physics = after ALS has turned the body this frame, so our cover facing is what gets drawn.
	// BP equivalent: Class Settings -> Tick Group "Post Physics".
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

const UHVCoverTuning* UHVCoverUserComponent::GetTuning() const
{
	const UHVCoverSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr;
	return Subsystem ? Subsystem->GetTuning() : GetDefault<UHVCoverTuning>();
}

bool UHVCoverUserComponent::EnterCover(AHVCoverPoint* Point)
{
	UHVCoverSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr;
	if (!Point || !Subsystem)
	{
		return false;
	}
	if (Cover.Get() == Point)
	{
		return true;
	}
	if (!Subsystem->ReservePoint(Point, GetOwner()))
	{
		return false;
	}
	if (AHVCoverPoint* Old = Cover.Get())
	{
		Subsystem->ReleasePoint(Old, GetOwner()); // switching cover: let go of the old one
	}
	else if (const AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(GetOwner()))
	{
		// Fresh into cover: remember his stance so leaving gives it back (crouched stays crouched).
		bWasCrouchedBefore = Character->GetDesiredStance() == EALSStance::Crouching;
	}
	Cover = Point;
	bPeeking = false;
	bStepping = false;
	bPushingEdge = false;
	bTouchingCover = true;
	Point->GetDefaultPeekSide(bPeekRight);
	ApplyStance();
	UpdateTickState();
	OnCoverChanged.Broadcast(Point);
	return true;
}

void UHVCoverUserComponent::LeaveCover()
{
	AHVCoverPoint* Old = Cover.Get();
	if (bSliding)
	{
		bSliding = false; // death or a dropped plan mid-slide: stop moving him
		UpdateTickState();
	}
	if (!Old && !bWeCrouched)
	{
		return;
	}
	if (UHVCoverSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr)
	{
		Subsystem->ReleasePoint(Old, GetOwner());
	}
	Cover.Reset();
	bPeeking = false;
	bStepping = false;
	bPushingEdge = false;
	if (bWeCrouched)
	{
		SetCrouched(bWasCrouchedBefore); // back to the stance he had before cover
		bWeCrouched = false;
	}
	PlayPose(nullptr, GetTuning()); // blend the cover pose out
	UpdateTickState();
	OnCoverChanged.Broadcast(nullptr);
}

void UHVCoverUserComponent::SetPeeking(bool bPeek, bool bRightSide)
{
	if (!Cover.IsValid() || (bPeek == bPeeking && bRightSide == bPeekRight))
	{
		return;
	}
	const bool bWasPeeking = bPeeking;
	bPeeking = bPeek;
	bPeekRight = bRightSide;
	ApplyStance();

	// Pose mode, high cover: glide out to the open side and back. (NPCs without pose mode are moved by their brain.)
	AHVCoverPoint* Point = Cover.Get();
	AActor* Owner = GetOwner();
	if (bPoseDriven && Point && Owner && Point->Height == EHVCoverHeight::High && bPeek != bWasPeeking)
	{
		const UHVCoverTuning* T = GetTuning();
		if (bPeek)
		{
			StepOrigin = Owner->GetActorLocation();
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Point->GetCoverDirection()).GetSafeNormal();
			StepTarget = StepOrigin + Right * (bPeekRight ? 1.f : -1.f) * T->HighPeekOffset;
		}
		else
		{
			StepTarget = StepOrigin;
		}
		bStepping = true;
	}
	OnPeekChanged.Broadcast(bPeeking, bPeekRight);
}

void UHVCoverUserComponent::SetPoseDriven(bool bOn)
{
	bPoseDriven = bOn;
	if (!bOn)
	{
		PlayPose(nullptr, GetTuning());
	}
	UpdateTickState();
}

void UHVCoverUserComponent::AddCoverMoveInput(const FVector& WorldInput)
{
	PendingInput += FVector(WorldInput.X, WorldInput.Y, 0.f);
}

void UHVCoverUserComponent::UpdateTickState()
{
	SetComponentTickEnabled((bPoseDriven && Cover.IsValid()) || bSliding);
}

void UHVCoverUserComponent::StartSlide(const FVector& Target, UAnimSequenceBase* Anim, float Duration, float PlayRate)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	bSliding = true;
	SlideStart = Character->GetActorLocation();
	SlideTarget = FVector(Target.X, Target.Y, SlideStart.Z);
	SlideElapsed = 0.f;
	SlideTime = FMath::Max(0.1f, Duration);
	const UHVCoverTuning* T = GetTuning();
	UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && AnimInstance && T)
	{
		// One-shot (loop count 1) in the same slot as the cover pose; the pose that follows blends over it.
		AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, T->PoseSlot, 0.1f, 0.25f, PlayRate, 1);
		CurrentPose = Anim;
	}
	UpdateTickState();
}

void UHVCoverUserComponent::TickSlideIn(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!bSliding || !Owner)
	{
		return;
	}
	SlideElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(SlideElapsed / SlideTime, 0.f, 1.f);
	const float Eased = 1.f - FMath::Square(1.f - Alpha); // fast start, slows into the cover. BP: "Ease" (Ease Out)
	FVector Wanted = FMath::Lerp(SlideStart, SlideTarget, Eased);
	Wanted.Z = Owner->GetActorLocation().Z; // the floor may slope: let the movement component keep the height
	FHitResult Hit;
	Owner->SetActorLocation(Wanted, true, &Hit);
	const FVector Dir = (SlideTarget - SlideStart).GetSafeNormal2D();
	if (!Dir.IsNearlyZero())
	{
		Owner->SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	}
	if (Alpha >= 1.f || Hit.bBlockingHit)
	{
		bSliding = false;
		UpdateTickState();
	}
}

void UHVCoverUserComponent::ApplyStance()
{
	// Low cover: ducked = crouch, peeking = stand. High cover: always standing.
	const AHVCoverPoint* Point = Cover.Get();
	const bool bCrouch = Point && Point->Height == EHVCoverHeight::Low && !bPeeking;
	SetCrouched(bCrouch);
	bWeCrouched = Point != nullptr; // in cover the stance is ours until LeaveCover gives it back
}

void UHVCoverUserComponent::SetCrouched(bool bCrouch)
{
	AALSBaseCharacter* Character = Cast<AALSBaseCharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	const bool bIsCrouched = Character->GetDesiredStance() == EALSStance::Crouching;
	if (bIsCrouched == bCrouch)
	{
		return;
	}
	// Same as the ALS crouch button. BP equivalent: "Set Desired Stance" + "Crouch" / "Un Crouch".
	Character->GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	Character->SetDesiredStance(bCrouch ? EALSStance::Crouching : EALSStance::Standing);
	if (bCrouch)
	{
		Character->Crouch();
	}
	else
	{
		Character->UnCrouch();
	}
}

bool UHVCoverUserComponent::IsAtCover() const
{
	const AHVCoverPoint* Point = Cover.Get();
	if (!Point || !GetOwner())
	{
		return false;
	}
	if (bPoseDriven)
	{
		return bTouchingCover && !bStepping; // he may have slid away from the point, but he is against the cover
	}
	return FVector::Dist2D(GetOwner()->GetActorLocation(), Point->GetActorLocation()) <= GetTuning()->ArriveRadius;
}

bool UHVCoverUserComponent::IsSuppressed() const
{
	return Cover.IsValid() && GetWorld() && GetWorld()->GetTimeSeconds() < SuppressedUntil;
}

bool UHVCoverUserComponent::IsProtectedFrom(const FVector& ThreatLocation) const
{
	const AHVCoverPoint* Point = Cover.Get();
	return Point && !bPeeking && IsAtCover() && Point->ProtectsFrom(ThreatLocation, GetTuning()->ProtectionAngle);
}

FVector UHVCoverUserComponent::GetPeekLocation() const
{
	const AHVCoverPoint* Point = Cover.Get();
	if (!Point)
	{
		return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	}
	return Point->GetPeekLocation(bPeekRight, GetTuning()->HighPeekOffset);
}

// ------------------------------------------------------------------ pose mode

void UHVCoverUserComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bSliding)
	{
		TickSlideIn(DeltaTime);
		PendingInput = FVector::ZeroVector;
		return; // cover pose starts when the slide is over
	}
	const AHVCoverPoint* Point = Cover.Get();
	if (!Point || !bPoseDriven || !GetOwner())
	{
		PendingInput = FVector::ZeroVector;
		UpdateTickState();
		return;
	}
	const UHVCoverTuning* T = GetTuning();
	const FVector CoverDir = Point->GetCoverDirection().GetSafeNormal2D();
	// His right while facing the cover. BP equivalent: "Get Right Vector" of the cover's rotation.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, CoverDir).GetSafeNormal();

	TickSlide(T, CoverDir, Right);
	TickHighStep(T, DeltaTime);
	TickFacing(T, CoverDir, DeltaTime);
	TickPoseAnim(T, Right);
	PendingInput = FVector::ZeroVector;
}

bool UHVCoverUserComponent::HasCoverAt(const UHVCoverTuning* T, const FVector& CoverDir, const FVector& AlongOffset) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}
	// Knee height: the lowest low cover still counts. Static + dynamic world objects (crates, carts), never pawns.
	const float FeetZ = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Start = FVector(Character->GetActorLocation().X, Character->GetActorLocation().Y, FeetZ + 50.f) + AlongOffset;
	const FVector End = Start + CoverDir * T->WallProbeDistance;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVCoverEdge), false, GetOwner());
	// BP equivalent: "Line Trace For Objects" (WorldStatic, WorldDynamic).
	return GetWorld()->LineTraceTestByObjectType(Start, End, Objects, Params);
}

void UHVCoverUserComponent::TickSlide(const UHVCoverTuning* T, const FVector& CoverDir, const FVector& Right)
{
	bPushingEdge = false;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || bPeeking || bStepping)
	{
		return;
	}
	bTouchingCover = HasCoverAt(T, CoverDir, FVector::ZeroVector);
	const float Along = FVector::DotProduct(PendingInput, Right); // only the part of the stick along the cover
	if (FMath::Abs(Along) < 0.2f)
	{
		return;
	}
	const float Sign = Along > 0.f ? 1.f : -1.f;
	bPeekRight = Sign > 0.f; // he turns to face the way he slides, and leans out of that end
	if (HasCoverAt(T, CoverDir, Right * Sign * T->EdgeProbeAhead))
	{
		Character->AddMovementInput(Right * Sign, FMath::Min(1.f, FMath::Abs(Along)));
	}
	else
	{
		bPushingEdge = true; // the cover ends here: stop, and look round the corner
	}
}

void UHVCoverUserComponent::TickHighStep(const UHVCoverTuning* T, float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!bStepping || !Owner)
	{
		return;
	}
	const FVector Loc = Owner->GetActorLocation();
	FVector Target = StepTarget;
	Target.Z = Loc.Z;
	const FVector Delta = Target - Loc;
	const float Step = T->PeekStepSpeed * DeltaTime;
	if (Delta.Size2D() <= Step)
	{
		Owner->SetActorLocation(Target, true);
		bStepping = false;
		return;
	}
	// Swept move: a wall or a person in the way stops the step. BP equivalent: "Set Actor Location" with Sweep ticked.
	FHitResult Hit;
	Owner->SetActorLocation(Loc + Delta.GetSafeNormal2D() * Step, true, &Hit);
	if (Hit.bBlockingHit)
	{
		bStepping = false;
	}
}

void UHVCoverUserComponent::TickFacing(const UHVCoverTuning* T, const FVector& CoverDir, float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (bPeeking || !Owner)
	{
		return; // out of cover to shoot: aiming decides the facing
	}
	const float Yaw = CoverDir.Rotation().Yaw + (IsAnimSideRight(T, CoverDir) ? T->PoseYawOffsetRight : T->PoseYawOffsetLeft);
	const FRotator Current = Owner->GetActorRotation();
	const FRotator Wanted(Current.Pitch, Yaw, Current.Roll);
	// BP equivalent: "RInterp To" then "Set Actor Rotation".
	Owner->SetActorRotation(FMath::RInterpTo(Current, Wanted, DeltaTime, T->PoseTurnSpeed));
}

void UHVCoverUserComponent::TickPoseAnim(const UHVCoverTuning* T, const FVector& Right)
{
	const AHVCoverPoint* Point = Cover.Get();
	UAnimSequenceBase* Wanted = nullptr;
	// The anims' Left/Right are the CHARACTER's own sides (after the back-to-wall turn), not the wall's.
	const bool bRight = Point && IsAnimSideRight(T, Point->GetCoverDirection().GetSafeNormal2D());
	const bool bMoving = FMath::Abs(FVector::DotProduct(GetOwner()->GetVelocity(), Right)) > T->PoseMoveMinSpeed;
	if (Point && Point->Height == EHVCoverHeight::Low && !bPeeking)
	{
		if (bPushingEdge)
		{
			Wanted = bRight ? T->LowLookRight : T->LowLookLeft;
		}
		else if (bMoving)
		{
			Wanted = bRight ? T->LowMoveRight : T->LowMoveLeft;
		}
		else
		{
			Wanted = bRight ? T->LowIdleRight : T->LowIdleLeft;
		}
	}
	else if (Point && Point->Height == EHVCoverHeight::High && !bPeeking && !bStepping)
	{
		// Standing against the wall (all null = plain ALS stand, as before).
		UAnimSequenceBase* Idle = (bRight && T->HighIdleRight) ? T->HighIdleRight.Get() : T->HighIdle.Get();
		UAnimSequenceBase* Move = bRight ? T->HighMoveRight.Get() : T->HighMoveLeft.Get();
		Wanted = (bMoving && Move) ? Move : Idle;
	}
	PlayPose(Wanted, T);
}

bool UHVCoverUserComponent::IsAnimSideRight(const UHVCoverTuning* T, const FVector& CoverDir) const
{
	// bPeekRight is the side along the wall as seen FACING the wall. Turn that into the character's own side after the
	// pose turn (PoseYawOffsetLeft; 180 = back to the wall, so the sides swap). BP equivalent: Dot of two right vectors.
	const FVector WallRight = FVector::CrossProduct(FVector::UpVector, CoverDir).GetSafeNormal();
	const FVector Facing = CoverDir.RotateAngleAxis(T->PoseYawOffsetLeft, FVector::UpVector);
	const FVector OwnRight = FVector::CrossProduct(FVector::UpVector, Facing).GetSafeNormal();
	return FVector::DotProduct(OwnRight, WallRight * (bPeekRight ? 1.f : -1.f)) > 0.f;
}

void UHVCoverUserComponent::PlayPose(UAnimSequenceBase* Anim, const UHVCoverTuning* T)
{
	if (Anim == CurrentPose || !T)
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* AnimInstance = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return;
	}
	if (Anim)
	{
		// A looping montage made on the fly from the sequence (no montage asset needed); a new one in the same slot blends
		// the old one out. BP equivalent: "Play Slot Animation as Dynamic Montage" (Loop Count high).
		AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, T->PoseSlot, T->PoseBlendIn, T->PoseBlendOut, 1.f, 100000);
	}
	else if (CurrentPose)
	{
		AnimInstance->StopSlotAnimation(T->PoseBlendOut, T->PoseSlot); // BP equivalent: "Stop Slot Animation"
	}
	CurrentPose = Anim;
}

void UHVCoverUserComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AHVCoverPoint* Point = Cover.Get())
	{
		if (UHVCoverSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UHVCoverSubsystem>() : nullptr)
		{
			Subsystem->ReleasePoint(Point, GetOwner());
		}
	}
	Cover.Reset();
	Super::EndPlay(EndPlayReason);
}
