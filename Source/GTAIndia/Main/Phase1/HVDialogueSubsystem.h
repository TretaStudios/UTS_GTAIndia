// Runs one dialogue at a time: shows rows from a DataTable, handles tap-to-advance and choices, posts each row's
// EventTag to the mission subsystem, and locks player move/look input while open.
// BP equivalent: a manager actor with Event Dispatchers (OnLineShown, OnDialogueEnded) - the subtitle widget listens.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Phase1/HVDialogueTypes.h"
#include "HVDialogueSubsystem.generated.h"

class UAudioComponent;
class UDataTable;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnLineShown, const FHVDialogueLine&, Line);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnDialogueEnded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnBarkShown, const FHVDialogueLine&, Line, AActor*, Speaker);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnBarkEnded);

UCLASS()
class GTAINDIA_API UHVDialogueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** False if a dialogue is already open or the row doesn't exist. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	bool StartDialogue(UDataTable* Table, FName StartRow);

	/** Tap: next row, or end. Does nothing while choices are showing. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	void Advance();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	void Choose(int32 ChoiceIndex);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	void EndDialogue();

	UFUNCTION(BlueprintPure, Category = "Hafta|Dialogue")
	bool IsDialogueActive() const { return bActive; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Dialogue")
	FHVOnLineShown OnLineShown;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Dialogue")
	FHVOnDialogueEnded OnDialogueEnded;

	// --- Barks: one-line subtitles that do NOT lock input or need a tap (cops, witnesses) ---

	/** Shows one row for its Duration (DefaultBarkDuration if 0). A newer bark replaces the current one. No EventTag is posted. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Dialogue")
	bool PlayBark(UDataTable* InTable, FName Row, AActor* Speaker);

	UFUNCTION(BlueprintPure, Category = "Hafta|Dialogue")
	bool IsBarkActive() const { return bBarkActive; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	float DefaultBarkDuration = 2.5f;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Dialogue")
	FHVOnBarkShown OnBarkShown;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Dialogue")
	FHVOnBarkEnded OnBarkEnded;

	// --- Voice-over: a row's optional Voice sound. Dialogue plays 2D; barks play attached to the speaker (3D via the
	// sound's own attenuation asset). A new line stops the previous one. Rows without a Voice stay subtitle-only. ---

	/** Volume multiplier for every voice line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	float VoiceVolume = 1.f;

	/** Timed rows and barks stay up at least as long as their voice clip (+ VoiceTailSeconds). Tap rows still wait for a tap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	bool bTimedLinesWaitForVoice = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Dialogue")
	float VoiceTailSeconds = 0.2f;

	virtual void Deinitialize() override;

private:
	/** Loads and plays Line.Voice. Speaker set = attached 3D sound, else 2D. Returns null when the row has no voice. */
	UAudioComponent* PlayVoice(const FHVDialogueLine& Line, AActor* Speaker);
	static void StopVoice(TObjectPtr<UAudioComponent>& Voice);
	/** Line.Duration, stretched to the voice length when bTimedLinesWaitForVoice. */
	float LineSeconds(float Duration, const UAudioComponent* Voice) const;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> DialogueVoice = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BarkVoice = nullptr;

	void EndBark();
	FTimerHandle BarkTimer;
	bool bBarkActive = false;

	void ShowRow(FName Row);
	void LockPlayerInput(bool bLock);

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Table = nullptr;

	FHVDialogueLine CurrentLine;
	FTimerHandle AutoAdvanceTimer;
	bool bActive = false;
};
