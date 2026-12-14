#include "UI/HVScreenMarkerWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

namespace
{
	/** Texture brush, or a code-drawn placeholder shape when there is no texture (no art asset needed). */
	FSlateBrush MakeMarkerBrush(UTexture2D* Texture, const FVector2D& Size)
	{
		FSlateBrush Brush;
		Brush.ImageSize = Size;
		Brush.TintColor = FSlateColor(FLinearColor::White); // the colour comes from the Image's ColorAndOpacity
		if (Texture)
		{
			Brush.SetResourceObject(Texture);
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
			Brush.OutlineSettings.Color = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.85f)); // dark rim reads on bright walls
			Brush.OutlineSettings.Width = 1.5f;
		}
		return Brush;
	}
}

TSharedRef<SWidget> UHVScreenMarkerWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UHVScreenMarkerWidget::BuildLayout()
{
	// A zero-size canvas: children are placed around (0,0), which the HUD moves to the target's screen point.
	// BP equivalent: Canvas Panel + Image + Text + Image in the Designer.
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MarkerRoot"));
	WidgetTree->RootWidget = Root;

	Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Icon"));
	Root->AddChildToCanvas(Icon);

	DistanceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Distance"));
	DistanceText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	DistanceText->SetShadowOffset(FVector2D(1.f, 1.f));
	DistanceText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	DistanceText->SetJustification(ETextJustify::Center);
	Root->AddChildToCanvas(DistanceText);

	Arrow = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Arrow"));
	Root->AddChildToCanvas(Arrow);
	Arrow->SetVisibility(ESlateVisibility::Collapsed);

	LayoutChildren();
}

void UHVScreenMarkerWidget::LayoutChildren()
{
	if (!Icon || !DistanceText || !Arrow)
	{
		return; // not built yet: RebuildWidget calls this again
	}
	Icon->SetBrush(MakeMarkerBrush(Current.Icon, Current.Size));
	Icon->SetColorAndOpacity(Current.Tint);
	if (UCanvasPanelSlot* IconSlot = Cast<UCanvasPanelSlot>(Icon->Slot))
	{
		IconSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		IconSlot->SetPosition(FVector2D::ZeroVector);
		IconSlot->SetSize(Current.Size);
	}
	Icon->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	DistanceText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Current.DistanceFontSize));
	DistanceText->SetVisibility(Current.bShowDistance ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* TextSlot = Cast<UCanvasPanelSlot>(DistanceText->Slot))
	{
		const float Gap = Current.Size.Y * 0.5f + 2.f;
		TextSlot->SetAutoSize(true);
		TextSlot->SetAlignment(FVector2D(0.5f, Current.bDistanceAboveIcon ? 1.f : 0.f));
		TextSlot->SetPosition(FVector2D(0.f, Current.bDistanceAboveIcon ? -Gap : Gap));
	}

	Arrow->SetBrush(MakeMarkerBrush(Current.ArrowIcon, Current.ArrowSize));
	Arrow->SetColorAndOpacity(Current.Tint);
	if (UCanvasPanelSlot* ArrowSlot = Cast<UCanvasPanelSlot>(Arrow->Slot))
	{
		ArrowSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ArrowSlot->SetPosition(FVector2D::ZeroVector);
		ArrowSlot->SetSize(Current.ArrowSize);
	}
	Arrow->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	LastMeters = MIN_int32; // redraw the text in the new format
	// Force the arrow state + placement to be re-applied with the new sizes.
	const bool bEdge = bLastEdge;
	const float Angle = LastAngle;
	bLastEdge = !bEdge;
	LastAngle = Angle + 1000.f;
	SetEdge(bEdge, Angle);
}

void UHVScreenMarkerWidget::ApplyStyle(FName StyleId, const FHVScreenMarkerStyle& Style)
{
	if (StyleId == CurrentStyleId && !StyleId.IsNone())
	{
		return;
	}
	CurrentStyleId = StyleId;
	Current = Style;
	LayoutChildren(); // style changes are rare (a pool slot switching between destination and alert)
}

void UHVScreenMarkerWidget::SetDistanceMeters(int32 Meters)
{
	if (Meters == LastMeters || !DistanceText || !Current.bShowDistance)
	{
		return;
	}
	LastMeters = Meters;
	FFormatNamedArguments Args; // BP equivalent: Format Text {Meters}
	Args.Add(TEXT("Meters"), FText::AsNumber(Meters));
	DistanceText->SetText(FText::Format(Current.DistanceFormat, Args));
}

void UHVScreenMarkerWidget::SetEdge(bool bOnEdge, float AngleDeg)
{
	if (!Arrow)
	{
		return;
	}
	if (bOnEdge != bLastEdge)
	{
		bLastEdge = bOnEdge;
		Arrow->SetVisibility(bOnEdge ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bOnEdge && !FMath::IsNearlyEqual(AngleDeg, LastAngle, 0.5f))
	{
		LastAngle = AngleDeg;
		// Sits just outside the icon, on the side of the target. Render transforms only (no layout pass).
		const float Radius = FMath::Max(Current.Size.X, Current.Size.Y) * 0.5f + FMath::Max(Current.ArrowSize.X, Current.ArrowSize.Y) * 0.5f + 2.f;
		const float Rad = FMath::DegreesToRadians(AngleDeg);
		Arrow->SetRenderTranslation(FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * Radius);
		Arrow->SetRenderTransformAngle(AngleDeg + (Current.ArrowIcon ? 0.f : 45.f)); // the placeholder square turns into a diamond
	}
}

void UHVScreenMarkerWidget::SetIconScale(float Scale)
{
	if (Icon && !FMath::IsNearlyEqual(Scale, LastIconScale, 0.01f))
	{
		LastIconScale = Scale;
		Icon->SetRenderScale(FVector2D(Scale, Scale));
	}
}
