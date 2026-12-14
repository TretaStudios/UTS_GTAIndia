// Small level markers for Police v2 (Docs/Police/Plan_v2.md). Drop them in the level and move them; no art.
//   AHVPatrolRoute       a spline a cop walks (loop or there-and-back), replaces Target Point lists
//   AHVPoliceSpawnPoint  where a backup havaldar appears when nobody is free to answer a call
//   AHVPoliceSpawner     the police manager: spawns the havaldar (class + optional route) and the backups
//   AHVPoliceZone        "police area" (the chowki): crimes inside count one level higher
//   AHVSafeSpot          where scared witnesses / civilians run to
// BP equivalent: Blueprint Actors with a Spline / Arrow / Sphere component and a few variables.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVPoliceActors.generated.h"

class UArrowComponent;
class UBillboardComponent;
class USphereComponent;
class USplineComponent;

UCLASS()
class GTAINDIA_API AHVPatrolRoute : public AActor
{
	GENERATED_BODY()

public:
	AHVPatrolRoute();

	/** Drag the points in the viewport (Alt-drag a point to add one). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Police")
	TObjectPtr<USplineComponent> Spline = nullptr;

	/** true: A-B-C-B-A (there and back). false: A-B-C-A (loop). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	bool bPingPong = true;

	/** Seconds a cop waits at every point you placed (not at the in-between steps). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float WaitTime = 2.f;

	/** Follow the curve: an extra step every this many cm along the spline between your points, so the cop walks the
	 *  bend instead of a straight NavMesh line. 0 = only your points (straight lines). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float FollowStep = 200.f;

	/** A phone call: if this route passes within this many cm of the call (and of the cop), he runs ALONG the route to
	 *  it instead of straight across. 0 = calls always go straight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float UseForCallsWithin = 800.f;

	/** The walk list: your points plus the curve steps. OutWait[i] = true at your own points (wait there). */
	void BuildWaypoints(TArray<FVector>& OutPoints, TArray<bool>& OutWait) const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	int32 GetNumPoints() const;

	/** World location of a spline point. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	FVector GetPoint(int32 Index) const;

	/** Index of the point closest to a location (a cop joins the route there). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	int32 FindClosestPoint(FVector Location) const;
};

UCLASS()
class GTAINDIA_API AHVPoliceSpawnPoint : public AActor
{
	GENERATED_BODY()

public:
	AHVPoliceSpawnPoint();

	/** The spawn point closest to a location (null if none in the level). */
	static AHVPoliceSpawnPoint* FindClosest(UWorld* World, const FVector& Location);

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow = nullptr;
#endif
};

/**
 * The police manager: ONE actor you place at the chowki. You give it the havaldar Blueprint and (optionally) a patrol
 * route; it spawns the havaldar when the game starts and every backup later. No havaldar has to be placed in the level.
 * Route set: he walks the spline points on the NavMesh. Route empty: he roams random NavMesh spots around this actor.
 * It is also a spawn point (parent class), so the dispatcher finds it like the old HV_PoliceSpawn.
 * BP equivalent: a manager Blueprint with "Spawn Actor from Class" in BeginPlay and a Route variable.
 */
UCLASS()
class GTAINDIA_API AHVPoliceSpawner : public AHVPoliceSpawnPoint
{
	GENERATED_BODY()

public:
	AHVPoliceSpawner();

	/** The havaldar Blueprint to spawn here (BP_Cop or a child of it). */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	TSubclassOf<class AHVCop> HavaldarClass;

	/** Spline route he patrols (pick the route actor, or use the eyedropper). EMPTY = he roams the NavMesh around here. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	TObjectPtr<AHVPatrolRoute> PatrolRoute = nullptr;

	/** Spawn one havaldar here when the game starts (he stands at this spot until a report). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	bool bSpawnAtStart = true;

	/** He walks the route (or roams) from the start. Off = he stands here at the post until a report. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	bool bPatrolBeforeReport = true;

	/** Backup havaldars appear at this spawner when nobody is free to answer a call. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	bool bUseForBackup = true;

	/** Backup Blueprint. Empty = the same as HavaldarClass. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	TSubclassOf<class AHVCop> BackupClass;

	/** Route for backups. Empty = the same as PatrolRoute. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Hafta|Police|Spawner")
	TObjectPtr<AHVPatrolRoute> BackupPatrolRoute = nullptr;

	/** How far he roams from this spot when there is NO route (cm). 0 = DA_PoliceTuning's RoamRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police|Spawner", meta = (ClampMin = "0"))
	float RoamRadius = 0.f;

	/** Spawns the havaldar if he isn't alive already (also used by the dev menu). Returns the cop, or null. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police|Spawner")
	AHVCop* SpawnHavaldar();

	/** Spawns a backup (the dispatcher calls this). Null when no class is set. */
	AHVCop* SpawnBackupCop();

	UFUNCTION(BlueprintPure, Category = "Hafta|Police|Spawner")
	AHVCop* GetHavaldar() const;

protected:
	virtual void BeginPlay() override;

private:
	AHVCop* SpawnCop(UClass* Class, AHVPatrolRoute* Route, bool bBackup);
	void WarnIfOffNavMesh() const;

	TWeakObjectPtr<AHVCop> Havaldar;
};

UCLASS()
class GTAINDIA_API AHVPoliceZone : public AActor
{
	GENERATED_BODY()

public:
	AHVPoliceZone();

	/** Radius of the police area (cm). The sphere shows it in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "100"))
	float Radius = 1500.f;

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	bool IsInside(FVector Location) const;

	/** True if any police zone in the level contains the location. */
	static bool IsInAnyZone(UWorld* World, const FVector& Location);

	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, Category = "Hafta|Police")
	TObjectPtr<USphereComponent> Area = nullptr;
};

UCLASS()
class GTAINDIA_API AHVSafeSpot : public AActor
{
	GENERATED_BODY()

public:
	AHVSafeSpot();

	/**
	 * Best spot to run to from From, away from Threat: far from the threat and not past it. Null = none in the level.
	 * BP equivalent: "Get All Actors Of Class" + a scoring loop.
	 */
	static AHVSafeSpot* FindBest(UWorld* World, const FVector& From, const FVector& Threat, float MaxDistance = 6000.f);

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow = nullptr;
#endif
};
