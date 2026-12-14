// Every Phase 2 encounter number in one Data Asset (DA_RaidEncounter, assigned on BP_HVGameMode -> Raid Encounter Tuning).
// The raid COP brain keeps its own DA_RaidTuning; this one is the encounter around it: zones, cop cap, Bhai as a
// fighter, the van, the in-place restart and the texts (Hinglish lives here, never in C++ - rule 7).
// Empty slot = these C++ defaults. Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md.
// BP equivalent: a Primary Data Asset Blueprint with variables.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVRaidEncounterTuning.generated.h"

class APawn;
class UHVAmmoDropTuning;
class UHVGunDataAsset;
class UWorld;

/** Where a failed raid restarts. APPEND-ONLY: never reorder (assets store the number). */
UENUM(BlueprintType)
enum class EHVRaidRestartMode : uint8
{
	RaidStart,  // back to the adda 3F (Raid.Restart marker), zone 1 again (the default)
	ZoneStart   // the current zone's Checkpoint marker, that zone again (testing)
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVRaidEncounterTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** DA_RaidEncounter from the game mode, else the C++ defaults. Never null. */
	static const UHVRaidEncounterTuning* Get(const UWorld* World);

	// --- Cops ---

	/** Raid cop Blueprint (BP_Cop_Raid). Empty = DA_RaidTuning -> Raid Cop Class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Cops")
	TSoftClassPtr<APawn> RaidCopClass;

	/** At most this many raid cops alive at once (cast cap: player + Bhai + ally + 4 = 7 of 8). Extras queue. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Cops", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxAliveCops = 4;

	/** Spawn-marker tier used for the zone size (Spawn.Police "tier:base" = flat 2/3/4). "report" is deferred (M9 heat). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Cops")
	FName SpawnTier = TEXT("base");

	/** A queued cop arrives this many seconds after one dies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Cops", meta = (ClampMin = "0"))
	float ReinforcementDelay = 2.f;

	/** Dead raid cops are destroyed after this many seconds (frees the animated-character slot). 0 = keep. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Cops", meta = (ClampMin = "0"))
	float DeadCopLifeSeconds = 8.f;

	/** Zones in the level (Zone.Trigger / Checkpoint / Spawn.Police markers use zone:1..N). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Zones", meta = (ClampMin = "1"))
	int32 ZoneCount = 3;

	// --- Bhai (the escortee) and the ally ---

	/** Bhai's health during the raid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai", meta = (ClampMin = "1"))
	float BhaiRaidHealth = 200.f;

	/** Bhai's AND the ally's gun spread is multiplied by this (they miss noticeably more than the player). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai", meta = (ClampMin = "0"))
	float GangRaidSpreadScale = 2.f;

	/** Bhai's damage multiplier (the ally keeps DA_GangTuning FollowerDamageScale). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai", meta = (ClampMin = "0"))
	float BhaiDamageScale = 0.5f;

	/** Bhai walks after the player when further than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai", meta = (ClampMin = "100"))
	float BhaiFollowDistance = 300.f;

	/** Bhai's pistol when his Blueprint has none. Empty = the ally's gun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai")
	TObjectPtr<UHVGunDataAsset> BhaiGunData = nullptr;

	/** Bhai's "low health" line below this share of his health (once per life). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai", meta = (ClampMin = "0", ClampMax = "1"))
	float BhaiLowHealthFraction = 0.35f;

	// --- Van ---

	/** The van can be used once zone N has been reached (normally the last zone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Van", meta = (ClampMin = "1"))
	int32 VanUnlockZone = 3;

	/** ... and only with Bhai this close to the van (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Van", meta = (ClampMin = "100"))
	float BhaiVanRadius = 600.f;

	/** Bhai says his "here's the van" line when this close to it (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Van", meta = (ClampMin = "100"))
	float BhaiNearVanBarkRadius = 1200.f;

	/** Interact prompt when the van can be used ("Van mein baitho"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Van")
	FText VanPromptText;

	/** Prompt while Bhai is too far ("Bhai ko saath lao"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Van")
	FText VanBlockedText;

	// --- Restart (fail -> end screen -> in place, no level reload) ---

	/** Default restart point. The dev menu Raid tab cycles it at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart")
	EHVRaidRestartMode RestartMode = EHVRaidRestartMode::RaidStart;

	/** Marker id (HVMarkerPointComponent TargetId or actor tag) the player restarts at in RaidStart mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart")
	FName RestartMarkerId = TEXT("Raid.Restart");

	/** Marker id Bhai is put back at in RaidStart mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart")
	FName BhaiRestartMarkerId = TEXT("Bhai.Adda3F");

	/** The mission step the raid resumes at (the escort step of DA_Mission_GangWar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart")
	FName EscortStepId = TEXT("EscortToVan");

	/** Screen fade to / from black (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart", meta = (ClampMin = "0"))
	float RestartFadeTime = 0.5f;

	/** Pistol rounds added on a restart (keeps at least a magazine). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart", meta = (ClampMin = "0"))
	int32 RestartAmmoTopUp = 12;

	/** Bhai and the ally are placed this far (cm) beside / behind the player after a restart. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Restart", meta = (ClampMin = "50"))
	float RestartCompanionOffset = 180.f;

	// --- Texts (rule 7: Hinglish here, filled by setup_raid_encounter.py) ---

	/** HUD toast when a zone is cleared ("Aage badho!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Text")
	FText ZoneClearedText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Text", meta = (ClampMin = "0.5"))
	float ZoneClearedToastSeconds = 2.5f;

	// --- Ammo drops (appended) ---

	/** DA_AmmoDrops: chance, amounts, pool size of the boxes dead raid cops drop. Empty = C++ defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|AmmoDrops")
	TObjectPtr<UHVAmmoDropTuning> AmmoDrops = nullptr;
};
