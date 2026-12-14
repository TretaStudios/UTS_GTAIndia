#include "Player/HVCameraRigComponent.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"

namespace
{
	FHVCameraProfile LerpProfile(const FHVCameraProfile& A, const FHVCameraProfile& B, float T)
	{
		// BP equivalent: "Lerp" / "Lerp (Vector)" on each field.
		FHVCameraProfile R = B;
		R.ArmLength = FMath::Lerp(A.ArmLength, B.ArmLength, T);
		R.SocketOffset = FMath::Lerp(A.SocketOffset, B.SocketOffset, T);
		R.TargetOffset = FMath::Lerp(A.TargetOffset, B.TargetOffset, T);
		R.FOV = FMath::Lerp(A.FOV, B.FOV, T);
		R.LagSpeed = FMath::Lerp(A.LagSpeed, B.LagSpeed, T);
		R.ProbeSize = FMath::Lerp(A.ProbeSize, B.ProbeSize, T);
		R.LookSensitivityScale = FMath::Lerp(A.LookSensitivityScale, B.LookSensitivityScale, T);
		R.bLag = T < 0.5f ? A.bLag : B.bLag;
		return R;
	}
}

UHVCameraRigComponent::UHVCameraRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // only ticks while blending
	// Run after the character moved so the arm uses this frame's values. BP equivalent: Tick Group "Post Physics".
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UHVCameraRigComponent::Setup(USpringArmComponent* InArm, UCameraComponent* InCamera)
{
	Arm = InArm;
	Camera = InCamera;
}

const UHVCameraProfileSet* UHVCameraRigComponent::GetProfileSet() const
{
	return Profiles ? Profiles.Get() : DefaultProfiles.Get();
}

void UHVCameraRigComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!Profiles)
	{
		DefaultProfiles = NewObject<UHVCameraProfileSet>(this); // C++ defaults, so the camera works without the asset
	}
	To = GetTargetProfile();
	From = To;
	Current = To;
	BlendAlpha = 1.f;
	CurrentShoulder = TargetShoulder;
	CurrentCrouchZ = TargetCrouchZ;
	Apply();
}

FHVCameraProfile UHVCameraRigComponent::GetTargetProfile() const
{
	const UHVCameraProfileSet* Set = GetProfileSet();
	if (!Set)
	{
		return FHVCameraProfile();
	}
	if (bDead)
	{
		return Set->Death;
	}
	if (bAiming)
	{
		return bHasAimOverride ? AimOverride : Set->Aim;
	}
	return Set->Default;
}

FHVCameraProfile* UHVCameraRigComponent::GetEditableTargetProfile()
{
	UHVCameraProfileSet* Set = Profiles ? Profiles.Get() : DefaultProfiles.Get();
	if (!Set)
	{
		return nullptr;
	}
	if (bDead)
	{
		return &Set->Death;
	}
	if (bAiming)
	{
		return bHasAimOverride ? &AimOverride : &Set->Aim;
	}
	return &Set->Default;
}

FString UHVCameraRigComponent::GetActiveProfileName() const
{
	if (bDead)
	{
		return TEXT("Death");
	}
	if (bAiming)
	{
		return bHasAimOverride ? TEXT("Aim (gun override)") : TEXT("Aim");
	}
	return TEXT("Default");
}

void UHVCameraRigComponent::StartBlend(float Duration)
{
	From = Current;
	To = GetTargetProfile();
	BlendDuration = FMath::Max(0.f, Duration);
	BlendAlpha = BlendDuration <= KINDA_SMALL_NUMBER ? 1.f : 0.f;
	if (BlendAlpha >= 1.f)
	{
		Current = To;
		Apply();
	}
	SetComponentTickEnabled(true);
}

void UHVCameraRigComponent::SetAiming(bool bNewAiming)
{
	if (bAiming == bNewAiming)
	{
		return;
	}
	bAiming = bNewAiming;
	StartBlend(GetTargetProfile().BlendTime); // blend time of the profile we go INTO
}

