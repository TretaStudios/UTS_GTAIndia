// Checkpoint save / load (Docs/Police/Plan_Save.md). Lives on the Game Instance, so it survives the level reload that
// Restart does. AHVGameMode::StartPlay hands every new level to it:
//   - a valid save for this map  -> restore (mission step, money, look, weapons, Gupta paid, police memory, respawn spot)
//   - no save / fresh start      -> the old slot is deleted so it can never leak into this run
// While playing it writes a checkpoint when a mission event in AHVGameMode::CheckpointEvents is posted AND the witness
// situation has settled (no half-made phone call is ever saved). Police memory changes re-save the slot.
// BP equivalent: a Game Instance Blueprint using "Save Game to Slot" / "Load Game from Slot".

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HVSaveSubsystem.generated.h"

class AHVGameMode;
class UHVSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnCheckpointSaved, FName, CheckpointId);

UCLASS()
class GTAINDIA_API UHVSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Called by AHVGameMode::StartPlay after the mission started. Returns true if a checkpoint was restored. */
	bool HandleLevelStarted(AHVGameMode* GameMode);

	UFUNCTION(BlueprintPure, Category = "Hafta|Save")
	bool HasCheckpoint() const { return CurrentSave != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Save")
	FName GetCheckpointId() const;

	/** Writes a checkpoint right now (dev menu). Normal play saves through the pending-checkpoint logic. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Save")
	void SaveCheckpointNow(UObject* WorldContext, FName CheckpointId);

	/** Police memory changed: copy it into the existing checkpoint (no new checkpoint is created). */
	void RefreshPoliceState(UWorld* World);

	/** Deletes the slot from disk. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Save")
	void ClearSave();

	/** Deletes the save and reloads the level (fresh run from step 1). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Save")
	void ClearSaveAndRestart(UObject* WorldContext);

	/** "AfterHafta @ 14:02:11" for the dev menu. */
	FString DescribeSave() const;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Save")
	FHVOnCheckpointSaved OnCheckpointSaved;

	static const FString SlotName;

private:
	UFUNCTION()
	void HandleMissionEvent(FName EventName);

	void TryWritePending();
	void WriteSave(UWorld* World, FName CheckpointId);
	void ApplySave(UWorld* World, const UHVSaveGame* Save);
	void FlushToDisk();

	UPROPERTY(Transient)
	TObjectPtr<UHVSaveGame> CurrentSave = nullptr;

	TWeakObjectPtr<UWorld> BoundWorld;
	TWeakObjectPtr<AHVGameMode> BoundGameMode;
	FName PendingCheckpoint;
	FTimerHandle PendingTimer;
	bool bAnyLevelStarted = false;
};
