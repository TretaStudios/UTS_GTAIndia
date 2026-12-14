// Weapon inventory: which weapons the character owns, which one is equipped, and their ammo + fire mode.
// Fists are always owned and equipped by default. Other weapons appear (in the wheel) only after AddWeapon().
// Equipping sets the ALS overlay pose; for a melee weapon it sets the combo data on UHVCombatComponent; for a gun
// it spawns the weapon actor (AHVWeaponBase) in the hand. The FHVWeaponState stored here is the truth: the weapon
// actor writes every ammo / mode change back, so the state travels with the gun on switch, drop and pick-up.
// BP equivalent: an Actor Component Blueprint with an array of structs (Id, State), an "Equipped Id" variable,
// "Spawn Actor" + "Attach To Component" for the gun and Event Dispatchers (OnWeaponAdded / OnEquippedChanged).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/HVWeaponData.h"
#include "Combat/HVWeaponTypes.h"
#include "Animation/AnimInstance.h" // FBranchingPointNotifyPayload (montage notify delegate)
#include "HVInventoryComponent.generated.h"

class AHVWeaponBase;
class UHVMeleeDataAsset;

/** A weapon the player has collected (the static data lives in UHVWeaponDataAsset / UHVGunDataAsset). */
USTRUCT(BlueprintType)
struct FHVOwnedWeapon
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Weapon")
	FName Id = NAME_None;

	/** Mag, reserve and fire mode. Travels with the gun. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Weapon")
	FHVWeaponState State;
};

// BP equivalent: Event Dispatchers.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWeaponAdded, FName, WeaponId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWeaponRemoved, FName, WeaponId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnEquippedChanged, FName, NewWeaponId, FName, OldWeaponId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnPrimaryAction, FName, EquippedWeaponId);
/** Ammo, fire mode or reload state of a weapon changed (the HUD refreshes on this). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWeaponStateChanged, FName, WeaponId);
/** The equipped gun fired a shot (the player flags the crime on this). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnShotFired);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVInventoryComponent();

	// --- Collecting ---

	/** Collect a weapon (pickup, mission reward). Gives its start ammo the first time; extra calls add ammo only. Returns false for an unknown id. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	bool AddWeapon(FName WeaponId, bool bEquipIt = false);

	/** Collect a gun WITH its state (a dropped gun keeps its ammo and mode). Owned already: its rounds are added as reserve. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	bool AddWeaponWithState(FName WeaponId, const FHVWeaponState& State, bool bEquipIt = true);

	/** Remove a weapon (never Fists). If it was equipped, fists are equipped instead. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	bool RemoveWeapon(FName WeaponId);

	/** Put the gun into the world as a pickup (keeps its ammo + mode) and remove it from the inventory. Never Fists. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	bool DropWeapon(FName WeaponId);

	/** Ammo for a gun: reserve is clamped to the gun's MaxReserve. Negative removes. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	void AddAmmo(FName WeaponId, int32 Rounds);

	// --- Equipping ---

	/** Switch to an owned weapon: cancels the current attack, sets the ALS overlay pose, melee data or spawns the gun. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	bool Equip(FName WeaponId);

	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	bool HasWeapon(FName WeaponId) const { return FindOwned(WeaponId) != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	FName GetEquippedId() const { return EquippedId; }

	/** Static data of the equipped weapon (null if the data asset is missing). */
	const FHVWeaponEntry* GetEquippedEntry() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	bool IsRangedEquipped() const;

	/** Owned weapons in WHEEL order (the data asset's row order). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	TArray<FName> GetOwnedIdsInWheelOrder() const;

	/** EVERY weapon id in the data asset, in wheel order (owned or not): the wheel keeps a fixed slot per weapon, empty until collected. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	TArray<FName> GetAllWeaponIdsInWheelOrder() const;

	const FHVOwnedWeapon* FindOwned(FName WeaponId) const;
	const FHVWeaponEntry* FindEntry(FName WeaponId) const;

	/** "12 / 60" for ranged weapons; empty for fists. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	FText GetAmmoText(FName WeaponId) const;

	// --- The gun in the hand ---

	/** The spawned weapon actor of the equipped gun, or null (fists). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	AHVWeaponBase* GetEquippedWeapon() const { return EquippedWeapon; }

	/** True while a gun is in the hand (the HUD shows the white dot, ammo and the touch FIRE button on this). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	bool IsGunEquipped() const { return EquippedWeapon != nullptr; }

	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	void ReloadEquipped();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	void ToggleEquippedFireMode();

	// --- Attack button routing ---

	/**
	 * The attack input (left mouse / PUNCH / FIRE). Melee weapon: runs the combo. Gun: starts firing (hold = auto when
	 * the mode is Auto). Blocked while the wheel is open. Returns true if something happened.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	bool PrimaryAction();

	/** The attack input was released: stops auto / burst fire. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	void PrimaryActionReleased();

	/** Set by the player controller while the wheel is open, so a click on the wheel doesn't punch or shoot. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Inventory")
	void SetWheelOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "Hafta|Inventory")
	bool IsWheelOpen() const { return bWheelOpen; }

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Inventory")
	FHVOnWeaponAdded OnWeaponAdded;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Inventory")
	FHVOnWeaponRemoved OnWeaponRemoved;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Inventory")
	FHVOnEquippedChanged OnEquippedChanged;

	/** Ranged weapon attack press (kept for listeners; the inventory fires the gun itself). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Inventory")
	FHVOnPrimaryAction OnPrimaryAction;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Inventory")
	FHVOnWeaponStateChanged OnWeaponStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Inventory")
	FHVOnShotFired OnShotFired;

	// --- Tuning ---

	/** DA_Weapons. Assign in BP_HVPlayer (setup_weapon_wheel_assets.py does it). Row 0 should be Fists. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Inventory")
	TObjectPtr<UHVWeaponDataAsset> WeaponData = nullptr;

	/** Id equipped at start and whenever the current weapon is removed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Inventory")
	FName DefaultWeaponId = TEXT("Fists");

	/** Newly collected weapons are equipped straight away (like GTA). Off = the player picks it in the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Inventory")
	bool bAutoEquipOnPickup = true;

	/** Seconds a dropped gun cannot be picked up again (so you don't re-grab it instantly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Inventory", meta = (ClampMin = "0"))
	float DropPickupDelay = 3.f;

	/** How far in front of the character (cm) a dropped gun lands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Inventory", meta = (ClampMin = "0"))
	float DropDistance = 90.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FHVOwnedWeapon* FindOwnedMutable(FName WeaponId);
	void ApplyEquipped();
	void SpawnWeaponActor(const FHVWeaponEntry& Entry, const FHVOwnedWeapon& Mine);
	/** Removes the gun in hand. bAnimated: play the unequip montage first and drop it on its UnequipDetach notify. */
	void HolsterWeaponActor(bool bAnimated);
	void DestroyWeaponActor();
	void FinishHolster();
	void RevealEquippedWeapon();
	void BindAnimNotifies();
	void UnbindAnimNotifies();

	/** EquipAttach / UnequipDetach from the owner's montages. BP equivalent: "On Play Montage Notify Begin". */
	UFUNCTION()
	void HandleMontageNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	/** Gun being put away (unequip montage playing). Already unbound from the HUD; destroyed by FinishHolster. */
	UPROPERTY(Transient)
	TObjectPtr<AHVWeaponBase> HolsteringWeapon = nullptr;

	/** New gun spawned hidden, waiting for its EquipAttach notify. */
	bool bRevealPending = false;
	bool bSkipHolsterAnim = false;
	bool bWarnedNoEquipNotify = false;
	bool bWarnedNoUnequipNotify = false;
	FTimerHandle RevealTimer;
	FTimerHandle HolsterTimer;
	TWeakObjectPtr<UAnimInstance> NotifyAnim;
	void SyncStateFromWeapon();
	int32 MaxReserveFor(FName WeaponId) const;

	UFUNCTION()
	void HandleWeaponAmmo(int32 AmmoInMag, int32 AmmoReserve);
	UFUNCTION()
	void HandleWeaponMode(EHVFireMode NewMode);
	UFUNCTION()
	void HandleWeaponFired(AHVWeaponBase* Weapon, FTransform MuzzleTransform);
	UFUNCTION()
	void HandleWeaponReloadStart(float Duration);
	UFUNCTION()
	void HandleWeaponReloadEnd();

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Inventory")
	TArray<FHVOwnedWeapon> Owned;

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Inventory")
	FName EquippedId = NAME_None;

	UPROPERTY(Transient)
	TObjectPtr<AHVWeaponBase> EquippedWeapon = nullptr;

	/** The character's own melee data (DA_Melee_Player), restored when a weapon without its own is equipped. */
	UPROPERTY(Transient)
	TObjectPtr<UHVMeleeDataAsset> BaseMeleeData = nullptr;

	bool bWheelOpen = false;
};
