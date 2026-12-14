// Ammo drops in the gang war (DA_AmmoDrops, assigned on DA_RaidEncounter -> Ammo Drops). When a raid cop dies,
// UHVAmmoDropSubsystem rolls these numbers and maybe puts an AHVAmmoPickup on the floor next to the body.
// Empty slot = these C++ defaults. Docs/Combat/Handover_AmmoDrops.md.
// BP equivalent: a Primary Data Asset Blueprint with variables + an array of structs.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVAmmoDropTuning.generated.h"

class AHVAmmoPickup;
class UWorld;

/** One gun that can come out of a drop. BP equivalent: a Struct asset. */
USTRUCT(BlueprintType)
struct FHVAmmoDropRule
{
	GENERATED_BODY()

	/** Id from DA_Weapons ("Pistol", "Rifle"). Only rolled while the player OWNS this gun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop")
	FName WeaponId = TEXT("Pistol");

	/** Relative chance of this gun among the ones that can drop (2 = twice as likely as 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Rounds in the box: a random number between Min and Max. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop", meta = (ClampMin = "1"))
	int32 MinRounds = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop", meta = (ClampMin = "1"))
	int32 MaxRounds = 12;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVAmmoDropTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UHVAmmoDropTuning();

	/** DA_RaidEncounter -> Ammo Drops, else the C++ defaults. Never null. */
	static const UHVAmmoDropTuning* Get(const UWorld* World);

	// --- When ---

	/** Master switch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Chance")
	bool bEnabled = true;

	/** Chance (0..1) that a dead raid cop drops ammo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Chance", meta = (ClampMin = "0", ClampMax = "1"))
	float DropChance = 0.5f;

	/** Below this share of max reserve (all droppable owned guns together) the chance becomes LowAmmoChance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Chance", meta = (ClampMin = "0", ClampMax = "1"))
	float LowAmmoFraction = 0.3f;

	/** Chance while the player is low on ammo (drops come when they are needed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Chance", meta = (ClampMin = "0", ClampMax = "1"))
	float LowAmmoChance = 0.9f;

	/** After this many kills in a row without a drop, the next kill always drops. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Chance", meta = (ClampMin = "0"))
	int32 PityAfterMisses = 3;

	// --- What ---

	/** Guns that can drop. A gun the player doesn't own, or whose reserve is full, is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|What")
	TArray<FHVAmmoDropRule> Rules;

	/** The gun in the player's hand gets its Weight multiplied by this. 1 = no preference. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|What", meta = (ClampMin = "0"))
	float EquippedWeightMultiplier = 2.f;

	/** Off: a player with a full reserve walks over the box and it stays on the floor for later. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|What")
	bool bCollectWhenFull = false;

	// --- Performance (mobile budget) ---

	/** Pool size: at most this many boxes on the floor. A new drop recycles the oldest one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Performance", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxActiveDrops = 3;

	/** Seconds a box stays on the floor. 0 = until taken or recycled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Performance", meta = (ClampMin = "0"))
	float Lifetime = 20.f;

	/** The box blinks for this many seconds before it goes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Performance", meta = (ClampMin = "0"))
	float BlinkSeconds = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Performance", meta = (ClampMin = "0.05"))
	float BlinkInterval = 0.25f;

	// --- Placement ---

	/** Random offset (cm) around the body, so the box doesn't hide under the ragdoll. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Placement", meta = (ClampMin = "0"))
	float ScatterRadius = 60.f;

	/** Box height above the floor hit (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Placement")
	float FloorOffset = 12.f;

	/** How far down (cm) to look for the floor from the body. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Placement", meta = (ClampMin = "50"))
	float FloorTraceDepth = 300.f;

	/** Walk-over radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Placement", meta = (ClampMin = "20"))
	float PickupRadius = 90.f;

	/** Box class. Empty = AHVAmmoPickup (engine cube placeholder). Make a BP child later for real art + sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Placement")
	TSubclassOf<AHVAmmoPickup> PickupClass;

	// --- Feedback ---

	/** HUD toast on pickup. Tokens: {Rounds}, {Weapon} (the DA_Weapons display name). Empty = no toast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Feedback")
	FText ToastFormat;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|AmmoDrop|Feedback", meta = (ClampMin = "0.3"))
	float ToastSeconds = 1.5f;
};
