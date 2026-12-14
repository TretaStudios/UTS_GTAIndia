#include "UI/HVMissionPassedWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UHVMissionPassedWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UHVMissionPassedWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CardRoot"));
	WidgetTree->RootWidget = Root;

	// Black fill, whole screen.
	Black = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Black"));
	Black->SetBrushColor(FLinearColor::Black);
	UCanvasPanelSlot* BlackSlot = Root->AddChildToCanvas(Black);
	BlackSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BlackSlot->SetOffsets(FMargin(0.f));

	// Centred text stack.
	TextBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TextBox"));
	UCanvasPanelSlot* BoxSlot = Root->AddChildToCanvas(TextBox);
	BoxSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	BoxSlot->SetAutoSize(true);

	auto MakeLine = [this](int32 Size, const FLinearColor& Color, bool bBold, const FName& Name)
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* VSlot = TextBox->AddChildToVerticalBox(Block);
		VSlot->SetHorizontalAlignment(HAlign_Center);
		VSlot->SetPadding(FMargin(0.f, 6.f));
		Block->SetVisibility(ESlateVisibility::Collapsed);
		return Block;
	};
	HeadingText = MakeLine(HeadingFontSize, HeadingColor, true, TEXT("Heading"));
	TitleText = MakeLine(TitleFontSize, FLinearColor::White, true, TEXT("Title"));
	DetailsText = MakeLine(DetailFontSize, FLinearColor(0.85f, 0.85f, 0.85f), false, TEXT("Details"));
}

void UHVMissionPassedWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Collapsed); // invisible + costs nothing until PlayCard
	SetAlpha(0.f);
}

void UHVMissionPassedWidget::PlayCard(const FText& Heading, const FText& Title, const TArray<FText>& Details, float FadeIn, float Hold, float FadeOut)
{
	auto Set = [](UTextBlock* Block, const FText& Text)
	{
		if (Block)
		{
			Block->SetText(Text);
			Block->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	};
	Set(HeadingText, Heading);
	Set(TitleText, Title);
	FString Joined;
	for (const FText& Line : Details)
	{
		Joined += (Joined.IsEmpty() ? TEXT("") : TEXT("\n")) + Line.ToString();
	}
	Set(DetailsText, Joined.IsEmpty() ? FText::GetEmpty() : FText::FromString(Joined));

	TFadeIn = FMath::Max(0.f, FadeIn);
	THold = FMath::Max(0.f, Hold);
	TFadeOut = FMath::Max(0.f, FadeOut);
	Elapsed = 0.f;
	bBlackFired = false;
	bPlaying = true;
	SetAlpha(TFadeIn <= 0.f ? 1.f : 0.f);
	SetVisibility(ESlateVisibility::Visible); // Visible (not HitTestInvisible) swallows stray clicks while the card shows
}

void UHVMissionPassedWidget::StopCard()
{
	if (!bPlaying)
	{
		return;
	}
	bPlaying = false;
	SetAlpha(0.f);
	SetVisibility(ESlateVisibility::Collapsed);
	OnFinished.Broadcast();
}

void UHVMissionPassedWidget::SetAlpha(float Alpha)
{
	if (Black)
	{
		Black->SetRenderOpacity(Alpha);
	}
	if (TextBox)
	{
		TextBox->SetRenderOpacity(Alpha);
	}
}

void UHVMissionPassedWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bPlaying)
	{
		return;
	}
	// Slate time, not world time: the card plays at normal speed even in slow motion. BP equivalent: Timeline (ignore time dilation).
	Elapsed += InDeltaTime;
	if (Elapsed < TFadeIn)
	{
		SetAlpha(Elapsed / FMath::Max(TFadeIn, 0.01f));
		return;
	}
	if (!bBlackFired)
	{
		bBlackFired = true;
		SetAlpha(1.f);
		OnFullyBlack.Broadcast();
	}
	const float OutStart = TFadeIn + THold;
	if (Elapsed < OutStart)
	{
		return;
	}
	if (Elapsed < OutStart + TFadeOut)
	{
		SetAlpha(1.f - (Elapsed - OutStart) / FMath::Max(TFadeOut, 0.01f));
		return;
	}
	StopCard(); // done: fires OnFinished
}
