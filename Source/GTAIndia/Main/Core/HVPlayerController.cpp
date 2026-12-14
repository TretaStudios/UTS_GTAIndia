#include "Core/HVPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "DevMenu/HVDevMenuSettings.h"
#include "DevMenu/HVDevMenuSubsystem.h"
#include "DevMenu/HVDevMenuWidget.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Player/HVPlayerCharacter.h"
#include "Player/HVCameraRigComponent.h"
#include "Player/HVHapticsComponent.h"
#include "Core/HVPlayerSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/HVCombatComponent.h"
#include "Combat/HVHealthComponent.h"
#include "Combat/HVInventoryComponent.h"
#include "Core/HVMissionSubsystem.h"
#include "Phase1/HVDialogueSubsystem.h"
#include "UI/HVWeaponWheelWidget.h"
#include "UI/HVTouchControlsWidget.h"
#include "AI/HVNPCDevMenu.h"
#include "Cover/HVCoverDevMenu.h"
#include "Phase1/HVMissionDevMenu.h"
#include "Police/HVPoliceDevMenu.h"
#include "UI/HVWantedWidget.h"
#include "Player/HVInteractionComponent.h"
#include "UI/HVEndScreenWidget.h"
#include "UI/HVHUDWidget.h"
#include "UI/HVMissionPassedWidget.h"
#include "UI/HVSubtitleWidget.h"

AHVPlayerController::AHVPlayerController()
{
	// The ALS camera manager is replaced by the player's own SpringArm camera. A plain manager just asks the view target
	// (the player) for its camera component. BP equivalent: Class Defaults -> Player Camera Manager Class.
	// NOTE: BP_HVPlayerController stores its own value; setup_camera_assets.py sets it to PlayerCameraManager too.
	PlayerCameraManagerClass = APlayerCameraManager::StaticClass();

	// BP equivalent: "Add Component" (HVHaptics) in the Components panel.
	HapticsComponent = CreateDefaultSubobject<UHVHapticsComponent>(TEXT("HapticsComponent"));
}

void AHVPlayerController::ApplyCameraLimits()
{
	const AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn());
	const UHVCameraProfileSet* Set = (HVPlayer && HVPlayer->CameraRig) ? HVPlayer->CameraRig->GetProfileSet() : nullptr;
	if (PlayerCameraManager)
	{
		// Look up / down limits. BP equivalent: "Set View Pitch Min/Max" on the camera manager.
		PlayerCameraManager->ViewPitchMin = Set ? Set->PitchMin : -70.f;
		PlayerCameraManager->ViewPitchMax = Set ? Set->PitchMax : 60.f;
	}
}

void AHVPlayerController::OnShoulderSwapInput(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->SwapShoulder();
	}
}

void AHVPlayerController::BeginPlay()
{
	if (HapticsComponent)
	{
		// Before Super: the component's own BeginPlay (run by Super) then applies the vibration settings.
		HapticsComponent->HapticsData = HapticsData;
	}
	Super::BeginPlay();
	if (HapticsComponent)
	{
		HapticsComponent->BindToPawn(GetPawn()); // the pawn may already be possessed before BeginPlay
	}
	ApplyDevMenuSettings();
	EnsureTouchControls();
	EnsureMissionWidgets();
}

