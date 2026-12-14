#include "AnimBlueprintEditTools.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimNodeBase.h"
#include "AnimGraphNode_Base.h"
#include "AnimGraphNode_StateMachineBase.h"
#include "AnimationGraphSchema.h"
#include "AnimationStateMachineGraph.h"
#include "AnimStateNodeBase.h"
#include "AnimStateTransitionNode.h"
#include "AssetToolsModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "FileHelpers.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

// Note: several AnimGraph node classes (state nodes, conduits, slots) are not exported from the AnimGraph module,
// so this file never casts to them; it uses the exported bases (UAnimGraphNode_Base, UAnimStateNodeBase,
// UAnimStateTransitionNode) plus class names and reflection. That keeps the plugin linkable in any project.
namespace AnimBlueprintEditTools
{
	UAnimBlueprint* Load(const FString& Path, FString& OutError)
	{
		UAnimBlueprint* Blueprint = LoadObject<UAnimBlueprint>(nullptr, *Path);
		if (!Blueprint)
		{
			OutError = FString::Printf(TEXT("ERROR: could not load Animation Blueprint %s\n"), *Path);
		}
		return Blueprint;
	}

	FString Title(const UEdGraphNode* Node)
	{
		return Node->GetNodeTitle(ENodeTitleType::ListView).ToString().Replace(TEXT("\n"), TEXT(" / "));
	}

	FString Simplify(FString Name)
	{
		for (TCHAR& Char : Name)
		{
			Char = FChar::IsAlnum(Char) ? FChar::ToLower(Char) : TEXT('_');
		}
		return Name;
	}

	FString SafeFileName(FString Name)
	{
		for (TCHAR& Char : Name)
		{
			if (!FChar::IsAlnum(Char) && Char != TEXT('_') && Char != TEXT('-'))
			{
				Char = TEXT('_');
			}
		}
		return Name;
	}

	/** Same lookup rules as UBlueprintEditTools: exact name or export spelling; "Parent/Child" disambiguates by outer graph. */
	UEdGraph* FindGraph(UBlueprint* Blueprint, FName GraphName)
	{
		TArray<UEdGraph*> Graphs;
		Blueprint->GetAllGraphs(Graphs);
		FString Parent, Child = GraphName.ToString();
		Child.Split(TEXT("/"), &Parent, &Child);
		for (UEdGraph* Graph : Graphs)
		{
			if (!Graph)
			{
				continue;
			}
			const UEdGraph* Outer = Graph->GetTypedOuter<UEdGraph>();
			if (!Parent.IsEmpty() && (!Outer || Simplify(Outer->GetName()) != Simplify(Parent)))
			{
				continue;
			}
			if (Graph->GetName() == Child || Simplify(Graph->GetName()) == Simplify(Child))
			{
				return Graph;
			}
		}
		return nullptr;
	}

