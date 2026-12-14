// Shared cover types (Docs/Combat/Plan_Cover.md). Used by cover points, the cover subsystem, the cover user
// component (player + NPCs) and, later, the AI shooter brain.
// BP equivalent: a Blueprint Enum + Structure asset.

#pragma once

#include "CoreMinimal.h"
#include "Core/HVTypes.h"
#include "HVCoverTypes.generated.h"

class AActor;
class AHVCoverPoint;

/** How tall the cover is. Append new values at the END only (assets store the number). */
UENUM(BlueprintType)
enum class EHVCoverHeight : uint8
{
	Low,   // waist-high (crate, car, wall stub): crouch behind it, stand up to shoot over it
	High   // full height (wall corner, pillar): stand behind it, step out left/right to shoot
};

/** Which side may use a cover point. */
UENUM(BlueprintType)
enum class EHVCoverSide : uint8
{
	Any,
	Gang,
	Police
};

/** One "where should I hide?" question. BP equivalent: a Structure passed into Find Best Cover. */
USTRUCT(BlueprintType)
struct FHVCoverQuery
{
	GENERATED_BODY()

	/** Where the asker stands now. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	FVector From = FVector::ZeroVector;

	/** Where the danger is (the target he wants to shoot / hide from). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	FVector Threat = FVector::ZeroVector;

	/** Team of the asker (Gang / Police points are filtered by it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	EHVTeam Team = EHVTeam::Police;

	/** Who asks: a point he already holds still counts as free. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	TObjectPtr<AActor> Asker = nullptr;

	/** Skip this point (the one he is leaving). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	TObjectPtr<AHVCoverPoint> Exclude = nullptr;

	/** 0 = use the tuning's SearchRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	float MaxDistance = 0.f;

	/** The point must let him shoot the threat from its peek spot (one trace per finalist). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	bool bNeedLineOfFire = true;

	/** -1 = any zone. Otherwise only points with this ZoneIndex (or -1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	int32 ZoneIndex = -1;

	/** Look for cover around SearchCentre instead (gang allies: around the player they protect). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	bool bUseSearchCentre = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	FVector SearchCentre = FVector::ZeroVector;

	/** Radius around SearchCentre (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover")
	float SearchCentreRadius = 800.f;
};
