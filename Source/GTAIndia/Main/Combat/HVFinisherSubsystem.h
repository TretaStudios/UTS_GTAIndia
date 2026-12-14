// World-wide "a finisher is playing" flag. Everyone else's punches and gunfire wait while it is on (the AI holds its
// attacks), so the cinematic is never interrupted. UHVCombatComponent::RequestAttack and AHVWeaponBase::FireTrigger ask it.
// BP equivalent: a variable on the Game Mode that every attack Branch checks.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HVFinisherSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnFinisherStateChanged, AActor*, Attacker, AActor*, Victim);

UCLASS()
class GTAINDIA_API UHVFinisherSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void BeginFinisher(AActor* Attacker, AActor* Victim);
	void EndFinisher();

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	bool IsFinisherActive() const { return ActiveAttacker.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	AActor* GetVictim() const { return ActiveVictim.Get(); }

	/** True when Actor must not start an attack / shot now (a finisher plays and Actor isn't its attacker). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	bool ShouldHoldAttacks(const AActor* Actor) const;

	/** Static shortcut for hot paths (no subsystem in the world = never hold). */
	static bool IsHoldingAttacks(const AActor* Actor);

	/** BP equivalent: Event Dispatchers (music sting, HUD hide...). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Finisher")
	FHVOnFinisherStateChanged OnFinisherStarted;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Finisher")
	FHVOnFinisherStateChanged OnFinisherEnded;

private:
	TWeakObjectPtr<AActor> ActiveAttacker;
	TWeakObjectPtr<AActor> ActiveVictim;
};
