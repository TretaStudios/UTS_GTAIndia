// Player controller: keeps ALS's input handling (movement, camera, jump, sprint, crouch, aim) and adds our own
// input mapping context on top for game actions. M1 adds the debug appearance keys; later modules add attack,
// interact, reload.
// BP equivalent: a Player Controller Blueprint (BP_HVPlayerController is the Blueprint child; it keeps ALS's
// input mapping contexts and camera manager settings).

#pragma once

#include "CoreMinimal.h"
#include "Character/ALSPlayerController.h"
#include "AI/HVNPCCharacter.h" // EHVNPCCombatStyle (dev menu test NPCs)
#include "HVPlayerController.generated.h"

class UHVDevMenuWidget;
class UHVEndScreenWidget;
class UHVHUDWidget;
class UHVMissionPassedWidget;
class UHVSubtitleWidget;
class UHVTouchControlsWidget;
class UHVWeaponWheelWidget;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UCLASS()
class GTAINDIA_API AHVPlayerController : public AALSPlayerController
{
	GENERATED_BODY()

public:
	/** Uses a plain PlayerCameraManager: the player has its own SpringArm camera (no ALS camera). */
	AHVPlayerController();

	/** Our game actions. Added with higher priority than ALS's context (ALS uses priority 1). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input")
	TObjectPtr<UInputMappingContext> HVInputMappingContext = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input")
	int32 HVInputPriority = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input|Debug")
	TObjectPtr<UInputAction> CycleShirtAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input|Debug")
	TObjectPtr<UInputAction> CycleHeadgearAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input|Debug")
	TObjectPtr<UInputAction> ToggleFaceCoverAction = nullptr;

	// --- Mission (Phase 1): input + C++ widgets ---

	/** IA_Interact: talk / advance dialogue (E, gamepad bottom face button). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input|Mission")
	TObjectPtr<UInputAction> InteractAction = nullptr;

	/** IA_Punch: melee combo (left mouse, gamepad right face button). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Input|Mission")
	TObjectPtr<UInputAction> PunchAction = nullptr;

	// --- Weapon wheel (hold to open, aim, release to equip) ---

	/** IA_WeaponWheel: press Tab / gamepad left shoulder to open; press again (or X / Esc) to close. Release does nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	TObjectPtr<UInputAction> WeaponWheelAction = nullptr;

	/** Leave empty for the C++ wheel; or a Widget Blueprint child to restyle it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	TSubclassOf<UHVWeaponWheelWidget> WeaponWheelClass;

	/** World speed while the wheel is open (GTA-style slow motion). 1 = no slow motion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float WheelTimeDilation = 0.1f;

	/** The camera stops turning while the wheel is open (the mouse / stick aims the wheel instead). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|WeaponWheel")
	bool bFreezeLookInWheel = true;

	/**
	 * bTouchMode false: held-key style (Tab / LB), direction from mouse or stick. true: touch, the wheel takes taps.
	 * Does nothing while dead, in dialogue, or after the mission failed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|WeaponWheel")
	void OpenWeaponWheel(bool bTouchMode = false);

	/** bApply true: equip the highlighted weapon. false: cancel (keeps the current one). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|WeaponWheel")
	void CloseWeaponWheel(bool bApply);

	/** Touch WEAPON button: opens the wheel; it stays open until a slot is tapped or X / Esc closes it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|WeaponWheel")
	void ToggleWeaponWheelTouch();

	UFUNCTION(BlueprintPure, Category = "Hafta|WeaponWheel")
	bool IsWeaponWheelOpen() const;

	/** Leave empty to use the C++ widgets as they are; set a Widget Blueprint child later to restyle each one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Mission")
	TSubclassOf<UHVHUDWidget> HUDClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Mission")
	TSubclassOf<UHVSubtitleWidget> SubtitleClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Mission")
	TSubclassOf<UHVEndScreenWidget> EndScreenClass;

	/** Wanted block (eye + "Police ko pata hai") inside the HUD. Empty = C++ UHVWantedWidget. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|UI")
	TSubclassOf<class UHVWantedWidget> WantedWidgetClass;

	/** Full-screen black MISSION PASSED / transition card. Empty = the C++ UHVMissionPassedWidget. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Mission")
	TSubclassOf<class UHVMissionPassedWidget> MissionPassedClass;

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	UHVMissionPassedWidget* GetMissionPassedWidget() const { return MissionPassedWidget; }

	/**
	 * Story lock (MISSION PASSED card, mission transition): move + look input ignored, and the character refuses fire /
	 * punch / aim / jump / interact (the touch buttons call the character directly, so the controller alone isn't enough).
	 * The touch HUD hides while locked. BP equivalent: "Set Ignore Move/Look Input" + a bool on the character.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void SetStoryLock(bool bLock);

	UFUNCTION(BlueprintPure, Category = "Hafta|Mission")
	bool IsStoryLocked() const { return bStoryLocked; }

	/** FINISH prompt up / down: maps F, V, gamepad Y to the finisher and shows the touch FinishButton (if any). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void SetFinisherInputActive(bool bActive);

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	UHVHUDWidget* GetHUDWidget() const { return HUDWidget; }

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	UHVSubtitleWidget* GetSubtitleWidget() const { return SubtitleWidget; }

	UFUNCTION(BlueprintPure, Category = "Hafta|UI")
	UHVEndScreenWidget* GetEndScreenWidget() const { return EndScreenWidget; }

	/**
	 * true: show the mouse cursor and allow UI clicks (dialogue, end screen). false: back to game-only input.
	 * Counted, so a dialogue and the end screen can overlap safely. Touch devices don't need the cursor.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission")
	void SetMissionUIMode(bool bUIMode);

	// --- Dev menu (works in every build, Shipping included) ---
	// Enable/disable, key (default Home), gamepad key and DEV button come from UHVDevMenuSettings
	// (editor menu bar > Dev Menu, or Project Settings > Game > Hafta Dev Menu).

	/** Leave empty to use the C++ widget as is; or set a Blueprint child to restyle it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|DevMenu")
	TSubclassOf<UHVDevMenuWidget> DevMenuClass;

	UFUNCTION(BlueprintCallable, Category = "Hafta|DevMenu")
	void ToggleDevMenu();

	/** Re-reads UHVDevMenuSettings: creates/removes the menu, shows/hides the DEV button, rebinds the keys. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|DevMenu")
	void ApplyDevMenuSettings();

	// --- Touch HUD (replaces the Touch Interface Setup / TIS virtual joysticks) ---

	/** Use our UMG touch HUD. When on, the old Touch Interface asset is switched off. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Touch")
	bool bUseTouchControls = true;

	/** Also show it on PC (PIE testing; the project maps mouse to touch). Phones always show it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Touch")
	bool bShowTouchControlsOnDesktop = true;

	/** The HUD Widget Blueprint (WBP_HVTouchControls). Empty = the C++ default layout. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Touch")
	TSubclassOf<UHVTouchControlsWidget> TouchControlsClass;

	UFUNCTION(BlueprintPure, Category = "Hafta|Touch")
	UHVTouchControlsWidget* GetTouchControls() const { return TouchControls; }

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void SetTouchControlsVisible(bool bVisible);

	/** Stops the engine creating the TIS virtual joysticks while our touch HUD is in use. */
	virtual void CreateTouchInterface() override;