	/** Node ids are the index among non-null nodes, matching the text export. */
	int32 NodeId(const UEdGraph* Graph, const UEdGraphNode* Target)
	{
		int32 Index = 0;
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (Node == Target)
			{
				return Index;
			}
			if (Node)
			{
				++Index;
			}
		}
		return -1;
	}

	UEdGraphNode* Resolve(UEdGraph* Graph, const FString& Ref)
	{
		if (Ref.StartsWith(TEXT("N")) && Ref.Mid(1).IsNumeric())
		{
			int32 Index = FCString::Atoi(*Ref.Mid(1));
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if (Node && Index-- == 0)
				{
					return Node;
				}
			}
			return nullptr;
		}
		FGuid Guid;
		if (FGuid::Parse(Ref, Guid))
		{
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if (Node && Node->NodeGuid == Guid)
				{
					return Node;
				}
			}
		}
		return nullptr;
	}

	bool OpenNode(const FString& Path, FName GraphName, const FString& Ref, UAnimBlueprint*& OutBlueprint, UEdGraph*& OutGraph,
		UEdGraphNode*& OutNode, FString& OutReport)
	{
		OutBlueprint = Load(Path, OutReport);
		if (!OutBlueprint)
		{
			return false;
		}
		OutGraph = FindGraph(OutBlueprint, GraphName);
		if (!OutGraph)
		{
			OutReport = FString::Printf(TEXT("ERROR: %s has no graph %s\n"), *OutBlueprint->GetName(), *GraphName.ToString());
			return false;
		}
		OutNode = Resolve(OutGraph, Ref);
		if (!OutNode)
		{
			OutReport = FString::Printf(TEXT("ERROR: %s/%s has no node %s\n"), *OutBlueprint->GetName(), *GraphName.ToString(), *Ref);
			return false;
		}
		return true;
	}

	bool IsPose(const UEdGraphPin* Pin)
	{
		return Pin && UAnimationGraphSchema::IsPosePin(Pin->PinType);
	}

	bool IsComponentSpace(const UEdGraphPin* Pin)
	{
		return Pin && UAnimationGraphSchema::IsComponentSpacePosePin(Pin->PinType);
	}

	FString PinDefault(const UEdGraphPin* Pin)
	{
		if (Pin->DefaultObject)
		{
			return Pin->DefaultObject->GetPathName();
		}
		if (!Pin->DefaultTextValue.IsEmpty())
		{
			return Pin->DefaultTextValue.ToString();
		}
		return Pin->DefaultValue;
	}

	bool IsPoseLinkStruct(const FProperty* Property)
	{
		// By name: FPoseLinkBase's StaticStruct is not exported from Engine.
		const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
		for (const UStruct* Struct = StructProperty ? StructProperty->Struct : nullptr; Struct; Struct = Struct->GetSuperStruct())
		{
			if (Struct->GetFName() == TEXT("PoseLinkBase"))
			{
				return true;
			}
		}
		return false;
	}

	/** "Alpha=0.5; bAlphaBoolEnabled=True" for every property of the inner FAnimNode_* that differs from the struct default. */
	FString NonDefaultNodeProperties(UAnimGraphNode_Base* AnimNode, int32 MaxValueLen = 120)
	{
		FStructProperty* NodeProperty = AnimNode->GetFNodeProperty();
		if (!NodeProperty || !NodeProperty->Struct)
		{
			return FString();
		}
		const UScriptStruct* Struct = NodeProperty->Struct;
		const void* Value = NodeProperty->ContainerPtrToValuePtr<void>(AnimNode);

		TArray<uint8> DefaultBuffer;
		DefaultBuffer.SetNumZeroed(Struct->GetStructureSize());
		Struct->InitializeStruct(DefaultBuffer.GetData());

		TArray<FString> Parts;
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			const FProperty* Property = *It;
			if (IsPoseLinkStruct(Property) || Property->HasAnyPropertyFlags(CPF_Transient))
			{
				continue;
			}
			if (Property->Identical_InContainer(Value, DefaultBuffer.GetData()))
			{
				continue;
			}
			FString Text;
			Property->ExportText_InContainer(0, Text, Value, DefaultBuffer.GetData(), AnimNode, PPF_None);
			if (Text.Len() > MaxValueLen)
			{
				Text = Text.Left(MaxValueLen) + TEXT("...");
			}
			Parts.Add(Property->GetName() + TEXT("=") + Text);
		}
		Struct->DestroyStruct(DefaultBuffer.GetData());
		return FString::Join(Parts, TEXT("; "));
	}

	FString DescribeGraph(const UEdGraph* Graph)
	{
		FString Out;
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node)
			{
				continue;
			}
			Out += FString::Printf(TEXT("[N%d] %s  (%s)\n"), NodeId(Graph, Node), *Title(Node), *Node->GetClass()->GetName());
			if (!Node->NodeComment.IsEmpty())
			{
				Out += FString::Printf(TEXT("    // %s\n"), *Node->NodeComment.Replace(TEXT("\n"), TEXT(" ")));
			}
			if (UAnimGraphNode_Base* AnimNode = Cast<UAnimGraphNode_Base>(const_cast<UEdGraphNode*>(Node)))
			{
				const FString Props = NonDefaultNodeProperties(AnimNode);
				if (!Props.IsEmpty())
				{
					Out += FString::Printf(TEXT("    props: %s\n"), *Props);
				}
			}
			if (const UAnimStateTransitionNode* Transition = Cast<UAnimStateTransitionNode>(Node))
			{
				const UAnimStateNodeBase* From = Transition->GetPreviousState();
				const UAnimStateNodeBase* To = Transition->GetNextState();
				Out += FString::Printf(TEXT("    transition: %s -> %s\n"), From ? *From->GetStateName() : TEXT("?"), To ? *To->GetStateName() : TEXT("?"));
			}
			for (const UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin || (Pin->bHidden && Pin->LinkedTo.Num() == 0))
				{
					continue;
				}
				const FString PinName = Pin->GetDisplayName().ToString();
				const TCHAR* Kind = IsPose(Pin) ? (IsComponentSpace(Pin) ? TEXT(" [cs-pose]") : TEXT(" [pose]")) : TEXT("");
				if (Pin->LinkedTo.Num() > 0)
				{
					TArray<FString> Links;
					for (const UEdGraphPin* Linked : Pin->LinkedTo)
					{
						Links.Add(FString::Printf(TEXT("N%d.%s"), NodeId(Graph, Linked->GetOwningNode()), *Linked->GetDisplayName().ToString()));
					}
					Out += FString::Printf(TEXT("    %s %s%s %s %s\n"), Pin->Direction == EGPD_Input ? TEXT("in ") : TEXT("out"), *PinName, Kind,
						Pin->Direction == EGPD_Input ? TEXT("<-") : TEXT("->"), *FString::Join(Links, TEXT(", ")));
				}
				else if (Pin->Direction == EGPD_Input)
				{
					const FString Default = PinDefault(Pin);
					if (!Default.IsEmpty())
					{
						Out += FString::Printf(TEXT("    in  %s = %s\n"), *PinName, *Default);
					}
				}
			}
		}
		return Out;
	}

	FString UniqueGraphFileName(const UEdGraph* Graph, TSet<FString>& Used)
	{
		FString Name = SafeFileName(Graph->GetName());
		if (Used.Contains(Name))
		{
			if (const UEdGraph* OuterGraph = Graph->GetTypedOuter<UEdGraph>())
			{
				Name = SafeFileName(Graph->GetName() + TEXT("__in_") + OuterGraph->GetName());
			}
			const FString Base = Name;
			for (int32 Index = 2; Used.Contains(Name); ++Index)
			{
				Name = FString::Printf(TEXT("%s__%d"), *Base, Index);
			}
		}
		Used.Add(Name);
		return Name;
	}

	/** Node classes that usually cost the most on low-end devices: listed in the summary so they are easy to find. */
	bool IsCostlyNodeClass(const FString& ClassName)
	{
		static const TCHAR* Markers[] = { TEXT("IK"), TEXT("FootPlacement"), TEXT("Fabrik"), TEXT("LookAt"), TEXT("SpringBone"),
			TEXT("AnimDynamics"), TEXT("RigidBody"), TEXT("PoseDriver"), TEXT("ControlRig"), TEXT("Trail"), TEXT("ModifyBone"),
			TEXT("CopyBone"), TEXT("Orientation"), TEXT("Stride"), TEXT("Warping") };
		for (const TCHAR* Marker : Markers)
		{
			if (ClassName.Contains(Marker, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}

	FString SlotNameOf(UAnimGraphNode_Base* AnimNode)
	{
		if (!AnimNode->GetClass()->GetName().Equals(TEXT("AnimGraphNode_Slot")))
		{
			return FString();
		}
		FStructProperty* NodeProperty = AnimNode->GetFNodeProperty();
		const FNameProperty* SlotProperty = NodeProperty ? CastField<FNameProperty>(NodeProperty->Struct->FindPropertyByName(TEXT("SlotName"))) : nullptr;
		if (!SlotProperty)
		{
			return TEXT("?");
		}
		return SlotProperty->GetPropertyValue_InContainer(NodeProperty->ContainerPtrToValuePtr<void>(AnimNode)).ToString();
	}

	UAnimStateNodeBase* FindState(UEdGraph* Graph, const FString& StateName)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UAnimStateNodeBase* State = Cast<UAnimStateNodeBase>(Node);
			if (State && !State->IsA<UAnimStateTransitionNode>() && State->GetStateName().Equals(StateName, ESearchCase::IgnoreCase))
			{
				return State;
			}
		}
		return nullptr;
	}

	/** True when the state machine's entry node points at this state (removing it would leave the machine without an entry). */
	bool IsEntryState(const UEdGraph* Graph, const UEdGraphNode* State)
	{
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node || !Node->GetClass()->GetName().Equals(TEXT("AnimStateEntryNode")))
			{
				continue;
			}
			for (const UEdGraphPin* Pin : Node->Pins)
			{
				for (const UEdGraphPin* Linked : Pin ? Pin->LinkedTo : TArray<UEdGraphPin*>())
				{
					if (Linked && Linked->GetOwningNode() == State)
					{
						return true;
					}
				}
			}
		}
		return false;
	}
}
#endif // WITH_EDITOR

