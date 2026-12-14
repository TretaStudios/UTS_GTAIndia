#include "UI/HVVirtualJoystick.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Texture2D.h"
#include "Misc/CoreDelegates.h"

namespace
{
	FSlateBrush MakeCircleBrush(UTexture2D* Texture, const FLinearColor& Color)
	{
		FSlateBrush Brush;
		Brush.TintColor = FSlateColor(Color);
		if (Texture)
		{
			Brush.SetResourceObject(Texture);
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		else
		{
			// Flat circle without a texture. BP equivalent: Brush "Draw As: Rounded Box", rounding "Half Height Radius".
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		}
		return Brush;
	}
}

TSharedRef<SWidget> UHVVirtualJoystick::RebuildWidget()
{
	// No designer layout -> build Base (fills) + Thumb (centred) in an Overlay.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("JoystickRoot"));
		WidgetTree->RootWidget = Root;

		Base = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Base"));
		UOverlaySlot* BaseSlot = Root->AddChildToOverlay(Base);
		BaseSlot->SetHorizontalAlignment(HAlign_Fill);
		BaseSlot->SetVerticalAlignment(VAlign_Fill);

		Thumb = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Thumb"));
		UOverlaySlot* ThumbSlot = Root->AddChildToOverlay(Thumb);
		ThumbSlot->SetHorizontalAlignment(HAlign_Center);
		ThumbSlot->SetVerticalAlignment(VAlign_Center);
	}
	TSharedRef<SWidget> Result = Super::RebuildWidget();
	ApplyLook();
	return Result;
}

void UHVVirtualJoystick::NativeConstruct()
{
	Super::NativeConstruct();
	// The whole square reacts to touches; the images just draw. BP equivalent: Visibility settings.
	SetVisibility(ESlateVisibility::Visible);
	if (Base) { Base->SetVisibility(ESlateVisibility::HitTestInvisible); }
	if (Thumb) { Thumb->SetVisibility(ESlateVisibility::HitTestInvisible); }
	ApplyLook();
	// A finger lifted while the app is in the background never sends Touch Ended, so the stick would stay "held"
	// (walking on its own, ignoring new touches). Release it when Android backgrounds us / the screen locks.
	// BP equivalent: "Application Will Deactivate" (Get Application Lifecycle Component) -> reset.
	DeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this, &UHVVirtualJoystick::HandleAppDeactivate);
}

void UHVVirtualJoystick::NativeDestruct()
{
	FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
	DeactivateHandle.Reset();
	Super::NativeDestruct();
}

void UHVVirtualJoystick::HandleAppDeactivate()
{
	ResetStick();
}

void UHVVirtualJoystick::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	// Slate took the finger away from us (e.g. another window/system gesture): treat it as a release.
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
	ResetStick();
}

void UHVVirtualJoystick::ApplyLook()
{
	if (Base)
	{
		Base->SetBrush(MakeCircleBrush(BaseTexture, BaseColor));
	}
	if (Thumb)
	{
		Thumb->SetBrush(MakeCircleBrush(ThumbTexture, ThumbColor));
	}
}

void UHVVirtualJoystick::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Keep the thumb sized to the current joystick size (it can be resized in the designer).
	const FVector2D Size = MyGeometry.GetLocalSize();
	if (Thumb && !Size.Equals(LastSize))
	{
		LastSize = Size;
		FSlateBrush Brush = Thumb->GetBrush();
		Brush.SetImageSize(FVector2D(FMath::Min(Size.X, Size.Y) * ThumbSize));
		Thumb->SetBrush(Brush);
	}
	if (Thumb)
	{
		Thumb->SetRenderTranslation(ThumbOffset);
	}
}

void UHVVirtualJoystick::UpdateFromPointer(const FGeometry& Geometry, const FVector2D& ScreenPosition)
{
	const FVector2D Size = Geometry.GetLocalSize();
	const float Radius = FMath::Max(1.f, FMath::Min(Size.X, Size.Y) * 0.5f * (1.f - ThumbSize * 0.5f));
	FVector2D Offset = Geometry.AbsoluteToLocal(ScreenPosition) - Size * 0.5f;
	if (Offset.Size() > Radius)
	{
		Offset = Offset.GetSafeNormal() * Radius;
	}
	ThumbOffset = Offset;

	FVector2D Normalized = Offset / Radius;           // -1..1, screen Y points down
	const float Length = Normalized.Size();
	if (Length < DeadZone)
	{
		Value = FVector2D::ZeroVector;
		return;
	}
	// Rescale so the edge of the dead zone reads 0 and the rim reads 1.
	Normalized = Normalized.GetSafeNormal() * ((Length - DeadZone) / (1.f - DeadZone));
	Value = FVector2D(Normalized.X, -Normalized.Y);
}

void UHVVirtualJoystick::ResetStick()
{
	ActivePointer = INDEX_NONE;
	Value = FVector2D::ZeroVector;
	ThumbOffset = FVector2D::ZeroVector;
}

FReply UHVVirtualJoystick::NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (ActivePointer != INDEX_NONE)
	{
		return FReply::Unhandled();
	}
	ActivePointer = InGestureEvent.GetPointerIndex();
	UpdateFromPointer(InGeometry, InGestureEvent.GetScreenSpacePosition());
	// Keep receiving this finger's moves even if it leaves the circle. BP equivalent: "Capture Mouse".
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UHVVirtualJoystick::NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (InGestureEvent.GetPointerIndex() != ActivePointer)
	{
		return FReply::Unhandled();
	}
	UpdateFromPointer(InGeometry, InGestureEvent.GetScreenSpacePosition());
	return FReply::Handled();
}

FReply UHVVirtualJoystick::NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (InGestureEvent.GetPointerIndex() != ActivePointer)
	{
		return FReply::Unhandled();
	}
	ResetStick();
	return FReply::Handled().ReleaseMouseCapture();
}
