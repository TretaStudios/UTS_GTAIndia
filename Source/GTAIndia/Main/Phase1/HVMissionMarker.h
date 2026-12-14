// THE mission marker (the GTA pink circle). Put ONE in the level. On every mission step change it reads the step's
// MarkerTargetId (mission data asset), finds the UHVMarkerPointComponent with that TargetId (on Bhai, Gupta, a shop
// door, the van ...) or, failing that, an actor tagged with that id, and RELOCATES there (SetActorLocation).
// It is never attached to anything. Empty id = hidden. If the target walks, a light timer (UpdateInterval) re-moves it.
// BP equivalent: one actor BP bound to the mission manager's "On Step Changed" that does Set Actor Location.
// Art: make a Blueprint child of this class and set MarkerMesh's Static Mesh + Material (no art is in C++).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HVMissionMarker.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UHVMarkerPointComponent;

UCLASS(Blueprintable)
class GTAINDIA_API AHVMissionMarker : public AActor
{
	GENERATED_BODY()

public:
	AHVMissionMarker();

	virtual void Tick(float DeltaTime) override;

	/** Extra offset added to the target's marker point (world space). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker")
	FVector Offset = FVector::ZeroVector;

	/** Extra height (cm) above the target position. Also the designer offset for targets that have no marker point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	float HeightOffset = 0.f;

	/** true = relocate on a timer so the marker follows a moving target (Gupta walking home).
	 *  false = snap once on the step change (static targets, cheapest). The marker is NEVER attached to the target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission")
	bool bFollowTarget = false; // default OFF: relocate once per step change (the shopkeeper chasing the player must not drag the marker)

	/** Seconds between relocations while following (0.2 = 5 times a second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Mission", meta = (EditCondition = "bFollowTarget", ClampMin = "0.02"))
	float UpdateInterval = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker")
	bool bSpin = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker", meta = (EditCondition = "bSpin"))
	float SpinDegreesPerSecond = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker")
	bool bBob = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker", meta = (EditCondition = "bBob"))
	float BobHeight = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker", meta = (EditCondition = "bBob"))
	float BobSpeed = 2.f;

	/** Hide the circle while the player is closer than this (cm). 0 = never hide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker")
	float HideWhenPlayerWithin = 0.f;

	/** Currently pointed-at TargetId (read-only, for debugging). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Marker")
	FName CurrentTargetId;

	/** Show the 3D circle mesh (A3). Off = only the HUD's screen marker shows the destination. Dev menu: Mission > Markers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Marker")
	bool bShowWorldMesh = true;

	/** Applies bShowWorldMesh now (call after changing it at runtime). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Marker")
	void SetShowWorldMesh(bool bShow);

	/**
	 * Where the destination is right now (live, also for a walking target), plus Offset and HeightOffset.
	 * False = no destination (no target this step, clean-gate blocked, target destroyed). The HUD screen marker reads this.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Marker")
	bool GetCurrentTarget(FVector& OutLocation) const;

	/** Point the marker at a TargetId by hand (cutscenes, scripted moments). None hides it. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Marker")
	void SetTargetId(FName NewTargetId);

	/** Blueprint hooks: sound, particles, pop-in animation. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Marker")
	void OnMarkerShown();

	UFUNCTION(BlueprintImplementableEvent, Category = "Hafta|Marker")
	void OnMarkerHidden();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Assign the pink circle mesh + material here (in the Blueprint child). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Marker")
	TObjectPtr<UStaticMeshComponent> MarkerMesh;
private:
	TWeakObjectPtr<UHVMarkerPointComponent> ScreenTargetPoint;

	UHVMarkerPointComponent* FindPointById(FName Id) const;
private:
	UFUNCTION()
	void HandleStepChanged(FName NewStepId, const FText& Objective);
	UFUNCTION()
	void HandleMissionFailed();
	UFUNCTION()
	void HandleWantedBlockChanged(bool bBlocked);

	void SetMarkerShown(bool bShow);
	void FindTarget();
	/** Where the target is now: marker point component if present, else actor location. False if the target is gone. */
	bool ResolveTargetLocation(FVector& OutLocation) const;
	/** Relocate (SetActorLocation) to the target. Called once on show, then by the timer if bFollowTarget. */
	void RelocateToTarget();

	// Either one is set. Weak pointers only: the marker never owns, parents or attaches to the target.
	TWeakObjectPtr<UHVMarkerPointComponent> TargetPoint;
	TWeakObjectPtr<AActor> TargetActor;
	FVector BaseLocation = FVector::ZeroVector;
	FTimerHandle FollowTimer;
	bool bShown = false;
};
