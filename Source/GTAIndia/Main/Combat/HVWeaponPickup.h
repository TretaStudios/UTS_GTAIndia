// A gun lying in the world: placed in the level (full ammo from the data asset) or dropped by the player (keeps the
// exact ammo and fire mode it had). Walk over it to take it. Also works as an ammo box (bAmmoOnly).
// Set the look (static mesh) in the Blueprint child, BP_Pickup_Pistol.
// BP equivalent: a Blueprint Actor with a Sphere (overlap) + mesh, "On Component Begin Overlap" -> "Add Weapon" on the
// player's inventory -> "Destroy Actor". No Tick.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/HVWeaponTypes.h"
#include "HVWeaponPickup.generated.h"

class UHVGunDataAsset;
class USphereComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPrimitiveComponent;
struct FHitResult;

UCLASS(Blueprintable)
class GTAINDIA_API AHVWeaponPickup : public AActor
{
	GENERATED_BODY()

public:
	AHVWeaponPickup();

	/** Used by the inventory when a gun is dropped: data + the live state, and a delay before it can be re-taken. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	void InitializeAsDrop(UHVGunDataAsset* InData, const FHVWeaponState& InState, float PickupDelay);

	/** Try to give this gun (or its ammo) to an actor with a UHVInventoryComponent. True = taken, pickup destroyed. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Weapon")
	bool TryPickup(AActor* Picker);

	UFUNCTION(BlueprintPure, Category = "Hafta|Weapon")
	const FHVWeaponState& GetState() const { return State; }

	/** Blueprint callback: play a pickup sound / FX here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Picked Up"))
	void OnPickedUp(AActor* Picker);

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Weapon", meta = (DisplayName = "On Spawned As Drop"))
	void OnSpawnedAsDrop();

	// --- Tuning ---

	/** Which gun (stats, id, weapon class). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UHVGunDataAsset> GunData = nullptr;

	/** true: a level-placed pickup starts with the data asset's full mag + start reserve. false: use State below. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bUseDataStartState = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (EditCondition = "!bUseDataStartState"))
	FHVWeaponState State;

	/** Take it just by walking into it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bAutoPickup = true;

	/** Ammo box: gives AmmoRounds to the matching gun if the character owns it, otherwise it is ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bAmmoOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (EditCondition = "bAmmoOnly", ClampMin = "1"))
	int32 AmmoRounds = 24;

	/** Equip the gun straight away when taken. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bEquipOnPickup = true;

	/** Radius (cm) of the pickup sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "20"))
	float PickupRadius = 90.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USphereComponent> PickupSphere = nullptr;

	/** Set the mesh in the Blueprint (e.g. the pack's Pistol_Pickup static mesh). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UStaticMeshComponent> PickupMesh = nullptr;

	/** For guns that only exist as a skeletal mesh (M9, SK_AR4_X). Static pose, no anim tick. Leave one of the two empty. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USkeletalMeshComponent> PickupSkeletalMesh = nullptr;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void EnableAfterDelay();

	bool bArmed = true;
	FTimerHandle ArmTimer;
};
