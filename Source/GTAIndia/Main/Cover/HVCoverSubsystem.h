// The cover "manager": knows every AHVCoverPoint in the level through a lookup grid, hands out reservations (one
// user per point), and answers "where is the best cover for me?" for NPCs and "what cover is next to me?" for the
// player's snap. Mobile rules: no actor iteration per query (grid cells only), at most LineOfFireChecks traces per
// query, at most MaxQueriesPerFrame queries per frame (the rest are told to retry next frame).
// Also draws the points for the dev menu (PC only; compiled out on phones).
// BP equivalent: a manager Blueprint holding an array of cover actors, with "Find Best Cover" / "Reserve" functions.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Cover/HVCoverTypes.h"
#include "HVCoverSubsystem.generated.h"

class AHVCoverPoint;
class UHVCoverTuning;

UCLASS()
class GTAINDIA_API UHVCoverSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// --- Registry (cover points call these) ---

	void RegisterPoint(AHVCoverPoint* Point);
	void UnregisterPoint(AHVCoverPoint* Point);

	// --- Searches ---

	/**
	 * Best cover for Query (protects from the threat, in range, free, short run, can shoot from the peek spot).
	 * bDeferred = true: the per-frame budget is used up, ask again next frame (result is null then).
	 * BP equivalent: Get All Actors Of Class -> filter + score loop -> Line Trace on the best few.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	AHVCoverPoint* FindBestCover(const FHVCoverQuery& Query, bool& bDeferred);

	/** Player snap: the nearest free, enabled point within Radius whose arrow roughly matches Facing (no traces). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	AHVCoverPoint* FindNearestCover(const FVector& Location, const FVector& Facing, float Radius, const AActor* Asker) const;

	/** Points within Radius (no filtering). For tools and debug. */
	void GetPointsNear(const FVector& Location, float Radius, TArray<AHVCoverPoint*>& Out) const;

	// --- Reservation ---

	/** Take the point. False = someone else holds it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	bool ReservePoint(AHVCoverPoint* Point, AActor* Holder);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void ReleasePoint(AHVCoverPoint* Point, AActor* Holder);

	/**
	 * Step D, suppression: every gun shot reports its line here. Anyone of an enemy team in cover within SuppressRadius
	 * of the line is marked suppressed (stays ducked). Pure math over the held points: no traces.
	 */
	void ReportShot(const AActor* Shooter, const FVector& Start, const FVector& End);

	// --- Tuning / stats ---

	/** DA_CoverTuning from BP_HVGameMode, else the C++ defaults. Never null. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	const UHVCoverTuning* GetTuning() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	int32 GetPointCount() const { return PointCount; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	int32 GetHeldCount() const;

	/** Cover searches in the last full second (dev menu). */
	int32 GetQueriesPerSecond() const { return QueriesLastSecond; }

	/** Searches pushed to the next frame by the budget, in the last full second (dev menu). */
	int32 GetDeferredPerSecond() const { return DeferredLastSecond; }

	/** Dev menu: draw every point near the camera (PC only). */
	static bool bDebugDraw;

	/** Dev menu: remember the last FindBestCover answer so the debug draw can show it (green). */
	TWeakObjectPtr<AHVCoverPoint> LastResult;

	// UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHVCoverSubsystem, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	FIntPoint CellOf(const FVector& Location) const;
	bool HasLineOfFire(const AHVCoverPoint* Point, const FVector& Threat, const AActor* Asker) const;
	void DrawDebug() const;

	TMap<FIntPoint, TArray<TWeakObjectPtr<AHVCoverPoint>>> Grid;
	int32 PointCount = 0;
	TArray<TWeakObjectPtr<AHVCoverPoint>> HeldPoints; // reserved right now (a handful): what ReportShot checks

	mutable TWeakObjectPtr<const UHVCoverTuning> CachedTuning;

	uint64 BudgetFrame = 0;
	int32 QueriesThisFrame = 0;
	int32 QueriesCounting = 0;
	int32 DeferredCounting = 0;
	int32 QueriesLastSecond = 0;
	int32 DeferredLastSecond = 0;
	float SecondTimer = 0.f;
};
