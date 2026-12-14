// Player-facing settings that are saved on the device (GameUserSettings.ini), so they survive restarts.
// BP equivalent: a "Save Game" object with a few variables, or the Game User Settings. Read them anywhere with
// UHVPlayerSettings::Get(); a future Settings screen only has to call the Set... functions below.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/HVPlayerDefaultsSettings.h" // EHVAimDotMode + the project defaults page
#include "HVPlayerSettings.generated.h"

/** How the AIM button works. */
UENUM(BlueprintType)
enum class EHVAimInputMode : uint8
{
	Hold,   // aim only while the button is held (mouse right / touch AIM)
	Toggle  // tap once to aim, tap again to stop
};

/** When aim assist (snap / friction / magnet) is on. Append-only. */
UENUM(BlueprintType)
enum class EHVAimAssistMode : uint8
{
	Auto, // on while the last look input came from touch, off for mouse / gamepad
	On,
	Off
};

UCLASS(Config = GameUserSettings)
class GTAINDIA_API UHVPlayerSettings : public UObject
{
	GENERATED_BODY()

public:
	/** Hold = aim while pressed. Toggle = press to start, press again to stop. Applies to touch, mouse and gamepad. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Hafta|Settings")
	EHVAimInputMode AimInputMode = EHVAimInputMode::Toggle;

	/**
	 * When the aim dot shows. The WEAPON decides if it has a dot (DA_Weapon_* -> Crosshair Type); this decides when.
	 * The player's own choice. UseProjectDefault = not chosen yet: the default is edited in the editor at
	 * Project Settings > Game > Hafta Player Defaults. Read it with GetEffectiveAimDotMode().
	 * BP equivalent: an enum variable in a Save Game, with "use default" as the first entry.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Hafta|Settings")
	EHVAimDotMode AimDotMode = EHVAimDotMode::UseProjectDefault;

	/** The mode to actually use: the player's choice, else the project default (never UseProjectDefault). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Settings")
	EHVAimDotMode GetEffectiveAimDotMode() const
	{
		if (AimDotMode != EHVAimDotMode::UseProjectDefault)
		{
			return AimDotMode;
		}
		const EHVAimDotMode Def = GetDefault<UHVPlayerDefaultsSettings>()->AimDotMode;
		return Def == EHVAimDotMode::UseProjectDefault ? EHVAimDotMode::OnlyWhileAiming : Def;
	}

	/** Aim assist: Auto = on for touch look, off for mouse. See UHVAimAssistComponent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Hafta|Settings")
	EHVAimAssistMode AimAssistMode = EHVAimAssistMode::Auto;

	/** Changes the aim assist mode and saves it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Settings")
	void SetAimAssistMode(EHVAimAssistMode NewMode)
	{
		AimAssistMode = NewMode;
		SaveConfig();
	}

	/** The one shared settings object (its class default object). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Settings")
	static UHVPlayerSettings* Get() { return GetMutableDefault<UHVPlayerSettings>(); }

	/** Changes the aim mode and saves it. Call this from a settings screen button. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Settings")
	void SetAimInputMode(EHVAimInputMode NewMode)
	{
		AimInputMode = NewMode;
		SaveConfig();
	}

	/** Changes when the aim dot shows and saves it. Call this from a settings screen button. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Settings")
	void SetAimDotMode(EHVAimDotMode NewMode)
	{
		AimDotMode = NewMode;
		SaveConfig();
	}

	// --- Vibration (phone) / rumble (gamepad). Applied by UHVHapticsComponent::ApplySettings on the controller. ---

	/** Off = no vibration at all (the controller's bForceFeedbackEnabled). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Hafta|Settings")
	bool bVibrationEnabled = true;

	/**
	 * 0..1, multiplies every vibration (the controller's ForceFeedbackScale). Phones without amplitude control only
	 * know on / off, so on those any value above 0 feels the same.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category = "Hafta|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VibrationStrength = 1.f;

	/** Turns vibration on / off and saves it. Then call UHVHapticsComponent::ApplySettings. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Settings")
	void SetVibrationEnabled(bool bEnabled)
	{
		bVibrationEnabled = bEnabled;
		SaveConfig();
	}

	/** Sets the vibration strength (clamped 0..1) and saves it. Then call UHVHapticsComponent::ApplySettings. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Settings")
	void SetVibrationStrength(float NewStrength)
	{
		VibrationStrength = FMath::Clamp(NewStrength, 0.f, 1.f);
		SaveConfig();
	}
};
