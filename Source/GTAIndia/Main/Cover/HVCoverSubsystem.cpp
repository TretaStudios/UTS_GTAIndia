#include "Cover/HVCoverSubsystem.h"

#include "Core/HVCharacterBase.h"
#include "Core/HVGameMode.h"
#include "Cover/HVCoverUserComponent.h"
#include "Cover/HVCoverPoint.h"
#include "Cover/HVCoverTuning.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

bool UHVCoverSubsystem::bDebugDraw = false;

bool UHVCoverSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

const UHVCoverTuning* UHVCoverSubsystem::GetTuning() const
{
	if (CachedTuning.IsValid())
	{
		return CachedTuning.Get();
	}
	const AHVGameMode* Mode = GetWorld() ? Cast<AHVGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	const UHVCoverTuning* Tuning = Mode && Mode->CoverTuning ? Mode->CoverTuning.Get() : GetDefault<UHVCoverTuning>();
	CachedTuning = Tuning;
	return Tuning;
}

FIntPoint UHVCoverSubsystem::CellOf(const FVector& Location) const
{
	const float Size = GetTuning()->CellSize;
	return FIntPoint(FMath::FloorToInt(Location.X / Size), FMath::FloorToInt(Location.Y / Size));
}

// ------------------------------------------------------------------ registry

void UHVCoverSubsystem::RegisterPoint(AHVCoverPoint* Point)
{
	if (!Point)
	{
		return;
	}
	Point->Cell = CellOf(Point->GetActorLocation());
	TArray<TWeakObjectPtr<AHVCoverPoint>>& Bucket = Grid.FindOrAdd(Point->Cell);
	if (!Bucket.Contains(Point))
	{
		Bucket.Add(Point);
		++PointCount;
	}
}

void UHVCoverSubsystem::UnregisterPoint(AHVCoverPoint* Point)
{
	if (!Point)
	{
		return;
	}
	if (TArray<TWeakObjectPtr<AHVCoverPoint>>* Bucket = Grid.Find(Point->Cell))
	{
		PointCount -= Bucket->Remove(Point);
	}
	Point->Holder.Reset();
}

void UHVCoverSubsystem::GetPointsNear(const FVector& Location, float Radius, TArray<AHVCoverPoint*>& Out) const
{
	// Only the grid cells the circle touches. BP equivalent: none (a plain array loop is the BP way, but slower).
	const FIntPoint Min = CellOf(Location - FVector(Radius, Radius, 0.f));
	const FIntPoint Max = CellOf(Location + FVector(Radius, Radius, 0.f));
	const float RadiusSq = Radius * Radius;
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			const TArray<TWeakObjectPtr<AHVCoverPoint>>* Bucket = Grid.Find(FIntPoint(X, Y));
			if (!Bucket)
			{
				continue;
			}
			for (const TWeakObjectPtr<AHVCoverPoint>& Weak : *Bucket)
			{
				AHVCoverPoint* Point = Weak.Get();
				if (Point && FVector::DistSquared2D(Point->GetActorLocation(), Location) <= RadiusSq)
				{
					Out.Add(Point);
				}
			}
		}
	}
}

// ------------------------------------------------------------------ searches

bool UHVCoverSubsystem::HasLineOfFire(const AHVCoverPoint* Point, const FVector& Threat, const AActor* Asker) const
{
	const UHVCoverTuning* T = GetTuning();
	bool bRight = true;
	Point->GetDefaultPeekSide(bRight);
	const FVector Eye = Point->GetPeekLocation(bRight, T->HighPeekOffset) + FVector(0.f, 0.f, T->PeekEyeHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HVCoverLineOfFire), false, Asker);
	Params.AddIgnoredActor(Point);
	// Pawns ignore Visibility in this project, so only walls / props can block. BP equivalent: Line Trace By Channel.
	return !GetWorld()->LineTraceTestByChannel(Eye, Threat + FVector(0.f, 0.f, 40.f), ECC_Visibility, Params);
}

