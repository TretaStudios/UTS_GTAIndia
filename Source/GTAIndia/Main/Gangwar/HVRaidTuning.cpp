#include "Gangwar/HVRaidTuning.h"

#include "Core/HVGameMode.h"
#include "Engine/World.h"

const UHVRaidTuning* UHVRaidTuning::Get(const UWorld* World)
{
	// BP equivalent: "Get Game Mode" -> Cast -> Raid Tuning (Is Valid? else the class defaults).
	const AHVGameMode* GameMode = World ? World->GetAuthGameMode<AHVGameMode>() : nullptr;
	if (GameMode && GameMode->RaidTuning)
	{
		return GameMode->RaidTuning;
	}
	return GetDefault<UHVRaidTuning>();
}
