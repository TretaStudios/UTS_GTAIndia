// Tuning for UHVAimAssistComponent (snap on AIM, friction, magnetism). One data asset: DA_AimAssist, assigned on
// BP_HVPlayer -> AimAssist component. With no asset the component falls back to these C++ defaults (plan v4 section 6.4).
// BP equivalent: a Data Asset (Primary Data Asset) holding the numbers; the component reads them.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVAimAssistTuning.generated.h"

UCLASS(BlueprintType)
class GTAINDIA_API UHVAimAssistTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Target scans per second (a timer, not Tick). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist", meta = (ClampMin = "1", ClampMax = "60"))
	float ScanRateHz = 20.f;

	/** Candidates farther than this (cm) are ignored. The gun's own range caps it too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist", meta = (ClampMin = "100"))
	float MaxRange = 3000.f;

	/** Bone aimed at (the chest). If the mesh lacks it, actor location + ChestHeight is used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist")
	FName ChestBone = TEXT("spine_03");

	/** Fallback chest height above the actor origin (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist")
	float ChestHeight = 40.f;

	// --- Snap ---

	/** Half-angle (degrees) around the crosshair in which an enemy is a candidate and AIM press snaps to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Snap", meta = (ClampMin = "0"))
	float SnapCone = 15.f;

	/** Seconds the snap takes (once per AIM press). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Snap", meta = (ClampMin = "0.01"))
	float SnapTime = 0.12f;

	// --- Friction ---

	/** Minimum half-angle (degrees) of "crosshair is over the enemy". It grows for close enemies (see FrictionRadius). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Friction", meta = (ClampMin = "0"))
	float FrictionCone = 3.f;

	/** Body radius (cm) used to size the cone by distance: close enemies are wide on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Friction", meta = (ClampMin = "0"))
	float FrictionRadius = 45.f;

	/** Look input is multiplied by this near an enemy (0.5 = half speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Friction", meta = (ClampMin = "0", ClampMax = "1"))
	float FrictionScale = 0.5f;

	// --- Magnetism ---

	/** While aiming, an enemy inside this half-angle (degrees) pulls the view toward him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Magnet", meta = (ClampMin = "0"))
	float MagnetCone = 6.f;

	/** Pull speed in degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AimAssist|Magnet", meta = (ClampMin = "0"))
	float MagnetRate = 2.f;
};
