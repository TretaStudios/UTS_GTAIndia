// Every Phase 1b "Heat" number + the player-facing description pieces (plan v4 section 6.10 / 7, Docs/Police/Plan.md).
// One asset (DA_PoliceTuning) is assigned on the game mode; witnesses, cops and the wanted HUD all read it.
// Rule 7: the C++ defaults below are ENGLISH placeholders; the Hinglish text lives in the asset (setup_police_assets.py).
// BP equivalent: a Primary Data Asset Blueprint with these variables.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/HVTypes.h"
#include "HVPoliceTuning.generated.h"

class AHVCop;
class UDataTable;

/**
 * Odds of each cop reaction to a crime he sees (Police v2 "smart randomness"). Only the ratios matter:
 * {Shout 1, Warn 7, Takedown 2} = 10% / 70% / 20%. BP equivalent: a struct variable.
 */
USTRUCT(BlueprintType)
struct FHVCopResponseWeights
{
	GENERATED_BODY()

	FHVCopResponseWeights() {}
	FHVCopResponseWeights(float InShout, float InWarn, float InTakedown) : Shout(InShout), Warn(InWarn), Takedown(InTakedown) {}

	/** Only shouts at you from where he stands (lazy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float Shout = 0.f;

	/** Walks up, questions + warns you (one strike). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float Warn = 1.f;

	/** Lathi takedown + arrest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float Takedown = 0.f;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVPoliceTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------ Witness

	/** Closer than this (cm) when he saw the crime: shirt + headgear + face are reported. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float CloseRange = 800.f;

	/** Closer than this: shirt + headgear. Beyond (up to SightRange): shirt only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float MidRange = 1500.f;

	/** A witness can see a crime up to this far (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float WitnessSightRange = 2500.f;

	/** Half of the witness view cone (degrees). 180 = sees all around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness", meta = (ClampMin = "1", ClampMax = "180"))
	float WitnessSightHalfAngle = 80.f;

	/** Seconds the witnesses cower before the runner runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float CowerTime = 1.f;

	/** Seconds the bystander (non-runner) cowers before fleeing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float BystanderCowerTime = 2.5f;

	/** The phone call at the booth (progress bar over his head). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float PhoneCallDuration = 5.f;

	/** Player this close to the runner (running or calling) = caught = Silenced. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float InterceptRadius = 200.f;

	/** A punch swing (hit or miss) this close to the runner scares him = Silenced. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float ScareRadius = 300.f;

	/** The bystander walks this far away from the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float FleeDistance = 1500.f;

	/** Runner counts as "at the booth" within this distance of its call point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float BoothReachRadius = 120.f;

	/** If he can't reach the booth in this many seconds, he calls from where he stands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float RunToPhoneTimeout = 20.f;

	// ------------------------------------------------------------------ Gunshots

	/** A gunshot is HEARD (no line of sight needed) within this radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Gunshot")
	float GunshotHearRadius = 3000.f;

	/** Chance (0..1) that each witness / cop who hears a shot reacts to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Gunshot", meta = (ClampMin = "0", ClampMax = "1"))
	float GunshotNoticeChance = 0.6f;

	// ------------------------------------------------------------------ Cop sight + match

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float CopSightRadius = 1500.f;

	/** Once he sees you he keeps seeing you up to this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float CopLoseSightRadius = 1800.f;

	/** Full view cone (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop", meta = (ClampMin = "1", ClampMax = "360"))
	float CopFOV = 75.f;

	/** Match ratio at which a cop calls you over ("Ae, idhar aa!"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop", meta = (ClampMin = "0", ClampMax = "1"))
	float SuspiciousRatio = 0.5f;

	/** Match ratio that counts as a full match (raises the early-takedown chance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop", meta = (ClampMin = "0", ClampMax = "1"))
	float ChaseRatio = 0.99f;

	// ------------------------------------------------------------------ Cop timing / distances

	/** Seconds he watches you after the questioning dialogue (running in this time = violation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float QuestionTime = 5.f;

	/** He stops this far from you to question you (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float QuestionStopDistance = 200.f;

	/** Player faster than this (cm/s) = running (violation while called / questioned). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float RunSpeedThreshold = 450.f;

	/** While he walks up to you: moving this much further away than when he called you = ignoring the call. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float IgnoreCallMargin = 400.f;

	/** After the questioning: walking calmly this far away ends it with a warning (no violation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float CalmWalkAwayDistance = 600.f;

	/** Arrest: a cop allowed to arrest you fills the HUD arrest bar while within this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Arrest")
	float ArrestRadius = 150.f;

	/** Arrest: seconds in range for the bar to fill (= arrested). Was 0.5 before the arrest bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Arrest", meta = (ClampMin = "0.1"))
	float ArrestHoldTime = 2.5f;

	/** Arrest: out of range, the bar drains this many times faster than it fills (you can break free). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Arrest", meta = (ClampMin = "0"))
	float ArrestDrainRate = 1.5f;

	/** Arrest: seconds with hands up between the full bar and the fail screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Arrest", meta = (ClampMin = "0"))
	float ArrestHandsUpTime = 1.2f;

	/** HUD label over the arrest bar while it fills. Put the Hinglish line here in DA_PoliceTuning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Arrest")
	FText ArrestLabel = NSLOCTEXT("Hafta", "ArrestLabel", "ARREST");

	/** HUD label when the bar is full (hands up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Arrest")
	FText ArrestedLabel = NSLOCTEXT("Hafta", "ArrestedLabel", "ARRESTED!");

	/** Takedown: he swings his lathi (combat component) when closer than this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float AttackRange = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float AttackInterval = 1.6f;

	/** No line of sight this long during a takedown chase -> Search. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float LoseSightTime = 6.f;

	/** Seconds he looks around the last-seen spot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float SearchTime = 8.f;

	/** Bribed: ignores you this long. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float BribeIgnoreTime = 60.f;

	/** After a warning he won't call you again for this long (seeing you after it = "spotted again" violation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float ReengageCooldown = 15.f;

	/** Seconds he waits at each patrol point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Cop")
	float PatrolWaitTime = 2.f;

	// ------------------------------------------------------------------ Warning strikes (user decision 2026-11-27)

	/** Each encounter / violation is one strike. At this many strikes: takedown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Strikes", meta = (ClampMin = "1"))
	int32 TakedownStrikes = 3;

	/** One strike before TakedownStrikes, he takes you down early with this chance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Strikes", meta = (ClampMin = "0", ClampMax = "1"))
	float EarlyTakedownChance = 0.3f;

	/** Same, when your look fully matches the report (ratio >= ChaseRatio). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Strikes", meta = (ClampMin = "0", ClampMax = "1"))
	float EarlyTakedownChanceFullMatch = 0.5f;

	/** From the 2nd strike he is "more alert": sight radius x this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Strikes", meta = (ClampMin = "1"))
	float AlertSightMultiplier = 1.3f;

	// ------------------------------------------------------------------ Money

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Money")
	int32 BribeCost = 500;

	// ------------------------------------------------------------------ AI

	/** AI update rate for cops and witnesses (plan section 5: 10 Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|AI", meta = (ClampMin = "0.02"))
	float AITickInterval = 0.1f;

	/** Behavior Tree sense service rate (s) and its random spread, so several cops never think on the same frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|AI", meta = (ClampMin = "0.05"))
	float SenseInterval = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|AI", meta = (ClampMin = "0"))
	float SenseRandomDeviation = 0.05f;

	/** Off-screen and further than FarSenseDistance: sense this often instead (mobile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|AI", meta = (ClampMin = "0.05"))
	float FarSenseInterval = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|AI")
	float FarSenseDistance = 3000.f;

	// ------------------------------------------------------------------ Dispatch (Police v2)

	/** A free havaldar this close (cm) to the phone booth answers the call himself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	float DispatchRadius = 2500.f;

	/** Never more cops alive at once (mobile budget). A backup only spawns below this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch", meta = (ClampMin = "1"))
	int32 MaxCops = 4;

	/** Backup havaldar spawned at the AHVPoliceSpawnPoint. Empty = the class of the first havaldar in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	TSubclassOf<AHVCop> BackupClass;

	/** Seconds a dispatched cop looks around the booth before he goes to investigate (or patrols). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	float RespondLookTime = 3.f;

	/** After the booth he walks to where the witness last saw you and searches there (user decision 2026-11-27). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	bool bInvestigateAfterCall = true;

	/** While answering a call / investigating: spotting you (look still matches) = straight into the chase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	bool bChaseWhenSpottedOnCall = true;

	/** A backup cop patrols this long, then disappears once off-screen and far from you. 0 = stays. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch", meta = (ClampMin = "0"))
	float BackupStayTime = 60.f;

	/** Patrol fallback (no route set): random NavMesh points within this radius of his post. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	float RoamRadius = 1200.f;

	/** Guard at his post: seconds between random looks around (min / max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Dispatch")
	FVector2D GuardLookInterval = FVector2D(3.f, 7.f);

	// ------------------------------------------------------------------ Crime levels (Police v2 ladder)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "1", ClampMax = "4"))
	int32 SeverityPunchCivilian = 1;

	/** Knocking out / killing a civilian, or punching again while the last crime is still fresh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "1", ClampMax = "4"))
	int32 SeverityKillCivilian = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "1", ClampMax = "4"))
	int32 SeverityHitOfficer = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "1", ClampMax = "4"))
	int32 SeverityGunshot = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "1", ClampMax = "4"))
	int32 SeverityShootOfficer = 4;

	/** The crime level drops one step every this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "1"))
	float CrimeLevelDecayTime = 45.f;

	/** Inside an AHVPoliceZone (the chowki) a crime counts this many levels higher. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime", meta = (ClampMin = "0"))
	int32 PoliceZoneBonus = 1;

	/** Level 3+: every cop this close (cm) joins the fight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	float AlertRadius = 2000.f;

	/** A cop this close notices a crime even behind his back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	float NoticeAnyDirectionDistance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	FHVCopResponseWeights Level1Weights = FHVCopResponseWeights(0.1f, 0.7f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	FHVCopResponseWeights Level2Weights = FHVCopResponseWeights(0.f, 0.15f, 0.85f);

	/** Personality multipliers on the weights above. Strict: rarely just warns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	FHVCopResponseWeights StrictMultiplier = FHVCopResponseWeights(0.3f, 0.5f, 2.f);

	/** Lazy: shouts more, rarely bothers with a takedown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	FHVCopResponseWeights LazyMultiplier = FHVCopResponseWeights(3.f, 1.f, 0.4f);

	/** Greedy: prefers questioning (that's where the bribe is). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Crime")
	FHVCopResponseWeights GreedyMultiplier = FHVCopResponseWeights(1.f, 1.6f, 0.6f);

	// ------------------------------------------------------------------ Combat (level 3+)

	/** Lathi cops arrest you in a fight only once your health is below this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float ArrestHealthFraction = 0.35f;

	/** Cops allowed to swing at you at the same time (the others wait around you). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat", meta = (ClampMin = "1"))
	int32 MaxMeleeAttackers = 1;

	/** Cops without the melee token wait this far away (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	float MeleeWaitDistance = 320.f;

	/** Gun cop keeps between these distances (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	float GunHoldMinDistance = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	float GunHoldMaxDistance = 1300.f;

	/** Seconds between drawing the gun and the first shot (time to react / run). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	float GunFirstShotDelay = 0.9f;

	/** Shots per burst (min / max) and the pause between bursts (min / max, s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	FIntPoint GunBurstShots = FIntPoint(2, 4);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	FVector2D GunBurstPause = FVector2D(1.f, 2.f);

	/** No shot when another cop stands this close (cm) to the line of fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Combat")
	float GunLineOfFireRadius = 60.f;

	// ------------------------------------------------------------------ Witness v2

	/** Reached by the player: the witness freezes (hands up, begging) this long, then runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float WitnessHoldTime = 2.f;

	/** Scared run to an AHVSafeSpot: give up after this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float ScaredRunMaxTime = 20.f;

	/** Cowering at the safe spot before going back to normal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	float SafeSpotCowerTime = 4.f;

	/** The caller was killed / silenced: another witness who SAW it runs to the phone instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Witness")
	bool bRetryCallWhenRunnerLost = true;

	// ------------------------------------------------------------------ Lines (DT_Barks_Police rows)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Lines")
	TObjectPtr<UDataTable> BarkTable = nullptr;

	/** Bark row names (non-blocking subtitles). Missing row = silent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Lines")
	TMap<FName, FName> BarkRows;

	/** Questioning dialogue start row (with the bribe / deny choices). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Lines")
	FName QuestionRow = TEXT("Cop_Question");

	/** Event tags posted by the questioning choices (EventTag column of their rows). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Lines")
	FName BribeEvent = TEXT("Police_Bribe");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Lines")
	FName DenyEvent = TEXT("Police_Deny");

	// ------------------------------------------------------------------ Description pieces (HUD)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText HUDPrefix = NSLOCTEXT("Hafta", "PoliceKnow", "Police know: ");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText WantedHeading = NSLOCTEXT("Hafta", "WantedHeading", "WANTED");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	TMap<EHVShirtColor, FText> ShirtTexts;

	/** Key = headgear id from DA_Headgear (Helmet, Cap...). Key None = bare head ("no helmet"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	TMap<FName, FText> HeadgearTexts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText FaceOpenText = NSLOCTEXT("Hafta", "FaceOpen", "face seen");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText FaceCoveredText = NSLOCTEXT("Hafta", "FaceCovered", "face was covered");

	/** Shown when the report has no traits (the caller only heard a shot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText UnknownLookText = NSLOCTEXT("Hafta", "UnknownLook", "no description");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText Separator = NSLOCTEXT("Hafta", "DescSep", ", ");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText ReportToast = NSLOCTEXT("Hafta", "ReportToast", "Someone told the police!");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Text")
	FText SilencedToast = NSLOCTEXT("Hafta", "SilencedToast", "Witness silenced.");

	/** "Laal shirt, bina helmet, chehra dekha hai" (only the KNOWN traits). BP equivalent: Append nodes. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	FText DescribeProfile(const FHVSuspectProfile& Profile) const;

	/** Row for a bark key (e.g. "Cop_Chase"); the key itself if not remapped. */
	FName GetBarkRow(FName Key) const
	{
		const FName* Found = BarkRows.Find(Key);
		return Found ? *Found : Key;
	}
};
