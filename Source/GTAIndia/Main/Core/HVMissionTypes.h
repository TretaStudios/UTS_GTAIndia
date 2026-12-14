// Mission data: what each step says and which event completes it. Steps live in a Data Asset (DA_MissionPhase1),
// so designers re-order or re-word the flow without touching C++.
// BP equivalent: a Data Asset Blueprint holding an array of structs.
// Rule 7: no Hindi/Hinglish text in C++ - objective texts live in the asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVMissionTypes.generated.h"

class UDataTable;
class UHVAtmospherePreset;
class UHVMissionDataAsset;

/** Event names the C++ itself reacts to. Dialogue rows post them (EventTag column); the dev menu can post them too. */
namespace HVMissionEvents
{
	inline FName AcceptHafta() { return FName(TEXT("Mission_AcceptHafta")); }
	inline FName ShopRefused() { return FName(TEXT("Shop_Refused")); }
	inline FName HaftaCollected() { return FName(TEXT("Hafta_Collected")); }   // mission adds HaftaAmount
	inline FName HaftaComplete() { return FName(TEXT("Mission_HaftaComplete")); } // player gets the pistol
	inline FName RaidStart() { return FName(TEXT("Raid_Start")); }
	inline FName FailedStepId() { return FName(TEXT("Failed")); }
	inline FName RaidVanReached() { return FName(TEXT("Raid_VanReached")); } // Phase 2: the getaway van was used
}

/** Why the mission failed (the end screen picks its title by this from UHVMissionDataAsset::FailTitles). */
namespace HVMissionFail
{
	inline FName Died() { return FName(TEXT("Died")); }
	inline FName Arrested() { return FName(TEXT("Arrested")); }
	inline FName BhaiDied() { return FName(TEXT("BhaiDied")); } // Phase 2 raid: Bhai was killed
}

/** What a mission-step action does. APPEND-ONLY: never reorder (assets store the number). */
UENUM(BlueprintType)
enum class EHVMissionActionType : uint8
{
	MoveNPC,    // NpcId walks (through WaypointIds) to DestinationId
	EscortNPC,  // every free Guard of Bhai's gang walks behind LeaderId, then takes a spot around where he stopped
	PostEvent   // posts EventName to the mission (generic hook: raid cops, disable guards ... later)
};

/**
 * One thing that happens when a step is entered ("world action", not an objective).
 * Ids are the TargetId of a UHVMarkerPointComponent (on the NPC himself, or on a TargetPoint in the level).
 * BP equivalent: a struct in the step's "On Enter" array, executed by the mission manager.
 */
