#include "Gangwar/HVGangTuning.h"

#include "Core/HVGameMode.h"
#include "Engine/World.h"

const UHVGangTuning* UHVGangTuning::Get(const UWorld* World)
{
	// BP equivalent: "Get Game Mode" -> Cast -> Gang Tuning (Is Valid? else the class defaults).
	const AHVGameMode* GameMode = World ? World->GetAuthGameMode<AHVGameMode>() : nullptr;
	if (GameMode && GameMode->GangTuning)
	{
		return GameMode->GangTuning;
	}
	return GetDefault<UHVGangTuning>();
}
