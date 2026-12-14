// Witness -> alert marker bridge (A4). Lives outside Police/ on purpose (no police code changes): it listens to every
// witness's OnStateChanged and adds / removes an alert marker over him through UHVAlertMarkerSubsystem.
// Which states show an alert, and in which style, is DA_ScreenMarkers -> Witness State Styles
// (Witnessed / RunningToPhone / Calling -> "Alert"; any other state removes it).
// New witnesses (spawned later) are picked up by a re-scan of the police registry every RescanInterval seconds.
// BP equivalent: a manager actor with a looping timer: Get Witnesses -> Bind Event to On State Changed.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Police/HVWitnessComponent.h" // EHVWitnessState (read only)
#include "HVWitnessAlertBridge.generated.h"

UCLASS()
class GTAINDIA_API UHVWitnessAlertBridge : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Seconds between re-scans for new witnesses. */
	float RescanInterval = 1.f;

private:
	void Rescan();

	UFUNCTION()
	void HandleWitnessStateChanged(UHVWitnessComponent* Witness, EHVWitnessState NewState);

	void ApplyState(UHVWitnessComponent* Witness, EHVWitnessState State);

	FTimerHandle RescanTimer;
	TArray<TWeakObjectPtr<UHVWitnessComponent>> Bound;
	/** Witness owner -> its alert handle. */
	TMap<TWeakObjectPtr<AActor>, int32> Handles;
};
