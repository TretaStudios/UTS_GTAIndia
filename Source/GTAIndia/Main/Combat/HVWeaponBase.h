// The gun: an actor attached to the shooter's hand. Fire / reload / fire modes / hitscan live here; every look
// (muzzle flash, shell, impact particles, sounds) is done in the Blueprint child through the events below.
// Stats come from a UHVGunDataAsset; the ammo and fire mode live in FHVWeaponState (owned by the inventory), so a
// dropped gun keeps its ammo. The shooter only has to implement IHVAimProvider, so cops/allies (M5) reuse this class.
// BP equivalent: a Blueprint Actor with a Skeletal Mesh, a Timer for the fire loop, a Line Trace and Event Dispatchers.
// No Tick: everything runs on timers.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/HVWeaponTypes.h"
#include "Animation/AnimInstance.h" // FBranchingPointNotifyPayload (montage notify delegate)
#include "HVWeaponBase.generated.h"

class AHVWeaponBase;
class UAnimMontage;
class UHVGunDataAsset;
class USkeletalMeshComponent;

// BP equivalent: Event Dispatchers (the same names exist as Blueprint events below).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnWeaponAmmoChanged, int32, AmmoInMag, int32, AmmoReserve);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWeaponFireMode, EHVFireMode, NewMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnWeaponFired, AHVWeaponBase*, Weapon, FTransform, MuzzleTransform);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHVOnWeaponHit, const FHitResult&, Hit, bool, bHeadshot, bool, bAllowImpactFX);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWeaponReloadStart, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnWeaponSimple);

