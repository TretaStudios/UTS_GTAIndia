// Weapon list as a Data Asset (DA_Weapons): one row per weapon the game knows about. Row ORDER = wheel order
// (row 0 is Fists, the always-owned default). Numbers and names are tuned here, no C++ needed.
// BP equivalent: a Data Asset Blueprint holding an array of structs (or a DataTable of weapon rows).
// The art is optional: no Icon = the wheel just shows the name. Drop a texture in later.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Library/ALSCharacterEnumLibrary.h" // EALSOverlayState (the ALS upper-body pose)
#include "HVWeaponData.generated.h"

class UHVGunDataAsset;
class UHVMeleeDataAsset;
class UTexture2D;

/** Weapon ids as FNames, so C++ and data agree without magic strings scattered around. BP equivalent: Name constants. */
namespace HVWeaponIds
{
	inline FName Fists() { return FName(TEXT("Fists")); }
	inline FName Pistol() { return FName(TEXT("Pistol")); }
}

UENUM(BlueprintType)
enum class EHVWeaponKind : uint8
{
	Melee,  // fists, bat... the attack button runs the combo in UHVCombatComponent
	Ranged  // pistol...: the attack button fires (M3 hooks UHVInventoryComponent::OnPrimaryAction)
};

USTRUCT(BlueprintType)
struct FHVWeaponEntry
{
	GENERATED_BODY()

	/** Unique id: "Fists", "Pistol", ... Used by pickups, the dev menu and save data. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FName Id = NAME_None;

	/** Name shown in the middle of the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	FText DisplayName;

	/** Optional slot art (soft pointer, loaded when the wheel opens). Empty = text only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	EHVWeaponKind Kind = EHVWeaponKind::Melee;

	/** ALS upper-body pose while this weapon is equipped (Default = fists, PistolOneHanded = pistol). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	EALSOverlayState OverlayState = EALSOverlayState::Default;

	/** Melee only: combo data used while equipped. Empty = keep the character's own (DA_Melee_Player for fists). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UHVMeleeDataAsset> MeleeData = nullptr;

	/** Ranged only: rounds per magazine. Shown under the slot as "mag / reserve". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	int32 MagazineSize = 12;

	/** Ranged only: spare rounds given when the weapon is first collected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon", meta = (ClampMin = "0"))
	int32 StartReserveAmmo = 60;

	/** true = the wheel shows no ammo line (fists). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	bool bHideAmmo = false;

	/**
	 * Ranged only (M3): the gun's full stats (DA_Weapon_Pistol). When set, mag size, reserve, overlay pose, weapon
	 * actor and pickup come from it and the MagazineSize / StartReserveAmmo / OverlayState fields above are ignored.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TObjectPtr<UHVGunDataAsset> GunData = nullptr;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVWeaponDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All weapons, in wheel order. Keep Fists first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Weapon")
	TArray<FHVWeaponEntry> Weapons;

	/** Row index of an id, or INDEX_NONE. */
	int32 IndexOf(FName Id) const;

	const FHVWeaponEntry* Find(FName Id) const;
};
