// "Put the mission marker here" point. Add it to any actor (NPC, shop door, van) and give it a TargetId.
// The single AHVMissionMarker in the level jumps to the point whose TargetId equals the current mission step's
// MarkerTargetId. Move/offset the component in the Blueprint viewport to change where the marker stands.
// BP equivalent: a Scene Component you drop on an actor + a Name variable "TargetId".
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "HVMarkerPointComponent.generated.h"

UCLASS(ClassGroup = "Hafta", meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVMarkerPointComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHVMarkerPointComponent()
	{
		PrimaryComponentTick.bCanEverTick = false;
		SetRelativeLocation(FVector(0.f, 0.f, -90.f)); // default: at the feet of a standard capsule
	}

	/** Matches FHVMissionStep.MarkerTargetId in the mission data asset (e.g. "Bhai", "Gupta"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker")
	FName TargetId;
};
