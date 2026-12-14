// Optimised ALS-based NPC (cops, gang allies, goons). Same ALS movement + pistol/melee overlay poses as the
// player, but with everything an NPC doesn't need switched off for mobile:
//   - no Mantle / Debug components (removed in BP_NPC)
//   - its own trimmed AnimBP (ABP_HVNPC: foot IK off)
//   - URO (far NPCs animate at a lower rate), animation only when on screen (montages still tick, so melee hit
//     notifies fire off-screen), fixed skeletal bounds, no overlap events
//   - AHVNPCAIController (self-defense on timers, no Behavior Tree); cops use AHVCopAIController (Behavior Tree)
// BP equivalent: a Character Blueprint whose parent is AHVCharacterBase. BP_NPC is the Blueprint child of this;
// cops, allies and goons are Blueprint children of BP_NPC configured by data (no C++ class per role).

#pragma once

#include "CoreMinimal.h"
#include "Core/HVCharacterBase.h"
#include "Core/HVTypes.h"
#include "HVNPCCharacter.generated.h"

class AHVWeaponBase;
class UHVGunDataAsset;

/** How the NPC fights - drives the ALS overlay pose now, and the M2/M5 combat code later. */
UENUM(BlueprintType)
enum class EHVNPCCombatStyle : uint8
{
	Unarmed,  // ALS Default overlay
	Melee,    // fists / lathi (ALS Default overlay for now; melee weapon pose later)
	Pistol    // ALS PistolOneHanded overlay
};

/** Cover v2 step F: his place in Bhai's gang (AHVGangAIController reads it). */
UENUM(BlueprintType)
enum class EHVGangRole : uint8
{
	None,      // not in the gang (cops, civilians, goons)
	Follower,  // BP_Gang_Ally: follows the player and fights beside him
	Guard,     // Bhai's bodyguard: stands at his post, fights cops near it
	Boss       // Bhai: hitting him starts a war with the whole gang
};

