#include "UI/HVSubtitleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DevMenu/HVDevMenuWidget.h" // UHVDevButton: non-focusable button that runs a lambda
#include "Engine/World.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UHVSubtitleWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

UTextBlock* UHVSubtitleWidget::MakeText(int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(true);
	return Block;
}

void UHVSubtitleWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SubtitleRoot"));
	WidgetTree->RootWidget = Root;

	// Full-screen invisible button: a tap anywhere advances. Added first so the panel and choices sit on top of it.
	UHVDevButton* TapCatcher = WidgetTree->ConstructWidget<UHVDevButton>(UHVDevButton::StaticClass(), TEXT("Catcher"));
	TapCatcher->SetBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
	UCanvasPanelSlot* CatcherSlot = Root->AddChildToCanvas(TapCatcher);
	CatcherSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	CatcherSlot->SetOffsets(FMargin(0.f));
	Catcher = TapCatcher;

	// Bark line: small box above the dialogue area, centred.
	UBorder* Bark = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BarkPanel"));
	Bark->SetBrushColor(BarkPanelColor);
	Bark->SetPadding(FMargin(16.f, 8.f));
	UCanvasPanelSlot* BarkSlot = Root->AddChildToCanvas(Bark);
	BarkSlot->SetAnchors(FAnchors(0.5f, 0.66f));
	BarkSlot->SetAlignment(FVector2D(0.5f, 1.f));
	BarkSlot->SetAutoSize(true);
	UHorizontalBox* BarkRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Bark->SetContent(BarkRow);
	BarkSpeakerText = MakeText(FontSize - 2, BarkSpeakerColor, true);
	BarkSpeakerText->SetAutoWrapText(false);
	BarkRow->AddChildToHorizontalBox(BarkSpeakerText)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	BarkLineText = MakeText(FontSize - 2, FLinearColor::White);
	BarkLineText->SetAutoWrapText(false);
	BarkRow->AddChildToHorizontalBox(BarkLineText);
	BarkPanel = Bark;

	// Dark box, bottom ~25% of the screen.
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Box->SetBrushColor(PanelColor);
	Box->SetPadding(FMargin(24.f, 14.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Box);
	PanelSlot->SetAnchors(FAnchors(0.08f, 0.72f, 0.92f, 0.97f));
	PanelSlot->SetOffsets(FMargin(0.f));
	Panel = Box;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Box->SetContent(Column);

	SpeakerText = MakeText(FontSize, SpeakerColor, true);
	Column->AddChildToVerticalBox(SpeakerText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	LineText = MakeText(FontSize + 2, FLinearColor::White);
	UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(LineText);
	LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UHorizontalBox* Choices = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ChoiceRow"));
	Column->AddChildToVerticalBox(Choices)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	ChoiceRow = Choices;

	HintText = MakeText(FontSize - 6, FLinearColor(0.7f, 0.7f, 0.7f));
	HintText->SetJustification(ETextJustify::Right);
	Column->AddChildToVerticalBox(HintText);
}

void UHVSubtitleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (Catcher)
	{
		Catcher->OnClicked.AddUniqueDynamic(this, &UHVSubtitleWidget::HandleCatcherClicked);
	}
	bDialogueVisible = false;
	bBarkVisible = false;
	if (Panel) { Panel->SetVisibility(ESlateVisibility::Collapsed); }
	if (Catcher) { Catcher->SetVisibility(ESlateVisibility::Collapsed); }
	if (BarkPanel) { BarkPanel->SetVisibility(ESlateVisibility::Collapsed); }
	RefreshRootVisibility();
	if (UHVDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UHVDialogueSubsystem>() : nullptr)
	{
		// BP equivalent: "Bind Event to On Line Shown" in Construct.
		Dialogue->OnLineShown.AddUniqueDynamic(this, &UHVSubtitleWidget::HandleLineShown);
		Dialogue->OnDialogueEnded.AddUniqueDynamic(this, &UHVSubtitleWidget::HandleDialogueEnded);
		Dialogue->OnBarkShown.AddUniqueDynamic(this, &UHVSubtitleWidget::HandleBarkShown);
		Dialogue->OnBarkEnded.AddUniqueDynamic(this, &UHVSubtitleWidget::HandleBarkEnded);
	}
}

