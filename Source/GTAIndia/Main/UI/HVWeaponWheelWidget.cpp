#include "UI/HVWeaponWheelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Combat/HVInventoryComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/HVPlayerController.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UHVWeaponWheelWidget::RebuildWidget()
{
	// No Designer layout: build the tree the first time Slate asks. BP equivalent: Construct nodes.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

UTextBlock* UHVWeaponWheelWidget::MakeText(int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(1.f, 1.f));
	Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	Block->SetJustification(ETextJustify::Center);
	return Block;
}

void UHVWeaponWheelWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WheelRoot"));
	WidgetTree->RootWidget = Root;

	// Dark backdrop over the whole screen.
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
	Backdrop->SetBrushColor(BackdropColor);
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
	BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackdropSlot->SetOffsets(FMargin(0.f));

	// Slots are added here each time the wheel opens (the owned weapons change during play).
	SlotLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SlotLayer"));
	UCanvasPanelSlot* LayerSlot = Root->AddChildToCanvas(SlotLayer);
	LayerSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	LayerSlot->SetOffsets(FMargin(0.f));

	// Centre: weapon name + ammo of the highlighted slot.
	CenterName = MakeText(FontSize + 6, FLinearColor::White, true);
	UCanvasPanelSlot* NameSlot = Root->AddChildToCanvas(CenterName);
	NameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	NameSlot->SetAlignment(FVector2D(0.5f, 1.f));
	NameSlot->SetPosition(FVector2D(0.f, 4.f));
	NameSlot->SetAutoSize(true);

	CenterAmmo = MakeText(FontSize, FLinearColor(0.85f, 0.85f, 0.85f), false);
	UCanvasPanelSlot* AmmoSlot = Root->AddChildToCanvas(CenterAmmo);
	AmmoSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	AmmoSlot->SetAlignment(FVector2D(0.5f, 0.f));
	AmmoSlot->SetPosition(FVector2D(0.f, 8.f));
	AmmoSlot->SetAutoSize(true);

	// Close (X) button, top-left, big enough for a thumb. Stays put; the wheel never closes by itself.
	CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseButton"));
	CloseButton->SetBackgroundColor(FLinearColor(0.75f, 0.12f, 0.1f, 0.95f));
	UTextBlock* CloseLabel = MakeText(FontSize + 14, FLinearColor::White, true);
	CloseLabel->SetText(FText::FromString(TEXT("X")));
	CloseButton->SetContent(CloseLabel);
	UCanvasPanelSlot* CloseSlot = Root->AddChildToCanvas(CloseButton);
	CloseSlot->SetAnchors(FAnchors(0.f, 0.f));
	CloseSlot->SetAlignment(FVector2D(0.f, 0.f));
	CloseSlot->SetPosition(FVector2D(24.f, 24.f));
	CloseSlot->SetSize(FVector2D(CloseButtonSize, CloseButtonSize));

	Hint = MakeText(FontSize - 4, FLinearColor(0.8f, 0.8f, 0.8f), false);
	Hint->SetText(HintText);
	UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(Hint);
	HintSlot->SetAnchors(FAnchors(0.5f, 1.f));
	HintSlot->SetAlignment(FVector2D(0.5f, 1.f));
	HintSlot->SetPosition(FVector2D(0.f, -40.f));
	HintSlot->SetAutoSize(true);
}

void UHVWeaponWheelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Collapsed); // hidden until OpenWheel
	// Bound here (not in BuildLayout) so a Designer "CloseButton" works too. BP equivalent: "Bind Event to On Clicked".
	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UHVWeaponWheelWidget::HandleCloseClicked);
	}
	if (Hint)
	{
		Hint->SetText(HintText);
	}
}

void UHVWeaponWheelWidget::OpenWheel(UHVInventoryComponent* Inventory, bool bTouchMode)
{
	Inv = Inventory;
	bTouch = bTouchMode;
	bOpen = true;
	Cursor = FVector2D::ZeroVector;
	RebuildSlots();
	bStickUsed = false;
	bTouchBegan = false; // the finger that pressed WEAPON must not count as a tap on the wheel
	// The wheel is a modal menu now (touch AND mouse): it takes taps/clicks and stays until a slot or X closes it.
	// BP equivalent: "Set Visibility (Visible)".
	SetVisibility(ESlateVisibility::Visible);
	OnWheelOpened(bTouchMode);
}

void UHVWeaponWheelWidget::HandleCloseClicked()
{
	if (AHVPlayerController* PC = Cast<AHVPlayerController>(GetOwningPlayer()))
	{
		PC->CloseWeaponWheel(false);
	}
}

