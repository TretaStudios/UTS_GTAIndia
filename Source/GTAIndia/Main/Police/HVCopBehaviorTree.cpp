#include "Police/HVCopBehaviorTree.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "Police/HVCopAIController.h"

// ------------------------------------------------------------------ service

UBTService_HVCopSense::UBTService_HVCopSense()
{
	NodeName = TEXT("HV Cop Sense");
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	Interval = 0.25f;          // DA_PoliceTuning.SenseInterval overrides it per cop at run time (controller)
	RandomDeviation = 0.05f;   // spreads several cops over different frames
	bCallTickOnSearchStart = true;
}

void UBTService_HVCopSense::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	if (AHVCopAIController* Cop = Cast<AHVCopAIController>(OwnerComp.GetAIOwner()))
	{
		const float NextInterval = Cop->SenseTick();
		if (NextInterval > 0.f)
		{
			// Far + off-screen cops sense less often. BP equivalent: none (C++ only: next tick time of a service).
			SetNextTickTime(NodeMemory, NextInterval);
		}
	}
}

FString UBTService_HVCopSense::GetStaticDescription() const
{
	return TEXT("Sight + report match (DA_PoliceTuning SenseInterval, slower when far/off-screen)");
}

// ------------------------------------------------------------------ decorator

UBTDecorator_HVCopMode::UBTDecorator_HVCopMode()
{
	NodeName = TEXT("HV Cop Mode Is");
	BlackboardKey.SelectedKeyName = HVCopKeys::CopMode();
	BlackboardKey.AddEnumFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_HVCopMode, BlackboardKey), StaticEnum<EHVCopState>());
	// Event-driven: the branch is re-checked only when CopMode changes. BP equivalent: Observer Aborts = Both.
	FlowAbortMode = EBTFlowAbortMode::Both;
}

bool UBTDecorator_HVCopMode::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!BB)
	{
		return false;
	}
	const EHVCopState Mode = static_cast<EHVCopState>(BB->GetValue<UBlackboardKeyType_Enum>(GetSelectedBlackboardKey()));
	return Modes.Contains(Mode);
}

FString UBTDecorator_HVCopMode::GetStaticDescription() const
{
	FString Names;
	for (const EHVCopState Mode : Modes)
	{
		Names += (Names.IsEmpty() ? TEXT("") : TEXT(", ")) + StaticEnum<EHVCopState>()->GetNameStringByValue(static_cast<int64>(Mode));
	}
	return FString::Printf(TEXT("CopMode is: %s"), *Names);
}

// ------------------------------------------------------------------ task

UBTTask_HVCopAction::UBTTask_HVCopAction()
{
	NodeName = TEXT("HV Cop Action");
	INIT_TASK_NODE_NOTIFY_FLAGS();
	bTickIntervals = true; // TickTask only at the AI rate (SetNextTickTime), not every frame
}

EBTNodeResult::Type UBTTask_HVCopAction::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AHVCopAIController* Cop = Cast<AHVCopAIController>(OwnerComp.GetAIOwner());
	if (!Cop)
	{
		return EBTNodeResult::Failed;
	}
	Cop->BeginAction(Action);
	SetNextTickTime(NodeMemory, 0.f); // first update on the next frame
	return EBTNodeResult::InProgress;
}

void UBTTask_HVCopAction::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AHVCopAIController* Cop = Cast<AHVCopAIController>(OwnerComp.GetAIOwner());
	if (!Cop)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}
	// The action keeps running until the decorator aborts it (mode changed); it never "finishes" on its own.
	Cop->TickAction(Action);
	SetNextTickTime(NodeMemory, Cop->GetActionInterval());
}

EBTNodeResult::Type UBTTask_HVCopAction::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (AHVCopAIController* Cop = Cast<AHVCopAIController>(OwnerComp.GetAIOwner()))
	{
		Cop->EndAction(Action);
	}
	return EBTNodeResult::Aborted;
}

FString UBTTask_HVCopAction::GetStaticDescription() const
{
	return FString::Printf(TEXT("Action: %s (10 Hz)"), *StaticEnum<EHVCopAction>()->GetNameStringByValue(static_cast<int64>(Action)));
}

// ------------------------------------------------------------------ builder