UCLASS(Blueprintable)
class GTAINDIA_API AHVWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AHVWeaponBase();

	// --- Setup (the inventory calls this right after spawning) ---

	/** Data + live state + who holds it. Fires OnEquipped (Blueprint) and the ammo events so the HUD fills in. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void Initialize(UHVGunDataAsset* InData, const FHVWeaponState& InState, AActor* InShooter);

	/** Holstered / dropped / switched: stops firing and reloading, fires OnUnequipped. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void Unequip(bool bDropped);

	// --- Shooting API (player input, NPC AI, touch buttons all call these) ---

	/** Trigger pressed. Single = one shot; Auto = repeats while held; Burst = one burst. Empty mag = dry fire / auto reload. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void StartFire();

	/** Trigger released. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void StopFire();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void Reload();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void CancelReload();

	/** Next allowed mode (Single -> Auto -> Burst, skipping modes the gun does not allow). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void ToggleFireMode();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void SetFireMode(EHVFireMode NewMode);


	/** Add rounds to the reserve (ammo pickups), clamped to MaxReserve. Returns rounds actually added. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	int32 AddReserveAmmo(int32 Rounds);

	// --- Queries ---

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	bool CanFire() const;

	/** Gun can't fire until this many seconds from now (the equip / draw animation). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void LockFireFor(float Seconds);

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	bool IsReloading() const { return bReloading; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	const FHVWeaponState& GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	EHVFireMode GetFireMode() const { return State.FireMode; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	UHVGunDataAsset* GetGunData() const { return Data; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	AActor* GetShooter() const { return Shooter; }

	/** Muzzle socket transform (falls back to the actor origin). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	FTransform GetMuzzleTransform() const;

	/** Spread cone half-angle right now (degrees), after aiming and the shooter's scale. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	float GetCurrentSpreadDeg() const;

	// --- Blueprint callbacks: set muzzle flash / shell / impact particles / sounds here, on the mesh ---

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Equipped"))
	void OnEquipped(AActor* NewShooter);

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Unequipped"))
	void OnUnequipped();

	/** Gun put into the world (dropped). Runs just before the weapon actor is destroyed. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Dropped"))
	void OnDropped();

	/** One shot left the barrel. bAllowMuzzleFX is false when 3 flashes are already alive (mobile budget). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Fired"))
	void OnFired(const FTransform& MuzzleTransform, bool bAllowMuzzleFX);

	/** The shot hit something (world or character). Spawn impact FX / decal / surface sound here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Hit"))
	void OnHit(const FHitResult& Hit, bool bHeadshot, bool bAllowImpactFX);

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Dry Fire"))
	void OnDryFire();

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Reload Start"))
	void OnReloadStart(float Duration);

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Reload End"))
	void OnReloadEnd();

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Ammo Changed"))
	void OnAmmoChanged(int32 AmmoInMag, int32 AmmoReserve);

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Fire Mode Changed"))
	void OnFireModeChanged(EHVFireMode NewMode);

	// --- Delegates (C++ / other Blueprints listen; the inventory uses these to keep the state) ---

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Weapon")
	FHVOnWeaponAmmoChanged OnAmmoChangedDelegate;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Weapon")
	FHVOnWeaponFireMode OnFireModeChangedDelegate;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Weapon")
	FHVOnWeaponFired OnFiredDelegate;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Weapon")
	FHVOnWeaponHit OnHitDelegate;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Weapon")
	FHVOnWeaponReloadStart OnReloadStartDelegate;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Weapon")
	FHVOnWeaponSimple OnReloadEndDelegate;

	// --- Tuning / components ---

	/** Fallback stats if Initialize is not called (a gun placed straight in a test level). The inventory overrides it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UHVGunDataAsset> GunData = nullptr;

	/** The gun mesh. Set the mesh in the Blueprint and add a socket named like GunData->MuzzleSocket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USkeletalMeshComponent> Mesh = nullptr;

	// --- Dev switches (dev menu Weapons tab); static = apply to every gun ---

	static bool bDevInfiniteAmmo;
	static bool bDevDrawTraces;
	static bool bDevNoSpread;
	static bool bDevImpactFX; // A/B the impact sparks' cost on the phone

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UParticleSystemComponent> MuzzleFlashComp = nullptr;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** "Play Montage Notify" from the shooter's AnimBP: Fire / ReloadRefill. BP equivalent: "On Play Montage Notify Begin". */
	UFUNCTION()
	void HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	void BindAnimNotifies();
	void UnbindAnimNotifies();

	void FireTrigger();
	/** One trigger pull: plays the fire montage and waits for the Fire notify (or fires at once without a montage). */
	void FireOneShot();
	/** The actual bullet: ammo, traces, damage, recoil, events. */
	void ExecuteShot();
	void FireNotifyTimedOut();
	void RefillMag();
	void LoopTick();
	void BurstTick();
	void FinishReload();
	void DryFire();
	void BroadcastAmmo();
	bool ResolveAim(FVector& OutOrigin, FVector& OutDirection, bool& bOutCamera) const;
	void ApplyRecoil() const;
	/** Pooled impact burst at the hit point, X along the surface normal (GunData ImpactFX*). Caller checks the budget. */
	void SpawnImpactFX(const FHitResult& Hit, bool bCharacter) const;
	/** Bullet streak muzzle -> EndLoc via UHVTracerSubsystem (GunData Tracer*). It has its own budget. */
	void SpawnTracer(const FVector& MuzzleLoc, const FVector& EndLoc) const;
	void PlaySoundSoft(const TSoftObjectPtr<class USoundBase>& Sound, const FVector& Location) const;

	UFUNCTION()
	void MuzzleParticleSetup();

	UPROPERTY(Transient)
	TObjectPtr<UHVGunDataAsset> Data = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<AActor> Shooter = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveReloadMontage = nullptr;

	FHVWeaponState State;

	bool bTriggerHeld = false;
	bool bTriggerLatched = false; // Single / Burst: must release before the next pull
	bool bReloading = false;
	bool bEquipped = false;
	int32 BurstRemaining = 0;
	double NextFireTime = 0.0;

	FTimerHandle LoopTimer;
	FTimerHandle BurstTimer;
	FTimerHandle ReloadTimer;
	FTimerHandle AutoReloadTimer;
	FTimerHandle FireNotifyTimer;

	TWeakObjectPtr<UAnimInstance> BoundAnim;
	bool bShotPending = false;      // fire montage playing, waiting for its Fire notify
	bool bRefilledThisReload = false;
	bool bWarnedNoFireNotify = false;
	bool bWarnedNoRefillNotify = false;
	double FireUnlockTime = 0.0;
};
