// Project-wide dev menu settings, saved to Config/DefaultGame.ini so they also apply to packaged builds
// (Development AND Shipping). Edit them from the editor's "Dev Menu" menu (after Help) or
// Project Settings > Game > Hafta Dev Menu.
// BP equivalent: a "Developer Settings" Blueprint-less config object (like Project Settings pages).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "Engine/DataTable.h"
#include "HVDevMenuSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Hafta Dev Menu"))
class GTAINDIA_API UHVDevMenuSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UHVDevMenuSettings();

	/** Master switch. Off = no dev menu, no DEV button, no key - in every build. Untick for a public release. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Dev Menu")
	bool bDevMenuEnabled = true;

	/** Keyboard key that opens/closes the dev menu. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Dev Menu")
	FKey ToggleKey;

	/** Gamepad / touch-interface key that opens/closes the dev menu (a TIS button can send it). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Dev Menu")
	FKey ToggleGamepadKey;

	/** The small on-screen DEV button (needed on phones without a keyboard). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Dev Menu")
	bool bShowDevButton = true;

	/** DataTable (row struct HVDevMapRow) listing the maps shown in the dev menu "Maps" tab.
	 *  NOTE: each map must also be in Project Settings > Packaging > List of maps to include, or it won't open on the phone. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Dev Menu|Maps", meta = (RequiredAssetDataTags = "RowStructure=/Script/GTAIndia.HVDevMapRow"))
	TSoftObjectPtr<UDataTable> MapTable;

	/** Saves to Config/DefaultGame.ini (the checked-in file packaged builds read). */
	void SaveToDefaultConfig();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
