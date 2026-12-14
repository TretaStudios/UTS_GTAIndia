// Decides IF and WHAT a dead raid cop drops, and owns the small pool of AHVAmmoPickup boxes (mobile: no spawn /
// destroy mid-fight, at most MaxActiveDrops on the floor). The encounter manager calls TryDropForKill on every raid
// cop death and ClearAll on restart / van. Numbers: DA_AmmoDrops (UHVAmmoDropTuning).
// BP equivalent: a World Subsystem has no direct BP twin; think "a manager actor with an array of reusable pickups".

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVAmmoDropSubsystem.generated.h"

class AHVAmmoPickup;
class UHVAmmoDropTuning;

/** Dev override of the roll. APPEND-ONLY. */
UENUM(BlueprintType)
enum class EHVAmmoDropDevMode : uint8
{
	Normal, // DA_AmmoDrops decides
	Always, // every kill drops (still needs an owned, not-full gun)
	Off     // nothing drops
};

UCLASS()
class GTAINDIA_API UHVAmmoDropSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Spawn the pool up front (raid start), hidden. Safe to call twice. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|AmmoDrop")
	void Prewarm();

	/** A raid cop died: roll the chance and maybe drop a box beside Victim. Returns true if a box appeared. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|AmmoDrop")
	bool TryDropForKill(AActor* Victim);

	/** Skip the roll: drop a box at Location for a random owned gun (dev menu). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|AmmoDrop")
	bool ForceDropAt(const FVector& Location);

	/** Every box back into the pool + streak reset (raid restart, van). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|AmmoDrop")
	void ClearAll();

	UFUNCTION(BlueprintPure, Category = "Hafta|AmmoDrop")
	int32 GetActiveCount() const;

	EHVAmmoDropDevMode DevMode = EHVAmmoDropDevMode::Normal;
	int32 GetMissStreak() const { return MissStreak; }
	int32 GetTotalDrops() const { return TotalDrops; }
	int32 GetTotalRolls() const { return TotalRolls; }
	int32 GetPoolSize() const { return Pool.Num(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Picks a gun by weight among owned, not-full ones. False = nothing worth dropping. */
	bool PickWeapon(const UHVAmmoDropTuning* T, FName& OutWeaponId, int32& OutRounds, float& OutReserveFraction) const;
	bool PlaceBox(const UHVAmmoDropTuning* T, const FVector& Around, const AActor* IgnoreActor, FName WeaponId, int32 Rounds);
	AHVAmmoPickup* GetFreeBox(const UHVAmmoDropTuning* T);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AHVAmmoPickup>> Pool;

	int32 MissStreak = 0;
	int32 TotalDrops = 0;
	int32 TotalRolls = 0;
};