AHVCoverPoint* UHVCoverSubsystem::FindBestCover(const FHVCoverQuery& Query, bool& bDeferred)
{
	bDeferred = false;
	const UHVCoverTuning* T = GetTuning();

	// Per-frame budget: a crowd asking at once is spread over a few frames (no hitch on the phone).
	if (BudgetFrame != GFrameCounter)
	{
		BudgetFrame = GFrameCounter;
		QueriesThisFrame = 0;
	}
	if (QueriesThisFrame >= T->MaxQueriesPerFrame)
	{
		bDeferred = true;
		++DeferredCounting;
		return nullptr;
	}
	++QueriesThisFrame;
	++QueriesCounting;

	// Step C: by default the search is centred on the TARGET, so a gunman only ever picks cover in the fight around the
	// player (never a "safe" crate far behind himself). The run is capped instead.
	// Step D: an explicit centre wins (gang allies hide near the player they protect).
	const bool bAroundTarget = !Query.bUseSearchCentre && T->bSearchAroundTarget && Query.MaxDistance <= 0.f;
	const bool bCapRun = bAroundTarget || Query.bUseSearchCentre;
	const float Radius = Query.bUseSearchCentre ? Query.SearchCentreRadius
		: Query.MaxDistance > 0.f ? Query.MaxDistance
		: (bAroundTarget ? FMath::Min(T->AICoverMaxFromTarget, T->MaxThreatDistance) : T->SearchRadius);
	const FVector Centre = Query.bUseSearchCentre ? Query.SearchCentre : (bAroundTarget ? Query.Threat : Query.From);
	TArray<AHVCoverPoint*> Near;
	GetPointsNear(Centre, Radius, Near);

	struct FScored { AHVCoverPoint* Point; float Score; };
	TArray<FScored> Candidates;
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(T->ProtectionAngle));
	for (AHVCoverPoint* Point : Near)
	{
		if (Point == Query.Exclude || !Point->bEnabled || !Point->IsFreeFor(Query.Asker) || !Point->AllowsTeam(Query.Team)
			|| (Query.ZoneIndex >= 0 && Point->ZoneIndex >= 0 && Point->ZoneIndex != Query.ZoneIndex))
		{
			continue;
		}
		const FVector Loc = Point->GetActorLocation();
		const float ThreatDist = FVector::Dist2D(Loc, Query.Threat);
		if (ThreatDist < T->MinThreatDistance || ThreatDist > T->MaxThreatDistance)
		{
			continue;
		}
		const float Facing = FVector::DotProduct((Query.Threat - Loc).GetSafeNormal2D(), Point->GetCoverDirection());
		if (Facing < MinDot)
		{
			continue; // the threat is beside or behind the cover: it doesn't protect from him
		}
		// Score: face the threat squarely, short run, near the ideal fighting distance. BP equivalent: float math nodes.
		const float RunDist = FVector::Dist2D(Loc, Query.From);
		if (bCapRun && RunDist > T->AIMaxRunDistance)
		{
			continue; // near the fight, but too far a run for him
		}
		const float Score = Facing * T->WeightFacing
			- RunDist * T->WeightRunDistance
			- FMath::Abs(ThreatDist - T->IdealThreatDistance) * T->WeightRangeError;
		Candidates.Add({ Point, Score });
	}
	Candidates.Sort([](const FScored& A, const FScored& B) { return A.Score > B.Score; });

	AHVCoverPoint* Result = nullptr;
	const int32 Checks = FMath::Min(Candidates.Num(), T->LineOfFireChecks);
	for (int32 i = 0; i < Checks; ++i)
	{
		if (!Query.bNeedLineOfFire || HasLineOfFire(Candidates[i].Point, Query.Threat, Query.Asker))
		{
			Result = Candidates[i].Point;
			break;
		}
	}
	LastResult = Result;
	return Result;
}

AHVCoverPoint* UHVCoverSubsystem::FindNearestCover(const FVector& Location, const FVector& Facing, float Radius, const AActor* Asker) const
{
	TArray<AHVCoverPoint*> Near;
	GetPointsNear(Location, Radius, Near);
	const FVector Dir = Facing.GetSafeNormal2D();
	AHVCoverPoint* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (AHVCoverPoint* Point : Near)
	{
		if (!Point->bEnabled || !Point->IsFreeFor(Asker))
		{
			continue;
		}
		// The arrow must point roughly where you are looking (you snap to the wall in front of you, not behind you).
		if (!Dir.IsNearlyZero() && FVector::DotProduct(Dir, Point->GetCoverDirection()) < 0.3f)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(Point->GetActorLocation(), Location);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Point;
		}
	}
	return Best;
}

// ------------------------------------------------------------------ reservation

bool UHVCoverSubsystem::ReservePoint(AHVCoverPoint* Point, AActor* Holder)
{
	if (!Point || !Point->IsFreeFor(Holder))
	{
		return false;
	}
	Point->Holder = Holder;
	HeldPoints.AddUnique(Point);
	return true;
}

