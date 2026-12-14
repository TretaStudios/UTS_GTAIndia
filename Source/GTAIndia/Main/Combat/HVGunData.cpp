#include "Combat/HVGunData.h"

bool UHVGunDataAsset::IsModeAllowed(EHVFireMode Mode) const
{
	switch (Mode)
	{
	case EHVFireMode::Single: return bAllowSingle;
	case EHVFireMode::Auto: return bAllowAuto;
	case EHVFireMode::Burst: return bAllowBurst;
	}
	return false;
}

FHVWeaponState UHVGunDataAsset::MakeStartState() const
{
	FHVWeaponState State;
	State.AmmoInMag = MagazineSize;
	State.AmmoReserve = FMath::Min(StartReserve, MaxReserve);
	State.FireMode = IsModeAllowed(DefaultFireMode) ? DefaultFireMode
		: (bAllowSingle ? EHVFireMode::Single : (bAllowAuto ? EHVFireMode::Auto : EHVFireMode::Burst));
	return State;
}
