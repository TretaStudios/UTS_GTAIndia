// Pulsing FINISH prompt over the enemy (C++-built UI, no asset). It follows the target's head on screen and is a
// tappable button on touch. UHVFinisherComponent creates, shows and hides it.
// BP equivalent: a Widget Blueprint with a Button + Text, moved each tick with "Project World to Screen" and pulsed
// with a looping Animation.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVFinisherPromptWidget.generated.h"

class UButton;
class UCanvasPanel;
class UTextBlock;

DECLARE_DELEGATE(FHVOnFinisherPromptPressed);

UCLASS()
class GTAINDIA_API UHVFinisherPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Target to follow, text, key hint, colour, pulse speed, cm above the head. */
	void ShowFor(AActor* InTarget, const FText& InText, const FText& InHint, const FLinearColor& InColor, float InPulseSpeed, float InHeight);
	void HidePrompt();

	/** Fired when the prompt itself is tapped / clicked. */
	FHVOnFinisherPromptPressed OnPressed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildLayout();

	UFUNCTION()
	void HandlePressed();

	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Root = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> Button = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Label = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Hint = nullptr;

	TWeakObjectPtr<AActor> Target;
	float PulseSpeed = 3.f;
	float Height = 45.f;
	float Age = 0.f;
};
