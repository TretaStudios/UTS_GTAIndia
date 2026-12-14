#include "UI/HVTouchControlsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/ALSBaseCharacter.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Combat/HVInventoryComponent.h"
#include "Core/HVPlayerController.h"
#include "Cover/HVPlayerCoverComponent.h"
#include "Player/HVAimAssistComponent.h"
#include "Player/HVInteractionComponent.h"
#include "Player/HVPlayerCharacter.h"
#include "Styling/CoreStyle.h"
#include "UI/HVTouchButton.h"
#include "UI/HVTouchLookArea.h"
#include "UI/HVVirtualJoystick.h"

TSharedRef<SWidget> UHVTouchControlsWidget::RebuildWidget()
{
	// Empty Widget Blueprint (or the bare C++ class) -> default layout. A designed WBP keeps its own layout.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	return Super::RebuildWidget();
}

void UHVTouchControlsWidget::BuildDefaultLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TouchRoot"));
	WidgetTree->RootWidget = Root;

	// Look area first, so buttons drawn later sit on top of it. Right ~55% of the screen.
	LookArea = WidgetTree->ConstructWidget<UHVTouchLookArea>(UHVTouchLookArea::StaticClass(), TEXT("LookArea"));
	UCanvasPanelSlot* LookSlot = Root->AddChildToCanvas(LookArea);
	LookSlot->SetAnchors(FAnchors(0.45f, 0.f, 1.f, 1.f));
	LookSlot->SetOffsets(FMargin(0.f));

	MoveJoystick = WidgetTree->ConstructWidget<UHVVirtualJoystick>(UHVVirtualJoystick::StaticClass(), TEXT("MoveJoystick"));
	UCanvasPanelSlot* StickSlot = Root->AddChildToCanvas(MoveJoystick);
	StickSlot->SetAnchors(FAnchors(0.f, 1.f));
	StickSlot->SetAlignment(FVector2D(0.f, 1.f));
	StickSlot->SetPosition(FVector2D(70.f, -70.f));
	StickSlot->SetSize(FVector2D(280.f, 280.f));

	auto AddButton = [this, Root](const TCHAR* Name, const TCHAR* Label, FVector2D Anchor, FVector2D Position, FVector2D Size) -> UButton*
	{
		UHVTouchButton* Button = WidgetTree->ConstructWidget<UHVTouchButton>(UHVTouchButton::StaticClass(), Name);
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(FText::FromString(Label));
		Text->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 20));
		Text->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
		Text->SetJustification(ETextJustify::Center);
		Button->SetContent(Text);
		UCanvasPanelSlot* ButtonSlot = Root->AddChildToCanvas(Button);
		ButtonSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		ButtonSlot->SetAlignment(Anchor);
		ButtonSlot->SetPosition(Position);
		ButtonSlot->SetSize(Size);
		return Button;
	};

	// Bottom-right action cluster.
	JumpButton = AddButton(TEXT("JumpButton"), TEXT("JUMP"), FVector2D(1.f, 1.f), FVector2D(-60.f, -70.f), FVector2D(150.f, 150.f));
	CrouchButton = AddButton(TEXT("CrouchButton"), TEXT("CROUCH"), FVector2D(1.f, 1.f), FVector2D(-230.f, -60.f), FVector2D(130.f, 100.f));
	SprintButton = AddButton(TEXT("SprintButton"), TEXT("SPRINT"), FVector2D(1.f, 1.f), FVector2D(-60.f, -240.f), FVector2D(150.f, 90.f));
	AimButton = AddButton(TEXT("AimButton"), TEXT("AIM"), FVector2D(1.f, 1.f), FVector2D(-230.f, -180.f), FVector2D(130.f, 100.f));

	// Right edge, middle: debug appearance buttons (police-memory testing).
	ShirtButton = AddButton(TEXT("ShirtButton"), TEXT("SHIRT"), FVector2D(1.f, 0.5f), FVector2D(-20.f, -110.f), FVector2D(120.f, 64.f));
	HeadgearButton = AddButton(TEXT("HeadgearButton"), TEXT("HELMET"), FVector2D(1.f, 0.5f), FVector2D(-20.f, -36.f), FVector2D(120.f, 64.f));
	FaceCoverButton = AddButton(TEXT("FaceCoverButton"), TEXT("GAMCHHA"), FVector2D(1.f, 0.5f), FVector2D(-20.f, 38.f), FVector2D(120.f, 64.f));

	// Mission buttons, left of the crouch/aim column. Interact only shows when something is in reach.
	PunchButton = AddButton(TEXT("PunchButton"), TEXT("PUNCH"), FVector2D(1.f, 1.f), FVector2D(-400.f, -70.f), FVector2D(130.f, 130.f));
	InteractButton = AddButton(TEXT("InteractButton"), TEXT("TALK"), FVector2D(1.f, 1.f), FVector2D(-400.f, -220.f), FVector2D(130.f, 100.f));

	// Weapon wheel button: top-right, under the money text.
	WeaponButton = AddButton(TEXT("WeaponButton"), TEXT("WEAPON"), FVector2D(1.f, 0.f), FVector2D(-20.f, 110.f), FVector2D(120.f, 64.f));

	// Gun buttons (only visible with a gun): FIRE takes PUNCH's place, RELOAD above AIM, MODE right edge under GAMCHHA.
	FireButton = AddButton(TEXT("FireButton"), TEXT("FIRE"), FVector2D(1.f, 1.f), FVector2D(-400.f, -70.f), FVector2D(130.f, 130.f));
	ReloadButton = AddButton(TEXT("ReloadButton"), TEXT("RELOAD"), FVector2D(1.f, 1.f), FVector2D(-230.f, -300.f), FVector2D(130.f, 90.f));
	ModeButton = AddButton(TEXT("ModeButton"), TEXT("MODE"), FVector2D(1.f, 0.5f), FVector2D(-20.f, 112.f), FVector2D(120.f, 64.f));
	ShoulderButton = AddButton(TEXT("ShoulderButton"), TEXT("SWAP"), FVector2D(1.f, 0.5f), FVector2D(-20.f, 186.f), FVector2D(120.f, 64.f));
	// COVER: above SPRINT, always on screen (dimmed when no cover is near).
	CoverButton = AddButton(TEXT("CoverButton"), TEXT("COVER"), FVector2D(1.f, 1.f), FVector2D(-60.f, -350.f), FVector2D(150.f, 90.f));
}

