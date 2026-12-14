// Camera profiles for the player's own SpringArm camera (replaces the ALS camera manager).
// GTA V style: "Default" = centred behind the player; "Aim" = over the shoulder (AIM held). Tune in DA_CameraProfiles.
// BP equivalent: a Struct + a Data Asset Blueprint holding one struct per camera state.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVCameraProfile.generated.h"

/** One camera setup. The rig blends between two of these over BlendTime. */
USTRUCT(BlueprintType)
struct FHVCameraProfile
{
	GENERATED_BODY()

	/** Distance from the pivot to the camera (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "0"))
	float ArmLength = 300.f;

	/** Offset at the camera end of the arm (X fwd, Y right = shoulder, Z up). Y is mirrored for the left shoulder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	FVector SocketOffset = FVector(0.f, 0.f, 40.f);

	/** Pivot offset from the capsule centre, in world space (Z up = look from higher). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	FVector TargetOffset = FVector(0.f, 0.f, 50.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "20", ClampMax = "130"))
	float FOV = 90.f;

	/** Camera follows the player with a little delay (smooth). Off = rigid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	bool bLag = true;

	/** Higher = tighter follow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "0"))
	float LagSpeed = 12.f;

	/** Sphere radius the arm uses to stop the camera going through walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "0"))
	float ProbeSize = 12.f;

	/** Multiplies the look speed (mouse / touch drag) while this profile is active. Aim < 1 = finer aiming. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "0.05"))
	float LookSensitivityScale = 1.f;

	/** Seconds to blend INTO this profile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "0"))
	float BlendTime = 0.25f;
};

/** All camera states of the player. One asset: /Game/Main/Data/Camera/DA_CameraProfiles. */
UCLASS(BlueprintType)
class GTAINDIA_API UHVCameraProfileSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UHVCameraProfileSet()
	{
		// GTA V: centred behind the player while not aiming.
		Default.ArmLength = 300.f;
		Default.SocketOffset = FVector(0.f, 0.f, 40.f);
		Default.TargetOffset = FVector(0.f, 0.f, 50.f);
		Default.FOV = 90.f;
		Default.BlendTime = 0.25f;

		// AIM held: over the right shoulder, closer, narrower.
		Aim.ArmLength = 120.f;
		Aim.SocketOffset = FVector(0.f, 60.f, 15.f);
		Aim.TargetOffset = FVector(0.f, 0.f, 55.f);
		Aim.FOV = 70.f;
		Aim.LagSpeed = 20.f;
		Aim.LookSensitivityScale = 0.6f;
		Aim.BlendTime = 0.2f;

		// Dead (ragdoll): pull back so the body is visible.
		Death.ArmLength = 450.f;
		Death.SocketOffset = FVector(0.f, 0.f, 120.f);
		Death.TargetOffset = FVector(0.f, 0.f, 0.f);
		Death.FOV = 90.f;
		Death.LagSpeed = 6.f;
		Death.BlendTime = 0.8f;
	}

	/** Not aiming (fists or gun held). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	FHVCameraProfile Default;

	/** AIM held with a gun (a gun can override this in its UHVGunDataAsset). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	FHVCameraProfile Aim;

	/** Player died (ragdoll). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	FHVCameraProfile Death;

	/** Extra pivot Z while crouching (negative = lower). The shrinking capsule already drops the camera ~30 cm;
	 *  this is on top of that, and camera lag smooths the step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	float CrouchPivotZ = -10.f;

	/** Seconds for the shoulder swap blend. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera", meta = (ClampMin = "0"))
	float ShoulderSwapTime = 0.2f;

	/** Look up / down limits (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	float PitchMin = -70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Camera")
	float PitchMax = 60.f;
};
