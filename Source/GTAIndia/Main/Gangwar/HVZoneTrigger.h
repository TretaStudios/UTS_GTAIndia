// A box across the road. The PLAYER walking into it activates its zone of the Phase 2 raid (AHVEncounterManager).
// Pushing early is allowed: walking into zone 3's box while zone 2 still has cops simply starts zone 3 too.
// Placed by Content/Main/Python/setup_raid_encounter.py at each Zone.Trigger marker (tag HVRaid).
// BP equivalent: a Trigger Box with "On Actor Begin Overlap" -> Cast to player -> call the manager.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVZoneTrigger.generated.h"

class UBoxComponent;

UCLASS()
class GTAINDIA_API AHVZoneTrigger : public AActor
{
	GENERATED_BODY()

public:
	AHVZoneTrigger();

	/** Which raid zone this box starts (1..N, matches the zone:N tag of the markers). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Zones", meta = (ClampMin = "1"))
	int32 ZoneIndex = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UBoxComponent> Box = nullptr;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