void UHVCameraRigComponent::SetAimOverride(const FHVCameraProfile* Override)
{
	bHasAimOverride = Override != nullptr;
	if (Override)
	{
		AimOverride = *Override;
	}
	if (bAiming)
	{
		StartBlend(GetTargetProfile().BlendTime);
	}
}

void UHVCameraRigComponent::SetCrouched(bool bNewCrouched)
{
	bCrouched = bNewCrouched;
	const UHVCameraProfileSet* Set = GetProfileSet();
	TargetCrouchZ = (bCrouched && Set) ? Set->CrouchPivotZ : 0.f;
	SetComponentTickEnabled(true);
}

void UHVCameraRigComponent::SetDead(bool bNewDead)
{
	if (bDead == bNewDead)
	{
		return;
	}
	bDead = bNewDead;
	StartBlend(GetTargetProfile().BlendTime);
}

void UHVCameraRigComponent::SetShoulderRight(bool bRight)
{
	TargetShoulder = bRight ? 1.f : -1.f;
	SetComponentTickEnabled(true);
}

void UHVCameraRigComponent::SwapShoulder()
{
	SetShoulderRight(!IsShoulderRight());
}

void UHVCameraRigComponent::RefreshNow()
{
	To = GetTargetProfile();
	From = To;
	Current = To;
	BlendAlpha = 1.f;
	Apply();
}

void UHVCameraRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	bool bBusy = false;

	if (BlendAlpha < 1.f)
	{
		BlendAlpha = FMath::Min(1.f, BlendAlpha + DeltaTime / FMath::Max(0.01f, BlendDuration));
		// Smoothstep ease in/out. BP equivalent: "Ease" node (Smooth Step).
		const float T = FMath::SmoothStep(0.f, 1.f, BlendAlpha);
		Current = LerpProfile(From, To, T);
		bBusy |= BlendAlpha < 1.f;
	}

	const UHVCameraProfileSet* Set = GetProfileSet();
	const float SwapTime = Set ? FMath::Max(0.01f, Set->ShoulderSwapTime) : 0.2f;
	if (!FMath::IsNearlyEqual(CurrentShoulder, TargetShoulder))
	{
		CurrentShoulder = FMath::FInterpConstantTo(CurrentShoulder, TargetShoulder, DeltaTime, 2.f / SwapTime);
		bBusy = true;
	}
	if (!FMath::IsNearlyEqual(CurrentCrouchZ, TargetCrouchZ))
	{
		// Crouch drop takes ~0.25 s whatever its size.
		const float Speed = FMath::Max(10.f, FMath::Abs(Set ? Set->CrouchPivotZ : 35.f) / 0.25f);
		CurrentCrouchZ = FMath::FInterpConstantTo(CurrentCrouchZ, TargetCrouchZ, DeltaTime, Speed);
		bBusy = true;
	}

	Apply();
	if (!bBusy)
	{
		SetComponentTickEnabled(false); // settled: no more per-frame cost
	}
}

void UHVCameraRigComponent::Apply()
{
	if (!Arm || !Camera)
	{
		return;
	}
	// BP equivalent: "Set Target Arm Length", "Set Socket Offset", "Set Field Of View"...
	Arm->TargetArmLength = Current.ArmLength;
	FVector Socket = Current.SocketOffset;
	Socket.Y *= CurrentShoulder; // mirror for the left shoulder
	Arm->SocketOffset = Socket;
	Arm->TargetOffset = Current.TargetOffset + FVector(0.f, 0.f, CurrentCrouchZ);
	Arm->bEnableCameraLag = Current.bLag;
	Arm->CameraLagSpeed = Current.LagSpeed;
	Arm->ProbeSize = Current.ProbeSize;
	Camera->SetFieldOfView(Current.FOV);
}
