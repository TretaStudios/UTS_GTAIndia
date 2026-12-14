// One on-screen marker (A3): icon + distance text + edge arrow. Built in C++ (no Designer). The HUD keeps a small pool
// of these in its canvas and moves them with SetRenderTranslation (a render transform only repaints; it never
// re-runs layout), so 20-30 updates a second stay cheap on the phone. Texts and brushes change only when their value
// changes (distance in whole metres, style).
// BP equivalent: a small Widget Blueprint (Image + Text + Image) whose Render Transform the HUD sets.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/HVScreenMarkerTypes.h"
#include "HVScreenMarkerWidget.generated.h"

class UImage;
class UTextBlock;

UCLASS()
class GTAINDIA_API UHVScreenMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Applies a look. Cheap to call every update: it returns at once when StyleId is unchanged. */
	void ApplyStyle(FName StyleId, const FHVScreenMarkerStyle& Style);

	/** Distance in whole metres (redraws the text only when it changes). */
	void SetDistanceMeters(int32 Meters);

	/** Edge mode: arrow shown, pointing at AngleDeg (0 = right, 90 = down). */
	void SetEdge(bool bOnEdge, float AngleDeg);

	/** Icon pulse (render scale on the icon only). */
	void SetIconScale(float Scale);

	FName GetStyleId() const { return CurrentStyleId; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildLayout();
	void LayoutChildren();

	UPROPERTY(Transient)
	TObjectPtr<UImage> Icon = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DistanceText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Arrow = nullptr;

	FName CurrentStyleId;
	FHVScreenMarkerStyle Current;
	int32 LastMeters = MIN_int32;
	bool bLastEdge = false;
	float LastAngle = 0.f;
	float LastIconScale = 1.f;
};
