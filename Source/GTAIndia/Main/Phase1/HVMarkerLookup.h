// Shared "find the actor behind a mission id" helper (improvements A2/A3). One place for the rule the mission marker,
// the boss bar and the screen markers use: 1) an actor carrying a UHVMarkerPointComponent with this TargetId,
// 2) fallback: an actor with this Actor Tag.
// BP equivalent: a Blueprint Function Library function "Find Marker Actor" (Get All Actors + Get Components by Class).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HVMarkerLookup.generated.h"

class UHVMarkerPointComponent;

UCLASS()
class GTAINDIA_API UHVMarkerLookup : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The actor behind Id: the owner of a marker point with this TargetId, else an actor tagged Id. Null = none.
	 * bNeedsHealth: only actors with a UHVHealthComponent (the boss bar wants the NPC, not a waypoint).
	 * A world scan: call it on a step change or a slow retry, never per frame.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Mission", meta = (WorldContext = "WorldContext"))
	static AActor* FindMarkerActor(const UObject* WorldContext, FName Id, bool bNeedsHealth = false);

	/** The marker point component with this TargetId (null = none). bOnPawn: only points on a pawn. */
	static UHVMarkerPointComponent* FindMarkerPoint(const UWorld* World, FName Id, bool bOnPawn = false);
};
