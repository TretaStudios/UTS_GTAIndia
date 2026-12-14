// Wearable headgear as a Data Asset: add a row (id + mesh + offset) and it shows up in the tea-stall / dev-menu
// cycle and in police descriptions - no code change. The player's BP points at one set (DA_Headgear).
// BP equivalent: a Data Asset Blueprint holding an array of structs.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HVHeadgearSet.generated.h"

class UStaticMesh;

USTRUCT(BlueprintType)
struct FHVHeadgearItem
{
	GENERATED_BODY()

	/** Unique name, used by police memory ("Helmet", "Cap", ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Headgear")
	FName Id;

	/** Shown in menus / the police description. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Headgear")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Headgear")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Relative to the head bone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Headgear")
	FTransform Offset;
};

UCLASS(BlueprintType)
class GTAINDIA_API UHVHeadgearSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Headgear")
	TArray<FHVHeadgearItem> Items;

	const FHVHeadgearItem* Find(FName Id) const
	{
		return Id.IsNone() ? nullptr : Items.FindByPredicate([Id](const FHVHeadgearItem& Item) { return Item.Id == Id; });
	}
};
