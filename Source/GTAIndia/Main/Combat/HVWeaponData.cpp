#include "Combat/HVWeaponData.h"

int32 UHVWeaponDataAsset::IndexOf(FName Id) const
{
	return Weapons.IndexOfByPredicate([Id](const FHVWeaponEntry& Entry) { return Entry.Id == Id; });
}

const FHVWeaponEntry* UHVWeaponDataAsset::Find(FName Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Weapons[Index] : nullptr;
}
