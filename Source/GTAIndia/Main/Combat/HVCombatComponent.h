// Melee combat for any character (player, Gupta): 3-hit combo from montages, input buffer, timed hit sphere,
// soft lock-on, hit-stop, stagger + shove on the victim. Numbers come from a UHVMeleeDataAsset.
// The pistol joins this component in M3.
// BP equivalent: an Actor Component Blueprint: "Play Anim Montage" + "Set Timer by Event" for the hit frame +
// "Sphere Overlap Actors" + "Apply Damage", with the combo index kept in an Integer variable.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/HVMeleeData.h"
#include "HVCombatComponent.generated.h"

class UAnimMontage;
class UCameraShakeBase;

// BP equivalent: Event Dispatchers.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnAttackStarted, int32, ComboIndex, UAnimMontage*, Montage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnMeleeHit, AActor*, Victim, float, Damage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHVOnHitReceived, AActor*, Attacker);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVCombatComponent();

	/**
	 * The attack input (player punch button, Gupta's AI). Starts the combo, or - while an attack plays - buffers the
	 * press so the next attack chains in. Returns true if the press was accepted.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	bool RequestAttack();

	/** Stops the current attack (montage + timers). Used when staggered, surrendering, dying. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void CancelAttack();

	/** Called on the VICTIM by the attacker's hit: cuts its attack, staggers, shoves, and reacts: the hit-react montage
	 *  if one is assigned, else the hit body part flinches (UHVHitReactComponent) at HitLocation / HitBone. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Combat")
	void ReceiveHit(AActor* Attacker, float ShoveImpulse, UAnimMontage* HitReactOverride = nullptr,
		FVector HitLocation = FVector::ZeroVector, FName HitBone = NAME_None);

	/** True while the current attack's hit box is live (between HitTime and HitTime + HitWindowLength). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool IsHitWindowOpen() const { return bWindowOpen; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool IsAttacking() const { return bAttacking; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	bool IsStaggered() const { return bStaggered; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Combat")
	int32 GetComboIndex() const { return ComboIndex; }

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Combat")
	FHVOnAttackStarted OnAttackStarted;

	/** Fires once per victim hit (the player uses it to flag the crime for witnesses). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Combat")
	FHVOnMeleeHit OnMeleeHit;

	/** Fires when this character is hit by someone (the HUD shows that attacker's health bar). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Combat")
	FHVOnHitReceived OnHitReceived;

	/** Tuning asset (DA_Melee_Player / DA_Melee_Gupta). Empty = this character can't attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Combat")
	TObjectPtr<UHVMeleeDataAsset> MeleeData = nullptr;

	/** Draw the hit box / sphere every sweep (PC only, not on phones). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Combat")
	bool bDebugDraw = false;

	/** Dev menu: draw every fighter's hit box (PC only). */
	static bool bDebugDrawAll;

	/** Dev switch to feel the difference. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Combat")
	bool bEnableHitStop = true;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void StartAttack(int32 Index);
	void DoHit();            // HitTime reached: FrontSphere check, or open the swept hit window
	void TraceStep();        // one sweep of the hit box along the limb's path since the last step
	void CloseHitWindow();
	bool ComputeTraceBox(const FHVMeleeAttack& Attack, FVector& OutCenter, FQuat& OutRotation, FVector& OutHalfSize);
	class UPrimitiveComponent* FindHeldWeapon() const;
	void ProcessVictim(AActor* Victim, const FVector& HitLocation, FName HitBone);
	void PushAttackTimers(float Extra);
	void HandleMontageEnded(UAnimMontage* Montage, bool bInterrupted, int32 Serial);
	void OpenChain();
	void EndAttack();
	void EndStagger();
	void EndHitStop();
	void ApplyHitStop(AActor* Victim);
	void SoftLockOnTarget();
	void SetMoveLock(bool bLock);
	void PlayShake(TSubclassOf<UCameraShakeBase> Shake, float Scale);
	bool IsOwnerDead() const;
	const FHVMeleeAttack* GetCurrentAttack() const;

	int32 ComboIndex = -1;
	bool bAttacking = false;
	bool bChainOpen = false;
	bool bStaggered = false;
	bool bMoveLocked = false;
	float LastPressTime = -1000.f;
	float LastAttackEndTime = -1000.f;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> CurrentMontage = nullptr;

	TWeakObjectPtr<AActor> HitStopVictim;

	// Hit window state (one swing).
	bool bWindowOpen = false;
	bool bHavePrevCenter = false;
	bool bShookThisSwing = false;
	FVector PrevCenter = FVector::ZeroVector;
	FName ChosenSocket = NAME_None;   // AutoLimb: the striking limb, picked when the window opens
	int32 AttackSerial = 0;           // ignores montage-ended callbacks of older attacks
	TArray<TWeakObjectPtr<AActor>> HitThisSwing;

	FTimerHandle TraceTimer;
	FTimerHandle WindowEndTimer;
	FTimerHandle HitTimer;
	FTimerHandle ChainTimer;
	FTimerHandle EndTimer;
	FTimerHandle StaggerTimer;
	FTimerHandle HitStopTimer;
};

