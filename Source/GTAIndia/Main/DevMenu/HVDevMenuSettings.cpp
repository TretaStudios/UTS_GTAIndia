#include "DevMenu/HVDevMenuSettings.h"

UHVDevMenuSettings::UHVDevMenuSettings()
{
	ToggleKey = EKeys::Home;
	ToggleGamepadKey = EKeys::Gamepad_Special_Right;
}

void UHVDevMenuSettings::SaveToDefaultConfig()
{
#if WITH_EDITOR
	TryUpdateDefaultConfigFile(); // writes Config/DefaultGame.ini
#else
	SaveConfig();
#endif
}