UCLASS()
class GTAINDIA_API AHVNPCCharacter : public AHVCharacterBase
{
	GENERATED_BODY()

public:
	AHVNPCCharacter(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC")
	void SetCombatStyle(EHVNPCCombatStyle NewStyle);

	UFUNCTION(BlueprintPure, Category = "Hafta|NPC")
	EHVNPCCombatStyle GetCombatStyle() const { return CombatStyle; }

	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC")
	void SetTeamColor(const FLinearColor& NewColor);

	// Team, health, combat and AI-sight stimuli come from AHVCharacterBase.

	// --- Tuning ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC")
	EHVNPCCombatStyle CombatStyle = EHVNPCCombatStyle::Unarmed;

	/** Shirt tint so teams read at a glance (police khaki / gang colours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC")
	FLinearColor TeamColor = FLinearColor(0.55f, 0.48f, 0.30f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC")
	bool bApplyTeamColor = true;

	/**
	 * Re-applies the mobile mesh savings at BeginPlay (URO, montage-only off-screen ticking, fixed bounds, no overlap
	 * events) even if a Blueprint or level instance saved other values - BP_NPC is a copy of ALS's demo Blueprint,
	 * which stores its own (unoptimised) mesh settings. Untick only to test the difference.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	bool bApplyMobileOptimizations = true;

	/**
	 * Distance/visibility throttling ("significance"): ALS logic + animation of far or off-screen NPCs update less
	 * often. Movement physics (CharacterMovement) always runs every frame, so NPCs never slide or fall through floors.
	 * BP equivalent: "Set Actor Tick Interval" + mesh "Set Component Tick Interval" from a looping timer.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	bool bThrottleByDistance = true;

	/** Closer than this (cm) to the camera: full rate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	float NearDistance = 1500.f;

	/** Beyond this (cm): far rate. Between Near and Far: mid rate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	float FarDistance = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	float MidTickInterval = 1.f / 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	float FarTickInterval = 0.1f;

	/** Not rendered recently (behind the camera / occluded). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	float OffscreenTickInterval = 0.2f;

	/** How often the tier is re-evaluated (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	float SignificanceCheckInterval = 0.25f;

	/** NPC dynamic shadows: off by default (each ALS mannequin shadow costs ~15 extra draw calls on mobile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Performance")
	bool bCastShadow = false;

	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Performance")
	void SetThrottleByDistance(bool bEnable);

	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Performance")
	void SetCastShadow(bool bEnable);

	/** Current tick interval the throttle chose (0 = every frame). For the dev menu. */
	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Performance")
	float GetCurrentTickInterval() const { return CurrentTickInterval; }

	// --- Gun (Police v2: the pistol guard). Same AHVWeaponBase as the player's gun: shoot, reload, stop on death. ---

	/** The gun this NPC can draw. Empty = no gun (melee / unarmed only). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Gun")
	TObjectPtr<UHVGunDataAsset> GunData = nullptr;

	/** Spawns the gun in the hand (pistol overlay pose). Already drawn = true. BP equivalent: Spawn Actor + Attach. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Gun")
	bool DrawGun();

	/** Puts the gun away (destroys the actor) and goes back to the melee pose. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Gun")
	void HolsterGun();

	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Gun")
	AHVWeaponBase* GetGun() const { return Gun; }

	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Gun")
	bool HasGunData() const { return GunData != nullptr; }

	/** Spread multiplier of the gun at 0 m, and how much it grows per 10 m to the target (plan 7: 3 deg + 1 per 10 m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Gun", meta = (ClampMin = "0"))
	float AimSpreadScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Gun", meta = (ClampMin = "0"))
	float AimSpreadPer10m = 0.35f;

	/** Runtime spread multiplier set by the AI (covering fire = wider). 1 = normal. Not saved. */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Hafta|NPC|Gun")
	float ExtraSpreadScale = 1.f;

	/** Aim at the focus target's location + this height (cm): chest, not the feet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Gun")
	float AimTargetHeight = 30.f;

	/** True while his gang controller holds a grudge / war against Victim. */
	virtual bool IsHuntingActor(const AActor* Victim) const override;

	/** Bhai (Boss) is never finished, whatever his flag says. */
	virtual bool CanBeFinished() const override { return Super::CanBeFinished() && GangRole != EHVGangRole::Boss; }

	// IHVAimProvider (from AHVCharacterBase): NPC = from the eyes to the AI focus target, spread grows with distance.
	virtual bool GetAimView(FVector& OutOrigin, FVector& OutDirection, bool& bOutOriginIsCamera) const override;
	virtual bool IsAiming() const override { return Gun != nullptr; }
	virtual float GetSpreadScale() const override;

	// --- Gang (Cover v2 step F) ---

	/**
	 * Role in Bhai's gang. Gang roles take the player's hits for real (only the player is punished for friendly fire)
	 * and tell the gang: a member you hit hunts you; hit the Boss and the whole gang does.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Gang")
	EHVGangRole GangRole = EHVGangRole::None;

	// --- Friendly fire (improvements A5). Per-NPC state lives here, not on the controller, so it also works for
	// Bhai's Phase 1 story controller. Read/written by AHVGangAIController::HandleFriendlyFire. ---

	/** Game time of his last friendly-fire complaint (cooldown: DA_GangTuning.FriendlyFireBarkCooldown). */
	float LastFriendlyFireBarkTime = -1000.f;

	/** Times of the player's recent hits on him (Bhai: counts toward BhaiWarHitCount inside BhaiWarHitWindow). */
	TArray<float> FriendlyFireHitTimes;

	/** Forget the hit count and the bark cooldown (raid restart). BP equivalent: reset two variables. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Gang")
	void ResetFriendlyFireState();

	/** bPlayerFriendlyFire right now: DA_GangTuning.bFriendlyFireDamage (Bhai: and not bBossInvulnerable), or true
	 *  while his gang AI hunts the player (so you can fight back in a grudge / the war). Cops are never affected. */
	void RefreshPlayerFriendlyFire(const AActor* Player);

	// --- Downed (M5 gaps; gang followers) ---

	/**
	 * Downed pose: holster the gun, stop, crouch, optionally the ALS Injured overlay. Bullets and sight traces pass
	 * through him and the AI sight system forgets him, so enemies stop wasting shots. Called from HealthComponent->OnDowned.
	 * BP equivalent: a Custom Event on the "On Downed" dispatcher.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Down")
	void EnterDowned();

	/** Gets up: collision, sight and the normal pose come back. Called from HealthComponent->OnRevived. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Down")
	void ExitDowned();

	/**
	 * Respawn down style: puts the ragdolled (and hidden) body back at Location/Rotation: physics off, mesh re-attached to
	 * the capsule at its stored relative transform, no ALS get-up montage, visible, ticking and walking again.
	 * Does nothing to health: call HealthComponent->Revive afterwards (ExitDowned then restores sight, collision, gun).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|NPC|Down")
	void RespawnAt(const FVector& Location, const FRotator& Rotation);

	/** True while the body is ragdolled / hidden in the Respawn down style. */
	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|Down")
	bool IsBodyRagdolledDown() const { return bDownedRagdoll; }

	/** Use the ALS "Injured" overlay while downed. Off = crouch only (use it if ABP_HVNPC has no Injured layer). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|Down")
	bool bDownedUseInjuredOverlay = true;

	// --- Self-defense (AHVNPCAIController reads these; Police v2) ---

	/** Reacts when attacked (fight back or run). Off for story NPCs that have their own fight logic (Gupta, Bhai). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense")
	bool bSelfDefense = true;

	/** 0 = always runs, 1 = always fights back (needs melee data on CombatComponent). Rolled +- BraveryJitter per NPC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense", meta = (ClampMin = "0", ClampMax = "1"))
	float Bravery = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense", meta = (ClampMin = "0", ClampMax = "1"))
	float BraveryJitter = 0.2f;

	/** A fighter breaks and runs once his health is below this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense", meta = (ClampMin = "0", ClampMax = "1"))
	float FleeHealthFraction = 0.4f;

	/** While fighting he re-checks his nerve this often (s): a random chance to break and run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense", meta = (ClampMin = "0.2"))
	float CourageCheckInterval = 2.f;

	/** Fight ends when the attacker leaves (this far, cm) or nobody hit him for FightCalmTime seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense")
	float FightLeashDistance = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense")
	float FightCalmTime = 8.f;

	/** Seconds between his swings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense")
	float FightAttackInterval = 1.4f;

	/** How far he runs when he flees (cm); an AHVSafeSpot is preferred. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|NPC|SelfDefense")
	float FleeDistance = 1500.f;

	/** This NPC's bravery after the per-NPC roll. */
	UFUNCTION(BlueprintPure, Category = "Hafta|NPC|SelfDefense")
	float GetRolledBravery() const { return RolledBravery; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual void HandleDamaged(AActor* Attacker, float Damage) override;
	virtual void FreezeRagdoll() override;

private:
	/** HealthComponent->OnPlayerTeamHit: tell the gang (grudge / Bhai war). */
	UFUNCTION()
	void HandlePlayerTeamHit(AActor* Player, float Damage);

	UFUNCTION()
	void HandleDownedEvent(AActor* Victim, AActor* Causer);

	UFUNCTION()
	void HandleRevivedEvent(AActor* Victim);

	UPROPERTY(Transient)
	TObjectPtr<AHVWeaponBase> Gun = nullptr;

	bool bInDownedPose = false;
	bool bDownedRagdoll = false;       // Respawn style: the body is a ragdoll (or hidden) until RespawnAt
	FVector SavedMeshRelLoc = FVector::ZeroVector;
	FRotator SavedMeshRelRot = FRotator::ZeroRotator;
	FTimerHandle DownHideTimer;
	void HideDownedBody();
	void StartSignificanceTimer();
	TEnumAsByte<ECollisionResponse> SavedMeshWeapon = ECR_Block;
	TEnumAsByte<ECollisionResponse> SavedMeshVisibility = ECR_Block;
	TEnumAsByte<ECollisionResponse> SavedCapsuleVisibility = ECR_Block;

	float RolledBravery = 0.35f;

	void ApplyMobileOptimizations();
	void UpdateSignificance();
	void ApplyTickInterval(float Interval);

	FTimerHandle SignificanceTimer;
	float CurrentTickInterval = 0.f;
	void ApplyCombatStyle();
};
