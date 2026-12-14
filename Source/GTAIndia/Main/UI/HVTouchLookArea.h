// Invisible area that turns a finger drag into camera look (usually the right side of the screen).
// Captures only the finger that started on it; ConsumeDelta() returns the drag since the last call (screen pixels).
// BP equivalent: a transparent Border with "On Touch Moved" storing the delta.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVTouchLookArea.generated.h"

UCLASS()
class GTAINDIA_API UHVTouchLookArea : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Drag since the last call, in screen pixels (X right, Y down). Resets to zero. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	FVector2D ConsumeDelta();

	/** Tint of the area - keep alpha 0 in game; raise it in the designer to see where it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	FLinearColor DebugTint = FLinearColor(1.f, 1.f, 1.f, 0.f);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
	virtual FReply NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
	virtual FReply NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;
	virtual FReply NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;

private:
	void ReleaseFinger();

	FDelegateHandle DeactivateHandle;
	FVector2D PendingDelta = FVector2D::ZeroVector;
	FVector2D LastPosition = FVector2D::ZeroVector;
	int32 ActivePointer = INDEX_NONE;
};
