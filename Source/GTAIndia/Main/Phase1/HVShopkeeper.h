// Gupta, the kirana shopkeeper: Idle -> Refused -> Fighting -> Surrendered -> Paid.
// Fighting: he walks up and attacks through UHVCombatComponent (same montages/hit logic as the player, his own
// DA_Melee_Gupta numbers). He chases along the NavMesh (AI MoveTo, partial paths allowed) so he walks around the
// counter; with no full path he waits at the end of the partial path, facing you, and retries. No melee tokens/goons.
// BP equivalent: an NPC Blueprint with an enum "State" variable and a Switch on it.

#pragma once

#include "CoreMinimal.h"
#include "AI/HVNPCCharacter.h"
#include "HVShopkeeper.generated.h"

class UHVDialogueComponent;

UENUM(BlueprintType)
enum class EHVShopkeeperState : uint8
{
	Idle,
	Refused,
	Fighting,
	Surrendered,
	Paid
};

UCLASS()
class GTAINDIA_API AHVShopkeeper : public AHVNPCCharacter
{
	GENERATED_BODY()

public:
	AHVShopkeeper(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "Hafta|Shopkeeper")
	EHVShopkeeperState GetState() const { return State; }

	/** Dev menu: skip the fight. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Shopkeeper")
	void ForceSurrender();

	/** Checkpoint load: he already paid - standing at home, not damageable, idle line only. No dialogue, no reward. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Shopkeeper")
	void RestorePaid();

	// --- Tuning ---

	/** Row shown on surrender (its EventTag pays the hafta). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	FName SurrenderRow = TEXT("Shop_Surrender");

	/** Row for talking to him after he paid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	FName PaidIdleRow = TEXT("Shop_Idle");

	/** Used only when no mission data asset is set (the data asset value wins). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SurrenderHealthFraction = 0.3f;

	/** Seconds between his attack attempts. Damage, hit timing and montages come from his UHVMeleeDataAsset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	float AttackInterval = 1.5f;

	/** Starts an attack when the player is closer than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	float AttackRange = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	float TurnSpeed = 8.f;

	/** After he paid he walks back to where he was placed in the level, then faces the way he started. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	bool bReturnHomeAfterPaying = true;

	/** Counts as home when this close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	float HomeTolerance = 60.f;

	/** If he can't get home in this many seconds (blocked), he is moved there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	float ReturnTimeout = 12.f;

	/** Walk home along the NavMesh (path around obstacles, faces the way he walks). Off = old straight line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	bool bUseNavMeshForReturn = true;

	/** NavMesh move acceptance radius (cm). Keep it smaller than HomeTolerance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "5.0"))
	float ReturnAcceptanceRadius = 40.f;

	/** Degrees per second he turns to his original facing once he is home. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "10.0"))
	float HomeTurnSpeed = 120.f;

	/** Fight chase along the NavMesh (walks around the counter / crates). Off = old straight-line chase (A/B test). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper")
	bool bUseNavMeshForChase = true;

	/** Seconds between chase move requests while he is already walking (the path also follows the player by itself). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "0.1"))
	float ChaseRepathInterval = 0.5f;

	/** While walking, only re-path when the player moved more than this (cm) since the last request. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "0.0"))
	float ChaseRepathDistance = 150.f;

	/** No full path (player on a roof, behind a wall): he waits at the end of the partial path and retries this often (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "0.1"))
	float NoPathRetryInterval = 1.f;

	/** NavMesh chase acceptance radius (cm). Both capsule radii are added on top, so keep it well under AttackRange. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Shopkeeper", meta = (ClampMin = "5.0"))
	float ChaseAcceptanceRadius = 60.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

private:
	/** Tells his UHVDialogueComponent (added in the Blueprint) whether he can be talked to / which row to use. */
	void RefreshTalkState();
	void SetState(EHVShopkeeperState NewState);
	class UDataTable* GetDialogueTable() const;

	/** Found at BeginPlay. Not a UPROPERTY: the Blueprint's own component variable is called DialogueComponent. */
	TWeakObjectPtr<UHVDialogueComponent> TalkComponent;

	UFUNCTION()
	void HandleMissionEvent(FName EventName);

	UFUNCTION()
	void HandleDialogueEnded();

	UFUNCTION()
	void HandleHealthChanged(float NewHealth, float Delta, AActor* DamageCauser);

	void StartFight();
	void Surrender();
	float GetSurrenderFraction() const;

	UPROPERTY(VisibleInstanceOnly, Category = "Hafta|Shopkeeper")
	EHVShopkeeperState State = EHVShopkeeperState::Idle;

	float LastAttackTime = -1000.f;

	void BeginReturnHome();
	void TickReturnHome(float DeltaTime);

	FVector HomeLocation = FVector::ZeroVector;
	FRotator HomeRotation = FRotator::ZeroRotator;
	bool bReturningHome = false;
	/** Walk finished, now turning to HomeRotation. */
	bool bTurningToHome = false;
	/** Walk paused because a dialogue is open. */
	bool bReturnPaused = false;
	float PauseStartTime = 0.f;
	float LastMoveRequestTime = -1000.f;
	/** LIVE rotation mode before the walk home (ALS LookingDirection turns the body toward the control rotation = the player). */
	EALSRotationMode SavedRotationMode = EALSRotationMode::LookingDirection;
	float ReturnStartTime = 0.f;

	/** Issues the NavMesh move. Returns false when there is no path (caller teleports). */
	bool RequestMoveHome();
	void FinishReturnHome(bool bTeleport);
	void TickTurnToHome(float DeltaTime);

	// --- Fight chase (NavMesh) ---

	/** Result of the last chase move request (dev menu + retry timing). Plain C++ enum: not saved, not shown in BP. */
	enum class EChasePath : uint8 { None, Full, Partial, Failed, AtPathEnd };

	void TickFight(float DeltaTime, APawn* Player);
	/** Old behaviour (bUseNavMeshForChase off): straight line + per-tick rotation. */
	void TickFightStraightLine(float DeltaTime, const FVector& ToPlayer, bool bBusy);
	/** AI MoveTo the player. Sets ChasePath. Returns true when he is now walking. */
	bool RequestChaseMove(APawn* Player);
	/** Stops path following (dialogue open, player dead, surrender). */
	void StopChase();
	/** Walking: ALS faces the way he walks (VelocityDirection), no focus. */
	void UseChaseMovingStyle();
	/** Standing: ALS LookingDirection + RInterpTo toward the player. */
	void FacePlayer(float DeltaTime, const FVector& ToPlayer);
	FString GetChaseDebugText() const;

	EChasePath ChasePath = EChasePath::None;
	float LastChaseMoveTime = -1000.f;
	FVector LastChaseTargetLocation = FVector::ZeroVector;
	/** Rotation mode before the fight; restored on surrender so the walk home saves the right one. */
	EALSRotationMode FightSavedRotationMode = EALSRotationMode::LookingDirection;
	bool bWarnedNoPath = false;
};

