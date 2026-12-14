// Game mode for the slice. Picks the pawn/controller (set in BP_HVGameMode, the Blueprint child), starts the
// data-driven mission (MissionData) once the level has begun play, hands the police tuning to the police memory,
// and lets the save subsystem restore a checkpoint (Docs/Police/Plan_Save.md).
// BP equivalent: a Game Mode Base Blueprint. Derives from AGameModeBase like ALS's ALS_GameMode_SP.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HVGameMode.generated.h"

class UHVMissionDataAsset;
class UHVPoliceTuning;
class UHVCoverTuning;

UCLASS()
class GTAINDIA_API AHVGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHVGameMode();

	/** Phase 1 mission steps + dialogue table (DA_MissionPhase1). Empty = no mission flow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	TObjectPtr<UHVMissionDataAsset> MissionData = nullptr;

	/** Witness / cop / wanted-HUD numbers and texts (DA_PoliceTuning). Empty = C++ defaults (English placeholders). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	TObjectPtr<UHVPoliceTuning> PoliceTuning = nullptr;

	/** Cover search / peek / snap numbers (DA_CoverTuning). Empty = C++ defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	TObjectPtr<UHVCoverTuning> CoverTuning = nullptr;

	/** Gang ally follow / fight / covering-fire numbers and lines (DA_GangTuning). Empty = C++ defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Gang")
	TObjectPtr<class UHVGangTuning> GangTuning = nullptr;

	/** Phase 2 raid-cop targeting / shooting / search numbers (DA_RaidTuning). Empty = C++ defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid")
	TObjectPtr<class UHVRaidTuning> RaidTuning = nullptr;

	/** Phase 2 encounter numbers: zones, cop cap, Bhai, van, restart, texts (DA_RaidEncounter). Empty = C++ defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid")
	TObjectPtr<class UHVRaidEncounterTuning> RaidEncounterTuning = nullptr;

	/** On-screen marker looks: destination hexagon, witness alerts (DA_ScreenMarkers). Empty = C++ placeholder look. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	TObjectPtr<class UHVScreenMarkerStyleSet> MarkerStyles = nullptr;

	/** Write and restore checkpoints (arrest / death -> respawn at the last checkpoint). Off = old full restart. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Save")
	bool bEnableCheckpoints = true;

	/** Mission event -> checkpoint id written when it is posted (and the witness situation has settled). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Save")
	TMap<FName, FName> CheckpointEvents;

	/** PIE only: a NEW Play session continues from the saved checkpoint. Off = every PIE session starts clean
	 *  (Restart inside the session still loads it). Packaged games always continue. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Save")
	bool bContinueFromSaveInEditor = false;

	/** true if this level started from a checkpoint. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Save")
	bool WasRestoredFromCheckpoint() const { return bRestoredFromCheckpoint; }

	virtual void StartPlay() override;

private:
	bool bRestoredFromCheckpoint = false;
};
