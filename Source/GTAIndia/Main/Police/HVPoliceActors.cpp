#include "Police/HVPoliceActors.h"

#include "Components/ArrowComponent.h"
#include "NavigationSystem.h"
#include "Police/HVCop.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	// Editor-only arrow so the marker can be seen and rotated; nothing is rendered in game.
	USceneComponent* MakeMarkerRoot(AActor* Owner)
	{
		USceneComponent* Root = Owner->CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
		Root->SetMobility(EComponentMobility::Static);
		return Root;
	}
}

// ------------------------------------------------------------------ patrol route

AHVPatrolRoute::AHVPatrolRoute()
{
	PrimaryActorTick.bCanEverTick = false;
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
	Spline->SetMobility(EComponentMobility::Static);
	Spline->SetClosedLoop(false);
	Spline->bDrawDebug = true;
	SetActorHiddenInGame(true);
}

int32 AHVPatrolRoute::GetNumPoints() const
{
	return Spline ? Spline->GetNumberOfSplinePoints() : 0;
}

FVector AHVPatrolRoute::GetPoint(int32 Index) const
{
	// BP equivalent: "Get Location at Spline Point" (World).
	return Spline ? Spline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World) : GetActorLocation();
}

void AHVPatrolRoute::BuildWaypoints(TArray<FVector>& OutPoints, TArray<bool>& OutWait) const
{
	OutPoints.Reset();
	OutWait.Reset();
	const int32 Num = GetNumPoints();
	for (int32 i = 0; i < Num; ++i)
	{
		OutPoints.Add(GetPoint(i));
		OutWait.Add(true); // your own point: he waits WaitTime here
		if (i == Num - 1 || FollowStep <= 0.f || !Spline)
		{
			continue;
		}
		// Steps along the curve to the next point. BP equivalent: a For Loop over
		// "Get Location at Distance Along Spline" (World), from this point's distance to the next one's.
		const float From = Spline->GetDistanceAlongSplineAtSplinePoint(i);
		const float To = Spline->GetDistanceAlongSplineAtSplinePoint(i + 1);
		for (float D = From + FollowStep; D < To - FollowStep * 0.5f; D += FollowStep)
		{
			OutPoints.Add(Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World));
			OutWait.Add(false); // a curve step: walk through without stopping
		}
	}
}

int32 AHVPatrolRoute::FindClosestPoint(FVector Location) const
{
	int32 Best = 0;
	float BestDist = BIG_NUMBER;
	for (int32 i = 0; i < GetNumPoints(); ++i)
	{
		const float D = FVector::DistSquared2D(GetPoint(i), Location);
		if (D < BestDist)
		{
			BestDist = D;
			Best = i;
		}
	}
	return Best;
}

// ------------------------------------------------------------------ spawn point

AHVPoliceSpawnPoint::AHVPoliceSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = MakeMarkerRoot(this);
#if WITH_EDITORONLY_DATA
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(RootComponent);
		Arrow->ArrowColor = FColor(60, 120, 255);
		Arrow->ArrowSize = 1.5f;
	}
#endif
}

AHVPoliceSpawnPoint* AHVPoliceSpawnPoint::FindClosest(UWorld* World, const FVector& Location)
{
	AHVPoliceSpawnPoint* Best = nullptr;
	float BestDist = BIG_NUMBER;
	for (TActorIterator<AHVPoliceSpawnPoint> It(World); It; ++It)
	{
		const AHVPoliceSpawner* Spawner = Cast<AHVPoliceSpawner>(*It);
		if (Spawner && !Spawner->bUseForBackup)
		{
			continue; // this spawner only makes the start havaldar
		}
		const float D = FVector::DistSquared(It->GetActorLocation(), Location);
		if (D < BestDist)
		{
			BestDist = D;
			Best = *It;
		}
	}
	return Best;
}

// ------------------------------------------------------------------ spawner

AHVPoliceSpawner::AHVPoliceSpawner()
{
#if WITH_EDITORONLY_DATA
	if (Arrow)
	{
		Arrow->ArrowColor = FColor(255, 160, 30); // orange: tells it apart from a plain (blue) spawn point
		Arrow->ArrowSize = 2.f;
	}
#endif
}

void AHVPoliceSpawner::BeginPlay()
{
	Super::BeginPlay();
	WarnIfOffNavMesh();
	if (bSpawnAtStart)
	{
		SpawnHavaldar();
	}
}

