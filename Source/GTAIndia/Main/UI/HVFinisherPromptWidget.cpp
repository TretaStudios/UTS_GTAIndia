#include "UI/HVFinisherPromptWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "UI/HVTouchButton.h"

namespace
{
	FSlateBrush MakePromptBrush(const FLinearColor& Fill)
	{
		// Code-drawn pill, no texture asset. BP equivalent: Button style -> Draw As "Rounded Box".
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.OutlineSettings.Color = FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.9f));
		Brush.OutlineSettings.Width = 2.f;
		return Brush;
	}
}

TSharedRef<SWidget> UHVFinisherPromptWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UHVFinisherPromptWidget::BuildLayout()
{
	// Full-screen canvas that ignores touches; only the pill button takes them.
	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PromptRoot"));
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Root;

	Button = WidgetTree->ConstructWidget<UHVTouchButton>(UHVTouchButton::StaticClass(), TEXT("FinishPromptButton"));
	Root->AddChildToCanvas(Button);
	Button->OnPressed.AddDynamic(this, &UHVFinisherPromptWidget::HandlePressed);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PromptBox"));
	Button->AddChild(Box);

	Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptLabel"));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 26));
	Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	Label->SetShadowOffset(FVector2D(1.f, 1.f));
	Label->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Label))
	{
		S->SetHorizontalAlignment(HAlign_Center);
	}

	Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptHint"));
	Hint->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 13));
	Hint->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.85f)));
	Hint->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Hint))
	{
		S->SetHorizontalAlignment(HAlign_Center);
	}

	if (UCanvasPanelSlot* ButtonSlot = Cast<UCanvasPanelSlot>(Button->Slot))
	{
		ButtonSlot->SetAutoSize(true);
		ButtonSlot->SetAlignment(FVector2D(0.5f, 1.f)); // bottom-centre sits on the point above the head
	}
	Button->SetRenderTransformPivot(FVector2D(0.5f, 1.f));
	Button->SetVisibility(ESlateVisibility::Collapsed);
}

void UHVFinisherPromptWidget::ShowFor(AActor* InTarget, const FText& InText, const FText& InHint, const FLinearColor& InColor, float InPulseSpeed, float InHeight)
{
	Target = InTarget;
	PulseSpeed = InPulseSpeed;
	Height = InHeight;
	Age = 0.f;
	if (!Button)
	{
		return;
	}
	FButtonStyle Style = Button->GetStyle();
	Style.SetNormal(MakePromptBrush(InColor));
	Style.SetHovered(MakePromptBrush(InColor * 1.15f));
	Style.SetPressed(MakePromptBrush(InColor * 0.8f));
	Style.SetNormalPadding(FMargin(22.f, 8.f));
	Style.SetPressedPadding(FMargin(22.f, 8.f));
	Button->SetStyle(Style);
	Label->SetText(InText);
	Hint->SetText(InHint);
	Hint->SetVisibility(InHint.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Button->SetVisibility(ESlateVisibility::Visible);
}

void UHVFinisherPromptWidget::HidePrompt()
{
	Target.Reset();
	if (Button)
	{
		Button->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UHVFinisherPromptWidget::HandlePressed()
{
	OnPressed.ExecuteIfBound();
}

void UHVFinisherPromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AActor* T = Target.Get();
	if (!T || !Button || Button->GetVisibility() == ESlateVisibility::Collapsed)
	{
		return;
	}
	// Above the head: the capsule top (character) or the bounds top. BP equivalent: Get Actor Bounds.
	FVector Point = T->GetActorLocation();
	if (const ACharacter* Char = Cast<ACharacter>(T))
	{
		Point.Z += Char->GetSimpleCollisionHalfHeight();
	}
	Point.Z += Height;

	// BP equivalent: "Project World Location to Widget Position" (already in DPI-scaled widget space).
	FVector2D ScreenPos;
	const bool bOnScreen = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), Point, ScreenPos, false);
	Button->SetRenderOpacity(bOnScreen ? 1.f : 0.f);
	if (UCanvasPanelSlot* ButtonSlot = Cast<UCanvasPanelSlot>(Button->Slot))
	{
		ButtonSlot->SetPosition(ScreenPos);
	}

	// Pulse: scale 1.0 -> 1.15 and back. Real time (the world may be in slow motion).
	Age += InDeltaTime;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * PulseSpeed * 2.f * PI);
	const float Scale = 1.f + 0.15f * Pulse;
	Button->SetRenderScale(FVector2D(Scale, Scale));
}
