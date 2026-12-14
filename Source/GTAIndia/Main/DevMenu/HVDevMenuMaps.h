// Dev menu "Maps" tab: one button per row of the DataTable set in Project Settings > Hafta Dev Menu > Map Table.
// BP equivalent: a row struct + DataTable, and a "ForEach row -> Add button -> Open Level (soft ref)" loop in a manager BP.
// Self-contained: it is a World Subsystem, so no other class needs editing. Works in Shipping.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVDevMenuMaps.generated.h"

USTRUCT(BlueprintType)
struct GTAINDIA_API FHVDevMapRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Button label. Falls back to the map asset name when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hafta|DevMenu")
	FText DisplayName;

	/** The level to open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hafta|DevMenu")
	TSoftObjectPtr<UWorld> Map;

	/** Optional URL options, e.g. "listen" or "Key=1?Other=2". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hafta|DevMenu")
	FString Options;

	/** Lower first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hafta|DevMenu")
	int32 SortOrder = 0;

	/** Untick to hide the row without deleting it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hafta|DevMenu")
	bool bEnabled = true;
};

UCLASS()
class GTAINDIA_API UHVDevMenuMaps : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
};
