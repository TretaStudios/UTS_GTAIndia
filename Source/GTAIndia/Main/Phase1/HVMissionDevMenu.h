// "Mission" tab of the dev menu: current step, jump to a step, post any mission event, +money, force the shopkeeper
// to surrender, give the pistol, fail the mission.
// BP equivalent: a debug Blueprint Function Library called from the player controller.

#pragma once

#include "CoreMinimal.h"

class AHVPlayerController;

namespace HVMissionDevMenu
{
	/** Adds the Mission tab rows (owner = the controller; removed with RemoveEntriesFor(controller)). */
	void Register(AHVPlayerController* Controller);
}
