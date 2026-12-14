// Project-wide DEFAULTS for the player settings, edited in the editor: Project Settings > Game > Hafta Player Defaults.
// Saved to Config/DefaultGame.ini, so packaged builds use them too. A player's own choice (UHVPlayerSettings, saved on
// the device) overrides these unless it is left on "Use Project Default".
// BP equivalent: a "Developer Settings" object (like Project Settings pages) holding default values.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "HVPlayerDefaultsSettings.generated.h"

/** When the white aim dot shows (only for guns whose data asset has CrosshairType = Dot). */
UENUM(BlueprintType)
enum class EHVAimDotMode : uint8
{
	UseProjectDefault, // player has not chosen: use Project Settings > Hafta Player Defaults
	WhileGunHeld,      // whenever a gun is in hand
	OnlyWhileAiming    // GTA V style: only while AIM is held
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Hafta Player Defaults"))
class GTAINDIA_API UHVPlayerDefaultsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Default for "when the aim dot shows". Must be WhileGunHeld or OnlyWhileAiming (not UseProjectDefault). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Aim Dot")
	EHVAimDotMode AimDotMode = EHVAimDotMode::OnlyWhileAiming;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
