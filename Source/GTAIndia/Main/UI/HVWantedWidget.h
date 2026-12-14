// RDR2-style wanted block (top-right, text based): an eye icon + heading, and "Police ko pata hai: Laal shirt, ..."
// Visible while the police have a report. Eye colour: grey = report only, yellow = a cop is onto you,
// red = takedown chase, blinking red = searching.
// The eye is a code-drawn rounded shape; set EyeBrush (any texture / material) in a Widget Blueprint child or on the
// HUD's WantedWidgetClass to use real art. Name widgets EyeImage / HeadingText / DescriptionText to use your layout.
// BP equivalent: a Widget Blueprint listening to the police memory's "On Wanted State Changed" / "On Profile Updated".

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/HVTypes.h"
#include "Styling/SlateBrush.h"
#include "HVWantedWidget.generated.h"

class UImage;
class UTextBlock;

UCLASS()
class GTAINDIA_API UHVWantedWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UHVWantedWidget(const FObjectInitializer& ObjectInitializer);

	// --- Style ---

	/** Eye icon. Default: a rounded "eye" shape drawn in code. Set a texture / material here for real art. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FSlateBrush EyeBrush;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FVector2D EyeSize = FVector2D(34.f, 20.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor ReportedColor = FLinearColor(0.6f, 0.6f, 0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor SuspiciousColor = FLinearColor(1.f, 0.82f, 0.1f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FLinearColor ChaseColor = FLinearColor(0.95f, 0.12f, 0.1f);

	/** Blinks per second while Searching. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	float BlinkRate = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	int32 FontSize = 18;

	/** Max width of the description before it wraps (px). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	float WrapWidth = 360.f;

	/** Leave empty to use DA_PoliceTuning's WantedHeading / HUDPrefix (Hinglish lives there). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FText HeadingOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|UI")
	FText PrefixOverride;

	// --- Getters ---

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	EHVWantedState GetWantedState() const { return ShownState; }

	/** "Police ko pata hai: ..." (prefix + description). */
	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	FText GetProfileText() const;

	/** Current eye colour (blink already applied). */
	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	FLinearColor GetEyeColor() const;

	// --- Designer slots (optional) ---
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> EyeImage = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HeadingText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionText = nullptr;

	// --- Blueprint hooks (call Parent to keep the default behaviour) ---

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnWantedStateChanged(EHVWantedState NewState);

	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|UI")
	void OnProfileChanged(const FText& Description);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildLayout();
	void Refresh();

	UFUNCTION() void HandleWantedState(EHVWantedState NewState);
	UFUNCTION() void HandleProfile(const FHVSuspectProfile& Profile);

	EHVWantedState ShownState = EHVWantedState::None;
	float BlinkTime = 0.f;
};