	// --- Dev menu AI tab: test NPCs (see AI/HVNPCDevMenu) ---

	/** NPC Blueprint the AI tab spawns (BP_NPC). Empty = the bare C++ class (no mesh). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|DevMenu")
	TSubclassOf<class AHVNPCCharacter> TestNPCClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|DevMenu")
	EHVNPCCombatStyle TestNPCStyle = EHVNPCCombatStyle::Pistol;

	FTimerHandle TestNPCWanderTimer;

	UFUNCTION(BlueprintPure, Category = "Hafta|DevMenu")
	UHVDevMenuWidget* GetDevMenu() const { return DevMenu; }

	// --- Haptics (phone vibration / gamepad rumble) ---

	/** DA_Haptics: the curve, scale and rate limit per event. Passed to HapticsComponent at BeginPlay. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Hafta|Haptics")
	TObjectPtr<class UHVHapticsData> HapticsData = nullptr;

	/** Listens to the possessed pawn (shots, hits, death) and plays the vibration. BP equivalent: an Actor Component. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Haptics")
	TObjectPtr<class UHVHapticsComponent> HapticsComponent = nullptr;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* NewPawn) override;
	virtual void OnUnPossess() override;
	virtual void SetupInputComponent() override;

private:
	void AddHVMappingContext();
	void CreateDevMenu();
	void RegisterSystemDevTab();
	void BindDevMenuKeys(bool bEnable);
	void EnsureTouchControls();
	void EnsureMissionWidgets();
	void OnInteractInput(const FInputActionValue& Value);
	void OnPunchInput(const FInputActionValue& Value);
	void OnPunchReleased(const FInputActionValue& Value);
	void OnReloadInput(const FInputActionValue& Value);
	void OnFireModeInput(const FInputActionValue& Value);
	void OnShoulderSwapInput(const FInputActionValue& Value);
	void AddGunMappingContext();
	void ApplyCameraLimits();
	void OnWeaponWheelPressed(const FInputActionValue& Value);
	void OnWheelClosePressed(const FInputActionValue& Value);
	void OnFinisherInput(const FInputActionValue& Value);

	UPROPERTY(Transient) TObjectPtr<UInputAction> FinisherAction = nullptr;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> FinisherContext = nullptr;

	/** Gun keys are created at runtime (no asset): R reload, B fire mode; gamepad D-pad left / right. BP equivalent: Input Actions. */
	UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction = nullptr;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireModeAction = nullptr;
	/** Z: swap camera shoulder (runtime, no asset). */
	UPROPERTY(Transient) TObjectPtr<UInputAction> ShoulderSwapAction = nullptr;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> GunContext = nullptr;

