// Phase 2 raid cop brain (M5 gaps). A clean, plain-C++ brain that is INDEPENDENT of the Phase 1b cops
// (AHVCopAIController / BT_Cop / police memory): no crime ladder, no arrest, no behaviour tree, no police-memory
// writes. Future missions add their own brain or tuning instead of editing Phase 1b.
//
//   Idle   - dormant until Activate() (M6 calls it when a zone starts), or calm after a finished search
//   Fight  - the shared cover brain (UHVShooterBrainComponent) against the target UHVTargetSelectorComponent picks:
//            the player ~60% of the time, an ally when clearly closer, never a downed one, sticky for 3 s
//   Search - lost the target for LoseSightTime: walk to where he was last seen, look around, then Idle
//
// Always carries a pistol (BP_Cop_Raid sets GunData). Runs on a 10 Hz timer (plan rule 8: no Behavior Tree).
// Numbers: DA_RaidTuning (UHVRaidTuning). BP equivalent: an AI Controller Blueprint with a looping timer, a state enum
// and calls into the cover component.

#pragma once

#include "CoreMinimal.h"
#include "AI/HVNPCAIController.h"
#include "HVRaidCopAIController.generated.h"

class AHVCharacterBase;
class UHVRaidTuning;
class UHVTargetSelectorComponent;

UENUM(BlueprintType)
enum class EHVRaidCopState : uint8
{
	Idle,
	Fight,
	Search
};

UCLASS()
class GTAINDIA_API AHVRaidCopAIController : public AHVNPCAIController
{
	GENERATED_BODY()

public:
	AHVRaidCopAIController(const FObjectInitializer& ObjectInitializer);

	/** Wakes him up: he heads for the player's position and fights whatever he sees. M6 calls this when a zone starts. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void Activate();

	/** Back to dormant: stops fighting and standing around. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Raid")
	void Deactivate();

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	EHVRaidCopState GetRaidState() const { return RaidState; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	bool IsActive() const { return bActive; }

	/** Who he is shooting at now (null when none). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	AActor* GetTargetActor() const;

	/** Seconds without a shot when he first engages: the override if set (>= 0), else DA_RaidTuning. M9 raises it for a disguised player. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Raid")
	float GetFirstShotGrace() const;

	/** Runtime override for the first-shot grace (M9 disguise). -1 = use DA_RaidTuning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid")
	float FirstShotGraceOverride = -1.f;

	/** Starts active (a cop placed in the level that should fight from the beginning). Spawned raid cops wait for Activate(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid")
	bool bActivateOnPossess = false;

	/** Picks who he shoots at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hafta|Components")
	TObjectPtr<UHVTargetSelectorComponent> TargetSelector = nullptr;

	/** Hit by an enemy: he becomes the target at once (no civilian fist fight / fleeing). */
	virtual void HandlePawnDamaged(AActor* InAttacker, float Damage) override;

	// Gun hooks for the cover brain.
	virtual void ShooterFire(float Now) override;
	virtual void ShooterHoldFire() override;
	virtual void ShooterReload(float BelowFraction) override;
	virtual void ShooterSuppress(float Now, AActor* Target) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Think();
	void TickFight(float Dt, AActor* Target);
	void TickSearch(float Dt);
	void EnterFight(float Now);
	void EnterSearch(const FVector& Spot, float Now);
	void SetRaidState(EHVRaidCopState NewState);
	void TryShoot(float Now, bool bIgnoreSight);
	bool HasClearLineOfFire(const AActor* Target) const;
	const UHVRaidTuning* GetTuning() const;

	EHVRaidCopState RaidState = EHVRaidCopState::Idle;
	bool bActive = false;
	FTimerHandle ThinkTimer;
	float NextShotTime = 0.f;
	int32 BurstLeft = 0;
	bool bSeesTarget = false;
	float LastSeenTime = 0.f;
	float SearchStartTime = 0.f;
	FVector SearchSpot = FVector::ZeroVector;
	bool bReachedSearchSpot = false;
};