void UHVCopBehaviorTreeLibrary::SetupCopBlackboard(UBlackboardData* Blackboard)
{
	if (!Blackboard)
	{
		return;
	}
	// UpdatePersistentKey only adds a key that is missing (re-runnable). BP equivalent: "New Key" in the Blackboard editor.
	if (UBlackboardKeyType_Enum* Mode = Blackboard->UpdatePersistentKey<UBlackboardKeyType_Enum>(HVCopKeys::CopMode()))
	{
		Mode->EnumType = StaticEnum<EHVCopState>();
	}
	if (UBlackboardKeyType_Object* Target = Blackboard->UpdatePersistentKey<UBlackboardKeyType_Object>(HVCopKeys::TargetActor()))
	{
		Target->BaseClass = AActor::StaticClass();
	}
	Blackboard->UpdatePersistentKey<UBlackboardKeyType_Vector>(HVCopKeys::MoveGoal());
	Blackboard->UpdateKeyIDs();
}

FString UHVCopBehaviorTreeLibrary::BuildCopTree(UBehaviorTree* Tree, UBlackboardData* Blackboard)
{
	if (!Tree || !Blackboard)
	{
		return TEXT("BuildCopTree: tree or blackboard missing");
	}
	SetupCopBlackboard(Blackboard);
	Tree->BlackboardAsset = Blackboard;

	UBTComposite_Selector* Root = NewObject<UBTComposite_Selector>(Tree);
	Root->NodeName = TEXT("Cop");
	Root->Services.Add(NewObject<UBTService_HVCopSense>(Tree));

	struct FBranch { TArray<EHVCopState> Modes; EHVCopAction Action; const TCHAR* Name; };
	const TArray<FBranch> Branches = {
		{ { EHVCopState::Arresting }, EHVCopAction::Arrest, TEXT("Arrest") },
		{ { EHVCopState::Combat, EHVCopState::Chase }, EHVCopAction::Fight, TEXT("Fight (lathi / pistol)") },
		{ { EHVCopState::Suspicious }, EHVCopAction::Approach, TEXT("Approach (Ae, idhar aa)") },
		{ { EHVCopState::Questioning, EHVCopState::Watching }, EHVCopAction::Question, TEXT("Question + watch") },
		{ { EHVCopState::Search, EHVCopState::Responding }, EHVCopAction::Search, TEXT("Go to spot + look around") },
		{ { EHVCopState::Patrol, EHVCopState::Bribed }, EHVCopAction::Patrol, TEXT("Patrol (route / roam)") },
		{ {}, EHVCopAction::Guard, TEXT("Guard post / chowki") },
	};
	for (const FBranch& Branch : Branches)
	{
		FBTCompositeChild Child;
		UBTTask_HVCopAction* Task = NewObject<UBTTask_HVCopAction>(Tree);
		Task->Action = Branch.Action;
		Task->NodeName = Branch.Name;
		Child.ChildTask = Task;
		if (Branch.Modes.Num() > 0)
		{
			UBTDecorator_HVCopMode* Decorator = NewObject<UBTDecorator_HVCopMode>(Tree);
			Decorator->Modes = Branch.Modes;
			Child.Decorators.Add(Decorator);
		}
		Root->Children.Add(Child);
	}
	Tree->RootNode = Root;
	Tree->RootDecorators.Reset();
#if WITH_EDITORONLY_DATA
	// Drop any old editor graph: the BT editor rebuilds the graph from these nodes the next time the asset opens.
	Tree->BTGraph = nullptr;
#endif
	Tree->MarkPackageDirty();
	return FString::Printf(TEXT("BuildCopTree: %s with %d branches on %s"), *Tree->GetName(), Root->Children.Num(), *Blackboard->GetName());
}

bool UHVCopBehaviorTreeLibrary::IsCopTreeValid(const UBehaviorTree* Tree)
{
	const UBTCompositeNode* Root = Tree ? Tree->RootNode.Get() : nullptr;
	if (!Root || Root->Children.Num() == 0)
	{
		return false;
	}
	for (const FBTCompositeChild& Child : Root->Children)
	{
		if (!Cast<UBTTask_HVCopAction>(Child.ChildTask))
		{
			return false; // a branch without its action task: the cop would stand still
		}
	}
	return true;
}

UBehaviorTree* UHVCopBehaviorTreeLibrary::CreateTransientCopTree(UObject* Outer)
{
	UBehaviorTree* Tree = NewObject<UBehaviorTree>(Outer, TEXT("BT_Cop_Default"), RF_Transient);
	UBlackboardData* Blackboard = NewObject<UBlackboardData>(Tree, TEXT("BB_Cop_Default"), RF_Transient);
	BuildCopTree(Tree, Blackboard);
	return Tree;
}
