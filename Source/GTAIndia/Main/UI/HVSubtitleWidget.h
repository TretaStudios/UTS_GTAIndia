// Subtitles. Two kinds:
//   - Dialogue (Bhai, Gupta, the cop's questioning): bottom box, speaker + line, choice buttons, tap anywhere to
//     advance. While open, an invisible full-screen tap catcher covers the touch HUD.
//   - Barks (witnesses, cop shouts): a small line above the box that fades after its duration, no input lock.
// Blueprint-friendly: in a Widget Blueprint child name widgets Panel / SpeakerText / LineText / HintText /
// ChoiceRow / Catcher / BarkPanel / BarkSpeakerText / BarkLineText (all optional) to use your own layout, or
// override the On... events. With no Designer layout the C++ builds a default one.
// BP equivalent: a Widget Blueprint listening to the dialogue manager's "On Line Shown" / "On Dialogue Ended".

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Phase1/HVDialogueTypes.h"
#include "HVSubtitleWidget.generated.h"

class UBorder;
class UButton;
class UHorizontalBox;
class UPanelWidget;
class UTextBlock;

UCLASS()
class GTAINDIA_API UHVSubtitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Subtitle")
	int32 FontSize = 24;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Subtitle")
	FLinearColor SpeakerColor = FLinearColor(1.f, 0.8f, 0.2f);

	/** Tinted tap hint under the line (set a Hinglish text in a Widget Blueprint later). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Subtitle")
	FText TapHintText = NSLOCTEXT("Hafta", "TapHint", "Tap to continue");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor PanelColor = FLinearColor(0.f, 0.f, 0.f, 0.75f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor BarkPanelColor = FLinearColor(0.f, 0.f, 0.f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor BarkSpeakerColor = FLinearColor(0.6f, 0.85f, 1.f);

	// --- Calls for your own Widget Blueprint buttons ---

	UFUNCTION(BlueprintCallable, Category = "Hafta|Subtitle")
	void AdvanceDialogue();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Subtitle")
	void PickChoice(int32 Index);

	// --- Designer slots (optional) ---
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> Catcher = nullptr;

	/** The dialogue box (shown / hidden with the dialogue). */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Panel = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpeakerText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LineText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HintText = nullptr;

	/** Choice buttons are code-built into this panel (any Horizontal/Vertical Box). */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> ChoiceRow = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> BarkPanel = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BarkSpeakerText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BarkLineText = nullptr;

	// --- Blueprint hooks (BlueprintNativeEvent: override; call Parent to keep the default look) ---

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnLineShown(const FHVDialogueLine& Line);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnDialogueEnded();

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnBarkShown(const FHVDialogueLine& Line, AActor* Speaker);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnBarkEnded();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildLayout();
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bBold = false);
	void RefreshRootVisibility();

	UFUNCTION() void HandleLineShown(const FHVDialogueLine& Line);
	UFUNCTION() void HandleDialogueEnded();
	UFUNCTION() void HandleBarkShown(const FHVDialogueLine& Line, AActor* Speaker);
	UFUNCTION() void HandleBarkEnded();
	UFUNCTION() void HandleCatcherClicked();

	bool bDialogueVisible = false;
	bool bBarkVisible = false;
};
