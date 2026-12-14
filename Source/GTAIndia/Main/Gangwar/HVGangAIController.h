// Bhai's gang (Cover v2 steps D + F). One controller for every gang role (AHVNPCCharacter::GangRole):
//
//   Follower (BP_Gang_Ally) - follows the player, fights cops from cover NEAR the player, gives him covering fire.
//   Guard (Bhai's bodyguards) - stands still at his post. Cops fighting (Chase / Combat) within GuardEngageRange of the
//            post -> draws and fights them from cover near the post, then walks back and stands still again.
//            He is Bhai's man, not the player's.
//   Grudge  - the player hits a gang member -> ONLY that one hunts the player (guard: pistol, follower: fists), and
//            forgets after GrudgeForgetTime / GrudgeBreakDistance, then goes back to his post or to following.
//   Bhai war - the player hits Bhai (GangRole Boss) -> EVERY gang member hunts the player with guns, and never forgets
//            (BhaiWarForgetTime 0). The player's death fails the mission (already the case).
//
// Runs on a 10 Hz timer (no Behavior Tree, plan rule 8). Numbers: DA_GangTuning. Bhai himself keeps his own story
// controller; he only reports the hit (AHVNPCCharacter -> ReportPlayerAttack).
// BP equivalent: an AI Controller Blueprint with a looping timer, a state enum and the cover component calls.

#pragma once

#include "CoreMinimal.h"
#include "AI/HVNPCAIController.h"
#include "AI/HVNPCCharacter.h" // EHVGangRole
#include "HVGangAIController.generated.h"

class AHVCharacterBase;
class AHVPlayerCharacter;
class UHVGangTuning;

UENUM(BlueprintType)
enum class EHVGangState : uint8
{
	Idle,    // not recruited yet (RecruitRadius)
	Follow,
	Fight,   // fighting cops
	Guard,   // standing at his post (step F)
	Hunt,    // after the player who hit him / hit Bhai (step F)
	Return,  // walking back to his post (step F)
	Down,    // M5 gaps: at 0 HP, waiting for the revive timer (followers only). APPENDED: never reorder.
	Escort   // walking behind the leader (Bhai) to his destination. APPENDED: never reorder.
};

