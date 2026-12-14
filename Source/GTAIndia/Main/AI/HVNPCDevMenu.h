// "AI" tab of the dev menu: spawn/remove optimised ALS test NPCs in front of the player, set their weapon pose,
// and make them wander on the NavMesh - a stress test to measure how many NPCs the phone holds at 30 fps.
// BP equivalent: a debug Blueprint Function Library called from the player controller.

#pragma once

#include "CoreMinimal.h"

class AHVPlayerController;

namespace HVNPCDevMenu
{
	/** Adds the AI tab rows (owner = the controller; removed with RemoveEntriesFor(controller)). */
	void Register(AHVPlayerController* Controller);
}
