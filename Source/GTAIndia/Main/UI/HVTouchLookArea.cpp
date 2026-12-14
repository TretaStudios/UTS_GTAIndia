#include "UI/HVTouchLookArea.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Misc/CoreDelegates.h"

TSharedRef<SWidget> UHVTouchLookArea::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Area = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LookAreaBorder"));
		Area->SetBrushColor(DebugTint);
		Area->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = Area;
	}
	return Super::RebuildWidget();
}

void UHVTouchLookArea::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible); // must receive touches even though it draws nothing
	// A finger lifted while backgrounded never sends Touch Ended; without this the area would ignore every later
	// touch (ActivePointer stuck). BP equivalent: "Application Will Deactivate" -> reset.
	DeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this, &UHVTouchLookArea::ReleaseFinger);
}

void UHVTouchLookArea::NativeDestruct()
{
	FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
	DeactivateHandle.Reset();
	Super::NativeDestruct();
}

void UHVTouchLookArea::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
	ReleaseFinger();
}

void UHVTouchLookArea::ReleaseFinger()
{
	ActivePointer = INDEX_NONE;
	PendingDelta = FVector2D::ZeroVector; // no camera jump on return
}

FVector2D UHVTouchLookArea::ConsumeDelta()
{
	const FVector2D Delta = PendingDelta;
	PendingDelta = FVector2D::ZeroVector;
	return Delta;
}

FReply UHVTouchLookArea::NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (ActivePointer != INDEX_NONE)
	{
		return FReply::Unhandled();
	}
	ActivePointer = InGestureEvent.GetPointerIndex();
	LastPosition = InGestureEvent.GetScreenSpacePosition();
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UHVTouchLookArea::NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (InGestureEvent.GetPointerIndex() != ActivePointer)
	{
		return FReply::Unhandled();
	}
	const FVector2D Position = InGestureEvent.GetScreenSpacePosition();
	PendingDelta += Position - LastPosition;
	LastPosition = Position;
	return FReply::Handled();
}

FReply UHVTouchLookArea::NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (InGestureEvent.GetPointerIndex() != ActivePointer)
	{
		return FReply::Unhandled();
	}
	ActivePointer = INDEX_NONE;
	return FReply::Handled().ReleaseMouseCapture();
}