UCLASS()
class GTAINDIA_API AHVGangAIController : public AHVNPCAIController
{
	GENERATED_BODY()

public:
	AHVGangAIController(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	EHVGangState GetGangState() const { return GangState; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	AActor* GetFightTarget() const { return FightTarget.Get(); }

	/** Hunting the player because of a grudge or the Bhai war. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	bool IsHunting() const { return GrudgeTarget.IsValid(); }

	/** His grudge / war target is Victim (same-team hits on him then do damage). */
	bool IsHuntingActor(const AActor* Victim) const { return Victim && GrudgeTarget.Get() == Victim; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	bool IsInBhaiWar() const { return GrudgeTarget.IsValid() && bWar; }

	/**
	 * The player hit Victim (a gang member or Bhai). Bhai -> every gang member hunts him; anyone else -> that member alone.
	 * Called by AHVNPCCharacter when its HealthComponent reports OnPlayerTeamHit.
	 */
	static void ReportPlayerAttack(AHVNPCCharacter* Victim, AActor* Player);

	/**
	 * A5 friendly fire: the player hit Victim (a gang member or Bhai; any controller, also Bhai's Phase 1 story one).
	 * - Already hunting the player: just refresh the grudge (ReportPlayerAttack).
	 * - Member: a random FriendlyFireBarkRows line (per-NPC cooldown); a grudge only with bPersonalGrudgeOnFriendlyFire.
	 * - Bhai: hits inside BhaiWarHitWindow are counted. One before BhaiWarHitCount = his warning line; at the count =
	 *   the existing Bhai war (ReportPlayerAttack). In the raid that is the same fail path as before.
	 * Called by AHVNPCCharacter when its HealthComponent reports OnPlayerTeamHit. State lives on the NPC.
	 */
	static void HandleFriendlyFire(AHVNPCCharacter* Victim, AActor* Player);

	/** Start (or refresh) hunting Player. bBhaiWar = the whole-gang war (guns, no forgetting). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Gang")
	void StartGrudge(AActor* Player, bool bBhaiWar, bool bBark = true);

	/** Forget the grudge now (back to the post / following). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Gang")
	void EndGrudge(bool bBark = false);

	/**
	 * Guard walks behind Leader (who has a UHVNPCRouteComponent walking) in his own slot, then picks a spot around where
	 * the leader stopped and makes it his new post. Index/Count spread the guards over the slots + stagger their start.
	 * A fight interrupts the escort (he fights, then carries on).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Gang")
	void BeginEscort(AActor* Leader, int32 Index, int32 Count);

	/** New post (guards come back here after a fight). BP equivalent: set the Post variable. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Gang")
	void SetPost(const FVector& Location, const FRotator& Rotation);

	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	bool IsEscorting() const { return bEscortActive; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	FVector GetPostLocation() const { return PostLocation; }

	/** Gets a downed follower up now (checkpoints, dev menu). No effect if he is not down. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Gang")
	void ReviveNow();

	/** Seconds until the revive timer gets him up (0 when not down). For the dev menu. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Gang")
	float GetReviveTimeLeft() const;

	/** Hit by an enemy: fight him (no fists / running away like a civilian). */
	virtual void HandlePawnDamaged(AActor* InAttacker, float Damage) override;

	// --- Phase 2 raid (appended; Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md B) ---

	/**
	 * Bhai during the raid: the Boss follows the PLAYER and fights like a follower (his numbers are set by the
	 * encounter from DA_RaidEncounter). He joins at once (no recruit radius). Set BEFORE Possess.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai")
	bool bRaidEscortee = false;

	/** Follow distance for this one controller (cm). -1 = DA_GangTuning FollowDistance. Bhai uses BhaiFollowDistance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Raid|Bhai")
	float FollowDistanceOverride = -1.f;

	/** Forget fights, grudges and moves (raid restart teleports him). Does not touch health. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Gang")
	void ResetForRestart();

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
	/** HealthComponent->OnDowned / OnRevived (BP: Bind Event). */
	UFUNCTION()
	void HandleDowned(AActor* Victim, AActor* Causer);
	UFUNCTION()
	void HandleRevived(AActor* Victim);

	FTimerHandle ReviveTimer;

	/** Followers: FollowerDamageScale, or full damage (1) while hunting when bGrudgeFullDamage is on. */
	void ApplyDamageScale();

	/** Respawn style: a NavMesh spot 8-15 m behind the player, off camera; false = none found (use the post). */
	bool FindRespawnPoint(FVector& OutLocation, FRotator& OutRotation) const;

	void Think();
	void ThinkFollower(float Now);
	void ThinkGuard(float Now);
	void TickFollow(float Dt);
	void TickGuardPost();
	void TickEscort(float Now);
	void FinishEscort(const AActor* Leader);
	bool FindEscortFitPoint(const AActor* Leader, FVector& OutLocation, FRotator& OutRotation) const;
	/** Gun fight against Target (cover brain; no cover = from the open). The caller sets the brain's search anchor. */
	void TickGunFight(float Dt, AActor* Target);
	void TickHunt(float Dt);
	void TickFistHunt(AActor* Target);
	void PickTarget(const FVector& Centre, float Range);
	void WatchPlayerForCoverFire();
	void TryShoot(float Now, bool bIgnoreSight);
	bool HasClearLineOfFire(const AActor* Target) const;
	void SetGangState(EHVGangState NewState);
	void Bark(FName Row, bool bForce = false);
	bool UsesFistsInGrudge() const;
	EHVGangRole GetRole() const;
	static bool IsHostileFighter(const AHVCharacterBase* Other);
	AHVPlayerCharacter* GetPlayer() const;
	const UHVGangTuning* GetTuning() const;

	EHVGangState GangState = EHVGangState::Idle;
	TWeakObjectPtr<AActor> FightTarget;
	FTimerHandle ThinkTimer;
	float NextTargetCheck = 0.f;
	float NextShotTime = 0.f;
	int32 BurstLeft = 0;
	bool bSeesTarget = false;
	float LastPlayerCoverOrder = -1000.f;
	float LastBarkTime = -1000.f;
	bool bPlayerWasReloading = false;
	bool bPlayerWasApproaching = false;

	// Step F
	FVector PostLocation = FVector::ZeroVector;
	FRotator PostRotation = FRotator::ZeroRotator;
	TWeakObjectPtr<AActor> GrudgeTarget;
	float LastGrudgeHit = 0.f;
	bool bWar = false;
	float LastPunchTime = -1000.f;

	// Escort (Mission 1 end: Bhai walks to his spot, guards follow)
	bool bEscortActive = false;
	bool bPostFromEscort = false; // his post is a fit point chosen after an escort (other guards avoid it)
	TWeakObjectPtr<AActor> EscortLeader;
	float EscortStartTime = 0.f;
	int32 EscortIndex = 0;
	int32 EscortCount = 1;
	float EscortSideSign = 1.f;
};
