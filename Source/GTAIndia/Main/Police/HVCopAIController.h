// A cop's brain (havaldar and chowki guards), Police v2 (Docs/Police/Plan_v2.md).
//
// Split of work (user decision 2026-11-27: Behavior Tree, mobile-safe):
//   - THIS controller decides WHAT the cop does: reacts to events (report filed, crime seen/heard, officer attacked,
//     dispatch, bribe), runs the warning strikes and the crime-level ladder, and writes the result to the Blackboard
//     key CopMode (SetState).
//   - BT_Cop (HVCopBehaviorTree.h) picks the branch for CopMode and calls BeginAction / TickAction / EndAction at
//     10 Hz; its sense service calls SenseTick every 0.25 s.
//
// States:
//   AtChowki / Guarding (post) --report--> Patrol (route or roam)   |  Responding: dispatched to the phone booth
//   Patrol --sees a match--> Suspicious ("Ae, idhar aa!") --> Questioning (bribe / deny) --> Watching --> warning
//   Strikes (2026-11-27): each encounter or violation = 1 strike; TakedownStrikes = takedown, one before by chance.
//   Crime ladder (Police v2): level 1 / 2 = weighted roll (shout / warn / takedown) shaped by personality;
//   level 3+ (hit an officer, gunfire) = Combat: every cop nearby joins, lathi cops melee (one at a time), the
//   pistol cop draws and shoots in bursts.  Chase = lathi takedown -> Arresting (mission failed).
//   Lost for LoseSightTime -> Search (last-seen spot) -> home state.   Bribed: ignores you BribeIgnoreTime.
// BP equivalent: an AI Controller Blueprint running a Behavior Tree, with Event Dispatcher bindings and Blackboard sets.

#pragma once

#include "CoreMinimal.h"
#include "AI/HVNPCAIController.h"
#include "Core/HVTypes.h"
#include "HVCopAIController.generated.h"

class AHVCop;
class AHVPlayerCharacter;
class UHVPoliceTuning;
struct FHVCopResponseWeights;

/** Saved in the Blackboard (CopMode). Append new values at the END only (assets store the numbers). */
UENUM(BlueprintType)
enum class EHVCopState : uint8
{
	AtChowki,     // havaldar waiting for a report
	Patrol,
	Suspicious,   // walking up to you after "Ae, idhar aa!"
	Questioning,  // the bribe / deny dialogue is open
	Watching,     // after the dialogue: watches you for QuestionTime
	Bribed,
	Chase,        // takedown (lathi + arrest)
	Search,
	Arresting,
	Guarding,     // chowki guard at his post
	Responding,   // dispatched to a phone call
	Combat        // level 3+: lathi or pistol, every cop nearby
};

/** What a BT_Cop branch runs (the task's Action). */
UENUM(BlueprintType)
enum class EHVCopAction : uint8
{
	Guard,
	Patrol,
	Approach,
	Question,
	Search,
	Fight,
	Arrest
};

UENUM(BlueprintType)
enum class EHVCopViolation : uint8
{
	Sighting,     // spotted you matching the report
	Crime,        // saw / heard a crime
	RanAway,      // ran while questioned / watched
	IgnoredCall   // walked off after "Ae, idhar aa!"
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnCopStateChanged, EHVCopState, NewState, int32, Strikes);

