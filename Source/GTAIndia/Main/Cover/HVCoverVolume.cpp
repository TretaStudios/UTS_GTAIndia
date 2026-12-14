#include "Cover/HVCoverVolume.h"

#include "Components/BoxComponent.h"
#include "Cover/HVCoverPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"

namespace
{
	// Obstacles = static + dynamic world geometry (walls, crates, parked cars). Pawns and ragdolls never count.
	FCollisionObjectQueryParams CoverObjects()
	{
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		return Objects;
	}
}

AHVCoverVolume::AHVCoverVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(500.f, 500.f, 200.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->ShapeColor = FColor(255, 200, 40);
	Box->SetLineThickness(3.f);
	RootComponent = Box;
	SetActorHiddenInGame(true);
	bIsEditorOnlyActor = true; // never cooked into the phone build
}

FName AHVCoverVolume::GetGeneratorTag() const
{
	return GetFName();
}

float AHVCoverVolume::MeasureObstacleHeight(const FVector& HitPoint, const FVector& IntoWall, float FloorZ) const
{
	// Tall test first: a trace at high-cover height. If it hits, the obstacle is at least MinHighHeight tall.
	// (Starting a downward trace inside a tall building would miss it, so we never do that.)
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVCoverBake), false, this);
	FHitResult Hit;
	const FVector Back = HitPoint - IntoWall * 40.f;
	const FVector HighStart(Back.X, Back.Y, FloorZ + MinHighHeight);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, HighStart, HighStart + IntoWall * 80.f, CoverObjects(), Params))
	{
		return MinHighHeight;
	}
	// Lower: drop a trace onto the top of the obstacle, just past the face we hit.
	const FVector Over = HitPoint + IntoWall * 15.f;
	const FVector Start(Over.X, Over.Y, FloorZ + MinHighHeight - 5.f);
	const FVector End(Over.X, Over.Y, FloorZ + 5.f);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, CoverObjects(), Params) && !Hit.bStartPenetrating)
	{
		return Hit.ImpactPoint.Z - FloorZ;
	}
	return -1.f;
}

bool AHVCoverVolume::IsSideOpen(const FVector& PointLoc, const FVector& IntoWall, const FVector& Along, float FloorZ) const
{
	// Can he step 80 cm sideways (nothing in the way), and is the wall gone there (he can see past it)?
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVCoverBake), false, this);
	FHitResult Hit;
	const FVector Chest(PointLoc.X, PointLoc.Y, FloorZ + 130.f);
	const FVector Step = Chest + Along * 80.f;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Chest, Step, CoverObjects(), Params))
	{
		return false;
	}
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Step, Step + IntoWall * (StandOff + ProbeDistance), CoverObjects(), Params);
}

bool AHVCoverVolume::IsTooClose(const FVector& Loc, const FVector& Dir, const TArray<AHVCoverPoint*>& Existing) const
{
	for (const AHVCoverPoint* Point : Existing)
	{
		if (FVector::Dist2D(Point->GetActorLocation(), Loc) < MinPointGap && FMath::Abs(Point->GetActorLocation().Z - Loc.Z) < 100.f
			&& FVector::DotProduct(Point->GetCoverDirection(), Dir) > 0.5f)
		{
			return true;
		}
	}
	return false;
}

void AHVCoverVolume::ClearGenerated()
{
	UWorld* World = GetWorld();
	if (!World || World->IsGameWorld())
	{
		LastResult = TEXT("Only in the editor (not while playing).");
		return;
	}
	int32 Removed = 0;
	for (TActorIterator<AHVCoverPoint> It(World); It; ++It)
	{
		if (It->GeneratedBy == GetGeneratorTag())
		{
			It->Destroy();
			++Removed;
		}
	}
	LastResult = FString::Printf(TEXT("Removed %d generated points."), Removed);
}

