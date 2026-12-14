#include "DevMenu/HVDevMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "RenderTimer.h"
#include "Styling/CoreStyle.h"

namespace HVDevMenuStyle
{
	const FLinearColor PanelColor(0.f, 0.f, 0.f, 0.85f);
	const FLinearColor SectionColor(1.f, 0.8f, 0.2f);
	const FLinearColor ValueColor(0.55f, 0.9f, 1.f);
	const FLinearColor TabActive(0.9f, 0.55f, 0.1f);
	const FLinearColor TabIdle(0.25f, 0.25f, 0.28f);
}

// ---------------------------------------------------------------- UHVDevButton

UHVDevButton::UHVDevButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Never steal keyboard focus from the game viewport (otherwise WASD stops after a click).
	InitIsFocusable(false);
}

void UHVDevButton::HandleClicked()
{
	if (Action)
	{
		Action();
	}
	// Belt and braces: hand focus back to the game after every press.
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

// ---------------------------------------------------------------- UHVDevMenuWidget

TSharedRef<SWidget> UHVDevMenuWidget::RebuildWidget()
{
	// This widget has no Designer layout: build the tree the first time Slate asks for it.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

UTextBlock* UHVDevMenuWidget::MakeText(const FString& Text, int32 Size, const FLinearColor& Color)
{
	// BP equivalent: Construct "Text" widget + Set Text + Set Font.
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

UHVDevButton* UHVDevMenuWidget::MakeButton(const FString& Caption, TFunction<void()> Action, int32 Size)
{
	UHVDevButton* Button = WidgetTree->ConstructWidget<UHVDevButton>(UHVDevButton::StaticClass());
	Button->Action = MoveTemp(Action);
	Button->OnClicked.AddDynamic(Button, &UHVDevButton::HandleClicked); // BP equivalent: "On Clicked" event
	Button->SetTouchMethod(EButtonTouchMethod::PreciseTap); // ignore taps that turn into drags (camera swipes)
	UTextBlock* Label = MakeText(Caption, Size > 0 ? Size : FontSize, FLinearColor::Black);
	Label->SetJustification(ETextJustify::Center);
	Button->SetContent(Label);
	return Button;
}

UHVDevMenuSubsystem* UHVDevMenuWidget::GetMenuSubsystem() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
}

void UHVDevMenuWidget::BuildLayout()
{
	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// Always-visible DEV button, top-right (touch). BP equivalent: Canvas Panel slot anchored top-right.
	DevButton = MakeButton(TEXT("DEV"), [this]() { ToggleMenu(); }, FontSize + 2);
	UCanvasPanelSlot* DevSlot = Root->AddChildToCanvas(DevButton);
	DevSlot->SetAnchors(FAnchors(1.f, 0.f));
	DevSlot->SetAlignment(FVector2D(1.f, 0.f));
	DevSlot->SetPosition(FVector2D(-16.f, 16.f));
	DevSlot->SetSize(FVector2D(110.f, 56.f));

	// Performance overlay, top-left (off by default).
	PerfText = MakeText(TEXT(""), FontSize, FLinearColor(0.4f, 1.f, 0.4f));
	UCanvasPanelSlot* PerfSlot = Root->AddChildToCanvas(PerfText);
	PerfSlot->SetAnchors(FAnchors(0.f, 0.f));
	PerfSlot->SetPosition(FVector2D(16.f, 16.f));
	PerfSlot->SetAutoSize(true);
	PerfText->SetVisibility(ESlateVisibility::Collapsed);

	// The panel itself.
	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(HVDevMenuStyle::PanelColor);
	Panel->SetPadding(FMargin(16.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.15f, 0.05f, 0.85f, 0.95f));
	PanelSlot->SetOffsets(FMargin(0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	// Header: title, live stats, close.
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(MakeText(TEXT("DEV MENU"), FontSize + 6, HVDevMenuStyle::SectionColor));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	HeaderStats = MakeText(TEXT(""), FontSize - 2, HVDevMenuStyle::ValueColor);
	UHorizontalBoxSlot* StatsSlot = Header->AddChildToHorizontalBox(HeaderStats);
	StatsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	StatsSlot->SetVerticalAlignment(VAlign_Center);
	StatsSlot->SetPadding(FMargin(24.f, 0.f));
	UHorizontalBoxSlot* CloseSlot = Header->AddChildToHorizontalBox(MakeButton(TEXT("  X  "), [this]() { SetMenuOpen(false); }));
	CloseSlot->SetVerticalAlignment(VAlign_Center);
	Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

	// Tab bar + scrolling rows.
	TabBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(TabBar)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

	RowList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(RowList);
	ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	Panel->SetVisibility(ESlateVisibility::Collapsed);
}

void UHVDevMenuWidget::SetMenuOpen(bool bOpen)
{
	bMenuOpen = bOpen;
	if (Panel)
	{
		Panel->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (bOpen)
	{
		BuiltVersion = MAX_uint32; // force a rebuild with the latest rows
	}
	OnMenuToggled(bOpen);
}

void UHVDevMenuWidget::SetPerfOverlayVisible(bool bVisible)
{
	bPerfOverlay = bVisible;
	if (PerfText)
	{
		PerfText->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UHVDevMenuWidget::SetDevButtonVisible(bool bVisible)
{
	if (DevButton)
	{
		DevButton->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UHVDevMenuWidget::RebuildTabs()
{
	TabBar->ClearChildren();
	UHVDevMenuSubsystem* Menu = GetMenuSubsystem();
	if (!Menu)
	{
		return;
	}
	const TArray<FString> Tabs = Menu->GetTabs();
	if (!Tabs.Contains(ActiveTab))
	{
		ActiveTab = Tabs.Num() > 0 ? Tabs[0] : FString();
	}
	for (const FString& Tab : Tabs)
	{
		UHVDevButton* TabButton = MakeButton(Tab, [this, Tab]()
		{
			ActiveTab = Tab;
			BuiltVersion = MAX_uint32;
		});
		TabButton->SetBackgroundColor(Tab == ActiveTab ? HVDevMenuStyle::TabActive : HVDevMenuStyle::TabIdle);
		UHorizontalBoxSlot* TabSlot = TabBar->AddChildToHorizontalBox(TabButton);
		TabSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}
}

void UHVDevMenuWidget::RebuildRows()
{
	RowList->ClearChildren();
	ValueCells.Reset();
	UHVDevMenuSubsystem* Menu = GetMenuSubsystem();
	if (!Menu || ActiveTab.IsEmpty())
	{
		RowList->AddChild(MakeText(TEXT("No dev entries registered yet."), FontSize));
		return;
	}

	const TArray<FHVDevEntry> Entries = Menu->GetEntries(ActiveTab);

	// Group by section, keeping first-seen order.
	TArray<FString> Sections;
	for (const FHVDevEntry& Entry : Entries)
	{
		Sections.AddUnique(Entry.Section);
	}

	for (const FString& Section : Sections)
	{
		UTextBlock* SectionText = MakeText(Section.ToUpper(), FontSize, HVDevMenuStyle::SectionColor);
		UScrollBoxSlot* SectionSlot = Cast<UScrollBoxSlot>(RowList->AddChild(SectionText));
		if (SectionSlot)
		{
			SectionSlot->SetPadding(FMargin(0.f, 12.f, 0.f, 4.f));
		}

		for (const FHVDevEntry& Entry : Entries)
		{
			if (Entry.Section != Section)
			{
				continue;
			}
			const TWeakObjectPtr<const UObject> Owner = Entry.Owner;

			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(MakeText(Entry.Label, FontSize));
			LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LabelSlot->SetVerticalAlignment(VAlign_Center);

			if (Entry.GetValue)
			{
				UTextBlock* Value = MakeText(TEXT(""), FontSize, HVDevMenuStyle::ValueColor);
				UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(Value);
				ValueSlot->SetVerticalAlignment(VAlign_Center);
				ValueSlot->SetPadding(FMargin(12.f, 0.f));
				ValueCells.Add({ Entry.GetValue, Value });
			}

			auto AddRowButton = [this, Row](const FString& Caption, TFunction<void()> Action)
			{
				UHorizontalBoxSlot* ButtonSlot = Row->AddChildToHorizontalBox(MakeButton(Caption, MoveTemp(Action)));
				ButtonSlot->SetPadding(FMargin(6.f, 2.f, 0.f, 2.f));
				ButtonSlot->SetVerticalAlignment(VAlign_Center);
			};

			switch (Entry.Type)
			{
			case EHVDevEntryType::Button:
			case EHVDevEntryType::Toggle:
			{
				TFunction<void()> Pressed = Entry.OnPressed;
				AddRowButton(Entry.Type == EHVDevEntryType::Toggle ? TEXT("Toggle") : Entry.ButtonText, [this, Owner, Pressed]()
				{
					if (Owner.IsValid() && Pressed) { Pressed(); }
					RefreshValues();
				});
				break;
			}
			case EHVDevEntryType::Cycle:
			{
				TFunction<void(int32)> Cycle = Entry.OnCycle;
				AddRowButton(TEXT("  <  "), [this, Owner, Cycle]() { if (Owner.IsValid() && Cycle) { Cycle(-1); } RefreshValues(); });
				AddRowButton(TEXT("  >  "), [this, Owner, Cycle]() { if (Owner.IsValid() && Cycle) { Cycle(+1); } RefreshValues(); });
				break;
			}
			case EHVDevEntryType::Info:
				break;
			}

			UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(RowList->AddChild(Row));
			if (RowSlot)
			{
				RowSlot->SetPadding(FMargin(8.f, 3.f));
			}
		}
	}
	RefreshValues();
}

void UHVDevMenuWidget::RefreshValues()
{
	for (const FValueCell& Cell : ValueCells)
	{
		if (Cell.Text.IsValid() && Cell.GetValue)
		{
			Cell.Text->SetText(FText::FromString(Cell.GetValue()));
		}
	}
}

void UHVDevMenuWidget::UpdateStats()
{
	// GGameThreadTime etc. are the same numbers "stat unit" shows (may read 0 in some Shipping builds).
	const FString Stats = FString::Printf(TEXT("FPS %.0f | Frame %.1f ms | Game %.1f | Render %.1f | GPU %.1f"),
		1.f / SmoothedDelta, SmoothedDelta * 1000.f,
		FPlatformTime::ToMilliseconds(GGameThreadTime),
		FPlatformTime::ToMilliseconds(GRenderThreadTime),
		FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
	if (bMenuOpen && HeaderStats)
	{
		HeaderStats->SetText(FText::FromString(Stats));
	}
	if (bPerfOverlay && PerfText)
	{
		PerfText->SetText(FText::FromString(Stats));
	}
}

void UHVDevMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Smooth the frame time every frame; refresh the text only every RefreshInterval (UI updates cost on mobile).
	SmoothedDelta = FMath::Lerp(SmoothedDelta, FMath::Max(InDeltaTime, KINDA_SMALL_NUMBER), 0.1f);
	RefreshTimer += InDeltaTime;
	if (RefreshTimer < RefreshInterval)
	{
		return;
	}
	RefreshTimer = 0.f;
	UpdateStats();

	if (!bMenuOpen)
	{
		return;
	}
	const UHVDevMenuSubsystem* Menu = GetMenuSubsystem();
	if (Menu && Menu->GetVersion() != BuiltVersion)
	{
		BuiltVersion = Menu->GetVersion();
		RebuildTabs();
		RebuildRows();
	}
	else
	{
		RefreshValues();
	}
}
