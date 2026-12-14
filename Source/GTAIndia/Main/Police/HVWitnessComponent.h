// A civilian who can witness the player's crimes (plan v4 section 6.10). Add it to any NPC (BP_Witness).
//   Idle -> Witnessed (cower) -> RunningToPhone -> Calling (PhoneCallDuration, bar over his head) -> Reported
//   Police v2 (2026-11-27):
//   - Reached by the player (runner or a scared bystander): Holding (frozen, begging, WitnessHoldTime) ->
//     ScaredRun (sprint to an AHVSafeSpot) -> cower there -> Idle. A runner who was reached is Silenced.
//   - A punch swing near the runner: Silenced at once -> ScaredRun.
//   - The runner is killed / silenced: the call fails; another witness who SAW it retries (UHVPoliceMemorySubsystem).
//   Bystander: Witnessed (cower) -> Fleeing (walks away from the player) -> Idle
// The police memory subsystem decides who is the runner (closest who SAW it). No Tick: a 10 Hz timer runs only
// during an incident, so idle witnesses cost nothing.
// BP equivalent: an Actor Component Blueprint with a state enum, a looping "Set Timer by Event" and AI MoveTo.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/HVTypes.h"
#include "HVWitnessComponent.generated.h"

class AHVPhoneBooth;
class UHVPoliceTuning;

UENUM(BlueprintType)
enum class EHVWitnessState : uint8
{
	Idle,
	Witnessed,       // cowering right after the crime (runner)
	RunningToPhone,
	Calling,
	Reported,
	Silenced,
	Cowering,        // bystander
	Fleeing,         // bystander
	Holding,         // reached by the player: frozen, begging (Police v2)
	ScaredRun        // sprinting to a safe spot (Police v2)
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnWitnessStateChanged, UHVWitnessComponent*, Witness, EHVWitnessState, NewState);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVWitnessComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVWitnessComponent();

	// --- Called by UHVPoliceMemorySubsystem ---

	/** Free to react to a new crime (idle / done, alive, not scared for good). */
	bool CanTakeIncident() const;

	/** Did he notice the crime? bOutSaw = in view with line of sight (a gunshot can also just be heard). */
	bool PerceiveCrime(AActor* Criminal, FVector Location, EHVCrimeType Type, float& OutDistance, bool& bOutSaw) const;

	/** What he can describe from that distance (only if he saw it). */
	FHVSuspectProfile BuildSnapshot(AActor* Criminal, FVector Location, float Distance, bool bSaw) const;

	/** bFirstToNotice: he shouts the "saw it" line. */
	void StartAsRunner(const FHVSuspectProfile& Snapshot, bool bFirstToNotice);
	void StartAsBystander(bool bShout);

	/** A punch swing near him. */
	void HandleThreat(FVector Location);

	/** Saw the crime earlier and can still go and call (not scared for good, alive, not already running). */
	bool CanRetryCall() const;

	/** The first caller was lost: run to the phone with his own snapshot (no cower first). */
	void StartAsRetryRunner(const FHVSuspectProfile& Snapshot);

	/** Dev menu: silence him now (as if caught). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Witness")
	void ForceSilence();

	// --- Queries ---

	UFUNCTION(BlueprintPure, Category = "Hafta|Witness")
	EHVWitnessState GetState() const { return State; }

	/** He is running to the phone or on the phone. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Witness")
	bool IsRunner() const { return State == EHVWitnessState::Witnessed || State == EHVWitnessState::RunningToPhone || State == EHVWitnessState::Calling; }

	/** Mid-incident (the checkpoint waits until nobody is). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Witness")
	bool IsBusy() const { return IsRunner() || State == EHVWitnessState::Cowering || State == EHVWitnessState::Holding; }

	/** Frozen or running scared (self-defense leaves him alone). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Witness")
	bool IsScared() const { return State == EHVWitnessState::Holding || State == EHVWitnessState::ScaredRun; }

	/** 0..1 while Calling (the HUD bar over his head), else 0. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Witness")
	float GetCallProgress() const;

	/** Bar anchor: owner location + this offset (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FVector BarOffset = FVector(0.f, 0.f, 120.f);

	/** Speaker-specific line keys (rows in the tuning BarkTable). A female witness can use other rows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName SawLine = TEXT("Wit_Saw");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName RunnerLine = TEXT("Wit_Runner");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName CallingLine = TEXT("Wit_Calling");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName ReportedLine = TEXT("Wit_Reported");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName CaughtLine = TEXT("Wit_Caught");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName ScaredLine = TEXT("Wit_Scared");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName CowerLine = TEXT("Wit_Cower");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName GunshotLine = TEXT("Wit_Gunshot");

	/** Police v2: frozen in front of the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName BegLine = TEXT("Wit_Beg");

	/** Police v2: starts the scared run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName RunAwayLine = TEXT("Wit_RunAway");

	/** Police v2: the first caller was lost and this one goes to the phone instead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Witness")
	FName RetryLine = TEXT("Wit_Retry");

	/** Fires on every state change (BP: play an anim / sound). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Witness")
	FHVOnWitnessStateChanged OnStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void SetState(EHVWitnessState NewState);
	void StartTimer();
	void StopTimer();
	void Think(); // 10 Hz while active
	void BeginRunToPhone();
	void BeginCall();
	void FinishCall();
	void Silence(bool bScared);
	void BeginHold(bool bWasRunner);
	void BeginScaredRun(bool bBark);
	void LoseCall(); // the runner stops being the caller (dead / silenced): someone else may retry
	void BeginFlee();

	UFUNCTION()
	void HandleOwnerDied(AActor* Victim, AActor* Killer);
	void GoIdle();
	void SetCowering(bool bCower);
	void Bark(FName Key) const;
	bool IsOwnerDead() const;
	APawn* GetPlayer() const;
	const UHVPoliceTuning* GetTuning() const;
	AHVPhoneBooth* FindNearestBooth() const;
	bool MoveTo(const FVector& Location, float Acceptance);
	void StopMove();

	EHVWitnessState State = EHVWitnessState::Idle;
	FHVSuspectProfile PendingReport;
	TWeakObjectPtr<AHVPhoneBooth> TargetBooth;
	FVector CallPoint = FVector::ZeroVector;
	FTimerHandle ThinkTimer;
	float StateStartTime = 0.f;
	bool bScaredForGood = false;   // silenced witnesses never report again
	bool bHeardOnly = false;
	bool bShoutPending = false;
	bool bHoldWasRunner = false;
	bool bReachedSafeSpot = false;
	FVector ScaredGoal = FVector::ZeroVector;
};
