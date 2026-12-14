// Full-screen black card (GTA V style): fades to black, shows a big heading + title + detail lines, holds, fades out.
// Used for MISSION PASSED (heading "MISSION PASSED", the mission's title and detail lines) and, with only a heading,
// for the black "Raat ko..." transition between missions. All TEXT comes from the mission data asset (rule 7).
// It only DISPLAYS: the mission subsystem owns the timing / input lock and listens to OnFullyBlack / OnFinished.
// Built in C++ (no Designer layout), like the HUD. BP equivalent: a full-screen Border + Text widgets driven by a Timeline.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVMissionPassedWidget.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnCardEvent);

UCLASS()
class GTAINDIA_API UHVMissionPassedWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * Plays the card: FadeIn seconds to black (text fades in with it), Hold seconds at full black, FadeOut seconds back.
	 * Heading empty / Title empty / no details = those lines are simply not shown.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void PlayCard(const FText& Heading, const FText& Title, const TArray<FText>& Details, float FadeIn, float Hold, float FadeOut);

	/** Cuts to clear right now (fires OnFinished). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void StopCard();

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsPlaying() const { return bPlaying; }

	/** The screen is fully black (the fade-in is done). Safe moment to swap the world behind it. */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnCardEvent OnFullyBlack;

	/** The fade-out finished (card gone). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Mission")
	FHVOnCardEvent OnFinished;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	int32 HeadingFontSize = 54;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	int32 TitleFontSize = 32;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	int32 DetailFontSize = 22;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	FLinearColor HeadingColor = FLinearColor(1.f, 0.85f, 0.3f);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildLayout();
	void SetAlpha(float Alpha);

	UPROPERTY(Transient) TObjectPtr<UBorder> Black = nullptr;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> TextBox = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeadingText = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailsText = nullptr;

	bool bPlaying = false;
	bool bBlackFired = false;
	float Elapsed = 0.f;
	float TFadeIn = 0.5f, THold = 4.f, TFadeOut = 0.7f;
};
