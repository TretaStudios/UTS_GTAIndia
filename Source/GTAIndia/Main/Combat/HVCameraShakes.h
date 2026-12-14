// Code-made camera shakes (no art assets): light swing, medium landed hit, heavy damage taken, gun fire.
// Pick which one plays for what in the melee data asset (AttackShake / HitShake / DamageShake) and scale it there.
// Want different numbers? Duplicate one as a Blueprint child (Camera Shake base) and edit its pattern, then assign it.
// BP equivalent: Camera Shake Blueprints with a Wave Oscillator pattern.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "HVCameraShakes.generated.h"

UCLASS()
class GTAINDIA_API UHVCameraShake_Light : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UHVCameraShake_Light(const FObjectInitializer& ObjectInitializer);
};

UCLASS()
class GTAINDIA_API UHVCameraShake_Medium : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UHVCameraShake_Medium(const FObjectInitializer& ObjectInitializer);
};

/** Short sharp kick for one gunshot (set as FireCameraShake in DA_Weapon_Pistol; scale it with FireShakeScale). */
UCLASS()
class GTAINDIA_API UHVCameraShake_GunFire : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UHVCameraShake_GunFire(const FObjectInitializer& ObjectInitializer);
};

UCLASS()
class GTAINDIA_API UHVCameraShake_Heavy : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UHVCameraShake_Heavy(const FObjectInitializer& ObjectInitializer);
};