void UHVWeaponWheelWidget::ConfirmPointer()
{
	// Owned slot = equip + close. Middle or far outside = close, nothing changes. Empty slot = nothing, stay open.
	const bool bFarOutside = LastRawTouchLength > TapOutsideCloses;
	const bool bMiddle = Cursor.Size() < DeadZone;
	const bool bOnOwned = !GetHighlightedId().IsNone();
	if (!bFarOutside && !bMiddle && !bOnOwned)
	{
		return;
	}
	if (AHVPlayerController* PC = Cast<AHVPlayerController>(GetOwningPlayer()))
	{
		PC->CloseWeaponWheel(!bFarOutside && !bMiddle && bOnOwned);
	}
}

FReply UHVWeaponWheelWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bOpen)
	{
		return FReply::Unhandled();
	}
	Cursor = TouchToCursor(InGeometry, InMouseEvent); // hover highlights the slot under the mouse
	UpdateHighlightFromCursor();
	return FReply::Handled();
}

FReply UHVWeaponWheelWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bOpen || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	Cursor = TouchToCursor(InGeometry, InMouseEvent);
	UpdateHighlightFromCursor();
	ConfirmPointer(); // a click selects
	return FReply::Handled();
}

void UHVWeaponWheelWidget::CloseWheel()
{
	bOpen = false;
	SetVisibility(ESlateVisibility::Collapsed);
	OnWheelClosed();
}

void UHVWeaponWheelWidget::RebuildSlots()
{
	if (!SlotLayer)
	{
		return;
	}
	SlotLayer->ClearChildren();
	SlotBorders.Reset();
	SlotNames.Reset();
	// Fixed slots: one per weapon row (owned or not), padded with spare empty slots up to MinSlots. Touch = bigger.
	SlotIds = Inv ? Inv->GetAllWeaponIdsInWheelOrder() : TArray<FName>{ FName(TEXT("Fists")) };
	while (SlotIds.Num() < MinSlots)
	{
		SlotIds.Add(NAME_None);
	}
	SlotOwned.Reset();
	const float Scale = bTouch ? TouchScale : 1.f;
	RadiusNow = RingRadius * Scale;
	SlotSizeNow = SlotSize * Scale;

	const int32 Count = SlotIds.Num();
	HighlightIndex = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const FName Id = SlotIds[i];
		const bool bOwned = !Id.IsNone() && Inv && Inv->HasWeapon(Id);
		SlotOwned.Add(bOwned);
		if (Inv && Inv->GetEquippedId() == Id)
		{
			HighlightIndex = i; // start on the equipped weapon
		}

		// Slot i sits on the circle, clockwise from the top. BP equivalent: sin/cos in a ForLoop.
		const float AngleRad = FMath::DegreesToRadians(360.f * i / Count);
		const FVector2D Pos(FMath::Sin(AngleRad) * RadiusNow, -FMath::Cos(AngleRad) * RadiusNow);

		UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrushColor(bOwned ? SlotColor : EmptySlotColor);
		Border->SetPadding(FMargin(8.f));
		Border->SetHorizontalAlignment(HAlign_Center);
		Border->SetVerticalAlignment(VAlign_Center);

		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Border->SetContent(Box);

		const FHVWeaponEntry* Entry = bOwned && Inv ? Inv->FindEntry(Id) : nullptr;
		if (!bOwned)
		{
			// Empty slot (GTA V style): a dim box with a "+", ready for a weapon you collect later.
			UTextBlock* Plus = MakeText(FontSize + 4, FLinearColor(1.f, 1.f, 1.f, 0.35f), true);
			Plus->SetText(EmptySlotText);
			Box->AddChildToVerticalBox(Plus)->SetHorizontalAlignment(HAlign_Center);
		}
		else if (Entry && !Entry->Icon.IsNull())
		{
			// Optional art. Loaded synchronously: tiny UI textures, and only when the wheel opens.
			if (UTexture2D* Tex = Entry->Icon.LoadSynchronous())
			{
				UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
				Icon->SetBrushFromTexture(Tex, false);
				Icon->SetDesiredSizeOverride(FVector2D(SlotSizeNow.Y * 0.5f, SlotSizeNow.Y * 0.5f));
				UVerticalBoxSlot* IconSlot = Box->AddChildToVerticalBox(Icon);
				IconSlot->SetHorizontalAlignment(HAlign_Center);
			}
		}
		if (bOwned)
		{
			UTextBlock* Name = MakeText(FontSize - 2, FLinearColor::White, true);
			Name->SetText(Entry && !Entry->DisplayName.IsEmpty() ? Entry->DisplayName : FText::FromName(Id));
			Box->AddChildToVerticalBox(Name)->SetHorizontalAlignment(HAlign_Center);

			const FText Ammo = Inv ? Inv->GetAmmoText(Id) : FText::GetEmpty(); // GTA IV puts the ammo under the slot
			if (!Ammo.IsEmpty())
			{
				UTextBlock* AmmoText = MakeText(FontSize - 4, FLinearColor(0.85f, 0.85f, 0.85f), false);
				AmmoText->SetText(Ammo);
				Box->AddChildToVerticalBox(AmmoText)->SetHorizontalAlignment(HAlign_Center);
			}
		}

		UCanvasPanelSlot* CanvasSlot = SlotLayer->AddChildToCanvas(Border);
		CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CanvasSlot->SetPosition(Pos);
		CanvasSlot->SetSize(SlotSizeNow);

		SlotBorders.Add(Border);
	}
	SetHighlight(HighlightIndex);
}

