// Mission runner: holds the current step, runs the data-asset steps, posts/receives mission events.
// BP equivalent: a manager actor with Event Dispatchers (OnStepChanged, OnEventPosted, OnMissionFailed).
// Money is forwarded to the player pawn (AHVPlayerCharacter owns the single money value, so the dev menu and HUD agree).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Core/HVTypes.h" // EHVWantedState
#include "HVMissionSubsystem.generated.h"

class UDataTable;
class UHVMissionDataAsset;
class AHVPlayerCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnStepChanged, FName, NewStepId, const FText&, Objective);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnMissionEvent, FName, EventName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnMissionFailed);
/** The mission just ended with the MISSION PASSED card (Data = the finished mission). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnMissionPassed, UHVMissionDataAsset*, PassedMission);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnMissionPassedClosed);
/** The clean gate switched on / off (true = the police are on you and the step is blocked). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnWantedBlockChanged, bool, bBlocked);
/** A new mission data asset started (chained or first). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnMissionStarted, UHVMissionDataAsset*, StartedMission);
/** A failed mission was resumed in place (Phase 2 raid restart): the end screen hides again. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnMissionResumed, FName, StepId);
/**
 * C++-only hook for the end screen's Restart button: return true when you restarted in place (no level reload).
 * The Phase 2 encounter binds it while the raid runs. BP equivalent: none (a plain C++ delegate with a return value).
 */
DECLARE_DELEGATE_RetVal(bool, FHVRestartOverride);

