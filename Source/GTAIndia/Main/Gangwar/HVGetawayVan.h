// The getaway van's door (Phase 2 end). Interact with Bhai close by, once the last zone is reached -> Raid_VanReached ->
// the mission's RaidComplete step -> MISSION PASSED card (cops down / time) -> the slice-complete end screen.
// Bhai too far -> the prompt says so (DA_RaidEncounter -> Van Blocked Text) and Interact does nothing.
// Placed by Content/Main/Python/setup_raid_encounter.py at the Van.Interact marker (tag HVRaid). The van MESH is the
// level's own blockout; this actor is only the door the player talks to.
// BP equivalent: an Actor with a Sphere Collision that implements the "Interactable" Blueprint Interface.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Phase1/HVInteractable.h"
#include "HVGetawayVan.generated.h"

class USphereComponent;

UCLASS()
class GTAINDIA_API AHVGetawayVan : public AActor, public IHVInteractable
{
	GENERATED_BODY()

public:
	AHVGetawayVan();

	// IHVInteractable
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	virtual FText GetPromptText_Implementation() const override;

	/** Bhai is close enough to leave (DA_RaidEncounter -> Bhai Van Radius). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Raid|Van")
	bool IsBhaiClose() const;

	/** The player's interaction scan finds Pawn-type shapes: this sphere is one (query only, blocks nothing). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<USphereComponent> InteractVolume = nullptr;

private:
	class AHVEncounterManager* GetEncounter() const;
};
