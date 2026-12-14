// "Mission Failed" / "Arrested" screen with a Restart button. Hidden until the mission subsystem reports a failure.
// Restart reloads the level; the save subsystem then restores the last checkpoint if there is one.
// Blueprint-friendly: make a Widget Blueprint child and name widgets TitleLabel (Text) / RestartLabel (Text) /
// RestartButton (Button) to use your own layout; with no Designer layout the C++ builds a default one.
// BP equivalent: a Widget Blueprint listening to the mission manager's "On Mission Failed" dispatcher.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVEndScreenWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS()
class GTAINDIA_API UHVEndScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Default title (when the mission data has no title for the fail reason). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|EndScreen")
	FText TitleText = NSLOCTEXT("Hafta", "FailedTitle", "Mission Failed");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|EndScreen")
	FText RestartText = NSLOCTEXT("Hafta", "RestartButton", "Restart");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|EndScreen")
	int32 FontSize = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor TitleColor = FLinearColor(0.9f, 0.2f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor DimColor = FLinearColor(0.f, 0.f, 0.f, 0.75f);

	/** Restart: reload (checkpoint restore happens on load). BP: call from your own button. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|EndScreen")
	void Restart();

	/** Title for the current fail reason (mission data FailTitles, else TitleText). */
	UFUNCTION(BlueprintPure, Category = "Hafta|EndScreen")
	FText GetTitleForReason(FName Reason) const;

	/** Restart caption ("Checkpoint se shuru karo" when a checkpoint exists). */
	UFUNCTION(BlueprintPure, Category = "Hafta|EndScreen")
	FText GetRestartCaption() const;

	// --- Designer slots (optional) ---
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleLabel = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RestartLabel = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> RestartButton = nullptr;

	/** BP hook: the mission failed. Default (Parent) fills the title + caption and shows the screen. */
	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnMissionFailed(FName Reason, const FText& Title);

	/** Title colour in win mode (the end of the slice). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor WinTitleColor = FLinearColor(1.f, 0.85f, 0.3f);

	/**
	 * Win mode (Phase 2: the slice is complete): shows Title, and the button clears the save and starts a fresh run.
	 * Empty texts = the default title / restart text. BP equivalent: a second "Show" event on the widget.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|EndScreen")
	void ShowWin(const FText& Title, const FText& ButtonText);

	/** Hides the screen and gives the mouse back to the game (in-place raid restart). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|EndScreen")
	void HideScreen();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildLayout();

	UFUNCTION()
	void HandleMissionFailed();

	UFUNCTION()
	void HandleRestartClicked();

	/** Mission subsystem: a failed raid restarted in place -> hide. */
	UFUNCTION()
	void HandleMissionResumed(FName StepId);

	/** Mission subsystem: the MISSION PASSED card closed -> win mode if the data asset asks for it. */
	UFUNCTION()
	void HandleMissionPassedClosed();

	/** Asks the controller for the mouse cursor once (it is ref-counted there). */
	void SetUIMode(bool bOn);

	bool bWinMode = false;
	bool bUIModeHeld = false;
};