void UHVTouchControlsWidget::HandleShoulderPressed()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->SwapShoulder(); }
}

void UHVTouchControlsWidget::HandleFirePressed()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->Punch(); } // gun equipped: starts firing (hold = auto)
}

void UHVTouchControlsWidget::HandleFireReleased()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->ReleaseAttack(); }
}

void UHVTouchControlsWidget::HandleReloadPressed()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->ReloadWeapon(); }
}

void UHVTouchControlsWidget::HandleModePressed()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->CycleFireMode(); }
}

void UHVTouchControlsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// Empty screen areas must let touches through to whatever is underneath. BP equivalent: "Self Hit Test Invisible".
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (WidgetTree && WidgetTree->RootWidget)
	{
		WidgetTree->RootWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	BindButtons();

	const ESlateVisibility AppearanceVisibility = bShowAppearanceButtons ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	for (UButton* Button : { ShirtButton.Get(), HeadgearButton.Get(), FaceCoverButton.Get() })
	{
		if (Button)
		{
			Button->SetVisibility(AppearanceVisibility);
		}
	}
}

void UHVTouchControlsWidget::BindButtons()
{
	// AddUniqueDynamic: safe if NativeConstruct runs again after the widget is re-added to the viewport.
	if (JumpButton)
	{
		JumpButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleJumpPressed);
		JumpButton->OnReleased.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleJumpReleased);
	}
	if (CrouchButton)
	{
		CrouchButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleCrouchPressed);
	}
	if (SprintButton)
	{
		SprintButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleSprintPressed);
		SprintButton->OnReleased.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleSprintReleased);
	}
	if (AimButton)
	{
		AimButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleAimPressed);
		AimButton->OnReleased.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleAimReleased);
	}
	if (ShirtButton)
	{
		ShirtButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleShirtPressed);
	}
	if (HeadgearButton)
	{
		HeadgearButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleHeadgearPressed);
	}
	if (FaceCoverButton)
	{
		FaceCoverButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleFaceCoverPressed);
	}
	if (InteractButton)
	{
		InteractButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleInteractPressed);
		InteractButton->SetVisibility(ESlateVisibility::Collapsed); // contextual: NativeTick shows it
	}
	if (FinishButton)
	{
		FinishButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleFinishPressed);
		FinishButton->SetVisibility(ESlateVisibility::Collapsed); // shown only while the FINISH prompt is up
	}
	if (PunchButton)
	{
		PunchButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandlePunchPressed);
	}
	if (WeaponButton)
	{
		WeaponButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleWeaponPressed);
	}
	if (FireButton)
	{
		FireButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleFirePressed);
		FireButton->OnReleased.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleFireReleased);
		FireButton->SetVisibility(ESlateVisibility::Collapsed); // NativeTick shows it with a gun
	}
	if (ReloadButton)
	{
		ReloadButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleReloadPressed);
		ReloadButton->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ModeButton)
	{
		ModeButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleModePressed);
		ModeButton->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ShoulderButton)
	{
		ShoulderButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleShoulderPressed);
		//ShoulderButton->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CoverButton)
	{
		CoverButton->OnPressed.AddUniqueDynamic(this, &UHVTouchControlsWidget::HandleCoverPressed);
		CoverButtonState = -1; // NativeTick sets dim / lit
	}
}