FString UAnimBlueprintEditTools::ExportAnimBlueprint(const FString& AnimBlueprintPath, const FString& OutputDir)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = Load(AnimBlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}

	const FString Folder = FPaths::Combine(OutputDir, SafeFileName(Blueprint->GetName()));
	IFileManager::Get().MakeDirectory(*Folder, true);

	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);

	FString Summary = FString::Printf(TEXT("ANIMBP\t%s\nSKELETON\t%s\nPARENT\t%s\nMULTITHREADED_UPDATE\t%s\nWARN_BP_USAGE\t%s\n"),
		*AnimBlueprintPath, *GetPathNameSafe(Blueprint->TargetSkeleton), *GetNameSafe(Blueprint->ParentClass.Get()),
		Blueprint->bUseMultiThreadedAnimationUpdate ? TEXT("true") : TEXT("false"),
		Blueprint->bWarnAboutBlueprintUsage ? TEXT("true") : TEXT("false"));

	FString Slots, Machines, Costly, GraphLines;
	TSet<FString> UsedNames;
	int32 TotalNodes = 0;
	for (UEdGraph* Graph : Graphs)
	{
		if (!Graph)
		{
			continue;
		}
		const FString FileName = UniqueGraphFileName(Graph, UsedNames);
		FFileHelper::SaveStringToFile(DescribeGraph(Graph), *FPaths::Combine(Folder, FileName + TEXT(".txt")),
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		const UEdGraph* Outer = Graph->GetTypedOuter<UEdGraph>();
		GraphLines += FString::Printf(TEXT("GRAPH\t%s\t%s\t%d nodes\tfile=%s.txt\n"), *Graph->GetName(),
			Outer ? *(TEXT("in ") + Outer->GetName()) : TEXT("top"), Graph->Nodes.Num(), *FileName);
		TotalNodes += Graph->Nodes.Num();

		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UAnimGraphNode_Base* AnimNode = Cast<UAnimGraphNode_Base>(Node);
			if (!AnimNode)
			{
				continue;
			}
			const FString Slot = SlotNameOf(AnimNode);
			if (!Slot.IsEmpty())
			{
				Slots += FString::Printf(TEXT("SLOT\t%s\tN%d\t%s\n"), *Graph->GetName(), NodeId(Graph, Node), *Slot);
			}
			if (IsCostlyNodeClass(AnimNode->GetClass()->GetName()))
			{
				Costly += FString::Printf(TEXT("COSTLY\t%s\tN%d\t%s\t(%s)\n"), *Graph->GetName(), NodeId(Graph, Node), *Title(Node), *AnimNode->GetClass()->GetName());
			}
			if (UAnimGraphNode_StateMachineBase* Machine = Cast<UAnimGraphNode_StateMachineBase>(AnimNode))
			{
				UEdGraph* MachineGraph = Machine->EditorStateMachineGraph;
				Machines += FString::Printf(TEXT("STATEMACHINE\t%s\tgraph=%s\tin %s N%d\n"), *Machine->GetStateMachineName(),
					*GetNameSafe(MachineGraph), *Graph->GetName(), NodeId(Graph, Node));
				if (!MachineGraph)
				{
					continue;
				}
				for (UEdGraphNode* StateNode : MachineGraph->Nodes)
				{
					if (const UAnimStateTransitionNode* Transition = Cast<UAnimStateTransitionNode>(StateNode))
					{
						const UAnimStateNodeBase* From = Transition->GetPreviousState();
						const UAnimStateNodeBase* To = Transition->GetNextState();
						Machines += FString::Printf(TEXT("  TRANSITION\t%s -> %s\n"), From ? *From->GetStateName() : TEXT("?"), To ? *To->GetStateName() : TEXT("?"));
					}
					else if (const UAnimStateNodeBase* State = Cast<UAnimStateNodeBase>(StateNode))
					{
						const bool bConduit = State->GetClass()->GetName().Contains(TEXT("Conduit"));
						Machines += FString::Printf(TEXT("  %s\t%s%s\n"), bConduit ? TEXT("CONDUIT") : TEXT("STATE"), *State->GetStateName(),
							IsEntryState(MachineGraph, State) ? TEXT("\t[entry]") : TEXT(""));
					}
				}
			}
		}
	}

	Summary += Slots + Machines + Costly + GraphLines;
	FFileHelper::SaveStringToFile(Summary, *FPaths::Combine(Folder, TEXT("_summary.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	return FString::Printf(TEXT("%s: %d graphs, %d nodes -> %s\n"), *Blueprint->GetName(), Graphs.Num(), TotalNodes, *Folder);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::ListSlotNames(const FString& AnimBlueprintPath)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = Load(AnimBlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : Graph ? Graph->Nodes : TArray<TObjectPtr<UEdGraphNode>>())
		{
			if (UAnimGraphNode_Base* AnimNode = Cast<UAnimGraphNode_Base>(Node))
			{
				const FString Slot = SlotNameOf(AnimNode);
				if (!Slot.IsEmpty())
				{
					Report += FString::Printf(TEXT("%s\tN%d\t%s\n"), *Graph->GetName(), NodeId(Graph, Node), *Slot);
				}
			}
		}
	}
	return Report.IsEmpty() ? TEXT("no slot nodes\n") : Report;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::BypassPoseNode(const FString& AnimBlueprintPath, FName GraphName, const FString& NodeRef, const FString& InputPinName)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = nullptr;
	UEdGraph* Graph = nullptr;
	UEdGraphNode* Node = nullptr;
	if (!OpenNode(AnimBlueprintPath, GraphName, NodeRef, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	const FString NodeTitle = Title(Node);

	UEdGraphPin* Output = nullptr;
	UEdGraphPin* Input = nullptr;
	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (!IsPose(Pin))
		{
			continue;
		}
		if (Pin->Direction == EGPD_Output && !Output)
		{
			Output = Pin;
		}
		else if (Pin->Direction == EGPD_Input && !Input)
		{
			const bool bNameMatches = InputPinName.IsEmpty()
				? Pin->LinkedTo.Num() > 0
				: (Pin->PinName.ToString().Equals(InputPinName, ESearchCase::IgnoreCase) || Pin->GetDisplayName().ToString().Equals(InputPinName, ESearchCase::IgnoreCase));
			if (bNameMatches)
			{
				Input = Pin;
			}
		}
	}
	if (!Output)
	{
		return FString::Printf(TEXT("ERROR: '%s' has no pose output; not bypassed\n"), *NodeTitle);
	}
	if (!Input || Input->LinkedTo.Num() == 0)
	{
		return FString::Printf(TEXT("ERROR: '%s' has no linked pose input%s; not bypassed\n"), *NodeTitle,
			InputPinName.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" named '%s'"), *InputPinName));
	}

	UEdGraphPin* Source = Input->LinkedTo[0];
	TArray<UEdGraphPin*> Consumers = Output->LinkedTo;
	for (const UEdGraphPin* Consumer : Consumers)
	{
		if (IsComponentSpace(Source) != IsComponentSpace(Consumer))
		{
			return FString::Printf(TEXT("ERROR: '%s' converts pose space (source %s, consumer %s); bypass its space-conversion pair instead\n"),
				*NodeTitle, IsComponentSpace(Source) ? TEXT("component") : TEXT("local"), IsComponentSpace(Consumer) ? TEXT("component") : TEXT("local"));
		}
	}

	// Value nodes (variable gets, math) that only feed this node become dead once it is gone.
	TArray<UEdGraphNode*> Feeders;
	for (const UEdGraphPin* Pin : Node->Pins)
	{
		if (!Pin || Pin->Direction != EGPD_Input || IsPose(Pin))
		{
			continue;
		}
		for (const UEdGraphPin* Linked : Pin->LinkedTo)
		{
			UEdGraphNode* Feeder = Linked->GetOwningNode();
			bool bOnlyFeedsThis = true;
			for (const UEdGraphPin* FeederPin : Feeder->Pins)
			{
				for (const UEdGraphPin* Target : FeederPin && FeederPin->Direction == EGPD_Output ? FeederPin->LinkedTo : TArray<UEdGraphPin*>())
				{
					bOnlyFeedsThis &= Target->GetOwningNode() == Node;
				}
				bOnlyFeedsThis &= !(FeederPin && FeederPin->Direction == EGPD_Input && FeederPin->LinkedTo.Num() > 0 && IsPose(FeederPin));
			}
			if (bOnlyFeedsThis)
			{
				Feeders.AddUnique(Feeder);
			}
		}
	}

	const UEdGraphSchema* Schema = Graph->GetSchema();
	Blueprint->Modify();
	Graph->Modify();
	FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);

	int32 Relinked = 0;
	for (UEdGraphPin* Consumer : Consumers)
	{
		if (Schema->TryCreateConnection(Source, Consumer))
		{
			++Relinked;
		}
		else
		{
			Report += FString::Printf(TEXT("ERROR: could not relink to %s.%s - check the graph\n"), *Title(Consumer->GetOwningNode()), *Consumer->GetDisplayName().ToString());
		}
	}

	int32 RemovedFeeders = 0;
	for (UEdGraphNode* Feeder : Feeders)
	{
		bool bStillUsed = false;
		for (const UEdGraphPin* Pin : Feeder->Pins)
		{
			bStillUsed |= Pin && Pin->Direction == EGPD_Output && Pin->LinkedTo.Num() > 0;
		}
		if (!bStillUsed)
		{
			FBlueprintEditorUtils::RemoveNode(Blueprint, Feeder, true);
			++RemovedFeeders;
		}
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: bypassed '%s' (%d consumer(s) relinked), removed %d value node(s); node ids in this graph changed, re-export\n"),
		*Blueprint->GetName(), *Graph->GetName(), *NodeTitle, Relinked, RemovedFeeders);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::SetAnimNodeProperty(const FString& AnimBlueprintPath, FName GraphName, const FString& NodeRef, const FString& PropertyPath, const FString& Value)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = nullptr;
	UEdGraph* Graph = nullptr;
	UEdGraphNode* Node = nullptr;
	if (!OpenNode(AnimBlueprintPath, GraphName, NodeRef, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	UAnimGraphNode_Base* AnimNode = Cast<UAnimGraphNode_Base>(Node);
	FStructProperty* NodeProperty = AnimNode ? AnimNode->GetFNodeProperty() : nullptr;
	if (!NodeProperty)
	{
		return FString::Printf(TEXT("ERROR: '%s' is not an anim graph node\n"), *Title(Node));
	}

	// Walk "A.B.C" through nested structs of the FAnimNode_* value.
	TArray<FString> Segments;
	PropertyPath.ParseIntoArray(Segments, TEXT("."));
	const UStruct* Struct = NodeProperty->Struct;
	void* Container = NodeProperty->ContainerPtrToValuePtr<void>(AnimNode);
	FProperty* Property = nullptr;
	for (int32 Index = 0; Index < Segments.Num(); ++Index)
	{
		Property = Struct ? Struct->FindPropertyByName(*Segments[Index]) : nullptr;
		if (!Property)
		{
			return FString::Printf(TEXT("ERROR: %s has no property '%s' (path %s)\n"), *NodeProperty->Struct->GetName(), *Segments[Index], *PropertyPath);
		}
		if (Index < Segments.Num() - 1)
		{
			const FStructProperty* Inner = CastField<FStructProperty>(Property);
			if (!Inner)
			{
				return FString::Printf(TEXT("ERROR: '%s' is not a struct; cannot step into it\n"), *Segments[Index]);
			}
			Container = Inner->ContainerPtrToValuePtr<void>(Container);
			Struct = Inner->Struct;
		}
	}

	void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Container);
	FString Before;
	Property->ExportTextItem_Direct(Before, ValuePtr, nullptr, AnimNode, PPF_None);

	AnimNode->Modify();
	if (!Property->ImportText_Direct(*Value, ValuePtr, AnimNode, PPF_None))
	{
		return FString::Printf(TEXT("ERROR: could not parse '%s' for %s (%s)\n"), *Value, *PropertyPath, *Property->GetCPPType());
	}
	FString After;
	Property->ExportTextItem_Direct(After, ValuePtr, nullptr, AnimNode, PPF_None);

	// An exposed property is also a pin; its default (or link) is what the compiled node uses.
	if (Segments.Num() == 1)
	{
		if (UEdGraphPin* Pin = AnimNode->FindPin(*Segments[0], EGPD_Input))
		{
			if (Pin->LinkedTo.Num() > 0)
			{
				Report += FString::Printf(TEXT("WARNING: pin '%s' is linked (N%d); the link overrides this value at runtime\n"),
					*Segments[0], NodeId(Graph, Pin->LinkedTo[0]->GetOwningNode()));
			}
			else
			{
				const FString PinValue = CastField<FBoolProperty>(Property) ? After.ToLower() : After;
				Graph->GetSchema()->TrySetDefaultValue(*Pin, PinValue);
			}
		}
	}

	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s N: '%s'.%s %s -> %s\n"), *Blueprint->GetName(), *Graph->GetName(), *Title(Node), *PropertyPath, *Before, *After);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::RemoveState(const FString& AnimBlueprintPath, FName StateMachineGraph, const FString& StateName)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = Load(AnimBlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	UEdGraph* Graph = FindGraph(Blueprint, StateMachineGraph);
	if (!Cast<UAnimationStateMachineGraph>(Graph))
	{
		return FString::Printf(TEXT("ERROR: %s is not a state machine graph of %s\n"), *StateMachineGraph.ToString(), *Blueprint->GetName());
	}
	UAnimStateNodeBase* State = FindState(Graph, StateName);
	if (!State)
	{
		return FString::Printf(TEXT("ERROR: no state '%s' in %s\n"), *StateName, *Graph->GetName());
	}
	if (IsEntryState(Graph, State))
	{
		return FString::Printf(TEXT("ERROR: '%s' is the entry state of %s; point the entry at another state first\n"), *StateName, *Graph->GetName());
	}

	TArray<UEdGraphNode*> Transitions;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		const UAnimStateTransitionNode* Transition = Cast<UAnimStateTransitionNode>(Node);
		if (Transition && (Transition->GetPreviousState() == State || Transition->GetNextState() == State))
		{
			Transitions.Add(Node);
		}
	}

	Blueprint->Modify();
	Graph->Modify();
	for (UEdGraphNode* Transition : Transitions)
	{
		FBlueprintEditorUtils::RemoveNode(Blueprint, Transition, true);
	}
	FBlueprintEditorUtils::RemoveNode(Blueprint, State, true);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s/%s: removed state '%s' and %d transition(s)\n"), *Blueprint->GetName(), *Graph->GetName(), *StateName, Transitions.Num());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::RemoveTransition(const FString& AnimBlueprintPath, FName StateMachineGraph, const FString& FromState, const FString& ToState)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = Load(AnimBlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	UEdGraph* Graph = FindGraph(Blueprint, StateMachineGraph);
	if (!Cast<UAnimationStateMachineGraph>(Graph))
	{
		return FString::Printf(TEXT("ERROR: %s is not a state machine graph of %s\n"), *StateMachineGraph.ToString(), *Blueprint->GetName());
	}

	TArray<UEdGraphNode*> Matches;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		const UAnimStateTransitionNode* Transition = Cast<UAnimStateTransitionNode>(Node);
		const UAnimStateNodeBase* From = Transition ? Transition->GetPreviousState() : nullptr;
		const UAnimStateNodeBase* To = Transition ? Transition->GetNextState() : nullptr;
		if (From && To && From->GetStateName().Equals(FromState, ESearchCase::IgnoreCase) && To->GetStateName().Equals(ToState, ESearchCase::IgnoreCase))
		{
			Matches.Add(Node);
		}
	}
	if (Matches.Num() == 0)
	{
		return FString::Printf(TEXT("ERROR: no transition %s -> %s in %s\n"), *FromState, *ToState, *Graph->GetName());
	}

	Blueprint->Modify();
	Graph->Modify();
	for (UEdGraphNode* Node : Matches)
	{
		FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s/%s: removed %d transition(s) %s -> %s\n"), *Blueprint->GetName(), *Graph->GetName(), Matches.Num(), *FromState, *ToState);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::SetAnimBlueprintFlags(const FString& AnimBlueprintPath, bool bUseMultiThreadedAnimationUpdate, bool bWarnAboutBlueprintUsage)
{
#if WITH_EDITOR
	using namespace AnimBlueprintEditTools;
	FString Report;
	UAnimBlueprint* Blueprint = Load(AnimBlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	Blueprint->Modify();
	Blueprint->bUseMultiThreadedAnimationUpdate = bUseMultiThreadedAnimationUpdate;
	Blueprint->bWarnAboutBlueprintUsage = bWarnAboutBlueprintUsage;
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s: multithreaded update %s, warn about BP usage %s\n"), *Blueprint->GetName(),
		bUseMultiThreadedAnimationUpdate ? TEXT("on") : TEXT("off"), bWarnAboutBlueprintUsage ? TEXT("on") : TEXT("off"));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UAnimBlueprintEditTools::DuplicateAsset(const FString& SourceObjectPath, const FString& DestPackagePath)
{
#if WITH_EDITOR
	UObject* Source = LoadObject<UObject>(nullptr, *SourceObjectPath);
	if (!Source)
	{
		return FString::Printf(TEXT("ERROR: could not load %s\n"), *SourceObjectPath);
	}
	if (!FPackageName::IsValidLongPackageName(DestPackagePath))
	{
		return FString::Printf(TEXT("ERROR: '%s' is not a package path like /Game/Folder/Name\n"), *DestPackagePath);
	}
	if (FPackageName::DoesPackageExist(DestPackagePath) || FindPackage(nullptr, *DestPackagePath))
	{
		return FString::Printf(TEXT("ERROR: %s already exists; not overwritten\n"), *DestPackagePath);
	}

	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	UObject* Copy = AssetTools.DuplicateAsset(FPackageName::GetShortName(DestPackagePath), FPackageName::GetLongPackagePath(DestPackagePath), Source);
	if (!Copy)
	{
		return FString::Printf(TEXT("ERROR: duplicate of %s failed\n"), *SourceObjectPath);
	}
	const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages({ Copy->GetOutermost() }, false);
	return FString::Printf(TEXT("duplicated %s -> %s, %s\n"), *SourceObjectPath, *Copy->GetPathName(), bSaved ? TEXT("saved") : TEXT("ERROR: save failed"));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

#if WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#endif

FString UAnimBlueprintEditTools::RotateSequenceYaw(UAnimSequence* Source, UAnimSequence* Target, float YawDegrees, bool bEnableRootMotion)
{
#if WITH_EDITOR
	if (!Source || !Target || !Target->GetSkeleton())
	{
		return TEXT("ERROR: no source / target / skeleton\n");
	}
	const FReferenceSkeleton& RefSkel = Target->GetSkeleton()->GetReferenceSkeleton();
	const FName Root = RefSkel.GetBoneName(0);
	const IAnimationDataModel* SrcModel = Source->GetDataModel();
	if (!SrcModel || !SrcModel->IsValidBoneTrackName(Root))
	{
		return FString::Printf(TEXT("ERROR: %s has no key track for the root bone '%s'\n"), *Source->GetName(), *Root.ToString());
	}
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(YawDegrees));
	FString Report;

	// Root: turn the path, and turn the rotation IN PLACE (conjugate) so frame 0 stays unrotated -> root motion deltas
	// come out in the turned direction. Direct children: turn by Q -> the visible pose turns (root lock pins the root).
	TArray<FName> Bones;
	Bones.Add(Root);
	for (int32 i = 1; i < RefSkel.GetNum(); ++i)
	{
		if (RefSkel.GetParentIndex(i) == 0)
		{
			Bones.Add(RefSkel.GetBoneName(i));
		}
	}
	IAnimationDataController& Controller = Target->GetController();
	{
		IAnimationDataController::FScopedBracket Bracket(Controller, NSLOCTEXT("BlueprintTools", "RotateYaw", "Rotate anim yaw"));
		for (const FName& Bone : Bones)
		{
			if (!SrcModel->IsValidBoneTrackName(Bone))
			{
				Report += FString::Printf(TEXT("  skip '%s' (no key track, uses ref pose)\n"), *Bone.ToString());
				continue;
			}
			TArray<FTransform> Keys;
			SrcModel->GetBoneTrackTransforms(Bone, Keys);
			const bool bRoot = Bone == Root;
			TArray<FVector> Pos;
			TArray<FQuat> Rot;
			TArray<FVector> Scale;
			for (const FTransform& Key : Keys)
			{
				Pos.Add(Turn.RotateVector(Key.GetLocation()));
				Rot.Add((bRoot ? Turn * Key.GetRotation() * Turn.Inverse() : Turn * Key.GetRotation()).GetNormalized());
				Scale.Add(Key.GetScale3D());
			}
			if (Keys.Num() == 0 || !Controller.SetBoneTrackKeys(Bone, Pos, Rot, Scale))
			{
				return FString::Printf(TEXT("ERROR: SetBoneTrackKeys failed on '%s'\n"), *Bone.ToString());
			}
			Report += FString::Printf(TEXT("  '%s' turned (%d keys) first (%.0f, %.0f, %.0f) last (%.0f, %.0f, %.0f)\n"), *Bone.ToString(), Keys.Num(),
				Pos[0].X, Pos[0].Y, Pos[0].Z, Pos.Last().X, Pos.Last().Y, Pos.Last().Z);
		}
	}
	Target->Modify();
	Target->bEnableRootMotion = bEnableRootMotion;
	Target->RootMotionRootLock = ERootMotionRootLock::RefPose;
	Target->bForceRootLock = false;
	Target->MarkPackageDirty();
	return FString::Printf(TEXT("%s <- %s turned %.1f deg, root motion %s\n%s"), *Target->GetName(), *Source->GetName(), YawDegrees,
		bEnableRootMotion ? TEXT("ON") : TEXT("off"), *Report);
#else
	return TEXT("ERROR: editor only\n");
#endif
}