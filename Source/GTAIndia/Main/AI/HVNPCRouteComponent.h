// "Walk this NPC along a route and stand there." Reusable for any NPC (Bhai to his 3rd-floor spot, a guard to a post ...).
// It walks the waypoints in order, then the destination, with the ALS walk gait, then turns to the final facing and
// fires OnRouteFinished. It uses the NPC's own AI controller (AI MoveTo), so crowd avoidance applies.
//
// STUCK SAFETY: no progress for StuckTime -> re-path. Still no progress after GiveUpTime (0 = never) -> he is simply PLACED
// at the destination. A broken stair NavMesh therefore can never stall a mission.
// BP equivalent: an Actor Component with a looping timer that calls AI MoveTo for each point in an array.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "HVNPCRouteComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHVOnRouteFinished);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVNPCRouteComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVNPCRouteComponent();

	/**
	 * Starts walking. Waypoints are visited in order, then Destination. FinalFacing is the direction he ends up looking
	 * (use the marker point's world rotation). Locations are FEET positions (marker point locations).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Route")
	void StartRoute(const TArray<FVector>& Waypoints, const FVector& Destination, const FRotator& FinalFacing);

	/** Stops walking (no OnRouteFinished). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Route")
	void CancelRoute();

	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Route")
	bool IsRouteActive() const { return bActive; }

	/** Where the route ends (feet position). Valid while active or after it finished. */
	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Route")
	FVector GetDestination() const { return Destination; }

	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Route")
	FRotator GetFinalFacing() const { return FinalFacing; }

	/** The point he is walking to now (feet position). */
	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Route")
	FVector GetCurrentTarget() const { return Points.IsValidIndex(Index) ? Points[Index] : Destination; }

	/** true when he arrived on his own, false when the safety placed him. For the dev menu / debugging. */
	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Route")
	bool WasPlacedBySafety() const { return bPlacedBySafety; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|NPC|Route")
	FHVOnRouteFinished OnRouteFinished;

	/** ALS gait while walking the route. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route")
	EALSGait Gait = EALSGait::Walking;

	/** Arrived when this close (cm, flat distance) to a point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route", meta = (ClampMin = "20"))
	float AcceptanceRadius = 80.f;

	/** How far he may be from the point's height (cm) and still count as arrived (so a floor below doesn't count). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route", meta = (ClampMin = "20"))
	float HeightTolerance = 150.f;

	/** No progress for this many seconds = stuck: stop and path again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route", meta = (ClampMin = "1"))
	float StuckTime = 8.f;

	/** Moving less than this (cm) in StuckTime counts as no progress. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route", meta = (ClampMin = "5"))
	float StuckMinProgress = 50.f;

	/** Still no progress after this many seconds = place him at the destination. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route", meta = (ClampMin = "0"))
	float GiveUpTime = 90.f;

	/** Seconds between checks (4 Hz is plenty for a walk). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Route", meta = (ClampMin = "0.05"))
	float TickInterval = 0.25f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Step();
	void RequestMove();
	void Finish(bool bBySafety);
	float FeetOffset() const;

	bool bActive = false;
	bool bPlacedBySafety = false;
	TArray<FVector> Points; // waypoints + destination (feet)
	int32 Index = 0;
	FVector Destination = FVector::ZeroVector;
	FRotator FinalFacing = FRotator::ZeroRotator;
	FVector ProgressLocation = FVector::ZeroVector;
	float LastProgressTime = 0.f;
	float LastMoveRequestTime = -1000.f;
	int32 RepathCount = 0;
	FTimerHandle StepTimer;
};
