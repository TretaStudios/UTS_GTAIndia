// Cinematic finisher on the player (God of War / Mortal Kombat style):
//  1. TRIGGER: 3 perfect punches in a row on the same enemy (no miss, no hit taken, chained in the combo window)
//     -> a pulsing FINISH prompt over him for ~1.5 s. Other triggers (a close-range pistol kill later) call OpenPrompt.
//  2. START (F / V / gamepad Y / tap the prompt): pick a row of DA_Finishers for the weapon in hand, find free floor,
//     slide both bodies into the paired-anim layout, play both montages on the same frame.
//  3. DURING: player invulnerable + input locked, everyone else holds attacks (UHVFinisherSubsystem), procedural
//     cinematic camera (best clear shot of several, slow orbit + dolly), slow-mo + shake + FOV punch-in on the impact.
//  4. The victim dies at DeathTime through the normal death path (ragdoll, police, encounter count); camera blends back.
// Ticks ONLY while a finisher plays (mobile: zero cost otherwise). No Sequencer.
// BP equivalent: an Actor Component with Event Dispatchers bound on the combat component, "Play Montage" on both
// characters, "Set View Target with Blend" to a spawned Camera Actor moved on Tick, and "Set Global Time Dilation".

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/HVFinisherData.h"
#include "HVFinisherComponent.generated.h"

class ACameraActor;
class AHVCharacterBase;
class UAnimMontage;
class UHVFinisherPromptWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnFinisherPromptChanged, bool, bOpen, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHVOnFinisherEvent, AActor*, Victim, FName, FinisherId);

