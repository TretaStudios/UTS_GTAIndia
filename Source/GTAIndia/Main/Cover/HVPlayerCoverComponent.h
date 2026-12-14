// The player's side of cover (Cover v2 step B, GTA V style). Lives on AHVPlayerCharacter, drives its UHVCoverUserComponent:
//   COVER button: lit when a free cover point is near in front of the camera, greyed (but still shown) when not.
//   Press it:     he walks (close) or runs (far) to the point on the NavMesh, then takes cover. Any stick input cancels.
//   In cover:     the stick slides him along the cover; pushing it away from the cover (or COVER again) leaves.
//   AIM:          peeks (low: stands up; high: steps out) with normal ALS aiming; let go = back into cover.
//   FIRE (no AIM): pops out, shoots, and ducks back FirePeekReturnDelay after the last shot.
// Works with any equipped weapon: the cover pose is below the weapon overlay. Numbers: DA_CoverTuning -> Player.
// BP equivalent: an Actor Component Blueprint on the player with Tick + the button's "Is Enabled" binding.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "HVPlayerCoverComponent.generated.h"

class AHVCoverPoint;
class UHVCoverUserComponent;
class UHVCoverTuning;

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVPlayerCoverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVPlayerCoverComponent();

	/** The COVER button: leave cover / cancel the run / go to the nearest cover. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Cover")
	void PressCover();

	/** Should the COVER button be lit? (a cover point is in reach, or he is already in cover / on the way) */
	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsCoverButtonActive() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsInCover() const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Cover")
	bool IsApproaching() const { return ApproachPoint.IsValid(); }

	/**
	 * Movement input from the stick / keys, in world space. Returns true when cover used it (in cover: slide along it),
	 * so the normal walk must NOT also get it. While running to cover, real input cancels the run (returns false).
	 */
	bool ConsumeMoveInput(const FVector& WorldInput);

	/** FIRE pressed / released (from AHVPlayerCharacter::Punch / ReleaseAttack). */
	void NotifyFirePressed();
	void NotifyFireReleased();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleAimChanged(bool bAiming);

	void StartApproach(AHVCoverPoint* Point);
	void CancelApproach();
	void ArriveAtCover();
	void LeaveCover();
	void UpdatePeek();
	void EndFirePeek();
	bool WantsPeek() const;
	UHVCoverUserComponent* GetUser() const;
	const UHVCoverTuning* GetTuning() const;

	TWeakObjectPtr<AHVCoverPoint> ApproachPoint;
	TArray<FVector> ApproachPath; // NavMesh path corners still ahead
	TWeakObjectPtr<AHVCoverPoint> NearbyPoint; // what the button would take (checked every ButtonCheckInterval)
	float NextButtonCheck = 0.f;
	float ApproachStart = 0.f;
	EALSGait GaitBeforeApproach = EALSGait::Running;
	FVector PendingInput = FVector::ZeroVector;
	float AwayTime = 0.f;
	bool bAimHeld = false;
	bool bFirePeek = false;
	FTimerHandle FirePeekTimer;
};