void AHVPlayerController::EnsureMissionWidgets()
{
	if (!IsLocalController() || !GetLocalPlayer() || HUDWidget)
	{
		return;
	}
	// BP equivalent: "Create Widget" + "Add to Viewport" with a Z-order. HUD under the touch controls (10), then the
	// subtitle box and the end screen above them, all below the dev menu (50).
	TSubclassOf<UHVHUDWidget> HUDType = HUDClass ? HUDClass : TSubclassOf<UHVHUDWidget>(UHVHUDWidget::StaticClass());
	HUDWidget = CreateWidget<UHVHUDWidget>(this, HUDType);
	if (HUDWidget)
	{
		if (WantedWidgetClass)
		{
			HUDWidget->WantedWidgetClass = WantedWidgetClass; // before AddToViewport: the HUD builds its layout then
		}
		HUDWidget->AddToViewport(5);
	}
	TSubclassOf<UHVSubtitleWidget> SubtitleType = SubtitleClass ? SubtitleClass : TSubclassOf<UHVSubtitleWidget>(UHVSubtitleWidget::StaticClass());
	SubtitleWidget = CreateWidget<UHVSubtitleWidget>(this, SubtitleType);
	if (SubtitleWidget)
	{
		SubtitleWidget->AddToViewport(20);
	}
	// Weapon wheel: above the HUD (5) and touch controls (10), below the subtitles (20). Hidden until opened.
	TSubclassOf<UHVWeaponWheelWidget> WheelType = WeaponWheelClass ? WeaponWheelClass : TSubclassOf<UHVWeaponWheelWidget>(UHVWeaponWheelWidget::StaticClass());
	WeaponWheelWidget = CreateWidget<UHVWeaponWheelWidget>(this, WheelType);
	if (WeaponWheelWidget)
	{
		WeaponWheelWidget->AddToViewport(15);
	}
	TSubclassOf<UHVEndScreenWidget> EndType = EndScreenClass ? EndScreenClass : TSubclassOf<UHVEndScreenWidget>(UHVEndScreenWidget::StaticClass());
	EndScreenWidget = CreateWidget<UHVEndScreenWidget>(this, EndType);
	if (EndScreenWidget)
	{
		EndScreenWidget->AddToViewport(30);
	}
	// MISSION PASSED / transition card: above everything but the dev menu (50). Collapsed until played.
	TSubclassOf<UHVMissionPassedWidget> CardType = MissionPassedClass ? MissionPassedClass : TSubclassOf<UHVMissionPassedWidget>(UHVMissionPassedWidget::StaticClass());
	MissionPassedWidget = CreateWidget<UHVMissionPassedWidget>(this, CardType);
	if (MissionPassedWidget)
	{
		MissionPassedWidget->AddToViewport(40);
	}
}

void AHVPlayerController::SetStoryLock(bool bLock)
{
	if (bStoryLocked == bLock)
	{
		return;
	}
	bStoryLocked = bLock;
	if (bLock)
	{
		CloseWeaponWheel(false);
	}
	// Engine counters: every "true" must be paired with a "false" (the bool above guarantees that).
	SetIgnoreMoveInput(bLock);
	SetIgnoreLookInput(bLock);
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->SetStoryLocked(bLock);
	}
	// Touch HUD hidden while locked; afterwards back to how it was (the dev menu can hide it on purpose).
	if (TouchControls)
	{
		if (bLock)
		{
			bTouchWasVisibleBeforeLock = TouchControls->IsVisible();
			SetTouchControlsVisible(false);
		}
		else
		{
			SetTouchControlsVisible(bTouchWasVisibleBeforeLock);
		}
	}
}

void AHVPlayerController::SetMissionUIMode(bool bUIMode)
{
	if (bUIMode)
	{
		if (MissionUIRefs++ == 0)
		{
			bCursorWasVisible = bShowMouseCursor;
			SetShowMouseCursor(true);
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			SetInputMode(Mode);
		}
	}
	else if (MissionUIRefs > 0 && --MissionUIRefs == 0)
	{
		SetShowMouseCursor(bCursorWasVisible);
		if (!bCursorWasVisible)
		{
			SetInputMode(FInputModeGameOnly());
		}
	}
}

void AHVPlayerController::OnInteractInput(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->InteractionComponent->TryInteract();
	}
}

void AHVPlayerController::OnPunchInput(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->Punch(); // attack button: fists -> combo, gun -> starts firing (hold = auto)
	}
}

void AHVPlayerController::OnPunchReleased(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->ReleaseAttack(); // stops auto / burst fire
	}
}

void AHVPlayerController::OnReloadInput(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->ReloadWeapon();
	}
}

void AHVPlayerController::OnFireModeInput(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->CycleFireMode();
	}
}

void AHVPlayerController::AddGunMappingContext()
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!Subsystem || !ReloadAction || !FireModeAction || !ShoulderSwapAction)
	{
		return;
	}
	if (!GunContext)
	{
		GunContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Gun_Runtime"));
		GunContext->MapKey(ReloadAction, EKeys::R);
		GunContext->MapKey(ReloadAction, EKeys::Gamepad_DPad_Left);
		GunContext->MapKey(FireModeAction, EKeys::B);
		GunContext->MapKey(FireModeAction, EKeys::Gamepad_DPad_Right);
		GunContext->MapKey(ShoulderSwapAction, EKeys::Z);
	}
	FModifyContextOptions Options;
	Options.bForceImmediately = 1;
	Subsystem->AddMappingContext(GunContext, 3, Options); // above ALS (1) and IMC_HV (2)
}