USTRUCT(BlueprintType)
struct FHVMissionAction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	EHVMissionActionType Type = EHVMissionActionType::MoveNPC;

	/** MoveNPC: TargetId of the marker point on the NPC who walks (e.g. "Bhai"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName NpcId;

	/** MoveNPC: TargetId of the marker point he walks to (e.g. "Bhai.Adda3F"). Its forward direction is how he ends up facing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName DestinationId;

	/** MoveNPC: marker point ids he passes first, in order (e.g. "Bhai.Route.1", "Bhai.Route.2" for the stairs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	TArray<FName> WaypointIds;

	/** EscortNPC: TargetId of the NPC the guards follow (e.g. "Bhai"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName LeaderId;

	/** PostEvent: the event name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName EventName;

	/** true = wait until the MISSION PASSED card has closed (only matters on a step with bCompletesMission). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	bool bRunAfterCard = true;
};

USTRUCT(BlueprintType)
struct FHVMissionStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName StepId;

	/** Shown top-centre on the HUD while this step is current. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FText ObjectiveText;

	/** Posting this event completes the step. None = the step never completes by itself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName CompleteOnEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName NextStepId;

	/** Where the mission marker (pink circle) goes during this step: the TargetId of a UHVMarkerPointComponent
	 *  (e.g. "Bhai", "Gupta"). None = marker hidden for this step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName MarkerTargetId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName MissionMarkerId;
	// --- Added 2026-12-02 (append-only: older assets keep working with these defaults) ---

	/**
	 * Clean gate: while this step is current and the police are on you (a cop suspicious / chasing / searching), the marker
	 * hides, the HUD shows WantedObjectiveText and the step's NPC refuses to talk. "Only reported" (no cop onto you) = clean.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Clean")
	bool bRequiresClean = false;

	/** Objective shown instead of ObjectiveText while the clean gate blocks the step ("Pehle police se bacho"). Hinglish lives in the asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Clean")
	FText WantedObjectiveText;

	/** Entering this step ends the mission: MISSION PASSED card, then the chain (NextMission). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	bool bCompletesMission = false;

	/** World actions run when the step is entered (Bhai walks to his spot, guards escort him ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Actions")
	TArray<FHVMissionAction> OnEnterActions;

	// --- Added 2026-12-03 (improvements A2, append-only) ---

	/** Boss bar for this step: the TargetId of a UHVMarkerPointComponent (or an actor tag) whose health the HUD shows
	 *  in a wide top bar (Gupta's fight, Bhai on the escort). None = no boss bar. Enemy = red, gang/ally = green. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|BossBar")
	FName BossTargetId;

	/** Name on the boss bar. Empty = the actor's DisplayName. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|BossBar")
	FText BossNameOverride;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVMissionDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	TArray<FHVMissionStep> Steps;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FName FirstStepId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	int32 StartMoney = 300;

	/** Added to the player's money when Hafta_Collected is posted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	int32 HaftaAmount = 2000;

	/** The shopkeeper gives up at or below this share of his health. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SurrenderHealthFraction = 0.3f;

	/** DT_Dialogue_Phase1 (rows of FHVDialogueLine). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	TObjectPtr<UDataTable> DialogueTable = nullptr;

	/** End-screen title per fail reason ("Died", "Arrested"). Missing reason = the end screen's own title. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	TMap<FName, FText> FailTitles;

	/** Restart button text when a checkpoint will be loaded (empty = the end screen's own text). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FText RestartFromCheckpointText;

	// --- Added 2026-12-02 (append-only): MISSION PASSED card + mission chain ---

	/** Name of this mission, shown on the card under the heading ("HAFTA VASOOLI"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	FText MissionTitle;

	/** Big card heading ("MISSION PASSED"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	FText PassedHeading;

	/** One line each under the title ("Hafta: Rs 2000", "Mila: Pistol"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	TArray<FText> PassedDetails;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed", meta = (ClampMin = "0"))
	float CardFadeIn = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed", meta = (ClampMin = "0"))
	float CardHold = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed", meta = (ClampMin = "0"))
	float CardFadeOut = 0.7f;

	/** The mission that starts by itself after this one (empty = the chain stops here). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	TSoftObjectPtr<UHVMissionDataAsset> NextMission;

	/** Seconds of free play between the card closing and the transition to NextMission (random X..Y). Walks and world actions run meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	FVector2D NextMissionDelay = FVector2D(60.f, 120.f);

	/** Text on the black screen between the missions ("Raat ko..."). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	FText TransitionText;

	/** Look applied while the screen is black (night). Empty = no change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	TObjectPtr<UHVAtmospherePreset> NightPreset = nullptr;

	/** Black screen: fade in / hold / fade out (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	FVector TransitionTimes = FVector(1.0, 3.0, 1.5);

	/** Shown big for BannerSeconds when THIS mission starts ("GANG WAR AT THE ADDA"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	FText StartBannerTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain", meta = (ClampMin = "0"))
	float StartBannerSeconds = 3.f;

	// --- Added 2026-12-02 (append-only): Phase 2 end of the slice ---

	/**
	 * After the MISSION PASSED card closes and NextMission is empty: show the end screen in "win" mode (EndScreenTitle +
	 * a button that clears the save and starts a fresh run). PassedDetails may use {Cops} / {Time} (filled by the raid).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	bool bShowEndScreenAfterCard = false;

	/** Win end screen title ("KAHANI JAARI HAI..."). Empty = the end screen's own title. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	FText EndScreenTitle;

	/** Win end screen button ("Phir se khelo"). Empty = the end screen's own restart text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Passed")
	FText EndScreenRestartText;

	// --- Added 2026-12-03 (improvements A1, append-only) ---

	/** HUD countdown during the free-play wait before NextMission. Tokens: {Title} = the next mission's StartBannerTitle
	 *  (else its MissionTitle), {Time} = m:ss. Empty = no countdown bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission|Chain")
	FText NextMissionCountdownFormat;

	const FHVMissionStep* FindStep(FName StepId) const
	{
		return Steps.FindByPredicate([StepId](const FHVMissionStep& Step) { return Step.StepId == StepId; });
	}
};
