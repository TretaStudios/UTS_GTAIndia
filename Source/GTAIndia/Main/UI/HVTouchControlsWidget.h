// Player touch HUD (replaces the old Touch Interface Setup asset): move joystick, drag-to-look area and buttons.
// It talks to the ALS character directly (same functions ALS's own input calls), so no key emulation is needed.
//
// Editing it (WBP_HVTouchControls in Content/Main/UI): it's a normal Widget Blueprint. Move/resize/restyle anything
// in the Designer. The C++ finds widgets by NAME, all optional:
//   MoveJoystick (HVVirtualJoystick) | LookArea (HVTouchLookArea)
//   JumpButton | CrouchButton | SprintButton | AimButton | ShirtButton | HeadgearButton | FaceCoverButton
//   | InteractButton (contextual: only visible when something can be talked to) | PunchButton   (any Button)
// Delete a button to drop that action; add your own Button and call the BlueprintCallable actions below from its
// events for new actions. If the Widget Blueprint is empty, a default layout is built in C++.
// BP equivalent: a HUD Widget Blueprint whose button events call the character's input events.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HVTouchControlsWidget.generated.h"

class UButton;
class UHVTouchLookArea;
class UHVVirtualJoystick;
class AALSBaseCharacter;
class AHVPlayerCharacter;

