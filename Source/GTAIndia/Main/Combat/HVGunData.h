// Every base stat of ONE gun (DA_Weapon_Pistol, DA_Weapon_Rifle...). The wheel list (UHVWeaponDataAsset) points here.
// Tune numbers in the asset, no C++ needed. Art (FX meshes, particles) is NOT here: it is set in the weapon Blueprint.
// BP equivalent: a Data Asset Blueprint (Primary Data Asset) full of variables.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/HVWeaponTypes.h"
#include "Library/ALSCharacterEnumLibrary.h" // EALSOverlayState
#include "Player/HVCameraProfile.h"           // FHVCameraProfile (per-gun aim camera)
#include "HVGunData.generated.h"

class AHVWeaponBase;
class AHVWeaponPickup;
class UAnimMontage;
class UCameraShakeBase;
class USoundBase;
class UTexture2D;
class UParticleSystem;
class UNiagaraSystem;


UENUM(BlueprintType)
enum class EHVCrosshairType : uint8
{
	Dot,  // white dot only (M3)
	None
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVGunDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- Identity ---

	/** Must match the Id of this gun's row in DA_Weapons ("Pistol"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FName WeaponId = NAME_None;

	/** The weapon Blueprint (mesh + muzzle socket + FX events), e.g. BP_Weapon_Pistol. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSubclassOf<AHVWeaponBase> WeaponClass;

	/** The world pickup used when the gun is dropped, e.g. BP_Pickup_Pistol. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSubclassOf<AHVWeaponPickup> PickupClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSoftObjectPtr<UTexture2D> HUDIcon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	EHVCrosshairType CrosshairType = EHVCrosshairType::Dot;

	/** ALS upper-body pose while held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	EALSOverlayState OverlayState = EALSOverlayState::PistolTwoHanded;

	// --- Damage ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float Damage = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "1"))
	float HeadshotMultiplier = 2.f;

	/** Bones that count as a headshot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TArray<FName> HeadBones = { TEXT("head"), TEXT("neck_01") };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "100"))
	float Range = 5000.f;

	/**
	 * Collision channel the shot traces on. Keep "Weapon" (HVCollision::Weapon, set up in DefaultEngine.ini): walls block
	 * it, character meshes block it (bone names = headshots), capsules ignore it. Visibility does NOT hit characters
	 * (the stock Pawn / CharacterMesh profiles ignore it).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TEnumAsByte<ECollisionChannel> TraceChannel = HVCollision::Weapon;

	/**
	 * Push on the hit bone when this shot KILLS a character (ragdoll velocity change, cm/s). 0 = just collapse.
	 * BP equivalent: "Add Impulse" (Vel Change ticked) on the mesh with the hit Bone Name.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float DeathImpulse = 350.f;

	// --- Fire modes ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bAllowSingle = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bAllowAuto = true;

	/** Off for the pistol; the rifle turns it on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bAllowBurst = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	EHVFireMode DefaultFireMode = EHVFireMode::Single;

	/** Seconds between shots in Auto (and the minimum between Single shots). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0.03"))
	float FireInterval = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "1"))
	int32 BurstCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0.03"))
	float BurstInterval = 0.08f;

	// --- Ammo ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "1"))
	int32 MagazineSize = 12;

	/** Spare rounds when the gun is first collected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	int32 StartReserve = 60;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	int32 MaxReserve = 120;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0.1"))
	float ReloadTime = 1.5f;

	/** Reload by itself when the mag runs empty (mobile friendly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bAutoReload = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float AutoReloadDelay = 0.25f;

	// --- Accuracy and recoil ---

	/** Cone half-angle in degrees, hip fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float HipSpreadDeg = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float AimSpreadDeg = 0.8f;

	/** Camera kick up per shot (degrees), on top of FireMontage and FireCameraShake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float RecoilPitch = 0.6f;

	/** Random sideways kick range per shot (+/- degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float RecoilYaw = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSubclassOf<UCameraShakeBase> FireCameraShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	float FireShakeScale = 0.4f;

	// --- Montages (optional; fire has none by design). Slot: see plan 3.2, e.g. "Arm R" / "Spine". ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UAnimMontage> EquipMontage = nullptr;

	// --- Sounds (optional; played by C++ at the muzzle. Leave empty to do it in the weapon Blueprint events.) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSoftObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSoftObjectPtr<USoundBase> DryFireSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSoftObjectPtr<USoundBase> ReloadSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSoftObjectPtr<USoundBase> EquipSound;

	// --- Attachment ---

	/** Bone/socket on the character. "VB RHS_ik_hand_gun" = where ALS holds its own M9 (grip matches the pistol poses). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FName AttachSocket = TEXT("VB RHS_ik_hand_gun");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FTransform AttachOffset;

	/** Muzzle socket on the weapon mesh (add it in the mesh / Blueprint). Falls back to the actor origin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FName MuzzleSocket = TEXT("MuzzleFlash");

	// --- Mobile FX budget (plan section 5) ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UParticleSystem> MuzzleFlashCascade = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0.1"))
	FVector MuzzleFlashScale = FVector(1.f);

	/** Max muzzle flashes alive at once across all guns (BP gets bAllowMuzzleFX = false above this). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "1"))
	int32 MaxActiveMuzzleFlashes = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0.01"))
	float MuzzleFlashLifetime = 0.1f;

	/** Max impact FX spawned per half second across all guns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "1"))
	int32 MaxImpactFXPerWindow = 6;

	// --- Impact FX (spawned by C++ at the hit point, from the engine's component pool: no per-shot allocation) ---
	// Cascade OR Niagara: if both are set, Niagara wins. Empty = no C++ impact FX (the BP "On Hit" event still runs).

	/** Spark burst on walls / props (Cascade). Keep it to one small sprite emitter for mobile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact")
	TObjectPtr<UParticleSystem> ImpactFXCascade = nullptr;

	/** Same, as a Niagara system (overrides the Cascade one when set). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact")
	TObjectPtr<UNiagaraSystem> ImpactFXNiagara = nullptr;

	/** Optional different burst when a CHARACTER is hit (blood puff later). Empty = use the world one above. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact")
	TObjectPtr<UParticleSystem> ImpactFXCharacterCascade = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact")
	TObjectPtr<UNiagaraSystem> ImpactFXCharacterNiagara = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact", meta = (ClampMin = "0.01"))
	FVector ImpactFXScale = FVector(1.f);

	/**
	 * The FX is rotated so its X axis points out of the surface (the hit normal). If your particle sprays along Z
	 * instead, set Pitch -90 here. BP equivalent: "Make Rot from X" (Normal) + "Combine Rotators".
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact")
	FRotator ImpactFXRotationOffset = FRotator::ZeroRotator;

	/** No impact FX farther than this from the player's camera (cm). 0 = no limit. Saves fill rate on mobile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Impact", meta = (ClampMin = "0"))
	float ImpactFXMaxDistance = 3500.f;

	// --- Bullet tracer (Cover v2 step A): a streak that flies from the muzzle to the hit point ---
	// The MilitaryWeapDark tracers (P_Pistol_Tracer_01 ...) are a mesh streak that does not move by itself, so
	// UHVTracerSubsystem moves the emitter along the shot at TracerSpeed and kills it at the hit point.

	/** Tracer emitter. Empty = no tracer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer")
	TObjectPtr<UParticleSystem> TracerCascade = nullptr;

	/** How fast the streak flies (cm/s). Real bullets are far faster; ~15000 is readable on a phone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer", meta = (ClampMin = "1000"))
	float TracerSpeed = 15000.f;

	/** 1 = every shot, 0.5 = about every other shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer", meta = (ClampMin = "0", ClampMax = "1"))
	float TracerChance = 1.f;

	/** No tracer when the hit is closer than this (cm): it would only flash inside the gun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer", meta = (ClampMin = "0"))
	float TracerMinDistance = 200.f;

	/** The streak's start offset along the shot (cm), so it begins just past the muzzle flash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer")
	float TracerStartOffset = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer", meta = (ClampMin = "0.01"))
	FVector TracerScale = FVector(1.f);

	/** The emitter's X axis is turned to point along the shot, then this offset is added (e.g. Yaw 90 if it flies sideways). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer")
	FRotator TracerRotationOffset = FRotator::ZeroRotator;

	/** Max tracers in the air at once across all guns (mobile budget). Extra shots get no tracer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Tracer", meta = (ClampMin = "1"))
	int32 MaxActiveTracers = 4;

	// --- M3b: montages driven by anim notifies (add a "Play Montage Notify" in the montage, Notify Name = the FName) ---
	// Montage slots: the pistol montages use the layered slots (Head / Spine / Arm L / Arm R) so they play while moving.

	/** Played on every shot (restarts). The shot itself happens on FireNotifyName. Empty = shot fires at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	TObjectPtr<UAnimMontage> FireMontage = nullptr;

	/** Played when switching away from this gun. Empty + bReverseEquipForUnequip = the Equip montage backwards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	TObjectPtr<UAnimMontage> UnequipMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	bool bReverseEquipForUnequip = true;

	/** Notify in FireMontage where the bullet leaves. Put it near the start (< 0.1 s) or shots lag the click. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	FName FireNotifyName = TEXT("Fire");

	/** Notify in ReloadMontage where the new mag goes in (ammo moves). Missing = at ReloadTime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	FName ReloadRefillNotifyName = TEXT("ReloadRefill");

	/** Notify in EquipMontage where the gun appears in the hand. Missing = at EquipAttachFallback of the montage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	FName EquipAttachNotifyName = TEXT("EquipAttach");

	/** Notify in UnequipMontage where the gun leaves the hand. Missing = at the montage end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage")
	FName UnequipDetachNotifyName = TEXT("UnequipDetach");

	/** No Fire notify within this many seconds of the fire montage starting = shoot anyway (+ one log warning). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage", meta = (ClampMin = "0"))
	float FireNotifyTimeout = 0.15f;

	/** Fraction (0..1) of the equip montage where the gun appears when the EquipAttach notify is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage", meta = (ClampMin = "0", ClampMax = "1"))
	float EquipAttachFallback = 0.4f;

	/** Seconds after equip before the gun can fire / reload (the draw animation). 0 = at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage", meta = (ClampMin = "0"))
	float EquipLockTime = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage", meta = (ClampMin = "0.1"))
	float FireMontagePlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage", meta = (ClampMin = "0.1"))
	float EquipMontagePlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Montage", meta = (ClampMin = "0.1"))
	float UnequipMontagePlayRate = 1.5f;

	/** Muzzle position in the weapon mesh's local space, used when MuzzleSocket does not exist on the mesh (M9). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FVector MuzzleLocalOffset = FVector::ZeroVector;

	/** Muzzle direction in mesh space for the fallback above (X = barrel). M9's barrel points along +Y: Yaw 90. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FRotator MuzzleLocalRotation = FRotator::ZeroRotator;

	/** Use AimCamera instead of DA_CameraProfiles' Aim profile while aiming this gun (e.g. rifle zooms more). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Camera")
	bool bOverrideAimCamera = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon|Camera", meta = (EditCondition = "bOverrideAimCamera"))
	FHVCameraProfile AimCamera;

	// --- Helpers ---

	bool IsModeAllowed(EHVFireMode Mode) const;

	/** Fresh state for a newly collected gun (full mag, StartReserve, default mode). */
	FHVWeaponState MakeStartState() const;
};