void UHVWeaponWheelWidget::SetHighlight(int32 Index)
{
	HighlightIndex = SlotIds.IsValidIndex(Index) ? Index : 0;
	for (int32 i = 0; i < SlotBorders.Num(); ++i)
	{
		const bool bOwned = SlotOwned.IsValidIndex(i) && SlotOwned[i];
		FLinearColor Color = bOwned ? SlotColor : EmptySlotColor;
		if (i == HighlightIndex)
		{
			Color = bOwned ? SlotHighlightColor : EmptySlotColor + FLinearColor(0.15f, 0.15f, 0.15f, 0.2f); // empty: only a faint lift
		}
		SlotBorders[i]->SetBrushColor(Color);
	}
	// Centre text of the highlighted weapon.
	const FName Id = GetHighlightedId();
	const FHVWeaponEntry* Entry = Inv ? Inv->FindEntry(Id) : nullptr;
	if (CenterName)
	{
		CenterName->SetText(Entry && !Entry->DisplayName.IsEmpty() ? Entry->DisplayName : (Id.IsNone() ? EmptySlotText : FText::FromName(Id)));
	}
	if (CenterAmmo)
	{
		CenterAmmo->SetText(Inv ? Inv->GetAmmoText(Id) : FText::GetEmpty());
	}
	OnHighlightChanged(Id);
}

void UHVWeaponWheelWidget::UpdateHighlightFromCursor()
{
	const int32 Count = SlotIds.Num();
	if (Count == 0 || Cursor.Size() < DeadZone)
	{
		return; // inside the dead zone: keep the current highlight
	}
	// Angle clockwise from the top, 0..360. BP equivalent: "Atan2 (Degrees)" then wrap.
	float Angle = FMath::RadiansToDegrees(FMath::Atan2(Cursor.X, -Cursor.Y));
	if (Angle < 0.f)
	{
		Angle += 360.f;
	}
	const int32 Index = FMath::RoundToInt(Angle / (360.f / Count)) % Count;
	if (Index != HighlightIndex)
	{
		SetHighlight(Index);
	}
}

void UHVWeaponWheelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bOpen)
	{
		return;
	}
	const APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}
	// Mouse/touch use the real pointer (events above). Only the gamepad right stick is polled here (stick Y is
	// positive UP). After using it, pressing LB again equips the highlighted weapon.
	float StickX = 0.f, StickY = 0.f;
	PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick, StickX, StickY);
	if (FVector2D(StickX, StickY).Size() > 0.4f)
	{
		bStickUsed = true;
		Cursor = FVector2D(StickX, -StickY);
		UpdateHighlightFromCursor();
	}
}

FVector2D UHVWeaponWheelWidget::TouchToCursor(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	FVector2D Offset = (Local - Geometry.GetLocalSize() * 0.5f) / FMath::Max(RadiusNow, 1.f);
	const_cast<UHVWeaponWheelWidget*>(this)->LastRawTouchLength = Offset.Size(); // before clamping: lets a far tap mean "close"
	if (Offset.Size() > 1.f)
	{
		Offset.Normalize();
	}
	return Offset;
}

FReply UHVWeaponWheelWidget::NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (!bOpen)
	{
		return FReply::Unhandled();
	}
	bTouchBegan = true; // a NEW finger went down on the wheel: its lift-off is a real tap
	Cursor = TouchToCursor(InGeometry, InGestureEvent);
	UpdateHighlightFromCursor();
	return FReply::Handled();
}

FReply UHVWeaponWheelWidget::NativeOnTouchMoved(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (!bOpen)
	{
		return FReply::Unhandled();
	}
	Cursor = TouchToCursor(InGeometry, InGestureEvent);
	UpdateHighlightFromCursor();
	return FReply::Handled();
}

FReply UHVWeaponWheelWidget::NativeOnTouchEnded(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	if (!bOpen)
	{
		return FReply::Unhandled();
	}
	if (!bTouchBegan)
	{
		return FReply::Handled(); // lift-off of the finger that opened the wheel: ignore, wheel stays open
	}
	bTouchBegan = false;
	Cursor = TouchToCursor(InGeometry, InGestureEvent);
	UpdateHighlightFromCursor();
	ConfirmPointer(); // lifting the finger on a slot is the tap
	return FReply::Handled();
}