void UHVCoverSubsystem::ReportShot(const AActor* Shooter, const FVector& Start, const FVector& End)
{
	const AHVCharacterBase* ShooterChar = Cast<AHVCharacterBase>(Shooter);
	if (!ShooterChar || HeldPoints.Num() == 0)
	{
		return;
	}
	const UHVCoverTuning* T = GetTuning();
	if (!T->bPlayerShotsSuppress && ShooterChar->IsPlayerControlled())
	{
		return; // your own fire doesn't pin cops down (they'd never shoot back); allies' covering fire does
	}
	const float Until = GetWorld()->GetTimeSeconds() + T->SuppressTime;
	HeldPoints.RemoveAll([](const TWeakObjectPtr<AHVCoverPoint>& Weak) { return !Weak.IsValid() || !Weak->Holder.IsValid(); });
	for (const TWeakObjectPtr<AHVCoverPoint>& Weak : HeldPoints)
	{
		AHVCharacterBase* Holder = Cast<AHVCharacterBase>(Weak->Holder.Get());
		if (!Holder || Holder == ShooterChar || Holder->IsDead() || Holder->Team == ShooterChar->Team
			|| Holder->Team == EHVTeam::Civilian || !Holder->CoverComponent || !Holder->CoverComponent->IsInCover())
		{
			continue;
		}
		// Distance from him to the bullet's line. BP equivalent: "Find Closest Point on Segment" + "Distance".
		const FVector Loc = Holder->GetActorLocation();
		if (FVector::Dist(FMath::ClosestPointOnSegment(Loc, Start, End), Loc) <= T->SuppressRadius)
		{
			Holder->CoverComponent->MarkSuppressed(Until);
		}
	}
}

void UHVCoverSubsystem::ReleasePoint(AHVCoverPoint* Point, AActor* Holder)
{
	if (Point && Point->Holder.Get() == Holder)
	{
		Point->Holder.Reset();
	}
}

int32 UHVCoverSubsystem::GetHeldCount() const
{
	int32 Count = 0;
	for (const TPair<FIntPoint, TArray<TWeakObjectPtr<AHVCoverPoint>>>& Pair : Grid)
	{
		for (const TWeakObjectPtr<AHVCoverPoint>& Weak : Pair.Value)
		{
			Count += Weak.IsValid() && Weak->Holder.IsValid() ? 1 : 0;
		}
	}
	return Count;
}

// ------------------------------------------------------------------ tick (stats + debug)

void UHVCoverSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	SecondTimer += DeltaTime;
	if (SecondTimer >= 1.f)
	{
		SecondTimer = 0.f;
		QueriesLastSecond = QueriesCounting;
		DeferredLastSecond = DeferredCounting;
		QueriesCounting = 0;
		DeferredCounting = 0;
	}
	if (bDebugDraw)
	{
		DrawDebug();
	}
}

void UHVCoverSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG && !PLATFORM_ANDROID && !PLATFORM_IOS
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const UHVCoverTuning* T = GetTuning();
	TArray<AHVCoverPoint*> Near;
	GetPointsNear(Pawn->GetActorLocation(), 4000.f, Near);
	for (const AHVCoverPoint* Point : Near)
	{
		const FVector Loc = Point->GetActorLocation() + FVector(0.f, 0.f, 20.f);
		const bool bHigh = Point->Height == EHVCoverHeight::High;
		FColor Color = !Point->bEnabled ? FColor(120, 120, 120) : bHigh ? FColor(255, 120, 10) : FColor(255, 230, 30);
		if (Point->Holder.IsValid())
		{
			Color = FColor::Red;
		}
		if (LastResult.Get() == Point)
		{
			Color = FColor::Green;
		}
		const float Top = bHigh ? 180.f : 90.f;
		DrawDebugLine(World, Loc, Loc + FVector(0.f, 0.f, Top), Color, false, -1.f, 0, 3.f);
		DrawDebugDirectionalArrow(World, Loc + FVector(0.f, 0.f, 40.f), Loc + FVector(0.f, 0.f, 40.f) + Point->GetCoverDirection() * 60.f,
			25.f, Color, false, -1.f, 0, 2.f);
		if (bHigh)
		{
			if (Point->bPeekLeft)
			{
				DrawDebugLine(World, Loc + FVector(0, 0, 60), Point->GetPeekLocation(false, T->HighPeekOffset) + FVector(0, 0, 80), FColor::Cyan, false, -1.f, 0, 1.5f);
			}
			if (Point->bPeekRight)
			{
				DrawDebugLine(World, Loc + FVector(0, 0, 60), Point->GetPeekLocation(true, T->HighPeekOffset) + FVector(0, 0, 80), FColor::Cyan, false, -1.f, 0, 1.5f);
			}
		}
	}
#endif
}