UCLASS()
class GTAINDIA_API UHVMissionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/**
	 * Called by AHVGameMode::StartPlay with its MissionData (and by the chain for NextMission).
	 * bChained = this mission continues the story: money is NOT reset to StartMoney (the hafta stays in your pocket).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void StartMission(UHVMissionDataAsset* InData, bool bChained = false);

	/** Completes the current step if it waits for this event; also applies built-in rewards (money, pistol). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void PostEvent(FName EventName);

	/** Fails with reason "Died". */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void FailMission();

	/** Fails with a reason the end screen shows (HVMissionFail::Arrested ...). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void FailMissionWithReason(FName Reason);

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	FName GetFailReason() const { return FailReason; }

	/**
	 * End screen Restart button. While the mission is FAILED and a restart override is set (the Phase 2 raid), the
	 * override restarts in place; otherwise the current level is reloaded (the save then restores the checkpoint).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void RestartLevel();

	/** Always reloads the current level (fresh run / checkpoint load), ignoring any restart override. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void ReloadLevel();

	/** Phase 2: the encounter sets this while the raid runs (unbind = level reload again). */
	void SetRestartOverride(const FHVRestartOverride& InOverride) { RestartOverride = InOverride; }
	void ClearRestartOverride() { RestartOverride.Unbind(); }

	/** An in-place restart is registered (the end screen then uses RestartFromCheckpointText as its caption). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool HasRestartOverride() const { return RestartOverride.IsBound(); }

	/**
	 * Clears a failure and goes back to StepId (its OnEnterActions run again), without reloading the level.
	 * Fires OnMissionResumed (the end screen hides). Phase 2 raid restart.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void ResumeStep(FName StepId);

	/**
	 * Values for {Name} tokens in the MISSION PASSED card's PassedDetails (e.g. Cops = 9, Time = "4:32"). The text stays
	 * in the asset; this only fills it in. BP equivalent: "Format Text" pins.
	 */
	void SetCardFormatArgs(const FFormatNamedArguments& InArgs) { CardFormatArgs = InArgs; }

	/** Dev/test: go straight to a step. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void JumpToStep(FName StepId);

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	FName GetCurrentStepId() const { return CurrentStepId; }

	/** The objective the HUD shows: the step's text, or its WantedObjectiveText while the clean gate blocks it. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	FText GetObjectiveText() const;

	// --- Clean gate (FHVMissionStep::bRequiresClean) ---

	/** Clean = no police report, or a report but no cop onto you (None / Reported). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsPlayerClean() const;

	/** The current step needs a clean player and he is not. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsStepBlockedByWanted() const;

	/** The step is blocked AND this actor is the step's marker target (Bhai during ReturnToBhai): he must refuse to talk. */
	bool IsActorBlockedByWanted(const AActor* Actor) const;

	// --- Chain / passed card ---

	/** Ends the mission now: MISSION PASSED card -> free play -> NextMission. Normally a step with bCompletesMission calls this. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void CompleteMission();

	/** Dev: cuts the free-play wait short (starts the transition now). Also skips the card if it is still showing. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void SkipNextMissionWait();

	/** Dev: starts NextMission right away (no card, no wait; the transition still plays). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void StartNextMissionNow();

	/** Seconds of free play left before the transition (-1 = no wait running). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	float GetNextMissionWaitLeft() const;

	/**
	 * Title of the mission that starts after the wait: NextMission's StartBannerTitle, else its MissionTitle (empty = none).
	 * Loads NextMission once per wait and caches the text, so the HUD can poll it.
	 * BP equivalent: Load Asset (soft ref) -> Break -> Select (StartBannerTitle empty ? MissionTitle : StartBannerTitle).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	FText GetNextMissionPreviewTitle();

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsMissionPassed() const { return bMissionPassed; }

	/** The card is on screen. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsCardShowing() const { return bCardShowing; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsFailed() const { return bFailed; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	UHVMissionDataAsset* GetData() const { return Data; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	UDataTable* GetDialogueTable() const;

	/** Step ids in data order (dev menu "jump to step"). */
	TArray<FName> GetStepIds() const;

	// --- Money (forwarded to the player) ---

	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void AddMoney(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	bool TrySpend(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	int32 GetMoney() const;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnStepChanged OnStepChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnMissionEvent OnEventPosted;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnMissionFailed OnMissionFailed;

	/** The MISSION PASSED card starts (the card widget + story input lock listen). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnMissionPassed OnMissionPassed;

	/** The card has closed and control is back. */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnMissionPassedClosed OnMissionPassedClosed;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnWantedBlockChanged OnWantedBlockChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnMissionStarted OnMissionStarted;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnMissionResumed OnMissionResumed;

private:
	FHVRestartOverride RestartOverride;
	FFormatNamedArguments CardFormatArgs;

	void SetStep(FName StepId);
	AHVPlayerCharacter* GetPlayer() const;
	class AHVPlayerController* GetController() const;

	void RunAction(const FHVMissionAction& Action);
	void CloseCard();
	void BeginTransition();
	void RefreshWantedBlock();
	void SetStoryLock(bool bLock);
	/** Plays the black card on the player's widget; false = no widget (the caller then continues at once). */
	bool PlayCard(const FText& Heading, const FText& Title, const TArray<FText>& Details, float FadeIn, float Hold, float FadeOut);

	UFUNCTION()
	void HandleWantedStateChanged(EHVWantedState NewState);

	/** Card widget events (BP equivalent: Bind Event to the widget's dispatchers). */
	UFUNCTION()
	void HandleCardBlack();
	UFUNCTION()
	void HandleCardFinished();

	enum class ECardMode : uint8 { None, Passed, Transition };
	ECardMode CardMode = ECardMode::None;

	UPROPERTY(Transient)
	TObjectPtr<UHVMissionDataAsset> Data = nullptr;

	FName CurrentStepId;
	FText CurrentObjective;
	bool bFailed = false;
	FName FailReason;

	// Clean gate
	bool bLastBlocked = false;

	// Passed card + chain
	bool bMissionPassed = false;
	bool bCardShowing = false;
	bool bTransitioning = false;
	bool bLocked = false;
	TArray<FHVMissionAction> PendingAfterCard;
	FTimerHandle WaitTimer;
	UPROPERTY(Transient)
	TObjectPtr<UHVMissionDataAsset> PendingNext = nullptr;

	// Next-mission preview title cache (A1): valid while CachedPreviewFor == Data.
	TWeakObjectPtr<UHVMissionDataAsset> CachedPreviewFor;
	FText CachedPreviewTitle;
};