UCLASS(ClassGroup = (Hafta), meta = (BlueprintSpawnableComponent))
class GTAINDIA_API UHVFinisherComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHVFinisherComponent();

	/** DA_Finishers. Defaults to /Game/Main/Blueprint/Data/Gameplay/Combat/DA_Finishers (made by setup_finisher.py). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Finisher")
	TSoftObjectPtr<UHVFinisherDataAsset> FinisherData;

	/**
	 * Shows the FINISH prompt over Target for PromptDuration (the trigger hook). The melee streak calls it; a future
	 * pistol close-range trigger calls it with Weapon = Pistol. Returns false if Target can't be finished or no row
	 * of the data asset matches the weapon.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Finisher")
	bool OpenPrompt(AActor* Target, EHVFinisherWeapon Weapon);

	UFUNCTION(BlueprintCallable, Category = "Hafta|Finisher")
	void ClosePrompt();

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	bool IsPromptOpen() const { return PromptTarget.IsValid(); }

	/** The FINISH input. Starts the finisher on the prompt's target. Returns true if it started. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Finisher")
	bool TryStartFinisher();

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	bool IsFinisherPlaying() const { return Phase != EPhase::Idle; }

	/** Can Target be finished right now (alive, flag on, hostile, not Bhai / Gupta)? */
	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	bool IsFinishable(const AActor* Target) const;

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	int32 GetStreakCount() const { return StreakCount; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	AActor* GetStreakTarget() const { return StreakTarget.Get(); }

	UFUNCTION(BlueprintPure, Category = "Hafta|Finisher")
	UHVFinisherDataAsset* GetData() const;

	/** Prompt shown / hidden (the controller maps the FINISH keys, the touch HUD shows its button). */
	UPROPERTY(BlueprintAssignable, Category = "Hafta|Finisher")
	FHVOnFinisherPromptChanged OnPromptChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Finisher")
	FHVOnFinisherEvent OnFinisherStarted;

	UPROPERTY(BlueprintAssignable, Category = "Hafta|Finisher")
	FHVOnFinisherEvent OnFinisherEnded;

	// --- Dev menu ---

	/** Opens the prompt on the nearest finishable enemy within 6 m. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Finisher")
	bool DevForcePrompt();

	/** Draw the camera candidates (green = picked, yellow = clear, red = blocked) and the layout tries. PC only. */
	static bool bDebugDraw;

	/** -1 = pick the best shot automatically, else force this index of the data asset's Shots. */
	int32 ForcedShotIndex = -1;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EPhase : uint8 { Idle, Aligning, Playing };

	// --- Streak ---
	UFUNCTION() void HandleAttackStarted(int32 ComboIndex, UAnimMontage* Montage);
	UFUNCTION() void HandleMeleeHit(AActor* Victim, float Damage);
	UFUNCTION() void HandleHitReceived(AActor* Attacker);
	UFUNCTION() void HandleOwnerHealthChanged(float NewHealth, float Delta, AActor* DamageCauser);
	UFUNCTION() void HandleVictimDied(AActor* Victim, AActor* Killer);
	void ResetStreak();
	void SetStreakTarget(AActor* NewTarget);
	void SetHealthFloor(AActor* Target, bool bOn);
	void OnPromptExpired();

	// --- Run ---
	EHVFinisherWeapon GetHeldWeapon() const;
	int32 PickEntry(EHVFinisherWeapon Weapon) const;
	bool PlanLayout(const FHVFinisherEntry& Entry, AHVCharacterBase* Victim, FVector& OutAttackerLoc, FVector& OutVictimLoc, FVector& OutForward) const;
	void FreezeVictim(AHVCharacterBase* Victim, bool bFreeze);
	void SetOwnerLocked(bool bLock);
	void StartMontages();
	void OnImpact();
	void OnDeathTime();
	void BeginCameraReturn();
	void EndSlowMo();
	void Finish(bool bAborted);
	void HandleAttackerMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted);
	void RegisterDevMenu();

	// --- Camera ---
	void SetupCamera();
	int32 ChooseShot(const FVector& Forward) const;
	float ScoreShot(const FHVFinisherShot& Shot, const FVector& Forward, bool bDraw) const;
	FVector ComputeShotLocation(const FHVFinisherShot& Shot, const FVector& Pivot, const FVector& Forward, float Separation, float Alpha) const;
	void UpdateCamera(float DeltaTime);
	void DestroyCamera();

	UPROPERTY(Transient) TObjectPtr<UHVFinisherDataAsset> LoadedData = nullptr;
	UPROPERTY(Transient) TObjectPtr<UHVFinisherPromptWidget> PromptWidget = nullptr;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> CineCamera = nullptr;

	// Streak state
	TWeakObjectPtr<AActor> StreakTarget;
	TWeakObjectPtr<AActor> FlooredTarget;
	int32 StreakCount = 0;
	int32 LastComboIndex = -1;
	bool bSwingPending = false;
	float LastHitTime = -1000.f;

	// Prompt state
	TWeakObjectPtr<AActor> PromptTarget;
	EHVFinisherWeapon PromptWeapon = EHVFinisherWeapon::Fists;
	FTimerHandle PromptTimer;

	// Run state
	EPhase Phase = EPhase::Idle;
	int32 EntryIndex = INDEX_NONE;
	TWeakObjectPtr<AHVCharacterBase> Victim;
	FVector PairForward = FVector::ForwardVector;
	FTransform AttackerFrom, AttackerTo, VictimFrom, VictimTo;
	float AlignElapsed = 0.f;
	float PlayElapsed = 0.f;
	float PlayLength = 1.f;
	bool bVictimKilled = false;

	// Mesh yaw offsets (FHVFinisherEntry::AttackerYawOffset / VictimYawOffset), restored when the finisher ends.
	void ApplyMeshYaw(bool bApply);
	bool bMeshYawApplied = false;
	FRotator AttackerMeshRotSaved = FRotator::ZeroRotator;
	FRotator VictimMeshRotSaved = FRotator::ZeroRotator;
	bool bCameraReturning = false;
	bool bOwnerCouldBeDamaged = true;
	bool bVictimCouldBeDamaged = true;
	uint8 SavedOwnerRotationMode = 0;
	uint8 SavedVictimRotationMode = 0;
	bool bTouchWasVisible = false;
	float SavedGlobalDilation = 1.f;
	bool bSlowMoOn = false;
	float PunchInClock = -1.f; // game seconds since the impact; < 0 = no punch-in running

	// Camera state
	int32 ShotIndex = INDEX_NONE;
	FVector CamPivot = FVector::ZeroVector;
	FVector CamLocation = FVector::ZeroVector;

	FTimerHandle ImpactTimer;
	FTimerHandle DeathTimer;
	FTimerHandle ReturnTimer;
	FTimerHandle SlowMoTimer;
	FTimerHandle SafetyTimer;
	FTimerHandle CameraCleanupTimer;
};
