#include "Combat/HVMeleeData.h"

#include "Combat/HVCameraShakes.h"

UHVMeleeDataAsset::UHVMeleeDataAsset()
{
	// Sensible defaults so a new asset already shakes; override in the asset. BP equivalent: Class Defaults.
	AttackShake = UHVCameraShake_Light::StaticClass();
	HitShake = UHVCameraShake_Medium::StaticClass();
	DamageShake = UHVCameraShake_Heavy::StaticClass();
}
