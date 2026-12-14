// Editor-only: adds a "Dev Menu" entry to the Level Editor's main menu bar, right after "Help".
//   Dev Menu > Enable Dev Menu (toggle)        - master switch, saved to DefaultGame.ini (affects packaged builds)
//            > Show DEV button (touch)         - the small on-screen button
//            > Toggle Key > Home / F1 / ...    - keyboard key (default Home)
//            > Open Dev Menu Settings...       - Project Settings page (any key, gamepad key)
//            > Toggle Dev Menu in running game - opens/closes it in the current Play session
// Compiled only in editor builds (WITH_EDITOR); the game module calls Register/Unregister at startup/shutdown.
// BP equivalent: an Editor Utility that extends the menu bar.

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
namespace HVDevMenuEditorMenu
{
	void Register();
	void Unregister();
}
#endif