void UHVTouchControlsWidget::PressCover()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer())
	{
		HVPlayer->PlayerCoverComponent->PressCover();
	}
}

void UHVTouchControlsWidget::OnCoverButtonStateChanged_Implementation(bool bAvailable, bool bInCover)
{
}

void UHVTouchControlsWidget::UpdateCoverButton()
{
	const AHVPlayerCharacter* HVPlayer = GetHVPlayer();
	const UHVPlayerCoverComponent* Cover = HVPlayer ? HVPlayer->PlayerCoverComponent.Get() : nullptr;
	const bool bInCover = Cover && (Cover->IsInCover() || Cover->IsApproaching());
	const bool bAvailable = Cover && Cover->IsCoverButtonActive();
	const int8 State = bInCover ? 2 : (bAvailable ? 1 : 0);
	if (State == CoverButtonState)
	{
		return;
	}
	CoverButtonState = State;
	if (CoverButton)
	{
		// Never hidden: greyed and not pressable when there is no cover. BP equivalent: "Set Is Enabled" + "Set Render Opacity".
		CoverButton->SetIsEnabled(State != 0);
		CoverButton->SetRenderOpacity(State == 0 ? CoverButtonDimOpacity : 1.f);
		CoverButton->SetColorAndOpacity(State == 2 ? CoverButtonActiveTint : FLinearColor::White);
	}
	OnCoverButtonStateChanged(State != 0, State == 2);
}

AALSBaseCharacter* UHVTouchControlsWidget::GetALSCharacter() const
{
	return Cast<AALSBaseCharacter>(GetOwningPlayerPawn()); // BP equivalent: "Get Owning Player Pawn" + Cast
}

AHVPlayerCharacter* UHVTouchControlsWidget::GetHVPlayer() const
{
	return Cast<AHVPlayerCharacter>(GetOwningPlayerPawn());
}

void UHVTouchControlsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AALSBaseCharacter* Character = GetALSCharacter();
	if (!Character)
	{
		return;
	}

	// Contextual Interact button: visible only while the interaction scanner has a target.
	{
		const AHVPlayerCharacter* HVPlayer = GetHVPlayer();
		const bool bCanInteract = HVPlayer && HVPlayer->InteractionComponent && HVPlayer->InteractionComponent->GetFocus() != nullptr;
		if (bCanInteract != bInteractShown)
		{
			bInteractShown = bCanInteract;
			OnInteractAvailabilityChanged(bCanInteract); // BP hook (custom buttons / animations)
		}
		if (InteractButton)
		{
			const ESlateVisibility Wanted = bCanInteract ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
			if (InteractButton->GetVisibility() != Wanted)
			{
				InteractButton->SetVisibility(Wanted);
			}
		}
	}

	{
		const AHVPlayerCharacter* HVPlayer = GetHVPlayer();
		const bool bGunNow = HVPlayer && HVPlayer->InventoryComponent && HVPlayer->InventoryComponent->IsGunEquipped();
		if (bGunNow != bGunShown)
		{
			bGunShown = bGunNow;
			OnGunModeChanged(bGunNow); // BP hook
		}
	}

	// Gun buttons: FIRE / RELOAD / MODE show only while a gun is in hand; FIRE takes PUNCH's place (if FIRE exists).
	// AIM joins them: with fists (the punch state) there is nothing to aim, so the button hides.
	if (FireButton || ReloadButton || ModeButton || ShoulderButton || AimButton)
	{
		const bool bGun = bGunShown;
		const ESlateVisibility GunVis = bGun ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
		/*for (UButton* Button : { FireButton.Get(), ReloadButton.Get(), ModeButton.Get(), ShoulderButton.Get(), AimButton.Get() })*/
		for (UButton* Button : { FireButton.Get(), ReloadButton.Get(), ModeButton.Get(), AimButton.Get() })
		{
			if (Button && Button->GetVisibility() != GunVis)
			{
				Button->SetVisibility(GunVis);
			}
		}
		if (PunchButton && FireButton)
		{
			const ESlateVisibility PunchVis = bGun ? ESlateVisibility::Collapsed : ESlateVisibility::Visible;
			if (PunchButton->GetVisibility() != PunchVis)
			{
				PunchButton->SetVisibility(PunchVis);
			}
		}
	}

	UpdateCoverButton();

	// FINISH pulse on the PUNCH button while the finisher window is open.
	if (bPunchIsFinish && PunchButton && FinishPunchPulseSpeed > 0.f)
	{
		FinishPulseClock += InDeltaTime;
		const float S = 1.f + 0.08f * FMath::Sin(FinishPulseClock * FinishPunchPulseSpeed);
		PunchButton->SetRenderScale(FVector2D(S, S));
	}

	// Movement: same calls ALS's own input makes, every frame while the stick is held.
	if (MoveJoystick)
	{
		const FVector2D Stick = MoveJoystick->GetValue();
		const bool bMoving = !Stick.IsNearlyZero();
		if (bMoving)
		{
			Character->ForwardMovementAction(Stick.Y);
			Character->RightMovementAction(Stick.X);
		}
		else if (bWasMoving && bStopSprintOnRelease && bSprinting)
		{
			SetSprinting(false);
		}
		bWasMoving = bMoving;
	}

	// Look: drag pixels -> ALS camera input. Screen Y grows downwards, so dragging up looks up.
	if (LookArea)
	{
		const FVector2D Drag = LookArea->ConsumeDelta();
		if (!Drag.IsNearlyZero())
		{
			// Tell the aim assist this look came from a finger (Auto mode: touch = assist on). Mouse never passes here.
			UHVAimAssistComponent* Assist = Cast<AHVPlayerCharacter>(Character) ? Cast<AHVPlayerCharacter>(Character)->AimAssistComponent.Get() : nullptr;
			if (Assist) { Assist->SetTouchLookContext(true); }
			Character->CameraRightAction(Drag.X * LookSensitivity);
			Character->CameraUpAction(-Drag.Y * LookSensitivity * (bInvertLookY ? -1.f : 1.f));
			if (Assist) { Assist->SetTouchLookContext(false); }
		}
	}
}