void AHVPoliceSpawner::WarnIfOffNavMesh() const
{
	// A cop can't walk from a spot that is off the NavMesh. BP equivalent: "Project Point to Navigation" + Branch.
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation Projected;
	if (Nav && !Nav->ProjectPointToNavigation(GetActorLocation(), Projected, FVector(80.f, 80.f, 250.f)))
	{
		UE_LOG(LogTemp, Warning, TEXT("HVPolice: spawner %s is not on the NavMesh - move it onto the green area and Build Paths"), *GetName());
	}
}

AHVCop* AHVPoliceSpawner::SpawnCop(UClass* Class, AHVPatrolRoute* Route, bool bBackup)
{
	if (!Class || !GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("HVPolice: spawner %s has no havaldar class set"), *GetName());
		return nullptr;
	}
	// Deferred spawn: the route / role are set BEFORE the cop's BeginPlay. BP equivalent: "Spawn Actor from Class" then
	// set variables before "Finish Spawning".
	AHVCop* Cop = GetWorld()->SpawnActorDeferred<AHVCop>(Class, GetActorTransform(), nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Cop)
	{
		return nullptr;
	}
	Cop->CopRole = EHVCopRole::Havaldar;
	Cop->bIsBackup = bBackup;
	Cop->PatrolRoute = Route;       // null = roam the NavMesh around the post
	Cop->RoamRadiusOverride = RoamRadius;
	Cop->bPatrolBeforeReport = bPatrolBeforeReport;
	Cop->FinishSpawning(GetActorTransform());
	return Cop;
}

AHVCop* AHVPoliceSpawner::SpawnHavaldar()
{
	if (Havaldar.IsValid() && !Havaldar->IsDead())
	{
		return Havaldar.Get();
	}
	AHVCop* Cop = SpawnCop(HavaldarClass, PatrolRoute, false);
	Havaldar = Cop;
	return Cop;
}

AHVCop* AHVPoliceSpawner::GetHavaldar() const
{
	return Havaldar.Get();
}

AHVCop* AHVPoliceSpawner::SpawnBackupCop()
{
	UClass* Class = BackupClass ? BackupClass.Get() : HavaldarClass.Get();
	AHVPatrolRoute* Route = BackupPatrolRoute ? BackupPatrolRoute.Get() : PatrolRoute.Get();
	return SpawnCop(Class, Route, true);
}

// ------------------------------------------------------------------ zone

AHVPoliceZone::AHVPoliceZone()
{
	PrimaryActorTick.bCanEverTick = false;
	Area = CreateDefaultSubobject<USphereComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetMobility(EComponentMobility::Static);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision); // only a visual; the check is a distance test
	Area->SetGenerateOverlapEvents(false);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(60, 120, 255);
	Area->SetSphereRadius(Radius);
	Area->SetHiddenInGame(true);
}

void AHVPoliceZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (Area)
	{
		Area->SetSphereRadius(Radius); // the editor sphere follows the Radius value
	}
}

bool AHVPoliceZone::IsInside(FVector Location) const
{
	return FVector::DistSquared2D(Location, GetActorLocation()) <= Radius * Radius;
}

bool AHVPoliceZone::IsInAnyZone(UWorld* World, const FVector& Location)
{
	for (TActorIterator<AHVPoliceZone> It(World); It; ++It)
	{
		if (It->IsInside(Location))
		{
			return true;
		}
	}
	return false;
}

// ------------------------------------------------------------------ safe spot

AHVSafeSpot::AHVSafeSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = MakeMarkerRoot(this);
#if WITH_EDITORONLY_DATA
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(RootComponent);
		Arrow->ArrowColor = FColor(60, 220, 90);
	}
#endif
}

AHVSafeSpot* AHVSafeSpot::FindBest(UWorld* World, const FVector& From, const FVector& Threat, float MaxDistance)
{
	AHVSafeSpot* Best = nullptr;
	float BestScore = -BIG_NUMBER;
	const FVector AwayDir = (From - Threat).GetSafeNormal2D();
	for (TActorIterator<AHVSafeSpot> It(World); It; ++It)
	{
		const FVector Spot = It->GetActorLocation();
		const float FromMe = FVector::Dist2D(Spot, From);
		if (FromMe > MaxDistance || FromMe < 150.f)
		{
			continue;
		}
		// Running toward the threat is the worst choice: the spot must lie on the far side, then the further from the
		// threat the better.
		const FVector ToSpot = (Spot - From).GetSafeNormal2D();
		const float Away = FVector::DotProduct(ToSpot, AwayDir); // 1 = straight away, -1 = straight at him
		if (Away < -0.2f && !AwayDir.IsNearlyZero())
		{
			continue;
		}
		const float Score = FVector::Dist2D(Spot, Threat) + Away * 800.f - FromMe * 0.3f;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = *It;
		}
	}
	return Best;
}