	UPROPERTY(Transient) TObjectPtr<UInputAction> WheelCloseAction = nullptr;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> WheelContext = nullptr;

	UPROPERTY(Transient) TObjectPtr<UHVWeaponWheelWidget> WeaponWheelWidget = nullptr;
	bool bWheelOpen = false;
	bool bWheelWasLookIgnored = false;
	float WheelPrevDilation = 1.f;

	UPROPERTY(Transient) TObjectPtr<UHVHUDWidget> HUDWidget = nullptr;
	UPROPERTY(Transient) TObjectPtr<UHVSubtitleWidget> SubtitleWidget = nullptr;
	UPROPERTY(Transient) TObjectPtr<UHVEndScreenWidget> EndScreenWidget = nullptr;
	UPROPERTY(Transient) TObjectPtr<UHVMissionPassedWidget> MissionPassedWidget = nullptr;
	bool bStoryLocked = false;
	bool bTouchWasVisibleBeforeLock = true;
	int32 MissionUIRefs = 0;
	bool bCursorWasVisible = false;

	UPROPERTY(Transient)
	TObjectPtr<UHVTouchControlsWidget> TouchControls = nullptr;
	void OnToggleDevMenuInput(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UHVDevMenuWidget> DevMenu = nullptr;

	/** Created at runtime (no asset) so the key can come from settings. BP equivalent: Input Action / Mapping Context assets. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DevMenuAction = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DevMenuContext = nullptr;

	bool bSystemTabRegistered = false;

	float DevTimeDilation = 1.f;

	void OnCycleShirt(const FInputActionValue& Value);
	void OnCycleHeadgear(const FInputActionValue& Value);
	void OnToggleFaceCover(const FInputActionValue& Value);
};
