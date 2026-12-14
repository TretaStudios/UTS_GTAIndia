// Every Phase 2 raid-cop number in one Data Asset (DA_RaidTuning, assigned on BP_HVGameMode -> Raid Tuning).
// Empty slot = these C++ defaults. Independent of the Phase 1b police tuning (DA_PoliceTuning): a future mission
// can ship its own tuning asset and its own brain without touching the Phase 1b cops.
// BP equivalent: a Primary Data Asset Blueprint with variables.

#pragma once

#include "CoreMinimal.h"
#include "AI/HVTargetSelectorComponent.h"
#include "Engine/DataAsset.h"
#include "HVRaidTuning.generated.h"

class APawn;
class UWorld;

UCLASS(BlueprintType)
class GTAINDIA_API UHVRaidTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** DA_RaidTuning from the game mode, else the C++ defaults. Never null. */
	static const UHVRaidTuning* Get(const UWorld* World);

	// --- Who he shoots at ---

	/** Player 60% of the time, an ally when clearly closer, sticky 3 s, 0.5 s rechecks, engage range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Targeting")
	FHVTargetingTuning Targeting;

	// --- Shooting ---

	/** Shots per burst (random X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Shooting")
	FIntPoint BurstShots = FIntPoint(2, 4);

	/** Pause between bursts (s, random X..Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Shooting")
	FVector2D BurstPause = FVector2D(1.f, 2.f);

	/** Delay before the first shot after he draws his gun (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Shooting", meta = (ClampMin = "0"))
	float FirstShotDelay = 0.9f;

	/** No shot for this long (s) when he first engages. M9: 3 s in Zone 1 when the player's disguise no longer matches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Shooting", meta = (ClampMin = "0"))
	float FirstShotGrace = 1.f;

	/** He holds fire when one of his own is this close (cm) to the line of fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Shooting", meta = (ClampMin = "0"))
	float LineOfFireRadius = 60.f;

	/** No usable cover: he keeps this distance band (cm) from his target while shooting in the open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Shooting")
	FVector2D OpenFightDistance = FVector2D(600.f, 1500.f);

	// --- Losing the target ---

	/** No sight of the target for this long (s) -> go to where he was last seen. (In cover the cover tuning's longer time wins.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Search", meta = (ClampMin = "1"))
	float LoseSightTime = 6.f;

	/** How long he searches (walk to the last seen spot, then stand and look around) before going Idle (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Search", meta = (ClampMin = "1"))
	float SearchTime = 8.f;

	// --- Dev menu ---

	/** What the dev menu's "Spawn raid cop" button spawns (BP_Cop_Raid). M6 spawns this class too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Dev")
	TSoftClassPtr<APawn> RaidCopClass;
};