UCLASS()
class GTAINDIA_API AHVCopAIController : public AHVNPCAIController
{
	GENERATED_BODY()

public:
	AHVCopAIController(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	EHVCopState GetCopState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	int32 GetStrikes() const { return Strikes; }

	/** What this cop adds to the HUD wanted state. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	EHVWantedState GetWantedContribution() const;

	/** HUD arrest bar: 0..1 while he is closing the cuffs on you, 1 once he arrests (Arresting). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	float GetArrestProgress() const;

	/** Dev menu: force a state (Patrol / Suspicious / Chase / Search / Combat / Guarding). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void DebugForceState(EHVCopState NewState);

	/** Dev menu / checkpoint: back to strike 0. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police")
	void ResetStrikes() { Strikes = 0; }

	// --- Called by UHVPoliceMemorySubsystem ---

	/** Free to answer a phone call (not busy with the player, alive). */
	bool IsFreeForDispatch() const;

	/** Go to a reported spot (phone booth), look around, then patrol. */
	void Dispatch(const FVector& Location);

	/** Level 3+: fight the target (lathi / pistol). */
	void EnterCombat(AActor* Target);

	// --- Called by BT_Cop nodes (HVCopBehaviorTree.h) ---

	/** Sight + match decisions. Returns the next sense interval (seconds). */
	float SenseTick();
	void BeginAction(EHVCopAction Action);
	void TickAction(EHVCopAction Action);
	void EndAction(EHVCopAction Action);
	float GetActionInterval() const;

	/** The BT branch running now (dev menu). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	EHVCopAction GetCurrentAction() const { return CurrentAction; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Police")
	FHVOnCopStateChanged OnCopStateChanged;

	// AHVNPCAIController: a cop never runs away; being hit = "officer attacked".
	virtual void HandlePawnDamaged(AActor* InAttacker, float Damage) override;

	// Shooter brain gun hooks: the pistol cop's bursts / holster-free stop / reload.
	virtual void ShooterFire(float Now) override;
	virtual void ShooterHoldFire() override;
	virtual void ShooterReload(float BelowFraction) override;
	virtual void ShooterSuppress(float Now, AActor* Target) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// --- Event handlers (BP: bound custom events) ---
	UFUNCTION() void HandleReportFiled(const FHVSuspectProfile& Profile);
	UFUNCTION() void HandlePoliceCrime(AActor* Criminal, AActor* Victim, FVector Location, EHVCrimeType Type, int32 Level);
	UFUNCTION() void HandleMissionEvent(FName EventName);
	UFUNCTION() void HandleDialogueEnded();

	void StartBrain();
	void SetState(EHVCopState NewState);
	EHVCopState GetHomeState() const;
	void Violation(EHVCopViolation Reason);
	bool ShouldTakedown() const;
	void EndEngagementWithWarning();
	void ChooseResponse(int32 Level);
	FHVCopResponseWeights GetPersonalityMultiplier() const;

	void TickGuard();
	void TickPatrol();
	void TickSuspicious();
	void TickQuestioning();
	void TickWatching();
	void TickChase(float Dt);
	void TickCombat(float Dt);
	void TickSearch(float Dt);

	bool CanSeePlayer(bool bAnyDirection) const;
	bool TrySightingEngage();
	void UpdateSighting();
	void BeginTakedown();
	/** Fill the arrest hold while in range and allowed, drain it otherwise. True = full (arrest now). */
	bool UpdateArrestHold(float Dt, float Dist, bool bAllowed);
	void BeginArrest();
	void FinishArrest();
	/** bIgnoreSight: covering fire (shoot into his cover even without seeing him). */
	void TryShoot(float Now, bool bIgnoreSight = false);
	bool HasClearLineOfFire() const;
	bool MeleeApproachAndSwing(float Dist, float Now);
	void LeaveFight();

	void MoveToPoint(const FVector& Location, float Acceptance) { MoveToPointThrottled(Location, Acceptance, 1.f); }
	void MoveToPlayer(float Acceptance);
	void Bark(FName Key) const;
	float StateTime() const;
	float PlayerDistance() const;
	float PlayerSpeed() const;
	bool IsPlayerBusyElsewhere() const;

	AHVCop* GetCop() const;
	AHVPlayerCharacter* GetPlayer() const;
	const UHVPoliceTuning* GetTuning() const;

	EHVCopState State = EHVCopState::AtChowki;
	EHVCopAction CurrentAction = EHVCopAction::Guard;
	int32 Strikes = 0;
	float StateStartTime = 0.f;
	float CooldownUntil = -1000.f;
	float BribedUntil = -1000.f;
	float LastSeenTime = -1000.f;
	float LastAttackTime = -1000.f;
	float CallDistance = 0.f;
	float ArrestHold = 0.f;
	float WaitUntil = -1000.f;
	float NextLookTime = 0.f;
	float NextShotTime = 0.f;
	int32 BurstLeft = 0;
	int32 PatrolIndex = 0;
	int32 PatrolDir = 1;
	// Patrol walk list, built once when Patrol starts (route points + curve steps). Wait = stop at that one.
	TArray<FVector> RouteWaypoints;
	TArray<bool> RouteWait;
	void BuildRouteWaypoints();
	// Answering a call along the route: walk RouteWaypoints from RouteLegIndex to RouteLegEnd, then straight to the spot.
	bool bRouteLeg = false;
	int32 RouteLegIndex = 0;
	int32 RouteLegEnd = 0;
	void TryStartRouteLeg(const FVector& Destination);
	int32 ClosestWaypoint(const FVector& Location, float& OutDist) const;
	bool bSeesPlayer = false;
	bool bReachedSearchSpot = false;
	bool bBribePaid = false;
	bool bBribeFailed = false;
	bool bDialogueStarted = false;
	bool bHasRoamGoal = false;
	bool bInvestigating = false; // Search that started from a phone call (spotting you = chase)
	FVector SearchSpot = FVector::ZeroVector;
	FVector RoamGoal = FVector::ZeroVector;
	FTimerHandle ArrestTimer;
	FTimerHandle StartTimer;
	double LastActionTime = 0.0;
};