UCLASS()
class GTAINDIA_API UHVTouchControlsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// --- Actions (call these from your own buttons in the Widget Blueprint) ---

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void PressJump();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void ReleaseJump();

	/** Stand <-> crouch (ALS: a quick double tap rolls). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void ToggleCrouch();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void SetSprinting(bool bSprint);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void ToggleSprint() { SetSprinting(!bSprinting); }

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void SetAiming(bool bAim);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void CycleShirt();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void CycleHeadgear();

	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void ToggleFaceCover();

	/** Interact / talk (also advances dialogue). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void PressInteract();

	/** Punch: starts / chains the melee combo. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void PressPunch();

	/** FINISH: starts the cinematic finisher while its prompt is up (the prompt over the enemy is tappable too). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void PressFinisher();

	/** Called by the controller when the FINISH prompt opens / closes: shows FinishButton (if the layout has one). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void SetFinisherAvailable(bool bAvailable);

	/** BP hook: FINISH became available / went away (e.g. flash the PUNCH button instead). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnFinisherAvailabilityChanged(bool bAvailable);

	/** WEAPON button: opens the weapon wheel (tap a slot to equip, tap the middle to cancel). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void PressWeaponWheel();

	UFUNCTION(BlueprintPure, Category = "Hafta|Touch")
	bool IsSprinting() const { return bSprinting; }

	// --- Blueprint hooks (BP: override the event; the C++ already shows/hides the named buttons) ---

	/** Something can be talked to / interacted with (the TALK button shows). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnInteractAvailabilityChanged(bool bAvailable);

	/** A gun was equipped (true) or put away (false): FIRE/RELOAD/MODE replace PUNCH. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|UI")
	void OnGunModeChanged(bool bGunEquipped);

	// --- Tuning (Details panel of the Widget Blueprint) ---

	/** Camera degrees-ish per screen pixel dragged. Raise on high-DPI phones if turning feels slow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	float LookSensitivity = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	bool bInvertLookY = false;

	/** true: tap Sprint to toggle; false: hold to sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	bool bSprintIsToggle = true;

	/** Stop sprinting automatically when the joystick is let go. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	bool bStopSprintOnRelease = true;

	/** Show the debug appearance buttons (shirt/headgear/gamchha). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	bool bShowAppearanceButtons = true;

	// --- Optional designer widgets (matched by name) ---

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UHVVirtualJoystick> MoveJoystick = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UHVTouchLookArea> LookArea = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> JumpButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CrouchButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SprintButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> AimButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ShirtButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> HeadgearButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> FaceCoverButton = nullptr;

	/** Shown only while something can be interacted with (contextual). Add it with add_mission_touch_buttons.py. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> InteractButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> PunchButton = nullptr;

	/** Optional: shown only while the FINISH prompt is up. Not required (the prompt over the enemy is tappable). */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> FinishButton = nullptr;

	/** Gun buttons (add them with add_gun_touch_buttons.py). Shown only while a gun is equipped; FIRE replaces PUNCH. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> FireButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ReloadButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ModeButton = nullptr;

	/** SWAP: camera to the other shoulder. Shown only with a gun. Add it with add_shoulder_touch_button.py. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ShoulderButton = nullptr;

	/** Opens the weapon wheel. Add it with add_weapon_wheel_touch_button.py. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> WeaponButton = nullptr;

	/** COVER (Cover v2): always shown; greyed + disabled until a cover point is in reach, lit in cover.
	 *  Add it with add_cover_touch_button.py. */
	UPROPERTY(BlueprintReadOnly, Category = "Hafta|Touch", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CoverButton = nullptr;

	/** While the finisher window is open, PUNCH turns into FINISH (same button, so the 3rd tap is the finisher). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	FText FinishPunchLabel = FText::FromString(TEXT("FINISH"));

	/** PUNCH button colour while it is the FINISH button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	FLinearColor FinishPunchTint = FLinearColor(1.f, 0.35f, 0.1f, 1.f);

	/** Pulse speed of the FINISH button (0 = no pulse). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch", meta = (ClampMin = "0"))
	float FinishPunchPulseSpeed = 8.f;

	/** COVER button opacity while no cover is in reach (it stays on screen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch", meta = (ClampMin = "0", ClampMax = "1"))
	float CoverButtonDimOpacity = 0.35f;

	/** COVER button tint while in cover (or running to it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Touch")
	FLinearColor CoverButtonActiveTint = FLinearColor(1.f, 0.8f, 0.2f, 1.f);

	/** BP hook: the COVER button changed state (bAvailable = cover in reach, bInCover = in cover or running to it). */
	UFUNCTION(BlueprintNativeEvent, Category = "Hafta|Touch")
	void OnCoverButtonStateChanged(bool bAvailable, bool bInCover);

	/** Same as tapping COVER. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Touch")
	void PressCover();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildDefaultLayout();
	void BindButtons();

	// PUNCH <-> FINISH swap. The original label / colour are remembered so they come back exactly.
	bool bPunchIsFinish = false;
	bool bPunchLookSaved = false;
	FText PunchSavedLabel;
	FLinearColor PunchSavedTint = FLinearColor::White;
	float FinishPulseClock = 0.f;
	AALSBaseCharacter* GetALSCharacter() const;
	AHVPlayerCharacter* GetHVPlayer() const;

	// Dynamic delegates need UFUNCTIONs. BP equivalent: the button "On Pressed"/"On Released" events.
	UFUNCTION() void HandleJumpPressed() { PressJump(); }
	UFUNCTION() void HandleJumpReleased() { ReleaseJump(); }
	UFUNCTION() void HandleCrouchPressed() { ToggleCrouch(); }
	UFUNCTION() void HandleSprintPressed();
	UFUNCTION() void HandleSprintReleased();
	UFUNCTION() void HandleAimPressed() { SetAiming(true); }
	UFUNCTION() void HandleAimReleased() { SetAiming(false); }
	UFUNCTION() void HandleShirtPressed() { CycleShirt(); }
	UFUNCTION() void HandleHeadgearPressed() { CycleHeadgear(); }
	UFUNCTION() void HandleFaceCoverPressed() { ToggleFaceCover(); }
	UFUNCTION() void HandleInteractPressed() { PressInteract(); }
	UFUNCTION() void HandlePunchPressed() { PressPunch(); }
	UFUNCTION() void HandleFinishPressed() { PressFinisher(); }
	UFUNCTION() void HandleWeaponPressed() { PressWeaponWheel(); }
	UFUNCTION() void HandleFirePressed();
	UFUNCTION() void HandleFireReleased();
	UFUNCTION() void HandleReloadPressed();
	UFUNCTION() void HandleModePressed();
	UFUNCTION() void HandleShoulderPressed();
	UFUNCTION() void HandleCoverPressed() { PressCover(); }
	void UpdateCoverButton();

	bool bSprinting = false;
	int8 CoverButtonState = -1; // 0 = dim, 1 = available, 2 = in cover (only touch the widget when it changes)
	bool bWasMoving = false;
	bool bInteractShown = false;
	bool bGunShown = false;
};