void AHVCoverVolume::GenerateCover()
{
	UWorld* World = GetWorld();
	if (!World || World->IsGameWorld())
	{
		LastResult = TEXT("Only in the editor (not while playing).");
		return;
	}
	ClearGenerated();

	TArray<AHVCoverPoint*> Existing; // hand-placed + other volumes' points + the ones we make now
	for (TActorIterator<AHVCoverPoint> It(World); It; ++It)
	{
		Existing.Add(*It);
	}

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVCoverBake), false, this);
	const FTransform& Xf = Box->GetComponentTransform();
	const FVector Extent = Box->GetUnscaledBoxExtent();
	const float TopZ = Xf.TransformPosition(FVector(0.f, 0.f, Extent.Z)).Z;
	const float BottomZ = Xf.TransformPosition(FVector(0.f, 0.f, -Extent.Z)).Z;
	const float LocalStepX = Spacing / FMath::Max(Xf.GetScale3D().X, 0.01f);
	const float LocalStepY = Spacing / FMath::Max(Xf.GetScale3D().Y, 0.01f);

	int32 Low = 0, High = 0, Probes = 0;
	for (float LX = -Extent.X; LX <= Extent.X; LX += LocalStepX)
	{
		for (float LY = -Extent.Y; LY <= Extent.Y; LY += LocalStepY)
		{
			const FVector P = Xf.TransformPosition(FVector(LX, LY, 0.f));
			// Find the floor under this probe spot.
			FHitResult Floor;
			if (!World->LineTraceSingleByObjectType(Floor, FVector(P.X, P.Y, TopZ), FVector(P.X, P.Y, BottomZ), CoverObjects(), Params)
				|| Floor.ImpactNormal.Z < 0.7f || Floor.bStartPenetrating)
			{
				continue;
			}
			++Probes;
			const float FloorZ = Floor.ImpactPoint.Z;
			const FVector Knee(P.X, P.Y, FloorZ + 50.f);

			for (int32 Dir = 0; Dir < 8; ++Dir)
			{
				const FVector Probe = FRotator(0.f, Dir * 45.f, 0.f).Vector();
				FHitResult Wall;
				if (!World->LineTraceSingleByObjectType(Wall, Knee, Knee + Probe * ProbeDistance, CoverObjects(), Params)
					|| FMath::Abs(Wall.ImpactNormal.Z) > 0.5f)
				{
					continue;
				}
				const FVector IntoWall = (-Wall.ImpactNormal).GetSafeNormal2D();
				const float Height = MeasureObstacleHeight(Wall.ImpactPoint, IntoWall, FloorZ);
				const bool bHigh = Height >= MinHighHeight;
				const bool bLow = Height >= MinLowHeight && Height <= MaxLowHeight;
				if (!bHigh && !bLow)
				{
					continue;
				}
				FVector Loc = Wall.ImpactPoint - IntoWall * StandOff;
				Loc.Z = FloorZ;
				if (IsTooClose(Loc, IntoWall, Existing))
				{
					continue;
				}
				if (bRequireNavMesh && Nav)
				{
					FNavLocation OnNav;
					if (!Nav->ProjectPointToNavigation(Loc, OnNav, FVector(40.f, 40.f, 100.f)))
					{
						continue;
					}
				}
				const FVector Right(-IntoWall.Y, IntoWall.X, 0.f); // the arrow's right-hand side
				bool bLeftOpen = false, bRightOpen = false;
				if (bHigh)
				{
					// Middle of a long wall = useless (can't shoot from it). Keep only the ends.
					bLeftOpen = IsSideOpen(Loc, IntoWall, -Right, FloorZ);
					bRightOpen = IsSideOpen(Loc, IntoWall, Right, FloorZ);
					if (!bLeftOpen && !bRightOpen)
					{
						continue;
					}
				}

				FActorSpawnParameters Spawn;
				Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AHVCoverPoint* Point = World->SpawnActor<AHVCoverPoint>(Loc, IntoWall.Rotation(), Spawn);
				if (!Point)
				{
					continue;
				}
				Point->Height = bHigh ? EHVCoverHeight::High : EHVCoverHeight::Low;
				Point->bPeekLeft = bLeftOpen;
				Point->bPeekRight = bRightOpen;
				Point->Side = Side;
				Point->ZoneIndex = ZoneIndex;
				Point->GeneratedBy = GetGeneratorTag();
#if WITH_EDITOR
				Point->SetFolderPath(*FString::Printf(TEXT("Cover/%s"), *GetActorLabel()));
				Point->SetActorLabel(FString::Printf(TEXT("Cover_%s_%d"), bHigh ? TEXT("High") : TEXT("Low"), Low + High));
				Point->RerunConstructionScripts(); // arrow colour / peek arrows
#endif
				Point->MarkPackageDirty();
				Existing.Add(Point);
				(bHigh ? High : Low)++;
			}
		}
	}
	LastResult = FString::Printf(TEXT("%d low + %d high cover points (%d floor probes)%s"), Low, High, Probes,
		bRequireNavMesh && !Nav ? TEXT(". No NavMesh found: kept all spots.") : TEXT("."));
}
