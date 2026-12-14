// An ammo box a dead raid cop drops (gang war). POOLED: UHVAmmoDropSubsystem spawns a few once and reuses them, so
// nothing is spawned or destroyed mid-fight. Walk over it = rounds for one gun the player owns + a HUD toast.
// No Tick: lifetime and blink run on timers. Placeholder look = engine cube (approved); a BP child can swap the mesh.
// BP equivalent: a Blueprint Actor with a Sphere (overlap) + mesh, "On Component Begin Overlap" -> "Add Ammo" on the
// player's inventory -> hide it (instead of "Destroy Actor", so it can be reused).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVAmmoPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class UHVAmmoDropTuning;
struct FHitResult;

UCLASS(Blueprintable)
class GTAINDIA_API AHVAmmoPickup : public AActor
{
	GENERATED_BODY()

public:
	AHVAmmoPickup();

	/** Put the box on the floor at Location with Rounds for WeaponId (called by the pool). */
	void ActivateDrop(const FVector& Location, FName InWeaponId, int32 InRounds, const UHVAmmoDropTuning* Tuning);

	/** Hide it, collision off, timers off: back into the pool. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|AmmoDrop")
	void DeactivateDrop();

	/** Give the rounds to Picker (the player). True = taken (and the box went back into the pool). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|AmmoDrop")
	bool TryCollect(AActor* Picker);

	UFUNCTION(BlueprintPure, Category = "Hafta|AmmoDrop")
	bool IsDropActive() const { return bDropActive; }

	UFUNCTION(BlueprintPure, Category = "Hafta|AmmoDrop")
	FName GetWeaponId() const { return WeaponId; }

	UFUNCTION(BlueprintPure, Category = "Hafta|AmmoDrop")
	int32 GetRounds() const { return Rounds; }

	/** World time when it was last put on the floor (the pool recycles the oldest). */
	float GetActivatedTime() const { return ActivatedTime; }

	/** Blueprint hooks: sound / FX. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|AmmoDrop", meta = (DisplayName = "On Drop Activated"))
	void OnDropActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|AmmoDrop", meta = (DisplayName = "On Ammo Picked Up"))
	void OnAmmoPickedUp(AActor* Picker, FName PickedWeaponId, int32 RoundsAdded);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USphereComponent> PickupSphere = nullptr;

	/** Engine cube by default (placeholder). Set another mesh in a BP child. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UStaticMeshComponent> BoxMesh = nullptr;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void StartBlink();
	void ToggleBlink();
	void Expire() { DeactivateDrop(); }
	/** The player stood on it while full: look again twice a second while he stays on it. */
	void RetryOverlap();
	void ClearTimers();

	FName WeaponId = NAME_None;
	int32 Rounds = 0;
	bool bDropActive = false;
	bool bCollectWhenFull = false;
	float ActivatedTime = 0.f;
	float ToastSeconds = 1.5f;
	float BlinkInterval = 0.25f;
	FText ToastFormat;

	FTimerHandle LifeTimer;
	FTimerHandle BlinkStartTimer;
	FTimerHandle BlinkTimer;
	FTimerHandle RetryTimer;
};
