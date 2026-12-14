#include "UI/HVWantedWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Police/HVPoliceMemorySubsystem.h"
#include "Police/HVPoliceTuning.h"
#include "Styling/CoreStyle.h"

UHVWantedWidget::UHVWantedWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Placeholder eye: a rounded box with pointed-looking ends (half-height radius) and a dark rim. No texture.
	EyeBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	EyeBrush.TintColor = FSlateColor(FLinearColor::White);
	EyeBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	EyeBrush.OutlineSettings.Color = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	EyeBrush.OutlineSettings.Width = 3.f;
}

TSharedRef<SWidget> UHVWantedWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UHVWantedWidget::BuildLayout()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WantedRoot"));
	WidgetTree->RootWidget = Column;

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetHorizontalAlignment(HAlign_Right);

	EyeImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("EyeImage"));
	UHorizontalBoxSlot* EyeSlot = Row->AddChildToHorizontalBox(EyeImage);
	EyeSlot->SetVerticalAlignment(VAlign_Center);
	EyeSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));

	HeadingText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HeadingText"));
	HeadingText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", FontSize + 2));
	HeadingText->SetShadowOffset(FVector2D(1.f, 1.f));
	HeadingText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	Row->AddChildToHorizontalBox(HeadingText)->SetVerticalAlignment(VAlign_Center);

	DescriptionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DescriptionText"));
	DescriptionText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FontSize));
	DescriptionText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	DescriptionText->SetShadowOffset(FVector2D(1.f, 1.f));
	DescriptionText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	DescriptionText->SetJustification(ETextJustify::Right);
	DescriptionText->SetAutoWrapText(true);
	DescriptionText->SetWrapTextAt(WrapWidth);
	UVerticalBoxSlot* DescSlot = Column->AddChildToVerticalBox(DescriptionText);
	DescSlot->SetHorizontalAlignment(HAlign_Right);
	DescSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
}

void UHVWantedWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (EyeImage)
	{
		FSlateBrush Brush = EyeBrush;
		Brush.ImageSize = EyeSize;
		EyeImage->SetBrush(Brush);
		EyeImage->SetDesiredSizeOverride(EyeSize);
	}
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		// BP equivalent: "Bind Event to On Wanted State Changed / On Profile Updated".
		Police->OnWantedStateChanged.AddUniqueDynamic(this, &UHVWantedWidget::HandleWantedState);
		Police->OnProfileUpdated.AddUniqueDynamic(this, &UHVWantedWidget::HandleProfile);
	}
	Refresh();
}

void UHVWantedWidget::NativeDestruct()
{
	if (UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr)
	{
		Police->OnWantedStateChanged.RemoveAll(this);
		Police->OnProfileUpdated.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UHVWantedWidget::Refresh()
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	OnWantedStateChanged(Police ? Police->GetWantedState() : EHVWantedState::None);
	OnProfileChanged(GetProfileText());
}

void UHVWantedWidget::HandleWantedState(EHVWantedState NewState)
{
	OnWantedStateChanged(NewState);
}

void UHVWantedWidget::HandleProfile(const FHVSuspectProfile& Profile)
{
	OnProfileChanged(GetProfileText());
}

FText UHVWantedWidget::GetProfileText() const
{
	const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
	if (!Police || !Police->HasReport())
	{
		return FText::GetEmpty();
	}
	const FText Prefix = PrefixOverride.IsEmpty() ? Police->GetTuning()->HUDPrefix : PrefixOverride;
	return FText::Format(FText::FromString(TEXT("{0}{1}")), Prefix, Police->GetProfileText());
}

void UHVWantedWidget::OnWantedStateChanged_Implementation(EHVWantedState NewState)
{
	ShownState = NewState;
	BlinkTime = 0.f;
	// RDR2: the block is only there while you are wanted. HitTestInvisible = never eats touches.
	SetVisibility(NewState == EHVWantedState::None ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (HeadingText)
	{
		const UHVPoliceMemorySubsystem* Police = GetWorld() ? GetWorld()->GetSubsystem<UHVPoliceMemorySubsystem>() : nullptr;
		HeadingText->SetText(HeadingOverride.IsEmpty() && Police ? Police->GetTuning()->WantedHeading : HeadingOverride);
		HeadingText->SetColorAndOpacity(FSlateColor(GetEyeColor()));
	}
	if (EyeImage)
	{
		EyeImage->SetColorAndOpacity(GetEyeColor());
	}
}

void UHVWantedWidget::OnProfileChanged_Implementation(const FText& Description)
{
	if (DescriptionText)
	{
		DescriptionText->SetText(Description);
	}
}

FLinearColor UHVWantedWidget::GetEyeColor() const
{
	switch (ShownState)
	{
	case EHVWantedState::Suspicious:
		return SuspiciousColor;
	case EHVWantedState::Chase:
		return ChaseColor;
	case EHVWantedState::Searching:
	{
		// Blink: full red / faint red. BP equivalent: a looping timeline on the opacity.
		const bool bOn = FMath::Fmod(BlinkTime * BlinkRate, 1.f) < 0.5f;
		FLinearColor C = ChaseColor;
		C.A = bOn ? 1.f : 0.2f;
		return C;
	}
	default:
		return ReportedColor;
	}
}

void UHVWantedWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ShownState == EHVWantedState::Searching)
	{
		BlinkTime += InDeltaTime;
		const FLinearColor C = GetEyeColor();
		if (EyeImage)
		{
			EyeImage->SetColorAndOpacity(C);
		}
		if (HeadingText)
		{
			HeadingText->SetColorAndOpacity(FSlateColor(C));
		}
	}
}
