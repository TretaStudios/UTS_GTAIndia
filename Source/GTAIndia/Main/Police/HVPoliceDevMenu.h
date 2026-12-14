// "Police" tab of the dev menu: report / profile / heat / wanted state, each cop's state + strikes, witness states,
// force a report, clear it, silence the runner, push the cop into a state, bribe now, ignore-player, sight cones,
// and the checkpoint (save now / load / clear).
// BP equivalent: a debug Blueprint Function Library called from the player controller.

#pragma once

#include "CoreMinimal.h"

class AHVPlayerController;

namespace HVPoliceDevMenu
{
	/** Adds the Police tab rows (owner = the controller; removed with RemoveEntriesFor(controller)). */
	void Register(AHVPlayerController* Controller);
}
