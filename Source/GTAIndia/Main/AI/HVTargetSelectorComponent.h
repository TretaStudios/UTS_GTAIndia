// Picks WHO a gunman shoots at (M5 gaps). Team-aware and reusable by any AI controller: it never mentions cops or
// gang. It looks at every character the owner's pawn is hostile to (AHVCharacterBase::GetTeamAttitudeTowards) and
// chooses one:
//   - dead or DOWNED characters are never targets;
//   - an ally (a non-player hostile) who is closer than the player by AllyCloserMargin is taken at once;
//   - otherwise the PLAYER is chosen PlayerTargetChance of the time, else the nearest visible ally;
//   - the choice is STICKY: kept at least TargetHoldTime seconds (unless it dies / goes down / leaves range);
//   - it re-checks every RecheckInterval seconds (traces only then), and remembers where the target was last seen.
// The controller owning it still does its own 10 Hz line-of-sight for the shooting itself.
// All numbers live in FHVTargetingTuning, so every brain (raid cops now, other missions later) owns its own values.
// BP equivalent: an Actor Component with a "Pick Target" function called from a timer, plus a struct variable.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HVTargetSelectorComponent.generated.h"

class AAIController;
class AHVCharacterBase;

USTRUCT(BlueprintType)
struct GTAINDIA_API FHVTargetingTuning
{
	GENERATED_BODY()

	/** Seconds between two target checks (the only time line-of-sight traces run). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting", meta = (ClampMin = "0.1"))
	float RecheckInterval = 0.5f;

	/** Chance (0..1) of choosing the player when both the player and an ally are visible and the ally is not clearly closer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting", meta = (ClampMin = "0", ClampMax = "1"))
	float PlayerTargetChance = 0.6f;

	/** An ally this much (cm) closer than the player is always chosen over the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting", meta = (ClampMin = "0"))
	float AllyCloserMargin = 300.f;

	/** A target is kept at least this long (s), unless it dies, goes down or leaves range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting", meta = (ClampMin = "0"))
	float TargetHoldTime = 3.f;

	/** Nobody further than this (cm) is a target (engage range). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting", meta = (ClampMin = "300"))
	float MaxRange = 4000.f;

	/**
	 * Phase 2 (appended): when the ally this picks is Bhai (GangRole Boss), he is kept only this share of the time;
	 * otherwise the player / another ally is taken. 1 = like any ally, 0 = never Bhai while someone else is visible.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting", meta = (ClampMin = "0", ClampMax = "1"))
	float BossTargetWeight = 0.5f;
};

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVTargetSelectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVTargetSelectorComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Targeting")
	FHVTargetingTuning Tuning;

	/**
	 * Call from the owner's AI tick (10 Hz is fine): validates the current target every call (cheap), and does the
	 * real pick + line-of-sight traces only once per RecheckInterval. Returns the current target (may be null).
	 */
	AActor* Update(float Now);

	UFUNCTION(BlueprintPure, Category = "Hafta|Targeting")
	AActor* GetTarget() const { return Target.Get(); }

	/** Where the target was last seen (the search spot). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Targeting")
	FVector GetLastKnownLocation() const { return LastKnownLocation; }

	/** The owner's own sight check saw the target now: refresh the last known spot. */
	void NoteTargetSeen();

	/** An attacker hit us: shoot him at once (still sticky for TargetHoldTime). Ignored if he is not a valid target. */
	void ForceTarget(AActor* NewTarget, float Now);

	/** Forget the target and the last known spot. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Targeting")
	void Reset();

	/** Alive, not downed and a character. Anything else is never a target. */
	static bool IsValidTargetActor(const AActor* Candidate);

private:
	AAIController* GetAI() const;
	AHVCharacterBase* GetBody() const;
	bool IsHostile(const AHVCharacterBase* Body, const AActor* Other) const;
	static bool IsBoss(const AHVCharacterBase* Candidate);

	TWeakObjectPtr<AActor> Target;
	FVector LastKnownLocation = FVector::ZeroVector;
	float NextCheckTime = 0.f;
	float AcquireTime = -1000.f;
};