void AHVPlayerController::OnFinisherInput(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->PressFinisher();
	}
}

void AHVPlayerController::SetFinisherInputActive(bool bActive)
{
	// Runtime mapping context, only while the FINISH prompt is up. Priority 4 > IMC_HV (2): F (normally Interact) and
	// gamepad Y (dev shirt cycle) mean FINISH for those 1.5 s, because the action consumes the key.
	// BP equivalent: "Add Mapping Context" / "Remove Mapping Context" on the Enhanced Input subsystem.
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (Subsystem && FinisherAction)
	{
		if (!FinisherContext)
		{
			FinisherContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Finisher_Runtime"));
			FinisherContext->MapKey(FinisherAction, EKeys::F);
			FinisherContext->MapKey(FinisherAction, EKeys::V);
			FinisherContext->MapKey(FinisherAction, EKeys::Gamepad_FaceButton_Top);
		}
		FModifyContextOptions Options;
		Options.bForceImmediately = 1;
		if (bActive)
		{
			Subsystem->AddMappingContext(FinisherContext, 4, Options);
		}
		else
		{
			Subsystem->RemoveMappingContext(FinisherContext, Options);
		}
	}
	if (TouchControls)
	{
		TouchControls->SetFinisherAvailable(bActive); // optional FinishButton in the touch HUD
	}
}

bool AHVPlayerController::IsWeaponWheelOpen() const
{
	return bWheelOpen;
}

void AHVPlayerController::OpenWeaponWheel(bool bTouchMode)
{
	AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn());
	UWorld* World = GetWorld();
	if (bWheelOpen || bStoryLocked || !HVPlayer || !World || !WeaponWheelWidget || HVPlayer->HealthComponent->IsDead() || HVPlayer->IsInputLocked())
	{
		return;
	}
	// Same guards as punching: not during dialogue, not after the mission failed.
	const UHVDialogueSubsystem* Dialogue = World->GetSubsystem<UHVDialogueSubsystem>();
	const UHVMissionSubsystem* Mission = World->GetSubsystem<UHVMissionSubsystem>();
	if ((Dialogue && Dialogue->IsDialogueActive()) || (Mission && Mission->IsFailed()))
	{
		return;
	}

	bWheelOpen = true;
	HVPlayer->InventoryComponent->SetWheelOpen(true); // a click while the wheel is open must not punch
	HVPlayer->CombatComponent->CancelAttack();
	WeaponWheelWidget->OpenWheel(HVPlayer->InventoryComponent, bTouchMode);

	// Modal menu: look + move don't fire through it, the mouse cursor shows and UI gets clicks. Undone in Close.
	if (bFreezeLookInWheel)
	{
		SetIgnoreLookInput(true); // BP equivalent: "Set Ignore Look Input"
		bWheelWasLookIgnored = true;
	}
	SetIgnoreMoveInput(true);
	SetMissionUIMode(true); // cursor on + Game-and-UI input mode (counted, so it can't leak)
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		// Esc / gamepad B close the wheel while it is open (a runtime mapping context, removed again on close).
		if (!WheelContext && WheelCloseAction)
		{
			WheelContext = NewObject<UInputMappingContext>(this, TEXT("IMC_WeaponWheel_Runtime"));
			WheelContext->MapKey(WheelCloseAction, EKeys::Escape);
			WheelContext->MapKey(WheelCloseAction, EKeys::Gamepad_FaceButton_Right);
		}
		if (WheelContext)
		{
			FModifyContextOptions Options;
			Options.bForceImmediately = 1;
			Input->AddMappingContext(WheelContext, 12, Options);
		}
	}
	WheelPrevDilation = UGameplayStatics::GetGlobalTimeDilation(this);
	UGameplayStatics::SetGlobalTimeDilation(this, WheelTimeDilation); // BP: "Set Global Time Dilation"
}

