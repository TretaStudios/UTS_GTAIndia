// "Cover" tab of the dev menu: draw cover points (PC only), counts and search budget, and a few test buttons that
// use the real cover code on the player (take the nearest cover, peek / duck, leave, run a search).
// BP equivalent: a debug Blueprint Function Library called from the player controller.

#pragma once

#include "CoreMinimal.h"

class AHVPlayerController;

namespace HVCoverDevMenu
{
	/** Adds the Cover tab rows (owner = the controller; removed with RemoveEntriesFor(controller)). */
	void Register(AHVPlayerController* Controller);
}
