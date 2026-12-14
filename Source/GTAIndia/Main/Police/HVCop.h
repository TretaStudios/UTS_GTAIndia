// A cop (havaldar or chowki guard): an ALS NPC driven by AHVCopAIController + BT_Cop. All behaviour numbers come
// from DA_PoliceTuning; this class only holds what differs per cop (role, personality, post, route, tree).
// Variants are Blueprint children with different data, not new C++ classes (Docs/Police/Plan_v2.md section 0):
//   BP_Cop (havaldar, also the backup)  ->  BP_Cop_GuardLathi, BP_Cop_GuardPistol (Role Guard, GunData on the pistol one)
// BP equivalent: a Character Blueprint (child of BP_NPC's class) whose AI Controller Class is the cop controller.

#pragma once

#include "CoreMinimal.h"
#include "AI/HVNPCCharacter.h"
#include "HVCop.generated.h"

class AHVCopAIController;
class AHVPatrolRoute;
class UBehaviorTree;

UENUM(BlueprintType)
enum class EHVCopRole : uint8
{
	Havaldar,  // waits at the chowki, patrols after a report, answers calls
	Guard      // stands at his post near the chowki; reacts to what happens around it
};

/** Shifts the odds of his reaction to a crime (DA_PoliceTuning *Multiplier). Random = rolled at BeginPlay. */
UENUM(BlueprintType)
enum class EHVCopPersonality : uint8
{
	Random,
	Strict,
	Lazy,
	Greedy
};

UCLASS()
class GTAINDIA_API AHVCop : public AHVNPCCharacter
{
	GENERATED_BODY()

public:
	AHVCop(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	EHVCopRole CopRole = EHVCopRole::Havaldar;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	EHVCopPersonality Personality = EHVCopPersonality::Random;

	/** Spline route he patrols. Empty: PatrolPoints below, else he roams random NavMesh points around his post. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Hafta|Police")
	TObjectPtr<AHVPatrolRoute> PatrolRoute = nullptr;

	/** Old Target Point route (kept so existing levels still work). PatrolRoute wins when both are set. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Hafta|Police")
	TArray<TObjectPtr<AActor>> PatrolPoints;

	/** PatrolPoints only. true: A-B-C-A... false: A-B-C-B-A (ping-pong). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	bool bLoopPatrol = true;

	/** Havaldar: walk his route (or roam) from the start instead of standing at the post until a report.
	 *  Crimes and calls work the same either way. A spawner sets it from its own option. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	bool bPatrolBeforeReport = false;

	/** Roam radius (cm) around his post when he has NO route. 0 = DA_PoliceTuning's RoamRadius. A spawner sets it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police", meta = (ClampMin = "0"))
	float RoamRadiusOverride = 0.f;

	/** BT_Cop. Empty = the C++ default tree (same branches). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hafta|Police")
	TObjectPtr<UBehaviorTree> BehaviorTree = nullptr;

	/** His post: where he stands / waits (his placed or spawn spot; set at BeginPlay). */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	FVector GetChowkiLocation() const { return ChowkiLocation; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	FRotator GetChowkiRotation() const { return ChowkiRotation; }

	/** Personality after the Random roll. */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	EHVCopPersonality GetPersonality() const { return RolledPersonality; }

	UFUNCTION(BlueprintPure, Category = "Hafta|Police")
	AHVCopAIController* GetCopController() const;

	/** Spawned by the dispatcher (not placed): disappears after DA_PoliceTuning.BackupStayTime when off-screen. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hafta|Police")
	bool bIsBackup = false;

	float GetSpawnTime() const { return SpawnTime; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FVector ChowkiLocation = FVector::ZeroVector;
	FRotator ChowkiRotation = FRotator::ZeroRotator;
	EHVCopPersonality RolledPersonality = EHVCopPersonality::Strict;
	float SpawnTime = 0.f;
};