void UHVSubtitleWidget::NativeDestruct()
{
	if (UHVDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UHVDialogueSubsystem>() : nullptr)
	{
		Dialogue->OnLineShown.RemoveAll(this);
		Dialogue->OnDialogueEnded.RemoveAll(this);
		Dialogue->OnBarkShown.RemoveAll(this);
		Dialogue->OnBarkEnded.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UHVSubtitleWidget::RefreshRootVisibility()
{
	// Visible root only while something shows. The catcher (a child) takes the taps; the root itself never blocks.
	SetVisibility(bDialogueVisible || bBarkVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

// ------------------------------------------------------------------ dialogue

void UHVSubtitleWidget::HandleLineShown(const FHVDialogueLine& Line)
{
	OnLineShown(Line);
}

void UHVSubtitleWidget::OnLineShown_Implementation(const FHVDialogueLine& Line)
{
	bDialogueVisible = true;
	if (Panel) { Panel->SetVisibility(ESlateVisibility::SelfHitTestInvisible); }
	if (Catcher) { Catcher->SetVisibility(ESlateVisibility::Visible); }
	if (SpeakerText) { SpeakerText->SetText(Line.Speaker); }
	if (LineText) { LineText->SetText(Line.Line); }

	// Choice buttons. Each button's click runs PickChoice(index).
	if (ChoiceRow)
	{
		ChoiceRow->ClearChildren();
		TWeakObjectPtr<UHVSubtitleWidget> Weak(this);
		for (int32 Index = 0; Index < Line.Choices.Num(); ++Index)
		{
			UHVDevButton* Button = WidgetTree->ConstructWidget<UHVDevButton>(UHVDevButton::StaticClass());
			Button->Action = [Weak, Index]() { if (Weak.IsValid()) { Weak->PickChoice(Index); } };
			Button->OnClicked.AddDynamic(Button, &UHVDevButton::HandleClicked);
			Button->SetTouchMethod(EButtonTouchMethod::PreciseTap);
			UTextBlock* Label = MakeText(FontSize, FLinearColor::Black, true);
			Label->SetText(Line.Choices[Index].Text);
			Label->SetJustification(ETextJustify::Center);
			Button->SetContent(Label);
			UPanelSlot* ChoiceSlot = ChoiceRow->AddChild(Button);
			if (UHorizontalBoxSlot* HSlot = Cast<UHorizontalBoxSlot>(ChoiceSlot))
			{
				HSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				HSlot->SetPadding(FMargin(8.f, 0.f));
			}
			else if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(ChoiceSlot))
			{
				VSlot->SetPadding(FMargin(0.f, 4.f));
			}
		}
	}
	if (HintText) { HintText->SetText(Line.Choices.Num() > 0 ? FText::GetEmpty() : TapHintText); }
	RefreshRootVisibility();
}

void UHVSubtitleWidget::HandleDialogueEnded()
{
	OnDialogueEnded();
}

void UHVSubtitleWidget::OnDialogueEnded_Implementation()
{
	bDialogueVisible = false;
	if (Panel) { Panel->SetVisibility(ESlateVisibility::Collapsed); }
	if (Catcher) { Catcher->SetVisibility(ESlateVisibility::Collapsed); }
	RefreshRootVisibility();
}

// ------------------------------------------------------------------ barks

void UHVSubtitleWidget::HandleBarkShown(const FHVDialogueLine& Line, AActor* Speaker)
{
	OnBarkShown(Line, Speaker);
}

void UHVSubtitleWidget::OnBarkShown_Implementation(const FHVDialogueLine& Line, AActor* Speaker)
{
	bBarkVisible = true;
	if (BarkPanel) { BarkPanel->SetVisibility(ESlateVisibility::HitTestInvisible); }
	if (BarkSpeakerText) { BarkSpeakerText->SetText(Line.Speaker); }
	if (BarkLineText) { BarkLineText->SetText(Line.Line); }
	RefreshRootVisibility();
}

void UHVSubtitleWidget::HandleBarkEnded()
{
	OnBarkEnded();
}

void UHVSubtitleWidget::OnBarkEnded_Implementation()
{
	bBarkVisible = false;
	if (BarkPanel) { BarkPanel->SetVisibility(ESlateVisibility::Collapsed); }
	RefreshRootVisibility();
}

// ------------------------------------------------------------------ input

void UHVSubtitleWidget::HandleCatcherClicked()
{
	AdvanceDialogue();
}

void UHVSubtitleWidget::PickChoice(int32 Index)
{
	if (UHVDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UHVDialogueSubsystem>() : nullptr)
	{
		Dialogue->Choose(Index);
	}
}

void UHVSubtitleWidget::AdvanceDialogue()
{
	if (UHVDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UHVDialogueSubsystem>() : nullptr)
	{
		Dialogue->Advance(); // ignored while choices are showing
	}
}
