// Base AI controller for every NPC (Police v2, Docs/Police/Plan_v2.md section 0).
//   - Self-defense: hit by someone -> a bravery roll (AHVNPCCharacter::Bravery) decides FIGHT (fists, via the
//     CombatComponent) or RUN (cower 1 s, then run to an AHVSafeSpot). A fighter re-rolls his nerve every few
//     seconds and breaks and runs when hurt. Runs on a 10 Hz timer ONLY while it is active, so calm NPCs cost nothing.
//   - Shared movement helpers (throttled AI MoveTo, ALS walk/run + facing) that the cop controller reuses.
// Class tree: AAIController -> AHVNPCAIController -> AHVCopAIController (cops run a Behavior Tree on top).
// BP equivalent: an AI Controller Blueprint with an "Event Any Damage" on the pawn, a state enum and a looping timer.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Library/ALSCharacterEnumLibrary.h"
#include "HVNPCAIController.generated.h"

class AHVNPCCharacter;

/** Mirrors the engine's ECrowdAvoidanceQuality (which isn't a UENUM, so it can't be a UPROPERTY). */
UENUM(BlueprintType)
enum class EHVCrowdQuality : uint8
{
	Low,
	Medium,
	Good,
	High
};

UENUM(BlueprintType)
enum class EHVSelfDefenseState : uint8
{
	None,
	Cower,   // short flinch before running
	Fight,   // punches back
	Flee     // runs to a safe spot
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnSelfDefenseChanged, EHVSelfDefenseState, NewState);

UCLASS()
class GTAINDIA_API AHVNPCAIController : public AAIController
{
	GENERATED_BODY()

public:
	/** Takes the ObjectInitializer so the path-following component can be swapped for UCrowdFollowingComponent (crowd avoidance).
	 *  EVERY child controller must pass its ObjectInitializer up to here. BP equivalent: "Detour Crowd AI Controller" parent. */
	AHVNPCAIController(const FObjectInitializer& ObjectInitializer);

	// --- Crowd avoidance (Hafta|NPC|Crowd): NPCs steer around each other instead of pushing / sticking. Read on possess. ---

	/** Master switch for this controller type (turn off if a type looks slidey with ALS). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd")
	bool bUseCrowdAvoidance = true;

	/** Low = cheapest; Medium (default) / Good / High see more neighbours. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd")
	EHVCrowdQuality AvoidanceQuality = EHVCrowdQuality::Medium;

	/** How strongly he keeps apart from others (0 = off). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd", meta = (ClampMin = "0"))
	float SeparationWeight = 2.f;

	/** My avoidance group (a bit index 0..31). Guards use GuardAvoidanceGroup. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd", meta = (ClampMin = "0", ClampMax = "31"))
	int32 AvoidanceGroup = 0;

	/** Bit index of the group every gang Guard is in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd", meta = (ClampMin = "0", ClampMax = "31"))
	int32 GuardAvoidanceGroup = 1;

	/** Bit mask of groups he does NOT steer around (the others steer around him). 0 = avoids everyone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd")
	int32 GroupsToIgnoreMask = 0;

	/** Bhai (GangRole Boss) ignores the guards' group, so guards steer around him and he never steers around them. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Crowd")
	bool bBossIgnoresGuards = true;

	/** AHVNPCCharacter calls this on every hit it takes. Virtual: cops react as "officer attacked" instead. */
	virtual void HandlePawnDamaged(AActor* InAttacker, float Damage);

	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|SelfDefense")
	EHVSelfDefenseState GetSelfDefenseState() const { return DefenseState; }

	/** Ends fighting / fleeing now (back to normal). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|SelfDefense")
	void StopSelfDefense();

	UPROPERTY(BlueprintAssignable, Category = "Hafta|NPC|SelfDefense")
	FHVOnSelfDefenseChanged OnSelfDefenseChanged;

	/** Where to run from Threat: the best AHVSafeSpot, else a NavMesh point Distance away from the threat. */
	static FVector FindFleePoint(UWorld* World, const FVector& From, const FVector& Threat, float Distance);

	/** Gunfight from cover (Docs/Combat/Plan_Cover.md). Any gunman controller drives it from its AI tick. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<class UHVShooterBrainComponent> ShooterBrain = nullptr;

	// --- Gun hooks the shooter brain calls (each gunman type shoots its own way). Base: no gun, do nothing. ---

	/** One fire attempt now (bursts, sight and friendly-fire checks are the controller's). */
	virtual void ShooterFire(float Now) {}
	/** Stop shooting (gun down). */
	virtual void ShooterHoldFire() {}
	/** Reload if the magazine is below this fraction. */
	virtual void ShooterReload(float BelowFraction) {}
	/** Covering fire (step D): fire at Target even without a clear sight (bullets into his cover), wider spread. */
	virtual void ShooterSuppress(float Now, AActor* Target) { ShooterFire(Now); }

protected:
	friend class UHVShooterBrainComponent; // uses the movement / facing helpers below
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Movement helpers (shared with the cop controller) ---

	/** AI MoveTo a point, re-pathing at most every RepathInterval seconds while already moving. */
	void MoveToPointThrottled(const FVector& Location, float Acceptance, float RepathInterval = 1.f);

	/** AI MoveTo an actor (follows it), re-pathing at most every RepathInterval seconds. */
	void MoveToActorThrottled(AActor* Target, float Acceptance, float RepathInterval = 0.5f);

	/** ALS: face the way he walks, at this gait. Clears the focus. */
	void UseMovingStyle(EALSGait Gait);

	/** ALS: body turns with the control rotation, which turns to Target (SetFocus). */
	void UseFacingStyle(AActor* Target);

	/** ALS "Aiming" rotation mode at Target: the gun overlay raises to the aim pose (same as the player holding AIM). */
	void UseAimingStyle(AActor* Target);

	/** Stand / crouch (the placeholder cower). */
	void SetCrouched(bool bCrouch);

	AHVNPCCharacter* GetNPC() const;

	float LastMoveRequestTime = -1000.f;

private:
	void ApplyCrowdSettings();
	void SetDefenseState(EHVSelfDefenseState NewState);
	void DefenseTick();
	void StartFleeing();
	bool CanFightBack() const;

	EHVSelfDefenseState DefenseState = EHVSelfDefenseState::None;
	TWeakObjectPtr<AActor> Attacker;
	FTimerHandle DefenseTimer;
	float StateStartTime = 0.f;
	float LastHitTime = 0.f;
	float NextCourageCheck = 0.f;
	float LastSwingTime = -1000.f;
	FVector FleeGoal = FVector::ZeroVector;
};
