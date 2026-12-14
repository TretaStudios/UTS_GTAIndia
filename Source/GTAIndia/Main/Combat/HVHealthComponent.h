// Health for anything that can be hurt (player, NPCs). Plan v4 section 6.2: team-aware, no friendly fire, regen,
// OnHealthChanged / OnDied. M2 and the shooting modules reuse this exact component.
// BP equivalent: an Actor Component Blueprint with Health variables and two Event Dispatchers, hooked to the owner's
// "Event AnyDamage".

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/HVTypes.h"
#include "HVHealthComponent.generated.h"

// BP equivalent: Event Dispatchers.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHVOnHealthChanged, float, NewHealth, float, Delta, AActor*, DamageCauser);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnDied, AActor*, Victim, AActor*, Killer);
/** Cover v2 step F: the PLAYER hit a member of his own team (a gang member / Bhai). Fires even if no damage is taken. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnPlayerTeamHit, AActor*, Player, float, Damage);
/** M5 gaps: a character with bCanBeDowned reached 0 HP (not dead: it can be revived). Causer may be null. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnDowned, AActor*, Victim, AActor*, Causer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnRevived, AActor*, Victim);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVHealthComponent();

	UFUNCTION(BlueprintPure, Category = "Hafta|Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Health")
	float GetHealthFraction() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Health")
	bool IsDead() const { return bIsDead; }

	/** Downed = 0 HP but alive (gang allies). Takes no damage until Revive(). Needs bCanBeDowned. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Health")
	bool IsDowned() const { return bIsDowned; }

	/** Gets a downed character up with this fraction of max health and fires OnRevived. No effect if not downed. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Health")
	void Revive(float HealthFraction = 0.5f);

	/** Down him now (dev menu / scripted). Only works with bCanBeDowned on, alive and not already down. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Health")
	void ForceDown(AActor* Causer = nullptr);

	/** False for same-team attackers (no friendly fire), dead or downed victims, or an owner with CanBeDamaged off. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Health")
	bool CanBeDamagedBy(const AActor* Causer) const;

	/** Does a punch from Causer land? CanBeDamagedBy, plus the player hitting his own team (step F: always counts). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Health")
	bool CanBeHitBy(const AActor* Causer) const;

	/** The player (Causer) hitting this character of his own team. */
	bool IsPlayerTeamHit(const AActor* Causer) const;

	UFUNCTION(BlueprintCallable, Category = "Hafta|Health")
	void Heal(float Amount);

	/** Back to full health, alive again (checkpoint respawn, revive). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Health")
	void ResetHealth();

	/** Instant death, ignores team. Dev menu / scripted deaths. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Health")
	void Kill(AActor* Killer = nullptr);

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Health")
	FHVOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Health")
	FHVOnDied OnDied;

	/** At 0 HP with bCanBeDowned: fires instead of OnDied. BP equivalent: Event Dispatcher. */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Health")
	FHVOnDowned OnDowned;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Health")
	FHVOnRevived OnRevived;

	/** The player hit this same-team character (step F: gang grudge). BP equivalent: Event Dispatcher. */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Health")
	FHVOnPlayerTeamHit OnPlayerTeamHit;

	/**
	 * Friendly fire exception for the PLAYER only (step F): his hits on this same-team character do damage.
	 * NPC-on-NPC hits inside a team stay harmless. Gang NPCs switch it on at BeginPlay (Bhai: off = invulnerable).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health")
	bool bPlayerFriendlyFire = false;

	// --- Tuning ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health")
	float MaxHealth = 100.f;

	/** Copied from the owner's team (IGenericTeamAgentInterface) at BeginPlay when it has one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health")
	EHVTeam Team = EHVTeam::Civilian;

	/** Player: on. NPCs: off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health")
	bool bRegenerates = false;

	/** Seconds after the last hit before regen starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health", meta = (EditCondition = "bRegenerates"))
	float RegenDelay = 4.f;

	/** Health per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health", meta = (EditCondition = "bRegenerates"))
	float RegenRate = 25.f;

	/** Tick this component never has; regen runs from a 10 Hz timer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health", meta = (EditCondition = "bRegenerates"))
	float RegenStep = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health")
	bool bAllowFriendlyFire = false;

	/** At 0 HP go "downed" (OnDowned) instead of dead, until Revive(). The gang controller switches it on for followers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Health")
	bool bCanBeDowned = false;

	/**
	 * Damage can't take health below this (runtime, not saved). The finisher sets 1 on the enemy you are chaining
	 * perfect punches on, so the FINISH prompt can open instead of him dying. Kill() ignores it. 0 = off.
	 */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Hafta|Health")
	float MinHealthFloor = 0.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Headshot (bone name check on OnTakePointDamage) is intentionally not here yet - M3 adds it.
	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void StartRegen();
	void RegenTick();
	void EnterDowned(AActor* Causer);

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Health")
	float Health = 100.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Health")
	bool bIsDead = false;

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Health")
	bool bIsDowned = false;

	FTimerHandle RegenDelayTimer;
	FTimerHandle RegenTimer;
};
