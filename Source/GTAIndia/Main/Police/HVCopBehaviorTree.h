// Behavior Tree pieces for cops (Police v2, user decision 2026-11-27: BT instead of the enum-only brain).
//
// How it fits together (mobile-safe):
//   - AHVCopAIController decides WHAT a cop does (crime ladder, strikes, dispatch) from events, and writes it to the
//     Blackboard key "CopMode" (EHVCopState).
//   - BT_Cop picks the branch for that mode. Each branch has a UBTDecorator_HVCopMode that OBSERVES the key (aborts the
//     running branch the moment the mode changes: event-driven, no polling).
//   - UBTTask_HVCopAction runs the branch's action at the AI rate (tick intervals, 10 Hz), never every frame.
//   - UBTService_HVCopSense (on the root) does sight + match checks every 0.25 s +- 0.05 (staggered across cops),
//     0.5 s when the cop is far and off-screen. No EQS, no AIPerception: one cone check + one line trace.
//
//   Root (Selector)  [Service: HV Cop Sense]
//    |- [Mode Arresting]                 HV Cop Action: Arrest
//    |- [Mode Combat, Chase]             HV Cop Action: Fight      (lathi / pistol, arrest)
//    |- [Mode Suspicious]                HV Cop Action: Approach   ("Ae, idhar aa!")
//    |- [Mode Questioning, Watching]     HV Cop Action: Question   (bribe / deny, watch you leave)
//    |- [Mode Search, Responding]        HV Cop Action: Search     (go to a spot, look around)
//    |- [Mode Patrol, Bribed]            HV Cop Action: Patrol     (spline route / NavMesh roam)
//    |- (no condition)                   HV Cop Action: Guard      (post / chowki)
//
// The tree can be edited in the BT editor (BT_Cop); the C++ fallback builds the same tree if a cop has none assigned.
// BP equivalent: a Behavior Tree asset + Blackboard, with custom Task / Decorator / Service Blueprints.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Police/HVCopAIController.h"
#include "HVCopBehaviorTree.generated.h"

class UBehaviorTree;
class UBlackboardData;

namespace HVCopKeys
{
	inline FName CopMode() { return TEXT("CopMode"); }
	inline FName TargetActor() { return TEXT("TargetActor"); }
	inline FName MoveGoal() { return TEXT("MoveGoal"); }
}

/** Sense service: sight + report match + "spotted you" decisions. */
UCLASS(meta = (DisplayName = "HV Cop Sense"))
class GTAINDIA_API UBTService_HVCopSense : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_HVCopSense();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual FString GetStaticDescription() const override;
};

/** Passes while the Blackboard key CopMode is one of Modes. Observes the key: aborts self + lower priority on change. */
UCLASS(meta = (DisplayName = "HV Cop Mode Is"))
class GTAINDIA_API UBTDecorator_HVCopMode : public UBTDecorator_BlackboardBase
{
	GENERATED_BODY()

public:
	UBTDecorator_HVCopMode();

	UPROPERTY(EditAnywhere, Category = "Hafta|Police")
	TArray<EHVCopState> Modes;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
	virtual FString GetStaticDescription() const override;
};

/** Runs one cop action (the controller's code for it) at the AI rate until the mode changes. */
UCLASS(meta = (DisplayName = "HV Cop Action"))
class GTAINDIA_API UBTTask_HVCopAction : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_HVCopAction();

	UPROPERTY(EditAnywhere, Category = "Hafta|Police")
	EHVCopAction Action = EHVCopAction::Guard;

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;
};

/** Builds BT_Cop / BB_Cop from code (setup_police_v2.py calls it; the controller uses it as a fallback). */
UCLASS()
class GTAINDIA_API UHVCopBehaviorTreeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Fills Blackboard with CopMode / TargetActor / MoveGoal (missing keys only). */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police|Editor")
	static void SetupCopBlackboard(UBlackboardData* Blackboard);

	/** Replaces the tree's nodes with the default cop tree (top comment of HVCopBehaviorTree.h). Returns a summary. */
	UFUNCTION(BlueprintCallable, Category = "Hafta|Police|Editor")
	static FString BuildCopTree(UBehaviorTree* Tree, UBlackboardData* Blackboard);

	/** A transient copy of the default tree (+ its blackboard) for cops without an assigned tree. */
	static UBehaviorTree* CreateTransientCopTree(UObject* Outer);

	/**
	 * Does Tree still have its branches (a task under every child)? False after BT_Cop was opened and saved in the
	 * Behavior Tree editor: the editor rebuilds the asset from its (empty) graph and drops every task and decorator.
	 */
	UFUNCTION(BlueprintPure, Category = "Hafta|Police|Editor")
	static bool IsCopTreeValid(const UBehaviorTree* Tree);
};
