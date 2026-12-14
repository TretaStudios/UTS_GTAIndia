// Editor helper that BAKES cover points: drop it over a street, scale the box, press "Generate Cover" in its Details.
// It probes the walls, crates and cars inside the box and places AHVCoverPoint actors at their edges:
//   obstacle MinLowHeight..MaxLowHeight high -> Low cover (anywhere along it)
//   obstacle >= MinHighHeight               -> High cover (only at the wall's ends, where you can step out to shoot)
// The result is ordinary cover point actors: move, edit or delete any of them. "Clear Generated" removes only the
// points this volume made (hand-placed ones are never touched). Nothing here runs in the game (zero phone cost).
// BP equivalent: an Editor Utility Actor with a "Call In Editor" function doing line traces and Spawn Actor.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Cover/HVCoverTypes.h"
#include "HVCoverVolume.generated.h"

class UBoxComponent;
class AHVCoverPoint;

UCLASS()
class GTAINDIA_API AHVCoverVolume : public AActor
{
	GENERATED_BODY()

public:
	AHVCoverVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Cover")
	TObjectPtr<UBoxComponent> Box = nullptr;

	/** Distance between probe spots (cm). Smaller = more points, slower bake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate", meta = (ClampMin = "50"))
	float Spacing = 150.f;

	/** An obstacle this close to a probe spot counts (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate", meta = (ClampMin = "20"))
	float ProbeDistance = 120.f;

	/** The point is placed this far out from the obstacle (≈ capsule radius + a bit) (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate", meta = (ClampMin = "20"))
	float StandOff = 50.f;

	/** Low cover: obstacle height range (cm). Under the minimum = not cover; between max and MinHighHeight = skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate")
	float MinLowHeight = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate")
	float MaxLowHeight = 130.f;

	/** High cover: obstacle at least this tall (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate")
	float MinHighHeight = 170.f;

	/** Points closer than this to an existing point facing the same way are skipped (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate", meta = (ClampMin = "20"))
	float MinPointGap = 110.f;

	/** Only keep spots that are on the NavMesh (build the NavMesh first). Off = keep everything. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate")
	bool bRequireNavMesh = true;

	/** Values copied to every generated point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate")
	EHVCoverSide Side = EHVCoverSide::Any;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Cover|Generate")
	int32 ZoneIndex = -1;

	/** Result of the last bake. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Cover|Generate")
	FString LastResult;

	// Buttons: a top-level category, because the Details panel hides Call In Editor buttons in nested categories.
	// Fallback without the buttons: Content/Main/Python/generate_cover.py.

	/** Remove this volume's old points, then bake new ones inside the box. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Cover Generator")
	void GenerateCover();

	/** Remove only the points this volume generated. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Cover Generator")
	void ClearGenerated();

private:
	/** Height of the obstacle just beyond Hit (cm above Floor), or -1 if nothing solid. */
	float MeasureObstacleHeight(const FVector& HitPoint, const FVector& IntoWall, float FloorZ) const;
	/** High cover: is the side Dir (along the wall) open within a short step? */
	bool IsSideOpen(const FVector& PointLoc, const FVector& IntoWall, const FVector& Along, float FloorZ) const;
	bool IsTooClose(const FVector& Loc, const FVector& Dir, const TArray<AHVCoverPoint*>& Existing) const;
	FName GetGeneratorTag() const;
};
