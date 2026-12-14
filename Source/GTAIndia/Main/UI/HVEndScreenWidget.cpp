#include "UI/HVEndScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/HVMissionSubsystem.h"
#include "Core/HVMissionTypes.h"
#include "Core/HVPlayerController.h"
#include "Core/HVSaveSubsystem.h"
#include "DevMenu/HVDevMenuWidget.h" // UHVDevButton (non-focusable UButton)
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UHVEndScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UHVEndScreenWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("EndRoot"));
	WidgetTree->RootWidget = Root;

	// Dim the whole screen and centre the title + button.
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(DimColor);
	UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(Dim);
	DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	DimSlot->SetOffsets(FMargin(0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ColumnSlot->SetAutoSize(true);

	TitleLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleLabel"));
	TitleLabel->SetText(TitleText);
	TitleLabel->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FontSize + 14));
	TitleLabel->SetColorAndOpacity(FSlateColor(TitleColor));
	TitleLabel->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleLabel);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 28.f));

	// UHVDevButton never takes keyboard focus (WASD keeps working); it is a UButton, so it fills RestartButton.
	RestartButton = WidgetTree->ConstructWidget<UHVDevButton>(UHVDevButton::StaticClass(), TEXT("RestartButton"));
	RestartButton->SetTouchMethod(EButtonTouchMethod::PreciseTap);
	RestartLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RestartLabel"));
	RestartLabel->SetText(RestartText);
	RestartLabel->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FontSize));
	RestartLabel->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	RestartLabel->SetJustification(ETextJustify::Center);
	RestartButton->SetContent(RestartLabel);
	UVerticalBoxSlot* ButtonSlot = Column->AddChildToVerticalBox(RestartButton);
	ButtonSlot->SetHorizontalAlignment(HAlign_Center);
	ButtonSlot->SetPadding(FMargin(40.f, 10.f));
}

void UHVEndScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (RestartButton)
	{
		RestartButton->OnClicked.AddUniqueDynamic(this, &UHVEndScreenWidget::HandleRestartClicked);
	}
	UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	SetVisibility(Mission && Mission->IsFailed() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (Mission)
	{
		Mission->OnMissionFailed.AddUniqueDynamic(this, &UHVEndScreenWidget::HandleMissionFailed);
		Mission->OnMissionResumed.AddUniqueDynamic(this, &UHVEndScreenWidget::HandleMissionResumed);
		Mission->OnMissionPassedClosed.AddUniqueDynamic(this, &UHVEndScreenWidget::HandleMissionPassedClosed);
	}
}

void UHVEndScreenWidget::NativeDestruct()
{
	if (UHVMissionSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr)
	{
		Sub->OnMissionFailed.RemoveAll(this);
		Sub->OnMissionResumed.RemoveAll(this);
		Sub->OnMissionPassedClosed.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UHVEndScreenWidget::SetUIMode(bool bOn)
{
	if (bOn == bUIModeHeld)
	{
		return;
	}
	if (AHVPlayerController* PC = Cast<AHVPlayerController>(GetOwningPlayer()))
	{
		bUIModeHeld = bOn;
		PC->SetMissionUIMode(bOn); // cursor on so the button can be clicked on PC (ref-counted in the controller)
	}
}

void UHVEndScreenWidget::HandleMissionResumed(FName StepId)
{
	HideScreen();
}

void UHVEndScreenWidget::HideScreen()
{
	bWinMode = false;
	SetVisibility(ESlateVisibility::Collapsed);
	SetUIMode(false);
}

void UHVEndScreenWidget::HandleMissionPassedClosed()
{
	// Phase 2: the last mission of the slice asks for the end screen after its card (no NextMission to chain to).
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	const UHVMissionDataAsset* Data = Mission ? Mission->GetData() : nullptr;
	if (Data && Data->bShowEndScreenAfterCard && Data->NextMission.IsNull())
	{
		ShowWin(Data->EndScreenTitle, Data->EndScreenRestartText);
	}
}

void UHVEndScreenWidget::ShowWin(const FText& Title, const FText& ButtonText)
{
	bWinMode = true;
	if (TitleLabel)
	{
		TitleLabel->SetText(Title.IsEmpty() ? TitleText : Title);
		TitleLabel->SetColorAndOpacity(FSlateColor(WinTitleColor));
	}
	if (RestartLabel)
	{
		RestartLabel->SetText(ButtonText.IsEmpty() ? RestartText : ButtonText);
	}
	SetVisibility(ESlateVisibility::Visible);
	SetUIMode(true);
}

FText UHVEndScreenWidget::GetTitleForReason(FName Reason) const
{
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	if (Mission && Mission->GetData())
	{
		if (const FText* Found = Mission->GetData()->FailTitles.Find(Reason))
		{
			return *Found;
		}
	}
	return TitleText;
}

FText UHVEndScreenWidget::GetRestartCaption() const
{
	const UGameInstance* GI = GetGameInstance();
	const UHVSaveSubsystem* Save = GI ? GI->GetSubsystem<UHVSaveSubsystem>() : nullptr;
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	// A checkpoint on disk, or the Phase 2 in-place restart ("Adde se dobara"), uses the mission's restart text.
	const bool bRestartsSomewhere = (Save && Save->HasCheckpoint()) || (Mission && Mission->HasRestartOverride());
	if (bRestartsSomewhere && Mission && Mission->GetData() && !Mission->GetData()->RestartFromCheckpointText.IsEmpty())
	{
		return Mission->GetData()->RestartFromCheckpointText;
	}
	return RestartText;
}

void UHVEndScreenWidget::HandleMissionFailed()
{
	const UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr;
	const FName Reason = Mission ? Mission->GetFailReason() : NAME_None;
	bWinMode = false;
	OnMissionFailed(Reason, GetTitleForReason(Reason));
	SetUIMode(true); // show the cursor so Restart can be clicked on PC
}

void UHVEndScreenWidget::OnMissionFailed_Implementation(FName Reason, const FText& Title)
{
	if (TitleLabel)
	{
		TitleLabel->SetText(Title);
		TitleLabel->SetColorAndOpacity(FSlateColor(TitleColor));
	}
	if (RestartLabel)
	{
		RestartLabel->SetText(GetRestartCaption());
	}
	SetVisibility(ESlateVisibility::Visible);
}

void UHVEndScreenWidget::HandleRestartClicked()
{
	Restart();
}

void UHVEndScreenWidget::Restart()
{
	if (bWinMode)
	{
		// Slice complete: a FRESH run (the checkpoint save is deleted first, so Mission 1 starts from the top).
		UGameInstance* GI = GetGameInstance();
		if (UHVSaveSubsystem* Save = GI ? GI->GetSubsystem<UHVSaveSubsystem>() : nullptr)
		{
			Save->ClearSaveAndRestart(this);
			return;
		}
	}
	if (UHVMissionSubsystem* Mission = GetWorld() ? GetWorld()->GetSubsystem<UHVMissionSubsystem>() : nullptr)
	{
		Mission->RestartLevel(); // a failed raid restarts in place (override); anything else reloads the level
	}
}
