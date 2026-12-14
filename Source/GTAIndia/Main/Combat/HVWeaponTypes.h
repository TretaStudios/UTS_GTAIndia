// Small shared types for guns: the fire mode enum and the per-gun state that TRAVELS with the gun
// (pick-up, drop, switch). The weapon actor is disposable; this struct is the truth.
// BP equivalent: an Enum asset + a Struct asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h" // ECollisionChannel
#include "HVWeaponTypes.generated.h"

namespace HVCollision
{
	// The "Weapon" trace channel from Config/DefaultEngine.ini ([/Script/Engine.CollisionProfile]). Walls block it,
	// character capsules ignore it, character meshes (physics asset) block it.
	// BP equivalent: pick "Weapon" in the Trace Channel dropdown of "Line Trace By Channel".
	constexpr ECollisionChannel Weapon = ECC_GameTraceChannel1;
}

UENUM(BlueprintType)
enum class EHVFireMode : uint8
{
	Single, // one shot per trigger pull
	Auto,   // repeats at FireInterval while held
	Burst   // BurstCount shots per trigger pull (rifle later; off for the pistol)
};

USTRUCT(BlueprintType)
struct FHVWeaponState
{
	GENERATED_BODY()

	/** Rounds loaded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	int32 AmmoInMag = 0;

	/** Spare rounds carried for this gun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	int32 AmmoReserve = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	EHVFireMode FireMode = EHVFireMode::Single;
};
