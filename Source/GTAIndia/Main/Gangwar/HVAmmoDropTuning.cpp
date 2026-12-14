#include "Gangwar/HVAmmoDropTuning.h"

#include "Gangwar/HVRaidEncounterTuning.h"

UHVAmmoDropTuning::UHVAmmoDropTuning()
{
	Rules.Add(FHVAmmoDropRule()); // Pistol, 6-12 rounds
	// Language-neutral default (rule 7: any Hinglish wording goes in the asset).
	ToastFormat = FText::FromString(TEXT("+{Rounds} {Weapon}"));
}

const UHVAmmoDropTuning* UHVAmmoDropTuning::Get(const UWorld* World)
{
	// BP equivalent: Get Game Mode -> Raid Encounter Tuning -> Ammo Drops (Is Valid? else the class defaults).
	const UHVRaidEncounterTuning* Raid = UHVRaidEncounterTuning::Get(World);
	if (Raid && Raid->AmmoDrops)
	{
		return Raid->AmmoDrops;
	}
	return GetDefault<UHVAmmoDropTuning>();
}
