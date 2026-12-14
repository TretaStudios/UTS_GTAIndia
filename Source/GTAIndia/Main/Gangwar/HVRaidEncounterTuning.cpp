#include "Gangwar/HVRaidEncounterTuning.h"

#include "Core/HVGameMode.h"
#include "Engine/World.h"

const UHVRaidEncounterTuning* UHVRaidEncounterTuning::Get(const UWorld* World)
{
	// BP equivalent: "Get Game Mode" -> Cast -> Raid Encounter Tuning (Is Valid? else the class defaults).
	const AHVGameMode* GameMode = World ? World->GetAuthGameMode<AHVGameMode>() : nullptr;
	if (GameMode && GameMode->RaidEncounterTuning)
	{
		return GameMode->RaidEncounterTuning;
	}
	return GetDefault<UHVRaidEncounterTuning>();
}