void UHVTouchControlsWidget::PressJump()
{
	if (AALSBaseCharacter* Character = GetALSCharacter()) { Character->JumpAction(true); }
}

void UHVTouchControlsWidget::ReleaseJump()
{
	if (AALSBaseCharacter* Character = GetALSCharacter()) { Character->JumpAction(false); }
}

void UHVTouchControlsWidget::ToggleCrouch()
{
	if (AALSBaseCharacter* Character = GetALSCharacter()) { Character->StanceAction(); }
}

void UHVTouchControlsWidget::SetSprinting(bool bSprint)
{
	bSprinting = bSprint;
	if (AALSBaseCharacter* Character = GetALSCharacter()) { Character->SprintAction(bSprint); }
}

void UHVTouchControlsWidget::HandleSprintPressed()
{
	if (bSprintIsToggle)
	{
		ToggleSprint();
	}
	else
	{
		SetSprinting(true);
	}
}

void UHVTouchControlsWidget::HandleSprintReleased()
{
	if (!bSprintIsToggle)
	{
		SetSprinting(false);
	}
}

void UHVTouchControlsWidget::SetAiming(bool bAim)
{
	if (AALSBaseCharacter* Character = GetALSCharacter()) { Character->AimAction(bAim); }
}

void UHVTouchControlsWidget::PressFinisher()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->PressFinisher(); }
}

void UHVTouchControlsWidget::SetFinisherAvailable(bool bAvailable)
{
	if (FinishButton)
	{
		FinishButton->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	// PUNCH becomes FINISH: the player keeps tapping the same button, so the next tap is the finisher.
	// (AHVPlayerCharacter::Punch starts the finisher while the window is open.) BP equivalent: Set Text + Set Background Color.
	if (PunchButton)
	{
		UTextBlock* Label = Cast<UTextBlock>(PunchButton->GetContent());
		if (!bPunchLookSaved)
		{
			PunchSavedTint = PunchButton->GetBackgroundColor();
			if (Label) { PunchSavedLabel = Label->GetText(); }
			bPunchLookSaved = true;
		}
		if (Label) { Label->SetText(bAvailable ? FinishPunchLabel : PunchSavedLabel); }
		PunchButton->SetBackgroundColor(bAvailable ? FinishPunchTint : PunchSavedTint);
		PunchButton->SetRenderScale(FVector2D(1.f, 1.f));
	}
	bPunchIsFinish = bAvailable;
	FinishPulseClock = 0.f;
	OnFinisherAvailabilityChanged(bAvailable);
}

void UHVTouchControlsWidget::PressInteract()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->InteractionComponent->TryInteract(); }
}

void UHVTouchControlsWidget::PressPunch()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->Punch(); }
}

void UHVTouchControlsWidget::PressWeaponWheel()
{
	if (AHVPlayerController* PC = Cast<AHVPlayerController>(GetOwningPlayer())) { PC->ToggleWeaponWheelTouch(); }
}

void UHVTouchControlsWidget::CycleShirt()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->CycleShirtColor(); }
}

void UHVTouchControlsWidget::CycleHeadgear()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->CycleHeadgear(); }
}

void UHVTouchControlsWidget::ToggleFaceCover()
{
	if (AHVPlayerCharacter* HVPlayer = GetHVPlayer()) { HVPlayer->ToggleFaceCover(); }
}