void AHVPlayerController::CloseWeaponWheel(bool bApply)
{
	if (!bWheelOpen)
	{
		return;
	}
	bWheelOpen = false;
	UGameplayStatics::SetGlobalTimeDilation(this, WheelPrevDilation);
	if (bWheelWasLookIgnored)
	{
		SetIgnoreLookInput(false);
		bWheelWasLookIgnored = false;
	}
	SetIgnoreMoveInput(false);
	SetMissionUIMode(false); // cursor + input mode back to normal
	if (WheelContext)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Input->RemoveMappingContext(WheelContext);
		}
	}

	FName Picked = NAME_None;
	if (WeaponWheelWidget)
	{
		Picked = WeaponWheelWidget->GetHighlightedId();
		WeaponWheelWidget->CloseWheel();
	}
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->InventoryComponent->SetWheelOpen(false);
		if (bApply && !Picked.IsNone() && !HVPlayer->HealthComponent->IsDead())
		{
			HVPlayer->InventoryComponent->Equip(Picked);
		}
	}
}

void AHVPlayerController::ToggleWeaponWheelTouch()
{
	if (!bWheelOpen)
	{
		OpenWeaponWheel(true);
	}
	/*if (!bWheelOpen)
	{
		CloseWeaponWheel(false);
	}
	else
	{
		OpenWeaponWheel(true);
	}*/
}

void AHVPlayerController::OnWeaponWheelPressed(const FInputActionValue& Value)
{
	// Tab / LB is a toggle; releasing the key does nothing. Pressing again closes (gamepad: equips if the stick
	// aimed at a weapon, otherwise just closes).
	if (bWheelOpen)
	{
		CloseWeaponWheel(WeaponWheelWidget && WeaponWheelWidget->WasStickUsed());
	}
	else
	{
		OpenWeaponWheel(false);
	}
}

void AHVPlayerController::OnWheelClosePressed(const FInputActionValue& Value)
{
	CloseWeaponWheel(false);
}

void AHVPlayerController::CreateTouchInterface()
{
	if (bUseTouchControls)
	{
		ActivateTouchInterface(nullptr); // our UMG HUD replaces the TIS virtual joysticks
		return;
	}
	Super::CreateTouchInterface();
}

void AHVPlayerController::EnsureTouchControls()
{
	if (!bUseTouchControls || TouchControls || !IsLocalController() || !GetLocalPlayer())
	{
		return;
	}
	const bool bTouchDevice = FPlatformMisc::SupportsTouchInput();
	if (!bTouchDevice && !bShowTouchControlsOnDesktop)
	{
		return;
	}
	ActivateTouchInterface(nullptr);
	// BP equivalent: "Create Widget" (WBP_HVTouchControls) + "Add to Viewport" (below the dev menu, which uses 50).
	TSubclassOf<UHVTouchControlsWidget> WidgetClass = TouchControlsClass ? TouchControlsClass : TSubclassOf<UHVTouchControlsWidget>(UHVTouchControlsWidget::StaticClass());
	TouchControls = CreateWidget<UHVTouchControlsWidget>(this, WidgetClass);
	if (TouchControls)
	{
		TouchControls->AddToViewport(10);
	}
}

void AHVPlayerController::SetTouchControlsVisible(bool bVisible)
{
	if (TouchControls)
	{
		TouchControls->SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void AHVPlayerController::ApplyDevMenuSettings()
{
	if (!IsLocalController())
	{
		return;
	}
	const UHVDevMenuSettings* Settings = GetDefault<UHVDevMenuSettings>(); // BP equivalent: "Get Class Defaults"
	if (Settings->bDevMenuEnabled)
	{
		if (!DevMenu)
		{
			CreateDevMenu();
		}
		if (!bSystemTabRegistered)
		{
			RegisterSystemDevTab();
			HVNPCDevMenu::Register(this); // "AI" tab: test NPC stress test
			HVMissionDevMenu::Register(this); // "Mission" tab: jump steps, post events, money, pistol
			HVPoliceDevMenu::Register(this); // "Police" tab: report, profile, cop state, witnesses, checkpoint
			HVCoverDevMenu::Register(this); // "Cover" tab: draw points, search budget, player cover test
			bSystemTabRegistered = true;
		}
		if (DevMenu)
		{
			DevMenu->SetDevButtonVisible(Settings->bShowDevButton);
		}
		BindDevMenuKeys(true);
	}
	else
	{
		if (DevMenu)
		{
			DevMenu->RemoveFromParent(); // BP equivalent: "Remove from Parent"
			DevMenu = nullptr;
		}
		if (bSystemTabRegistered)
		{
			if (UHVDevMenuSubsystem* Menu = GetWorld()->GetSubsystem<UHVDevMenuSubsystem>())
			{
				Menu->RemoveEntriesFor(this);
			}
			bSystemTabRegistered = false;
		}
		BindDevMenuKeys(false);
	}
}

void AHVPlayerController::BindDevMenuKeys(bool bEnable)
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!Subsystem || !DevMenuAction)
	{
		return;
	}
	if (!DevMenuContext)
	{
		DevMenuContext = NewObject<UInputMappingContext>(this, TEXT("IMC_DevMenu_Runtime"));
	}
	Subsystem->RemoveMappingContext(DevMenuContext);
	if (!bEnable)
	{
		return;
	}
	// Rebuild the key list from settings every time, so a key changed in the editor applies straight away.
	const UHVDevMenuSettings* Settings = GetDefault<UHVDevMenuSettings>();
	DevMenuContext->UnmapAll();
	if (Settings->ToggleKey.IsValid())
	{
		DevMenuContext->MapKey(DevMenuAction, Settings->ToggleKey);
	}
	if (Settings->ToggleGamepadKey.IsValid())
	{
		DevMenuContext->MapKey(DevMenuAction, Settings->ToggleGamepadKey);
	}
	FModifyContextOptions Options;
	Options.bForceImmediately = 1;
	Subsystem->AddMappingContext(DevMenuContext, 10, Options); // above ALS (1) and IMC_HV (2)
}

void AHVPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseWeaponWheel(false); // never leave the world in slow motion
	if (UHVDevMenuSubsystem* Menu = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr)
	{
		Menu->RemoveEntriesFor(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AHVPlayerController::CreateDevMenu()
{
	// BP equivalent: "Create Widget" + "Add to Viewport" (high Z-order so it draws over the HUD and touch sticks).
	TSubclassOf<UHVDevMenuWidget> WidgetClass = DevMenuClass ? DevMenuClass : TSubclassOf<UHVDevMenuWidget>(UHVDevMenuWidget::StaticClass());
	DevMenu = CreateWidget<UHVDevMenuWidget>(this, WidgetClass);
	if (DevMenu)
	{
		DevMenu->AddToViewport(50);
	}
}

void AHVPlayerController::RegisterSystemDevTab()
{
	UHVDevMenuSubsystem* Menu = GetWorld() ? GetWorld()->GetSubsystem<UHVDevMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}
	TWeakObjectPtr<AHVPlayerController> Weak(this);
	const FString Tab = TEXT("System");

	FString Section = TEXT("Performance");
	Menu->AddToggle(this, Tab, Section, TEXT("FPS / ms overlay"),
		[Weak]() { return Weak.IsValid() && Weak->DevMenu && Weak->DevMenu->IsPerfOverlayVisible(); },
		[Weak]()
		{
			if (Weak.IsValid() && Weak->DevMenu)
			{
				Weak->DevMenu->SetPerfOverlayVisible(!Weak->DevMenu->IsPerfOverlayVisible());
			}
		});

	Section = TEXT("Touch controls");
	Menu->AddToggle(this, Tab, Section, TEXT("Touch HUD visible"),
		[Weak]() { return Weak.IsValid() && Weak->TouchControls && Weak->TouchControls->IsVisible(); },
		[Weak]()
		{
			if (Weak.IsValid() && Weak->TouchControls)
			{
				Weak->SetTouchControlsVisible(!Weak->TouchControls->IsVisible());
			}
		});
	Menu->AddCycle(this, Tab, Section, TEXT("Look sensitivity"),
		[Weak]() { return Weak.IsValid() && Weak->TouchControls ? FString::Printf(TEXT("%.2f"), Weak->TouchControls->LookSensitivity) : FString(TEXT("-")); },
		[Weak](int32 Dir)
		{
			if (Weak.IsValid() && Weak->TouchControls)
			{
				Weak->TouchControls->LookSensitivity = FMath::Clamp(Weak->TouchControls->LookSensitivity + 0.05f * Dir, 0.05f, 2.f);
			}
		});
	Menu->AddToggle(this, Tab, Section, TEXT("Sprint is toggle (off = hold)"),
		[Weak]() { return Weak.IsValid() && Weak->TouchControls && Weak->TouchControls->bSprintIsToggle; },
		[Weak]()
		{
			if (Weak.IsValid() && Weak->TouchControls)
			{
				Weak->TouchControls->bSprintIsToggle = !Weak->TouchControls->bSprintIsToggle;
			}
		});

	// Saved to GameUserSettings.ini (UHVPlayerSettings), then pushed onto this controller by the haptics component.
	Section = TEXT("Vibration");
	Menu->AddToggle(this, Tab, Section, TEXT("Vibration"),
		[]() { return UHVPlayerSettings::Get()->bVibrationEnabled; },
		[Weak]()
		{
			UHVPlayerSettings* Settings = UHVPlayerSettings::Get();
			Settings->SetVibrationEnabled(!Settings->bVibrationEnabled);
			if (Weak.IsValid() && Weak->HapticsComponent)
			{
				Weak->HapticsComponent->ApplySettings();
			}
		});
	Menu->AddCycle(this, Tab, Section, TEXT("Strength"),
		[]() { return FString::Printf(TEXT("%d %%"), FMath::RoundToInt(UHVPlayerSettings::Get()->VibrationStrength * 100.f)); },
		[Weak](int32 Dir)
		{
			UHVPlayerSettings* Settings = UHVPlayerSettings::Get();
			// 10 % steps; rounding first keeps the value on the grid (no 0.30000001 drift).
			const int32 Step = FMath::Clamp(FMath::RoundToInt(Settings->VibrationStrength * 10.f) + Dir, 0, 10);
			Settings->SetVibrationStrength(Step / 10.f);
			if (Weak.IsValid() && Weak->HapticsComponent)
			{
				Weak->HapticsComponent->ApplySettings();
				Weak->HapticsComponent->PlayEvent(EHVHapticEvent::MeleeHitTaken); // feel the new strength right away
			}
		});

	Section = TEXT("Time");
	Menu->AddCycle(this, Tab, Section, TEXT("Game speed"),
		[Weak]() { return Weak.IsValid() ? FString::Printf(TEXT("x%.2f"), Weak->DevTimeDilation) : FString(); },
		[Weak](int32 Dir)
		{
			if (!Weak.IsValid())
			{
				return;
			}
			static const float Speeds[] = { 0.1f, 0.25f, 0.5f, 1.f, 2.f };
			int32 Index = 3;
			for (int32 i = 0; i < UE_ARRAY_COUNT(Speeds); ++i)
			{
				if (FMath::IsNearlyEqual(Speeds[i], Weak->DevTimeDilation)) { Index = i; }
			}
			Index = FMath::Clamp(Index + Dir, 0, int32(UE_ARRAY_COUNT(Speeds)) - 1);
			Weak->DevTimeDilation = Speeds[Index];
			UGameplayStatics::SetGlobalTimeDilation(Weak.Get(), Weak->DevTimeDilation); // BP: "Set Global Time Dilation"
		});

	Section = TEXT("Dev menu");
	Menu->AddButton(this, Tab, Section, TEXT("Hide the DEV button (F1 still opens)"), TEXT("Hide"),
		[Weak]() { if (Weak.IsValid() && Weak->DevMenu) { Weak->DevMenu->SetDevButtonVisible(false); } });
}

void AHVPlayerController::ToggleDevMenu()
{
	if (DevMenu)
	{
		DevMenu->ToggleMenu();
	}
}

void AHVPlayerController::OnToggleDevMenuInput(const FInputActionValue& Value)
{
	ToggleDevMenu();
}

void AHVPlayerController::OnPossess(APawn* NewPawn)
{
	Super::OnPossess(NewPawn); // ALS: its mapping context (its camera hookup is skipped: not an ALS camera manager)
	AddHVMappingContext();
	AddGunMappingContext();
	ApplyCameraLimits();
	// Input subsystem/component are guaranteed to exist here (BeginPlay can run before them in PIE spawns).
	ApplyDevMenuSettings();
	EnsureTouchControls();
	EnsureMissionWidgets();
	if (HapticsComponent)
	{
		HapticsComponent->BindToPawn(NewPawn); // respawn / re-possess: listen to the new body
	}
}

void AHVPlayerController::OnUnPossess()
{
	if (HapticsComponent)
	{
		HapticsComponent->BindToPawn(nullptr);
	}
	Super::OnUnPossess();
}

void AHVPlayerController::SetupInputComponent()
{
	// ALS clears ALL bindings in its SetupInputComponent, so ours must be bound after Super.
	Super::SetupInputComponent();

	// BP equivalent: "EnhancedInputAction <Name>" event nodes.
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (CycleShirtAction)
		{
			Input->BindAction(CycleShirtAction, ETriggerEvent::Started, this, &AHVPlayerController::OnCycleShirt);
		}
		if (CycleHeadgearAction)
		{
			Input->BindAction(CycleHeadgearAction, ETriggerEvent::Started, this, &AHVPlayerController::OnCycleHeadgear);
		}
		if (ToggleFaceCoverAction)
		{
			Input->BindAction(ToggleFaceCoverAction, ETriggerEvent::Started, this, &AHVPlayerController::OnToggleFaceCover);
		}
		if (InteractAction)
			{
				Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AHVPlayerController::OnInteractInput);
			}
			if (PunchAction)
			{
				Input->BindAction(PunchAction, ETriggerEvent::Started, this, &AHVPlayerController::OnPunchInput);
				Input->BindAction(PunchAction, ETriggerEvent::Completed, this, &AHVPlayerController::OnPunchReleased);
				Input->BindAction(PunchAction, ETriggerEvent::Canceled, this, &AHVPlayerController::OnPunchReleased);
			}
			// Gun actions: created here (no asset), keys mapped in AddGunMappingContext.
			if (!ReloadAction)
			{
				ReloadAction = NewObject<UInputAction>(this, TEXT("IA_Reload_Runtime"));
			}
			if (!FireModeAction)
			{
				FireModeAction = NewObject<UInputAction>(this, TEXT("IA_FireMode_Runtime"));
			}
			Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &AHVPlayerController::OnReloadInput);
			Input->BindAction(FireModeAction, ETriggerEvent::Started, this, &AHVPlayerController::OnFireModeInput);
			if (!ShoulderSwapAction)
			{
				ShoulderSwapAction = NewObject<UInputAction>(this, TEXT("IA_ShoulderSwap_Runtime"));
			}
			Input->BindAction(ShoulderSwapAction, ETriggerEvent::Started, this, &AHVPlayerController::OnShoulderSwapInput);
			if (WeaponWheelAction)
			{
				// Press = toggle the wheel. Release does nothing.
				Input->BindAction(WeaponWheelAction, ETriggerEvent::Started, this, &AHVPlayerController::OnWeaponWheelPressed);
			}
			// Close action (Esc / gamepad B) is created here, no asset; mapped only while the wheel is open.
			if (!WheelCloseAction)
			{
				WheelCloseAction = NewObject<UInputAction>(this, TEXT("IA_WeaponWheelClose_Runtime"));
			}
			Input->BindAction(WheelCloseAction, ETriggerEvent::Started, this, &AHVPlayerController::OnWheelClosePressed);
			// FINISH (cinematic finisher): runtime action, mapped only while the prompt shows (SetFinisherInputActive).
			if (!FinisherAction)
			{
				FinisherAction = NewObject<UInputAction>(this, TEXT("IA_Finisher_Runtime"));
			}
			Input->BindAction(FinisherAction, ETriggerEvent::Started, this, &AHVPlayerController::OnFinisherInput);
			// Dev menu action is created here (no asset); its keys are mapped from settings in BindDevMenuKeys.
		if (!DevMenuAction)
		{
			DevMenuAction = NewObject<UInputAction>(this, TEXT("IA_DevMenu_Runtime"));
		}
		Input->BindAction(DevMenuAction, ETriggerEvent::Started, this, &AHVPlayerController::OnToggleDevMenuInput);
	}
}

void AHVPlayerController::AddHVMappingContext()
{
	// BP equivalent: Enhanced Input Local Player Subsystem -> "Add Mapping Context".
	if (!HVInputMappingContext)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		FModifyContextOptions Options;
		Options.bForceImmediately = 1;
		Subsystem->AddMappingContext(HVInputMappingContext, HVInputPriority, Options);
	}
}

void AHVPlayerController::OnCycleShirt(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->CycleShirtColor();
	}
}

void AHVPlayerController::OnCycleHeadgear(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->CycleHeadgear();
	}
}

void AHVPlayerController::OnToggleFaceCover(const FInputActionValue& Value)
{
	if (AHVPlayerCharacter* HVPlayer = Cast<AHVPlayerCharacter>(GetPawn()))
	{
		HVPlayer->ToggleFaceCover();
	}
}
