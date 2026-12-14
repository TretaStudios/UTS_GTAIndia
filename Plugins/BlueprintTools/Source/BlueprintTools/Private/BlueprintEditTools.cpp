#include "BlueprintEditTools.h"
#include "BlueprintGraphMetrics.h"

#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Components/Widget.h"
#include "Framework/Application/SlateApplication.h"
#include "Blueprint/UserWidget.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "UObject/UObjectIterator.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimMontage.h"

#if WITH_EDITOR
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "FileHelpers.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_CallFunction.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_ClearDelegate.h"
#include "K2Node_Event.h"
#include "K2Node_Timeline.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Message.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet/KismetArrayLibrary.h"
#include "EdGraphNode_Comment.h"
#include "K2Node_AsyncAction.h"
#include "K2Node_CustomEvent.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputAction.h"
#include "K2Node_EnhancedInputAction.h"
#include "K2Node_GetInputActionValue.h"
#include "K2Node_SwitchEnum.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_CallParentFunction.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Knot.h"
#include "ScopedTransaction.h"
#include "BlueprintEditor.h"
#include "Editor.h"
#include "GraphEditor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Components/PanelSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "ClothingAsset.h"
#include "ClothingAssetFactoryInterface.h"
#include "ClothingSystemEditorInterfaceModule.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshModel.h"

namespace BlueprintEditTools
{
	UBlueprint* Load(const FString& Path, FString& OutError)
	{
		UBlueprint* Blueprint = nullptr;
		FString MapPath;
		if (Path.Split(TEXT(":LevelScript"), &MapPath, nullptr))
		{
			// "<map package>:LevelScript" = that map's level Blueprint (never created if missing).
			const UWorld* World = LoadObject<UWorld>(nullptr, *(MapPath + TEXT(".") + FPackageName::GetShortName(MapPath)));
			Blueprint = World && World->PersistentLevel ? World->PersistentLevel->GetLevelScriptBlueprint(true) : nullptr;
		}
		else
		{
			Blueprint = LoadObject<UBlueprint>(nullptr, *Path);
		}
		if (!Blueprint)
		{
			OutError = FString::Printf(TEXT("ERROR: could not load %s\n"), *Path);
		}
		return Blueprint;
	}

	/** Compiles and saves; reports instead of saving when the compile has errors. */
	FString CompileAndSave(UBlueprint* Blueprint)
	{
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error)
		{
			return FString::Printf(TEXT("ERROR: %s failed to compile; not saved\n"), *Blueprint->GetName());
		}

		const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages({ Blueprint->GetOutermost() }, false);
		return FString::Printf(TEXT("%s: compiled, %s\n"), *Blueprint->GetName(), bSaved ? TEXT("saved") : TEXT("ERROR: save failed"));
	}

	FString Title(const UEdGraphNode* Node)
	{
		return Node->GetNodeTitle(ENodeTitleType::ListView).ToString().Replace(TEXT("\n"), TEXT(" / "));
	}

	UEdGraph* FindGraph(UBlueprint* Blueprint, FName GraphName)
	{
		TArray<UEdGraph*> Graphs;
		Blueprint->GetAllGraphs(Graphs);
		auto Simplify = [](FString Name)
		{
			for (TCHAR& Char : Name)
			{
				Char = FChar::IsAlnum(Char) ? FChar::ToLower(Char) : TEXT('_');
			}
			return Name;
		};
		// "Parent/Child" picks a collapsed graph by the graph it sits in (two collapsed graphs can share a name).
		FString Parent, Child = GraphName.ToString();
		Child.Split(TEXT("/"), &Parent, &Child);
		for (UEdGraph* Graph : Graphs)
		{
			const UEdGraph* Outer = Graph ? Graph->GetTypedOuter<UEdGraph>() : nullptr;
			if (!Parent.IsEmpty() && (!Outer || Simplify(Outer->GetName()) != Simplify(Parent)))
			{
				continue;
			}
			// Exact name, or the spelling used by the text export (spaces and symbols as underscores).
			if (Graph && (Graph->GetName() == Child || Simplify(Graph->GetName()) == Simplify(Child)))
			{
				return Graph;
			}
		}
		return nullptr;
	}

	TArray<UEdGraphNode*> FindNodes(const UEdGraph* Graph, const FString& NodeTitle)
	{
		TArray<UEdGraphNode*> Found;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (Node && Title(Node) == NodeTitle)
			{
				Found.Add(Node);
			}
		}
		return Found;
	}

	/** Pin names compared without spaces or case, e.g. "Is Not Valid" == "IsNotValid". */
	FString Normalize(const FString& Name)
	{
		return Name.Replace(TEXT(" "), TEXT("")).ToLower();
	}

	UEdGraphPin* FindPin(const UEdGraphNode* Node, EEdGraphPinDirection Direction, bool bExec, const FString& Name = FString())
	{
		// Pin names win over display names: a function's "Target" input and the self pin both display as "Target".
		for (const bool bByDisplayName : { false, true })
		{
			for (UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin || Pin->Direction != Direction || (Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec) != bExec)
				{
					continue;
				}
				const FString PinText = bByDisplayName ? Pin->GetDisplayName().ToString() : Pin->PinName.ToString();
				if (Name.IsEmpty() || Normalize(PinText) == Normalize(Name))
				{
					return Pin;
				}
			}
		}
		return nullptr;
	}

	bool Link(UEdGraphPin* A, UEdGraphPin* B, FString& Report)
	{
		const bool bLinked = A && B && GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(A, B);
		if (!bLinked)
		{
			Report += FString::Printf(TEXT("ERROR: could not connect %s -> %s\n"),
				A ? *A->GetName() : TEXT("null"), B ? *B->GetName() : TEXT("null"));
		}
		return bLinked;
	}

	/**
	 * One undo step for a graph edit (BP equivalent: Ctrl+Z works after a tool call). Create it right BEFORE the first
	 * change, after validation. Modify() is called on the Blueprint, the graph and every node so links, pins and positions
	 * are restorable. The destructor redraws open graph tabs.
	 */
	struct FToolEdit
	{
		FScopedTransaction Tx;
		TArray<UEdGraph*> Graphs;

		/** Graph given = that graph only; null Graph + bAllGraphs = every graph; null + false = Blueprint-level change only. */
		FToolEdit(UBlueprint* Blueprint, UEdGraph* Graph, const TCHAR* Label, bool bAllGraphs = false)
			: Tx(FText::FromString(FString::Printf(TEXT("BlueprintTools: %s"), Label)))
		{
			if (Blueprint)
			{
				Blueprint->Modify();
			}
			if (Graph)
			{
				Graphs.Add(Graph);
			}
			else if (Blueprint && bAllGraphs)
			{
				Blueprint->GetAllGraphs(Graphs);
			}
			for (UEdGraph* G : Graphs)
			{
				G->Modify();
				for (UEdGraphNode* Node : G->Nodes)
				{
					if (Node)
					{
						Node->Modify();
					}
				}
			}
		}

		/** Drops the undo step (the edit failed or changed nothing). */
		void Cancel() { Tx.Cancel(); }

		~FToolEdit()
		{
			for (UEdGraph* G : Graphs)
			{
				G->NotifyGraphChanged();
			}
		}
	};

	UEdGraph* StandardMacro(FName MacroName)
	{
		const UBlueprint* Library = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
		if (Library)
		{
			for (UEdGraph* Graph : Library->MacroGraphs)
			{
				if (Graph && Graph->GetFName() == MacroName)
				{
					return Graph;
				}
			}
		}
		return nullptr;
	}

	UK2Node_MacroInstance* SpawnMacro(UEdGraph* Graph, UEdGraph* Macro, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_MacroInstance> Creator(*Graph);
		UK2Node_MacroInstance* Node = Creator.CreateNode();
		Node->SetMacroGraph(Macro);
		Node->NodePosX = X;
		Node->NodePosY = Y;
		Creator.Finalize();
		return Node;
	}

	/** Shared lookup for the graph-editing calls: loads the Blueprint and finds one node by title. */
	bool LoadUniqueNode(const FString& Path, FName GraphName, const FString& NodeTitle,
		UBlueprint*& OutBlueprint, UEdGraph*& OutGraph, UEdGraphNode*& OutNode, FString& OutError)
	{
		OutBlueprint = Load(Path, OutError);
		if (!OutBlueprint)
		{
			return false;
		}
		OutGraph = FindGraph(OutBlueprint, GraphName);
		if (!OutGraph)
		{
			OutError = FString::Printf(TEXT("ERROR: %s has no graph %s\n"), *OutBlueprint->GetName(), *GraphName.ToString());
			return false;
		}
		TArray<UEdGraphNode*> Nodes = FindNodes(OutGraph, NodeTitle);
		if (Nodes.Num() > 1)
		{
			// A function's entry/return share its title with calls to it; prefer the calls.
			Nodes.RemoveAll([](const UEdGraphNode* Node) { return Node->IsA<UK2Node_FunctionEntry>() || Node->IsA<UK2Node_FunctionResult>(); });
		}
		if (Nodes.Num() != 1)
		{
			OutError = FString::Printf(TEXT("ERROR: %s/%s has %d nodes titled '%s' (need exactly 1)\n"),
				*OutBlueprint->GetName(), *GraphName.ToString(), Nodes.Num(), *NodeTitle);
			return false;
		}
		OutNode = Nodes[0];
		return true;
	}

	/** Loads the Blueprint and picks a node by its export index, checking its title. */
	bool LoadNodeAt(const FString& Path, FName GraphName, int32 Index, const FString& ExpectedTitle,
		UBlueprint*& OutBlueprint, UEdGraph*& OutGraph, UEdGraphNode*& OutNode, FString& OutError)
	{
		OutBlueprint = Load(Path, OutError);
		OutGraph = OutBlueprint ? FindGraph(OutBlueprint, GraphName) : nullptr;
		if (!OutGraph)
		{
			OutError = OutBlueprint ? FString::Printf(TEXT("ERROR: no graph %s\n"), *GraphName.ToString()) : OutError;
			return false;
		}

		// The export numbers non-null nodes in graph order.
		TArray<UEdGraphNode*> Nodes;
		for (UEdGraphNode* Node : OutGraph->Nodes)
		{
			if (Node)
			{
				Nodes.Add(Node);
			}
		}
		OutNode = Nodes.IsValidIndex(Index) ? Nodes[Index] : nullptr;
		if (!OutNode || Title(OutNode) != ExpectedTitle)
		{
			OutError = FString::Printf(TEXT("ERROR: %s/%s node N%d is '%s', expected '%s'; nothing changed\n"), *OutBlueprint->GetName(),
				*GraphName.ToString(), Index, OutNode ? *Title(OutNode) : TEXT("missing"), *ExpectedTitle);
			return false;
		}
		return true;
	}

	/** Removes an impure node, reconnecting execution around it and dropping pure nodes that only fed it. */
	FString Bypass(UBlueprint* Blueprint, UEdGraphNode* Node, FName GraphName)
	{
		FString Report;
		const FString NodeTitle = Title(Node);
		UEdGraphPin* ExecIn = FindPin(Node, EGPD_Input, true);
		UEdGraphPin* ExecOut = FindPin(Node, EGPD_Output, true);
		if (!ExecIn)
		{
			return FString::Printf(TEXT("ERROR: '%s' has no exec input; not bypassed\n"), *NodeTitle);
		}

		const TArray<UEdGraphPin*> Sources = ExecIn->LinkedTo;
		const TArray<UEdGraphPin*> Targets = ExecOut ? ExecOut->LinkedTo : TArray<UEdGraphPin*>();

		// Pure nodes feeding this one (e.g. "Get FinisherUI"); removed below if nothing else uses them.
		TSet<UEdGraphNode*> Feeders;
		for (const UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin->Direction == EGPD_Input && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec)
			{
				for (const UEdGraphPin* Linked : Pin->LinkedTo)
				{
					UEdGraphNode* Feeder = Linked->GetOwningNode();
					if (!FindPin(Feeder, EGPD_Input, true) && !FindPin(Feeder, EGPD_Output, true))
					{
						Feeders.Add(Feeder);
					}
				}
			}
		}

		Node->BreakAllNodeLinks();
		for (UEdGraphPin* Source : Sources)
		{
			for (UEdGraphPin* Target : Targets)
			{
				Link(Source, Target, Report);
			}
		}
		FBlueprintEditorUtils::RemoveNode(Blueprint, Node, /*bDontRecompile=*/ true);

		int32 RemovedFeeders = 0;
		for (UEdGraphNode* Feeder : Feeders)
		{
			const bool bStillUsed = Feeder->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return Pin->LinkedTo.Num() > 0; });
			if (!bStillUsed)
			{
				FBlueprintEditorUtils::RemoveNode(Blueprint, Feeder, /*bDontRecompile=*/ true);
				++RemovedFeeders;
			}
		}

		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		return Report + FString::Printf(TEXT("%s/%s: bypassed '%s' (%d in, %d out), removed %d unused input node(s)\n"),
			*Blueprint->GetName(), *GraphName.ToString(), *NodeTitle, Sources.Num(), Targets.Num(), RemovedFeeders);
	}
}
#endif // WITH_EDITOR

FString UBlueprintEditTools::RemoveFunctionAndCalls(const FString& BlueprintPath, FName FunctionName)
{
#if WITH_EDITOR
	FString Error;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Error);
	if (!Blueprint)
	{
		return Error;
	}

	UEdGraph* FunctionGraph = nullptr;
	for (UEdGraph* Graph : Blueprint->FunctionGraphs)
	{
		if (Graph && Graph->GetFName() == FunctionName)
		{
			FunctionGraph = Graph;
			break;
		}
	}
	if (!FunctionGraph)
	{
		return FString::Printf(TEXT("ERROR: %s has no function %s\n"), *Blueprint->GetName(), *FunctionName.ToString());
	}

	// Collect first: removing nodes while iterating the graphs would invalidate the iteration.
	TArray<UK2Node_CallFunction*> Calls;
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (const UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Node);
			if (Call && Call->FunctionReference.IsSelfContext() && Call->FunctionReference.GetMemberName() == FunctionName)
			{
				Calls.Add(Call);
			}
		}
	}

	BlueprintEditTools::FToolEdit Edit(Blueprint, nullptr, TEXT("Remove Function"), true);
	for (UK2Node_CallFunction* Call : Calls)
	{
		Call->BreakAllNodeLinks();
		FBlueprintEditorUtils::RemoveNode(Blueprint, Call, /*bDontRecompile=*/ true);
	}
	FBlueprintEditorUtils::RemoveGraph(Blueprint, FunctionGraph);

	return FString::Printf(TEXT("%s: removed function %s and %d call(s)\n"), *Blueprint->GetName(), *FunctionName.ToString(), Calls.Num())
		+ BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RemoveUnusedVariable(const FString& BlueprintPath, FName VariableName)
{
#if WITH_EDITOR
	FString Error;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Error);
	if (!Blueprint)
	{
		return Error;
	}
	if (FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VariableName) == INDEX_NONE)
	{
		return FString::Printf(TEXT("ERROR: %s has no variable %s\n"), *Blueprint->GetName(), *VariableName.ToString());
	}
	if (FBlueprintEditorUtils::IsVariableUsed(Blueprint, VariableName))
	{
		return FString::Printf(TEXT("ERROR: %s.%s is still used; not removed\n"), *Blueprint->GetName(), *VariableName.ToString());
	}

	BlueprintEditTools::FToolEdit Edit(Blueprint, nullptr, TEXT("Remove Variable"));
	FBlueprintEditorUtils::RemoveMemberVariable(Blueprint, VariableName);
	return FString::Printf(TEXT("%s: removed variable %s\n"), *Blueprint->GetName(), *VariableName.ToString())
		+ BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::CompileAndSave(const FString& BlueprintPath)
{
#if WITH_EDITOR
	FString Error;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Error);
	return Blueprint ? BlueprintEditTools::CompileAndSave(Blueprint) : Error;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::BypassNode(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Bypass Node"));
	return Bypass(Blueprint, Node, GraphName);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::InsertDoOnceAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}

	UEdGraphPin* ExecOut = FindPin(Node, EGPD_Output, true);
	UEdGraph* DoOnceMacro = StandardMacro(TEXT("DoOnce"));
	if (!ExecOut || !DoOnceMacro)
	{
		return FString::Printf(TEXT("ERROR: '%s' has no exec output, or DoOnce macro not found\n"), *NodeTitle);
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Insert DoOnce"));
	const TArray<UEdGraphPin*> Targets = ExecOut->LinkedTo;
	UK2Node_MacroInstance* DoOnce = SpawnMacro(Graph, DoOnceMacro, Node->NodePosX + 300, Node->NodePosY + 150);

	// DoOnce has two exec inputs; the one that isn't "Reset" runs it.
	UEdGraphPin* DoOnceIn = nullptr;
	for (UEdGraphPin* Pin : DoOnce->Pins)
	{
		if (Pin->Direction == EGPD_Input && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec && Normalize(Pin->PinName.ToString()) != TEXT("reset"))
		{
			DoOnceIn = Pin;
			break;
		}
	}
	UEdGraphPin* Completed = FindPin(DoOnce, EGPD_Output, true);

	ExecOut->BreakAllPinLinks();
	Link(ExecOut, DoOnceIn, Report);
	for (UEdGraphPin* Target : Targets)
	{
		Link(Completed, Target, Report);
	}

	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: inserted DoOnce after '%s' (%d target(s))\n"),
		*Blueprint->GetName(), *GraphName.ToString(), *NodeTitle, Targets.Num());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::GuardWithIsValid(const FString& BlueprintPath, FName GraphName, const FString& TargetNodeTitle, const FString& SourceNodeTitle)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	UEdGraph* Graph = FindGraph(Blueprint, GraphName);
	if (!Graph)
	{
		return FString::Printf(TEXT("ERROR: %s has no graph %s\n"), *Blueprint->GetName(), *GraphName.ToString());
	}

	// The target node whose data input comes from the source node, e.g. Set Visibility <- Get FinisherUI.
	// Every target node whose data input comes from the source node, e.g. each Set Paused <- Get CutsceneSound.
	TArray<TPair<UEdGraphNode*, UEdGraphPin*>> Matches;
	for (UEdGraphNode* Candidate : FindNodes(Graph, TargetNodeTitle))
	{
		for (const UEdGraphPin* Pin : Candidate->Pins)
		{
			for (UEdGraphPin* Linked : Pin->LinkedTo)
			{
				// Data inputs only: an event feeds both the exec pin and the object.
				if (Pin->Direction == EGPD_Input && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec && Title(Linked->GetOwningNode()) == SourceNodeTitle)
				{
					Matches.Add({ Candidate, Linked });
				}
			}
		}
	}
	UEdGraph* IsValidMacro = StandardMacro(TEXT("IsValid"));
	if (Matches.Num() == 0 || !IsValidMacro)
	{
		return FString::Printf(TEXT("ERROR: %s/%s has no '%s' fed by '%s'\n"), *Blueprint->GetName(), *GraphName.ToString(), *TargetNodeTitle, *SourceNodeTitle);
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Guard With IsValid"));
	for (const TPair<UEdGraphNode*, UEdGraphPin*>& Match : Matches)
	{
		UEdGraphNode* Target = Match.Key;
		UEdGraphPin* ExecIn = FindPin(Target, EGPD_Input, true);
		UEdGraphPin* ExecOut = FindPin(Target, EGPD_Output, true);
		if (!ExecIn || !ExecOut)
		{
			Report += FString::Printf(TEXT("ERROR: '%s' is not an exec node; skipped\n"), *TargetNodeTitle);
			continue;
		}

		const TArray<UEdGraphPin*> Sources = ExecIn->LinkedTo;
		const TArray<UEdGraphPin*> Nexts = ExecOut->LinkedTo;
		UK2Node_MacroInstance* IsValid = SpawnMacro(Graph, IsValidMacro, Target->NodePosX - 250, Target->NodePosY + 150);

		ExecIn->BreakAllPinLinks();
		for (UEdGraphPin* Source : Sources)
		{
			Link(Source, FindPin(IsValid, EGPD_Input, true), Report);
		}
		Link(Match.Value, FindPin(IsValid, EGPD_Input, false), Report);
		Link(FindPin(IsValid, EGPD_Output, true, TEXT("Is Valid")), ExecIn, Report);
		for (UEdGraphPin* Next : Nexts)
		{
			Link(FindPin(IsValid, EGPD_Output, true, TEXT("Is Not Valid")), Next, Report);
		}
	}

	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: %d '%s' node(s) now run only if '%s' is valid\n"),
		*Blueprint->GetName(), *GraphName.ToString(), Matches.Num(), *TargetNodeTitle, *SourceNodeTitle);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::EarlyReturnIf(const FString& BlueprintPath, FName FunctionGraphName, FName PredicateFunction)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	UEdGraph* Graph = FindGraph(Blueprint, FunctionGraphName);
	if (!Graph)
	{
		return FString::Printf(TEXT("ERROR: %s has no graph %s\n"), *Blueprint->GetName(), *FunctionGraphName.ToString());
	}

	TArray<UK2Node_FunctionEntry*> Entries;
	TArray<UK2Node_FunctionResult*> Results;
	Graph->GetNodesOfClass(Entries);
	Graph->GetNodesOfClass(Results);
	const UFunction* Predicate = Blueprint->SkeletonGeneratedClass ? Blueprint->SkeletonGeneratedClass->FindFunctionByName(PredicateFunction) : nullptr;

	// Blueprint functions return values as out parameters, C++ ones as a return value; accept either.
	const FBoolProperty* BoolResult = nullptr;
	if (Predicate)
	{
		for (TFieldIterator<FProperty> It(Predicate); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_ReturnParm | CPF_OutParm) && CastField<FBoolProperty>(*It))
			{
				BoolResult = CastField<FBoolProperty>(*It);
				break;
			}
		}
	}
	if (Entries.Num() != 1 || Results.Num() == 0 || !BoolResult)
	{
		return FString::Printf(TEXT("ERROR: %s/%s needs one entry, a Return Node and a bool function %s\n"),
			*Blueprint->GetName(), *FunctionGraphName.ToString(), *PredicateFunction.ToString());
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Early Return"));
	UK2Node_FunctionEntry* Entry = Entries[0];
	UEdGraphPin* EntryOut = FindPin(Entry, EGPD_Output, true);
	const TArray<UEdGraphPin*> OldTargets = EntryOut->LinkedTo;

	FGraphNodeCreator<UK2Node_CallFunction> CallCreator(*Graph);
	UK2Node_CallFunction* Call = CallCreator.CreateNode();
	Call->SetFromFunction(Predicate);
	Call->NodePosX = Entry->NodePosX + 200;
	Call->NodePosY = Entry->NodePosY + 200;
	CallCreator.Finalize();

	FGraphNodeCreator<UK2Node_IfThenElse> BranchCreator(*Graph);
	UK2Node_IfThenElse* Branch = BranchCreator.CreateNode();
	Branch->NodePosX = Entry->NodePosX + 450;
	Branch->NodePosY = Entry->NodePosY + 200;
	BranchCreator.Finalize();

	EntryOut->BreakAllPinLinks();
	if (UEdGraphPin* CallIn = FindPin(Call, EGPD_Input, true))
	{
		// Predicate isn't pure: run it first.
		Link(EntryOut, CallIn, Report);
		Link(FindPin(Call, EGPD_Output, true), Branch->GetExecPin(), Report);
	}
	else
	{
		Link(EntryOut, Branch->GetExecPin(), Report);
	}
	Link(Call->FindPin(BoolResult->GetFName(), EGPD_Output), Branch->GetConditionPin(), Report);
	Link(Branch->GetThenPin(), FindPin(Results[0], EGPD_Input, true), Report);
	for (UEdGraphPin* Target : OldTargets)
	{
		Link(Branch->GetElsePin(), Target, Report);
	}

	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: returns early when %s() is true\n"),
		*Blueprint->GetName(), *FunctionGraphName.ToString(), *PredicateFunction.ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

namespace BlueprintEditTools
{
#if WITH_EDITOR
	/** Puts NewNode on the exec wire leaving Node: Node -> NewNode -> whatever Node ran before. */
	void SpliceAfter(UEdGraphNode* Node, UEdGraphNode* NewNode, FString& Report)
	{
		UEdGraphPin* ExecOut = FindPin(Node, EGPD_Output, true);
		const TArray<UEdGraphPin*> Targets = ExecOut ? ExecOut->LinkedTo : TArray<UEdGraphPin*>();
		if (ExecOut)
		{
			ExecOut->BreakAllPinLinks();
		}
		Link(ExecOut, FindPin(NewNode, EGPD_Input, true), Report);
		for (UEdGraphPin* Target : Targets)
		{
			Link(FindPin(NewNode, EGPD_Output, true), Target, Report);
		}
	}
#endif
}

FString UBlueprintEditTools::InsertCallAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, FName FunctionName)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	// A C++ function is given by path, e.g. "/Script/MyGame.MyComponent:MyFunction".
	const UFunction* Function = FunctionName.ToString().Contains(TEXT(":"))
		? FindObject<UFunction>(nullptr, *FunctionName.ToString())
		: Blueprint->SkeletonGeneratedClass ? Blueprint->SkeletonGeneratedClass->FindFunctionByName(FunctionName) : nullptr;
	if (!Function)
	{
		return FString::Printf(TEXT("ERROR: %s has no function or event %s\n"), *Blueprint->GetName(), *FunctionName.ToString());
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Insert Call"));
	// Keep the layout tidy: the call goes in line after the node and everything to its right moves over.
	const int32 Gap = 320;
	for (UEdGraphNode* Other : Graph->Nodes)
	{
		if (Other != Node && Other->NodePosX > Node->NodePosX)
		{
			Other->NodePosX += Gap;
		}
	}
	FGraphNodeCreator<UK2Node_CallFunction> Creator(*Graph);
	UK2Node_CallFunction* Call = Creator.CreateNode();
	Call->SetFromFunction(Function);
	Call->NodePosX = Node->NodePosX + Gap;
	Call->NodePosY = Node->NodePosY;
	Creator.Finalize();

	SpliceAfter(Node, Call, Report);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: inserted call to %s after '%s'\n"),
		*Blueprint->GetName(), *GraphName.ToString(), *FunctionName.ToString(), *NodeTitle);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::InsertSetComponentVariableAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle,
	FName ComponentVariable, FName MemberVariable, const FString& Value)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	const FObjectProperty* ComponentProperty = Blueprint->SkeletonGeneratedClass
		? CastField<FObjectProperty>(Blueprint->SkeletonGeneratedClass->FindPropertyByName(ComponentVariable)) : nullptr;
	UClass* ComponentClass = ComponentProperty ? ComponentProperty->PropertyClass.Get() : nullptr;
	if (!ComponentClass || !ComponentClass->FindPropertyByName(MemberVariable))
	{
		return FString::Printf(TEXT("ERROR: %s has no component variable %s with member %s\n"),
			*Blueprint->GetName(), *ComponentVariable.ToString(), *MemberVariable.ToString());
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Insert Set Component Variable"));
	FGraphNodeCreator<UK2Node_VariableGet> GetCreator(*Graph);
	UK2Node_VariableGet* Getter = GetCreator.CreateNode();
	Getter->VariableReference.SetSelfMember(ComponentVariable);
	Getter->NodePosX = Node->NodePosX + 50;
	Getter->NodePosY = Node->NodePosY + 350;
	GetCreator.Finalize();

	FGraphNodeCreator<UK2Node_VariableSet> SetCreator(*Graph);
	UK2Node_VariableSet* Setter = SetCreator.CreateNode();
	Setter->VariableReference.SetExternalMember(MemberVariable, ComponentClass);
	Setter->NodePosX = Node->NodePosX + 250;
	Setter->NodePosY = Node->NodePosY + 250;
	SetCreator.Finalize();

	Link(FindPin(Getter, EGPD_Output, false), Setter->FindPin(UEdGraphSchema_K2::PN_Self, EGPD_Input), Report);
	if (UEdGraphPin* ValuePin = Setter->FindPin(MemberVariable, EGPD_Input))
	{
		GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*ValuePin, Value);
	}
	else
	{
		Report += FString::Printf(TEXT("ERROR: no value pin %s on the Set node\n"), *MemberVariable.ToString());
	}

	SpliceAfter(Node, Setter, Report);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: inserted Set %s.%s = %s after '%s'\n"), *Blueprint->GetName(), *GraphName.ToString(),
		*ComponentVariable.ToString(), *MemberVariable.ToString(), *Value, *NodeTitle);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetPinDefault(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, const FString& PinName, const FString& Value)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	UEdGraphPin* Pin = FindPin(Node, EGPD_Input, false, PinName);
	if (!Pin || Pin->LinkedTo.Num() > 0)
	{
		return FString::Printf(TEXT("ERROR: '%s' has no unconnected input pin '%s'\n"), *NodeTitle, *PinName);
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Set Pin Default"));
	const FString Old = Pin->DefaultObject ? Pin->DefaultObject->GetPathName() : Pin->DefaultValue;
	GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*Pin, Value);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s/%s: '%s'.%s  %s -> %s\n"), *Blueprint->GetName(), *GraphName.ToString(), *NodeTitle, *PinName, *Old,
		Pin->DefaultObject ? *Pin->DefaultObject->GetPathName() : *Pin->DefaultValue);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::LinkArrayLastIndex(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, const FString& PinName, FName ArrayVariable)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	UEdGraphPin* Target = FindPin(Node, EGPD_Input, false, PinName);
	if (!Target)
	{
		return FString::Printf(TEXT("ERROR: '%s' has no input pin '%s'\n"), *NodeTitle, *PinName);
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Link Array Last Index"));
	FGraphNodeCreator<UK2Node_VariableGet> GetCreator(*Graph);
	UK2Node_VariableGet* Getter = GetCreator.CreateNode();
	Getter->VariableReference.SetSelfMember(ArrayVariable);
	Getter->NodePosX = Node->NodePosX - 450;
	Getter->NodePosY = Node->NodePosY + 200;
	GetCreator.Finalize();

	FGraphNodeCreator<UK2Node_CallArrayFunction> CallCreator(*Graph);
	UK2Node_CallArrayFunction* LastIndex = CallCreator.CreateNode();
	LastIndex->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UKismetArrayLibrary, Array_LastIndex)));
	LastIndex->NodePosX = Node->NodePosX - 220;
	LastIndex->NodePosY = Node->NodePosY + 200;
	CallCreator.Finalize();

	Target->BreakAllPinLinks();
	Link(FindPin(Getter, EGPD_Output, false), LastIndex->FindPin(TEXT("TargetArray"), EGPD_Input), Report);
	Link(LastIndex->GetReturnValuePin(), Target, Report);

	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: '%s'.%s now = LastIndex(%s)\n"),
		*Blueprint->GetName(), *GraphName.ToString(), *NodeTitle, *PinName, *ArrayVariable.ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RemoveUnusedVariables(const FString& BlueprintPath, const TArray<FName>& VariableNames)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}

	TArray<FName> ToRemove;
	TArray<FString> Skipped;
	for (const FName& Name : VariableNames)
	{
		const int32 Index = FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, Name);
		if (Index == INDEX_NONE)
		{
			Skipped.Add(Name.ToString() + TEXT(" (not found)"));
			continue;
		}
		const FBPVariableDescription& Variable = Blueprint->NewVariables[Index];
		const bool bInstanceEditable = (Variable.PropertyFlags & CPF_Edit) && !(Variable.PropertyFlags & CPF_DisableEditOnInstance);
		const bool bRisky = bInstanceEditable || Variable.HasMetaData(FBlueprintMetadata::MD_ExposeOnSpawn)
			|| (Variable.PropertyFlags & (CPF_Interp | CPF_Net)) || Variable.VarType.PinCategory == UEdGraphSchema_K2::PC_MCDelegate;
		if (bRisky)
		{
			Skipped.Add(Name.ToString() + TEXT(" (editable/spawn/cinematic/replicated/dispatcher)"));
		}
		else if (FBlueprintEditorUtils::IsVariableUsed(Blueprint, Name))
		{
			Skipped.Add(Name.ToString() + TEXT(" (used)"));
		}
		else
		{
			ToRemove.Add(Name);
		}
	}

	if (ToRemove.Num() > 0)
	{
		BlueprintEditTools::FToolEdit Edit(Blueprint, nullptr, TEXT("Remove Unused Variables"));
		FBlueprintEditorUtils::BulkRemoveMemberVariables(Blueprint, ToRemove);
	}
	TArray<FString> Removed;
	for (const FName& Name : ToRemove)
	{
		Removed.Add(Name.ToString());
	}
	return FString::Printf(TEXT("%s: removed %d [%s]; kept %d [%s]\n"), *Blueprint->GetName(),
		ToRemove.Num(), *FString::Join(Removed, TEXT(", ")), Skipped.Num(), *FString::Join(Skipped, TEXT(", ")));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RemoveDeadNodes(const FString& BlueprintPath)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}

	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	TArray<UEdGraphNode*> Dead;
	TMap<FString, int32> ByTitle;
	for (const UEdGraph* Graph : Graphs)
	{
		// Anim graphs and state machines wire differently; leave them alone.
		if (!Graph || !Graph->GetSchema() || Graph->GetSchema()->GetClass()->GetName().Contains(TEXT("Anim")))
		{
			continue;
		}
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node || Node->IsA<UK2Node_Event>() || Node->IsA<UK2Node_FunctionEntry>() || Node->IsA<UK2Node_FunctionResult>()
				|| Node->IsA<UK2Node_Timeline>() || Node->IsA<UK2Node_Tunnel>())
			{
				continue;
			}
			const FString ClassName = Node->GetClass()->GetName();
			if (ClassName.Contains(TEXT("Comment")) || ClassName.Contains(TEXT("Input")) || ClassName.Contains(TEXT("Composite")))
			{
				continue;
			}
			const bool bLinked = Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return Pin && Pin->LinkedTo.Num() > 0; });
			if (!bLinked)
			{
				Dead.Add(Node);
				ByTitle.FindOrAdd(BlueprintEditTools::Title(Node))++;
			}
		}
	}

	if (Dead.Num() > 0)
	{
		BlueprintEditTools::FToolEdit Edit(Blueprint, nullptr, TEXT("Remove Dead Nodes"), true);
		for (UEdGraphNode* Node : Dead)
		{
			FBlueprintEditorUtils::RemoveNode(Blueprint, Node, /*bDontRecompile=*/ true);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	}

	TArray<FString> Summary;
	for (const TPair<FString, int32>& Pair : ByTitle)
	{
		Summary.Add(FString::Printf(TEXT("%s x%d"), *Pair.Key, Pair.Value));
	}
	return FString::Printf(TEXT("%s: removed %d dead node(s) [%s]\n"), *Blueprint->GetName(), Dead.Num(), *FString::Join(Summary, TEXT(", ")));
#else
	return TEXT("ERROR: editor only\n");
#endif
}
FString UBlueprintEditTools::LinkPinsAt(const FString& BlueprintPath, FName GraphName, int32 FromIndex, const FString& FromTitle, const FString& FromPin,
	int32 ToIndex, const FString& ToTitle, const FString& ToPin)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* From;
	UEdGraphNode* To;
	FString Report;
	if (!LoadNodeAt(BlueprintPath, GraphName, FromIndex, FromTitle, Blueprint, Graph, From, Report)
		|| !LoadNodeAt(BlueprintPath, GraphName, ToIndex, ToTitle, Blueprint, Graph, To, Report))
	{
		return Report;
	}

	// Exec pins are found by name; an empty name means the node's first non-exec pin (e.g. an anim pose).
	auto Pick = [](UEdGraphNode* Node, EEdGraphPinDirection Direction, const FString& Name)
	{
		UEdGraphPin* Pin = FindPin(Node, Direction, false, Name);
		return Pin ? Pin : (Name.IsEmpty() ? nullptr : FindPin(Node, Direction, true, Name));
	};
	UEdGraphPin* Out = Pick(From, EGPD_Output, FromPin);
	UEdGraphPin* In = Pick(To, EGPD_Input, ToPin);
	FToolEdit Edit(Blueprint, Graph, TEXT("Link Pins"));
	if (!Link(Out, In, Report))
	{
		Edit.Cancel();
		return Report;
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s/%s: linked N%d '%s'.%s -> N%d '%s'.%s\n"), *Blueprint->GetName(), *GraphName.ToString(),
		FromIndex, *FromTitle, *Out->GetDisplayName().ToString(), ToIndex, *ToTitle, *In->GetDisplayName().ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::BypassNodeAt(const FString& BlueprintPath, FName GraphName, int32 Index, const FString& ExpectedTitle)
{
#if WITH_EDITOR
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!BlueprintEditTools::LoadNodeAt(BlueprintPath, GraphName, Index, ExpectedTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	BlueprintEditTools::FToolEdit Edit(Blueprint, Graph, TEXT("Bypass Node"));
	return BlueprintEditTools::Bypass(Blueprint, Node, GraphName);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::InsertClearDispatcherAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, FName Dispatcher)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;

	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!LoadUniqueNode(BlueprintPath, GraphName, NodeTitle, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	const FMulticastDelegateProperty* Property = Blueprint->SkeletonGeneratedClass
		? FindFProperty<FMulticastDelegateProperty>(Blueprint->SkeletonGeneratedClass, Dispatcher) : nullptr;
	if (!Property)
	{
		return FString::Printf(TEXT("ERROR: %s has no event dispatcher %s\n"), *Blueprint->GetName(), *Dispatcher.ToString());
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Insert Clear Dispatcher"));
	FGraphNodeCreator<UK2Node_ClearDelegate> Creator(*Graph);
	UK2Node_ClearDelegate* Clear = Creator.CreateNode();
	Clear->SetFromProperty(Property, /*bSelfContext=*/ true, Property->GetOwnerClass());
	Clear->NodePosX = Node->NodePosX + 250;
	Clear->NodePosY = Node->NodePosY + 200;
	Creator.Finalize();

	SpliceAfter(Node, Clear, Report);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s/%s: unbind all from %s after '%s'\n"),
		*Blueprint->GetName(), *GraphName.ToString(), *Dispatcher.ToString(), *NodeTitle);
#else
	return TEXT("ERROR: editor only\n");
#endif
}
#if WITH_EDITOR
namespace BlueprintEditTools
{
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

	UEdGraphPin* ResolvePin(UEdGraphNode* Node, EEdGraphPinDirection Direction, const FString& Name)
	{
		if (Name.IsEmpty())
		{
			return FindPin(Node, Direction, true);
		}
		UEdGraphPin* Pin = FindPin(Node, Direction, false, Name);
		return Pin ? Pin : FindPin(Node, Direction, true, Name);
	}

	/** Loads the Blueprint and graph; OutReport holds the error when it returns false. */
	bool Open(const FString& Path, FName GraphName, UBlueprint*& OutBlueprint, UEdGraph*& OutGraph, FString& OutReport)
	{
		OutBlueprint = Load(Path, OutReport);
		OutGraph = OutBlueprint ? FindGraph(OutBlueprint, GraphName) : nullptr;
		if (OutBlueprint && !OutGraph)
		{
			OutReport = FString::Printf(TEXT("ERROR: %s has no graph %s\n"), *OutBlueprint->GetName(), *GraphName.ToString());
		}
		return OutGraph != nullptr;
	}

	bool OpenNode(const FString& Path, FName GraphName, const FString& Ref, UBlueprint*& OutBlueprint, UEdGraph*& OutGraph,
		UEdGraphNode*& OutNode, FString& OutReport)
	{
		if (!Open(Path, GraphName, OutBlueprint, OutGraph, OutReport))
		{
			return false;
		}
		OutNode = Resolve(OutGraph, Ref);
		if (!OutNode)
		{
			OutReport = FString::Printf(TEXT("ERROR: %s/%s has no node %s\n"), *OutBlueprint->GetName(), *GraphName.ToString(), *Ref);
		}
		return OutNode != nullptr;
	}

	template <typename NodeType>
	NodeType* Spawn(UEdGraph* Graph, UClass* Class, int32 X, int32 Y, TFunctionRef<void(NodeType*)> Setup)
	{
		NodeType* Node = NewObject<NodeType>(Graph, Class);
		Node->CreateNewGuid();
		Node->NodePosX = X;
		Node->NodePosY = Y;
		Setup(Node);
		Graph->AddNode(Node, false, false);
		// Engine order (FEdGraphSchemaAction_NewNode): pins first; reversed, a Return node gets its exec pin twice.
		Node->AllocateDefaultPins();
		Node->PostPlacedNewNode();
		return Node;
	}
}

namespace BlueprintEditTools
{
	/** "Var" = this Blueprint's variable; "/Game/X/BP_Y.BP_Y_C:Var" = another class's (e.g. a component's) variable. */
	static void SetVariableReference(FMemberReference& Reference, const FString& Value)
	{
		FString ClassPath, Name;
		if (Value.Split(TEXT(":"), &ClassPath, &Name))
		{
			Reference.SetExternalMember(FName(*Name), LoadObject<UClass>(nullptr, *ClassPath));
		}
		else
		{
			Reference.SetSelfMember(FName(*Value));
		}
	}
}
#endif

FString UBlueprintEditTools::AddNode(const FString& BlueprintPath, FName GraphName, const FString& Spec, int32 X, int32 Y)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	FString Report;
	if (!Open(BlueprintPath, GraphName, Blueprint, Graph, Report))
	{
		return Report;
	}
	// One undo step; dropped again when the spec is rejected (all the validation returns below are errors).
	FToolEdit Edit(Blueprint, Graph, TEXT("Add Node"));
	const FString Result = [&]() -> FString
	{
	FString Kind, Value;
	Spec.Split(TEXT(":"), &Kind, &Value);
	UEdGraphNode* Node = nullptr;
	if (Kind == TEXT("call") || Kind == TEXT("message"))
	{
		const UFunction* Function = nullptr;
		FString ClassPath, FunctionName;
		if (Value.Split(TEXT(":"), &ClassPath, &FunctionName))
		{
			const UClass* Class = LoadObject<UClass>(nullptr, *ClassPath);
			Function = Class ? Class->FindFunctionByName(FName(*FunctionName)) : nullptr;
		}
		else if (Blueprint->SkeletonGeneratedClass)
		{
			Function = Blueprint->SkeletonGeneratedClass->FindFunctionByName(FName(*Value));
		}
		if (!Function)
		{
			return FString::Printf(TEXT("ERROR: function %s not found\n"), *Value);
		}
		if (Kind == TEXT("message"))
		{
			Node = Spawn<UK2Node_Message>(Graph, UK2Node_Message::StaticClass(), X, Y,
				[Function](UK2Node_Message* Message) { Message->SetFromFunction(Function); });
		}
		else if (Function->GetOwnerClass()->IsChildOf(UBlueprintAsyncActionBase::StaticClass()))
		{
			Node = Spawn<UK2Node_AsyncAction>(Graph, UK2Node_AsyncAction::StaticClass(), X, Y,
				[Function](UK2Node_AsyncAction* Async) { Async->InitializeProxyFromFunction(Function); });
		}
		else
		{
			Node = Spawn<UK2Node_CallFunction>(Graph, UK2Node_CallFunction::StaticClass(), X, Y,
				[Function](UK2Node_CallFunction* Call) { Call->SetFromFunction(Function); });
		}
	}
	else if (Kind == TEXT("bind"))
	{
		// "bind:/Game/X/BP_Y.BP_Y_C:Dispatcher" = Bind Event to <Dispatcher> on another class.
		FString ClassPath, DispatcherName;
		Value.Split(TEXT(":"), &ClassPath, &DispatcherName, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		const UClass* Class = LoadObject<UClass>(nullptr, *ClassPath);
		const FMulticastDelegateProperty* Dispatcher = Class ? FindFProperty<FMulticastDelegateProperty>(Class, FName(*DispatcherName)) : nullptr;
		if (!Dispatcher)
		{
			return FString::Printf(TEXT("ERROR: dispatcher %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_AddDelegate>(Graph, UK2Node_AddDelegate::StaticClass(), X, Y,
			[Dispatcher, Class](UK2Node_AddDelegate* Bind) { Bind->SetFromProperty(Dispatcher, false, const_cast<UClass*>(Class)); });
	}
	else if (Kind == TEXT("get"))
	{
		Node = Spawn<UK2Node_VariableGet>(Graph, UK2Node_VariableGet::StaticClass(), X, Y,
			[&Value](UK2Node_VariableGet* Get) { SetVariableReference(Get->VariableReference, Value); });
	}
	else if (Kind == TEXT("set"))
	{
		Node = Spawn<UK2Node_VariableSet>(Graph, UK2Node_VariableSet::StaticClass(), X, Y,
			[&Value](UK2Node_VariableSet* Set) { SetVariableReference(Set->VariableReference, Value); });
	}
	else if (Kind == TEXT("event"))
	{
		Node = Spawn<UK2Node_CustomEvent>(Graph, UK2Node_CustomEvent::StaticClass(), X, Y,
			[&Value](UK2Node_CustomEvent* Event) { Event->CustomFunctionName = FName(*Value); Event->bIsEditable = true; });
	}
	else if (Kind == TEXT("input"))
	{
		const UInputAction* Action = LoadObject<UInputAction>(nullptr, *Value);
		if (!Action)
		{
			return FString::Printf(TEXT("ERROR: input action %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_EnhancedInputAction>(Graph, UK2Node_EnhancedInputAction::StaticClass(), X, Y,
			[Action](UK2Node_EnhancedInputAction* Input) { Input->InputAction = Action; });
	}
	else if (Kind == TEXT("inputvalue"))
	{
		// "Get <input action>" value node, e.g. "inputvalue:/Game/_Input/Actions/IA_Aim" (a bool action gives a bool pin).
		const UInputAction* Action = LoadObject<UInputAction>(nullptr, *Value);
		if (!Action)
		{
			return FString::Printf(TEXT("ERROR: input action %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_GetInputActionValue>(Graph, UK2Node_GetInputActionValue::StaticClass(), X, Y,
			[Action](UK2Node_GetInputActionValue* Get) { Get->InputAction = Action; });
	}
	else if (Kind == TEXT("switch"))
	{
		UEnum* Enum = LoadObject<UEnum>(nullptr, *Value);
		if (!Enum)
		{
			return FString::Printf(TEXT("ERROR: enum %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_SwitchEnum>(Graph, UK2Node_SwitchEnum::StaticClass(), X, Y,
			[Enum](UK2Node_SwitchEnum* Switch) { Switch->SetEnum(Enum); });
	}
	else if (Kind == TEXT("array"))
	{
		// Array function by name, e.g. "array:Array_RemoveItem" (wildcard pins take the type of the array linked to them).
		const UFunction* Function = UKismetArrayLibrary::StaticClass()->FindFunctionByName(FName(*Value));
		if (!Function)
		{
			return FString::Printf(TEXT("ERROR: array function %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_CallArrayFunction>(Graph, UK2Node_CallArrayFunction::StaticClass(), X, Y,
			[Function](UK2Node_CallArrayFunction* Call) { Call->SetFromFunction(Function); });
	}
	else if (Kind == TEXT("macro"))
	{
		// Standard macro by name, e.g. "macro:ForEachLoop" (a fresh one, so its wildcard pins take the new type), or a
		// project macro library's: "macro:/Game/X/Lib.Lib:Name".
		FString Library = TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros");
		FString MacroName = Value;
		Value.Split(TEXT(":"), &Library, &MacroName);
		const UBlueprint* Macros = LoadObject<UBlueprint>(nullptr, *Library);
		UEdGraph* Macro = nullptr;
		for (UEdGraph* Candidate : Macros ? Macros->MacroGraphs : TArray<TObjectPtr<UEdGraph>>())
		{
			Macro = Candidate->GetName() == MacroName ? Candidate : Macro;
		}
		if (!Macro)
		{
			return FString::Printf(TEXT("ERROR: standard macro %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_MacroInstance>(Graph, UK2Node_MacroInstance::StaticClass(), X, Y,
			[Macro](UK2Node_MacroInstance* Instance) { Instance->SetMacroGraph(Macro); });
	}
	else if (Kind == TEXT("override"))
	{
		// "override:/Game/X/BPI_Y.BPI_Y_C:Event" = implement an interface (or parent) event that has no outputs.
		FString ClassPath, EventName;
		Value.Split(TEXT(":"), &ClassPath, &EventName, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		UClass* Class = LoadObject<UClass>(nullptr, *ClassPath);
		if (!Class || !Class->FindFunctionByName(FName(*EventName)))
		{
			return FString::Printf(TEXT("ERROR: event %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_Event>(Graph, UK2Node_Event::StaticClass(), X, Y, [Class, &EventName](UK2Node_Event* Event)
		{
			Event->EventReference.SetExternalMember(FName(*EventName), Class);
			Event->bOverrideFunction = true;
		});
	}
	else if (Kind == TEXT("parent"))
	{
		// "parent:Function" = "Parent: Function" call (inside an overridden event/function of a child Blueprint).
		const UFunction* Function = Blueprint->ParentClass ? Blueprint->ParentClass->FindFunctionByName(FName(*Value)) : nullptr;
		if (!Function)
		{
			return FString::Printf(TEXT("ERROR: parent class has no function %s\n"), *Value);
		}
		Node = Spawn<UK2Node_CallParentFunction>(Graph, UK2Node_CallParentFunction::StaticClass(), X, Y,
			[Function](UK2Node_CallParentFunction* Call) { Call->SetFromFunction(Function); });
	}
	else if (Kind == TEXT("boundevent"))
	{
		// "boundevent:WidgetOrComponentVariable:Dispatcher", e.g. "boundevent:Btn_Load:OnClicked" (like the "+" on a widget's events).
		FString VariableName, DispatcherName;
		Value.Split(TEXT(":"), &VariableName, &DispatcherName);
		const FObjectProperty* Variable = Blueprint->SkeletonGeneratedClass
			? FindFProperty<FObjectProperty>(Blueprint->SkeletonGeneratedClass, FName(*VariableName)) : nullptr;
		const FMulticastDelegateProperty* Dispatcher = Variable
			? FindFProperty<FMulticastDelegateProperty>(Variable->PropertyClass, FName(*DispatcherName)) : nullptr;
		if (!Dispatcher)
		{
			return FString::Printf(TEXT("ERROR: no variable %s with dispatcher %s (widgets need 'Is Variable')\n"), *VariableName, *DispatcherName);
		}
		Node = Spawn<UK2Node_ComponentBoundEvent>(Graph, UK2Node_ComponentBoundEvent::StaticClass(), X, Y, [Variable, Dispatcher](UK2Node_ComponentBoundEvent* Event)
		{
			Event->InitializeComponentBoundEventParams(Variable, Dispatcher);
		});
	}
	else if (Kind == TEXT("cast"))
	{
		// "cast:/Script/GTAIndia.HVPlayerCharacter" or "cast:/Game/X/BP_Y.BP_Y_C" (a bare "/Game/X/BP_Y" also works) = Cast To <Class>.
		FString ClassPath = Value;
		if (!ClassPath.Contains(TEXT(".")))
		{
			ClassPath = FString::Printf(TEXT("%s.%s_C"), *ClassPath, *FPackageName::GetShortName(ClassPath));
		}
		UClass* Class = LoadObject<UClass>(nullptr, *ClassPath);
		if (!Class)
		{
			return FString::Printf(TEXT("ERROR: cast class %s not found\n"), *Value);
		}
		Node = Spawn<UK2Node_DynamicCast>(Graph, UK2Node_DynamicCast::StaticClass(), X, Y,
			[Class](UK2Node_DynamicCast* CastNode) { CastNode->TargetType = Class; });
	}
	else if (Kind == TEXT("class"))
	{
		UClass* Class = FindFirstObject<UClass>(*Value, EFindFirstObjectOptions::NativeFirst);
		if (!Class || !Class->IsChildOf(UEdGraphNode::StaticClass()))
		{
			return FString::Printf(TEXT("ERROR: node class %s not found\n"), *Value);
		}
		Node = Spawn<UEdGraphNode>(Graph, Class, X, Y, [](UEdGraphNode*) {});
	}
	else
	{
		return FString::Printf(TEXT("ERROR: unknown node spec %s\n"), *Spec);
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("OK %s\n"), *Node->NodeGuid.ToString());
	}();
	if (Result.StartsWith(TEXT("ERROR")))
	{
		Edit.Cancel();
	}
	return Result;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::LinkNodes(const FString& BlueprintPath, FName GraphName, const FString& FromRef, const FString& FromPin, const FString& ToRef, const FString& ToPin)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* From;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, FromRef, Blueprint, Graph, From, Report))
	{
		return Report;
	}
	UEdGraphNode* To = Resolve(Graph, ToRef);
	if (!To)
	{
		return FString::Printf(TEXT("ERROR: no node %s\n"), *ToRef);
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Link Nodes"));
	if (!BlueprintEditTools::Link(ResolvePin(From, EGPD_Output, FromPin), ResolvePin(To, EGPD_Input, ToPin), Report))
	{
		Edit.Cancel();
		return Report;
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("linked %s.%s -> %s.%s\n"), *Title(From), *FromPin, *Title(To), *ToPin);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::UnlinkNodes(const FString& BlueprintPath, FName GraphName, const FString& FromRef, const FString& FromPin, const FString& ToRef, const FString& ToPin)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* From;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, FromRef, Blueprint, Graph, From, Report))
	{
		return Report;
	}
	// With ToRef empty, FromPin may also be an input: every link on it is broken.
	UEdGraphPin* Pin = ResolvePin(From, EGPD_Output, FromPin);
	if (!Pin && ToRef.IsEmpty())
	{
		Pin = ResolvePin(From, EGPD_Input, FromPin);
	}
	if (!Pin)
	{
		return FString::Printf(TEXT("ERROR: %s has no pin %s\n"), *Title(From), *FromPin);
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Unlink Nodes"));
	if (ToRef.IsEmpty())
	{
		Pin->BreakAllPinLinks(true);
	}
	else
	{
		UEdGraphNode* To = Resolve(Graph, ToRef);
		UEdGraphPin* Other = To ? ResolvePin(To, EGPD_Input, ToPin) : nullptr;
		if (!Other || !Pin->LinkedTo.Contains(Other))
		{
			Edit.Cancel();
			return FString::Printf(TEXT("ERROR: %s.%s is not linked to %s.%s\n"), *Title(From), *FromPin, *ToRef, *ToPin);
		}
		Pin->BreakLinkTo(Other);
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("unlinked %s.%s\n"), *Title(From), *FromPin);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetDefault(const FString& BlueprintPath, FName GraphName, const FString& Ref, const FString& PinName, const FString& Value)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, Ref, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	UEdGraphPin* Pin = ResolvePin(Node, EGPD_Input, PinName);
	if (!Pin)
	{
		return FString::Printf(TEXT("ERROR: %s has no input %s\n"), *Title(Node), *PinName);
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Set Default"));
	GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*Pin, Value);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s.%s = %s\n"), *Title(Node), *PinName, *Pin->GetDefaultAsString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::MoveNode(const FString& BlueprintPath, FName GraphName, const FString& Ref, int32 X, int32 Y)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, Ref, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Move Node"));
	Node->NodePosX = X;
	Node->NodePosY = Y;
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("moved %s\n"), *Title(Node));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::ResizeNode(const FString& BlueprintPath, FName GraphName, const FString& Ref, int32 Width, int32 Height)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, Ref, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	if (!Node->IsA<UEdGraphNode_Comment>())
	{
		return FString::Printf(TEXT("ERROR: %s is not a comment box\n"), *Title(Node));
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Resize Node"));
	Node->NodeWidth = Width;
	Node->NodeHeight = Height;
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("resized %s\n"), *Title(Node));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RemoveNode(const FString& BlueprintPath, FName GraphName, const FString& Ref)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, Ref, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	const FString Removed = Title(Node);
	FToolEdit Edit(Blueprint, Graph, TEXT("Remove Node"));
	FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);
	return FString::Printf(TEXT("removed %s\n"), *Removed);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::AddComment(const FString& BlueprintPath, FName GraphName, const FString& Text, int32 X, int32 Y, int32 Width, int32 Height)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	FString Report;
	if (!Open(BlueprintPath, GraphName, Blueprint, Graph, Report))
	{
		return Report;
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Add Comment"));
	UEdGraphNode_Comment* Comment = NewObject<UEdGraphNode_Comment>(Graph);
	Comment->CreateNewGuid();
	Comment->NodePosX = X;
	Comment->NodePosY = Y;
	Comment->NodeWidth = Width;
	Comment->NodeHeight = Height;
	Comment->NodeComment = Text;
	Graph->AddNode(Comment, false, false);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("OK %s\n"), *Comment->NodeGuid.ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::ListNodes(const FString& BlueprintPath, FName GraphName)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	FString Report;
	if (!Open(BlueprintPath, GraphName, Blueprint, Graph, Report))
	{
		return Report;
	}
	int32 Index = 0;
	for (const UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node)
		{
			Report += FString::Printf(TEXT("N%d\t%s\t%d\t%d\t%d\t%d\t%s\n"), Index++, *Title(Node), Node->NodePosX, Node->NodePosY,
				Node->NodeWidth, Node->NodeHeight, *Node->NodeGuid.ToString());
		}
	}
	return Report;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::FocusNode(const FString& BlueprintPath, FName GraphName, const FString& Ref)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, Ref, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	FKismetEditorUtilities::BringKismetToFocusAttentionOnObject(Node);
	return FString::Printf(TEXT("focused %s\n"), *Title(Node));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::ViewGraph(const FString& BlueprintPath, FName GraphName, int32 X, int32 Y, float Zoom)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	FString Report;
	if (!Open(BlueprintPath, GraphName, Blueprint, Graph, Report))
	{
		return Report;
	}
	UAssetEditorSubsystem* Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
	Editors->OpenEditorForAsset(Blueprint);
	// A UBlueprint always opens in an FBlueprintEditor.
	FBlueprintEditor* Editor = static_cast<FBlueprintEditor*>(Editors->FindEditorForAsset(Blueprint, true));
	TSharedPtr<SGraphEditor> GraphEditor = Editor ? Editor->OpenGraphAndBringToFront(Graph) : nullptr;
	if (!GraphEditor.IsValid())
	{
		return TEXT("ERROR: could not open the graph editor\n");
	}
	GraphEditor->SetViewLocation(FVector2f(X, Y), Zoom);
	return FString::Printf(TEXT("viewing %s at %d, %d zoom %.2f\n"), *GraphName.ToString(), X, Y, Zoom);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::ReplacePrintStrings(const FString& BlueprintPath, const FString& ReplacementFunction, FName TextPin)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	const UFunction* PrintString = UKismetSystemLibrary::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UKismetSystemLibrary, PrintString));
	const UFunction* DebugLog = FindObject<UFunction>(nullptr, *ReplacementFunction);
	if (!Blueprint || !DebugLog)
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: function %s not found\n"), *ReplacementFunction) : Report;
	}
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	int32 Replaced = 0;
	FToolEdit Edit(Blueprint, nullptr, TEXT("Replace Print Strings"), true);
	for (UEdGraph* Graph : Graphs)
	{
		TArray<UK2Node_CallFunction*> Prints;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Node);
			const UEdGraphPin* ToScreen = Call ? Call->FindPin(TEXT("bPrintToScreen")) : nullptr;
			if (Call && Call->GetTargetFunction() == PrintString && ToScreen && ToScreen->LinkedTo.Num() == 0 && ToScreen->DefaultValue == TEXT("true"))
			{
				Prints.Add(Call);
			}
		}
		for (UK2Node_CallFunction* Print : Prints)
		{
			// Same place, same wires: exec in/out and the text (linked or typed).
			UK2Node_CallFunction* Log = NewObject<UK2Node_CallFunction>(Graph);
			Log->CreateNewGuid();
			Log->NodePosX = Print->NodePosX;
			Log->NodePosY = Print->NodePosY;
			Log->SetFromFunction(DebugLog);
			Graph->AddNode(Log, false, false);
			Log->PostPlacedNewNode();
			Log->AllocateDefaultPins();
			auto Move = [](UEdGraphPin* From, UEdGraphPin* To)
			{
				if (From && To)
				{
					To->DefaultValue = From->DefaultValue;
					for (UEdGraphPin* Linked : TArray<UEdGraphPin*>(From->LinkedTo))
					{
						From->BreakLinkTo(Linked);
						To->MakeLinkTo(Linked);
					}
				}
			};
			Move(Print->GetExecPin(), Log->GetExecPin());
			Move(Print->GetThenPin(), Log->GetThenPin());
			Move(Print->FindPin(TEXT("InString")), Log->FindPin(TextPin));
			FBlueprintEditorUtils::RemoveNode(Blueprint, Print, true);
			++Replaced;
		}
	}
	if (Replaced == 0)
	{
		Edit.Cancel();
		return FString::Printf(TEXT("%s: no on-screen Print String\n"), *Blueprint->GetName());
	}
	return FString::Printf(TEXT("%s: %d Print String -> %s; "), *Blueprint->GetName(), Replaced, *DebugLog->GetName()) + BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

bool UBlueprintEditTools::SetBoolVariable(UObject* Object, FName Name, bool bValue)
{
	const FBoolProperty* Property = Object ? CastField<FBoolProperty>(Object->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (Property)
	{
		Property->SetPropertyValue_InContainer(Object, bValue);
	}
	return Property != nullptr;
}

bool UBlueprintEditTools::SetNumberVariable(UObject* Object, FName Name, double Value)
{
	const FNumericProperty* Property = Object ? CastField<FNumericProperty>(Object->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (Property && Property->IsFloatingPoint())
	{
		Property->SetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Object), Value);
		return true;
	}
	if (Property && Property->IsInteger())
	{
		Property->SetIntPropertyValue(Property->ContainerPtrToValuePtr<void>(Object), static_cast<int64>(Value));
		return true;
	}
	return false;
}

FString UBlueprintEditTools::SetObjectProperty(UObject* Object, FName Property, const FString& Value)
{
	FProperty* Found = Object ? Object->GetClass()->FindPropertyByName(Property) : nullptr;
	if (!Found)
	{
		return FString::Printf(TEXT("ERROR: %s has no property %s"), *GetNameSafe(Object), *Property.ToString());
	}
	Object->Modify();
	void* Address = Found->ContainerPtrToValuePtr<void>(Object);
	if (!Found->ImportText_Direct(*Value, Address, Object, PPF_None))
	{
		return FString::Printf(TEXT("ERROR: %s.%s does not take '%s'"), *Object->GetName(), *Property.ToString(), *Value);
	}
	Object->MarkPackageDirty();
	FString Now;
	Found->ExportTextItem_Direct(Now, Address, nullptr, Object, PPF_None);
	return FString::Printf(TEXT("%s.%s = %s"), *Object->GetName(), *Property.ToString(), *Now);
}

bool UBlueprintEditTools::DealDamage(AActor* Victim, AActor* Causer, float Amount)
{
	if (!Victim)
	{
		return false;
	}
	const APawn* Pawn = Cast<APawn>(Causer);
	AController* InstigatorController = Pawn ? Pawn->GetController() : nullptr;
	return UGameplayStatics::ApplyDamage(Victim, Amount, InstigatorController, Causer, UDamageType::StaticClass()) != 0.f;
}

FString UBlueprintEditTools::AddTestCloth(USkeletalMesh* Mesh, int32 SectionIndex, float MaxDistance)
{
#if WITH_EDITOR
	if (!Mesh || !Mesh->GetImportedModel() || !Mesh->GetImportedModel()->LODModels.IsValidIndex(0)
		|| !Mesh->GetImportedModel()->LODModels[0].Sections.IsValidIndex(SectionIndex))
	{
		return TEXT("ERROR: no such mesh / section\n");
	}
	UClothingAssetCommon* Cloth = nullptr;
	{
		FScopedSkeletalMeshPostEditChange PostEdit(Mesh);
		Mesh->Modify();
		FSkeletalMeshClothBuildParams Params;
		Params.AssetName = FString::Printf(TEXT("TestCloth_%d"), SectionIndex);
		Params.LodIndex = 0;
		Params.SourceSection = SectionIndex;
		UClothingAssetFactoryBase* Factory = FModuleManager::LoadModuleChecked<FClothingSystemEditorInterfaceModule>("ClothingSystemEditorInterface").GetClothingAssetFactory();
		Cloth = Cast<UClothingAssetCommon>(Factory ? Factory->CreateFromSkeletalMesh(Mesh, Params) : nullptr);
		if (!Cloth)
		{
			return TEXT("ERROR: clothing asset not created\n");
		}
		Mesh->AddClothingAsset(Cloth);
	}
	// Painted max distances, as after the Paint tool (the default 0 keeps every vertex fixed).
	for (FClothLODDataCommon& Lod : Cloth->LodData)
	{
		if (FPointWeightMap* Map = Lod.PhysicalMeshData.FindWeightMap(EWeightMapTargetCommon::MaxDistance))
		{
			Map->Values.Init(MaxDistance, Lod.PhysicalMeshData.Vertices.Num());
		}
	}
	FSkeletalMeshLODModel& LodModel = Mesh->GetImportedModel()->LODModels[0];
	const bool bBound = [&]
	{
		FScopedSkeletalMeshPostEditChange PostEdit(Mesh);
		const bool bOk = Cloth->BindToSkeletalMesh(Mesh, 0, SectionIndex, 0);
		if (bOk)
		{
			FSkelMeshSourceSectionUserData& User = LodModel.UserSectionsData.FindOrAdd(LodModel.Sections[SectionIndex].OriginalDataSectionIndex);
			User.CorrespondClothAssetIndex = static_cast<int16>(Mesh->GetMeshClothingAssets().Find(Cloth));
			User.ClothingData.AssetGuid = Cloth->GetAssetGuid();
			User.ClothingData.AssetLodIndex = 0;
		}
		return bOk;
	}();
	return FString::Printf(TEXT("%s: cloth %s on section %d, bound %d, %d verts\n"), *Mesh->GetName(), *Cloth->GetName(), SectionIndex, bBound,
		Cloth->LodData.Num() ? Cloth->LodData[0].PhysicalMeshData.Vertices.Num() : 0);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

AActor* UBlueprintEditTools::SpawnForBot(AActor* WorldContext, UClass* Class, FVector Location, FRotator Rotation)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || !Class)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Actor = World->SpawnActor<AActor>(Class, Location, Rotation, Params);
	if (APawn* Pawn = Cast<APawn>(Actor); Pawn && !Pawn->GetController())
	{
		Pawn->SpawnDefaultController();
	}
	return Actor;
}

bool UBlueprintEditTools::PressKeyForBot(APlayerController* Controller, FName Key, bool bDown)
{
	const FKey Pressed(Key);
	if (!Controller || !Pressed.IsValid())
	{
		return false;
	}
	return Controller->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Pressed,
		bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
}

bool UBlueprintEditTools::SetAnimSkeleton(UAnimationAsset* Anim, USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Anim || !Skeleton)
	{
		return false;
	}
	Anim->SetSkeleton(Skeleton);
	Anim->MarkPackageDirty();
	return UEditorLoadingAndSavingUtils::SavePackages({ Anim->GetPackage() }, false);
#else
	return false;
#endif
}

FString UBlueprintEditTools::SetMontageAnim(UAnimMontage* Montage, UAnimSequenceBase* Anim, float StartTime, float EndTime, float StatesEndAt)
{
#if WITH_EDITOR
	if (!Montage || !Anim || Montage->SlotAnimTracks.IsEmpty() || Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()
		|| EndTime <= StartTime)
	{
		return TEXT("ERROR: no montage / anim / segment, or bad times\n");
	}
	FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.SetNum(1);
	Segment.SetAnimReference(Anim);
	Segment.AnimStartTime = StartTime;
	Segment.AnimEndTime = EndTime;
	Segment.AnimPlayRate = 1.f;
	Segment.StartPos = 0.f;
	Segment.LoopingCount = 1;
	const float Length = EndTime - StartTime;
	Montage->SetCompositeLength(Length);
	// The template's notifies keep their times; anything past the new end goes, states end by StatesEndAt (or the end).
	const float StatesEnd = StatesEndAt > 0.f ? FMath::Min(StatesEndAt, Length) : Length;
	Montage->Notifies.RemoveAll([Length](const FAnimNotifyEvent& Event) { return Event.GetTime() >= Length; });
	for (FAnimNotifyEvent& Event : Montage->Notifies)
	{
		Event.SetDuration(FMath::Max(0.f, FMath::Min(Event.GetDuration(), StatesEnd - Event.GetTime())));
	}
	Montage->RefreshCacheData();
	Montage->MarkPackageDirty();
	const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages({ Montage->GetPackage() }, false);
	return FString::Printf(TEXT("%s: %s %.2f-%.2f, %d notifies, saved %d\n"), *Montage->GetName(), *Anim->GetName(), StartTime, EndTime,
		Montage->Notifies.Num(), bSaved);
#else
	return FString();
#endif
}

FString UBlueprintEditTools::SetMontageSlotTracks(UAnimMontage* Montage, UAnimSequenceBase* Anim, const TArray<FName>& SlotNames,
	float StartTime, float EndTime)
{
#if WITH_EDITOR
	if (!Montage || !Anim || SlotNames.IsEmpty())
	{
		return TEXT("ERROR: no montage / anim / slot names\n");
	}
	const float AnimLength = Anim->GetPlayLength();
	const float Start = FMath::Clamp(StartTime, 0.f, AnimLength);
	const float End = EndTime < 0.f ? AnimLength : FMath::Clamp(EndTime, Start, AnimLength);
	const float Length = End - Start;
	if (Length <= KINDA_SMALL_NUMBER)
	{
		return TEXT("ERROR: empty time range\n");
	}
	Montage->SlotAnimTracks.Reset();
	for (const FName& Slot : SlotNames)
	{
		FSlotAnimationTrack& Track = Montage->SlotAnimTracks.AddDefaulted_GetRef();
		Track.SlotName = Slot;
		FAnimSegment Segment;
		Segment.SetAnimReference(Anim);
		Segment.AnimStartTime = Start;
		Segment.AnimEndTime = End;
		Segment.AnimPlayRate = 1.f;
		Segment.StartPos = 0.f;
		Segment.LoopingCount = 1;
		Track.AnimTrack.AnimSegments.Add(Segment);
	}
	Montage->SetCompositeLength(Length);
	Montage->Notifies.RemoveAll([Length](const FAnimNotifyEvent& Event) { return Event.GetTime() >= Length; });
	Montage->RefreshCacheData();
	Montage->MarkPackageDirty();
	const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages({ Montage->GetPackage() }, false);
	FString Slots;
	for (const FName& Slot : SlotNames)
	{
		Slots += Slot.ToString() + TEXT(" ");
	}
	FString Notes;
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		// The name a Play Montage Notify broadcasts is on the notify object, not the event.
		FName Name = Event.NotifyName;
		if (Event.Notify)
		{
			if (const FNameProperty* Prop = FindFProperty<FNameProperty>(Event.Notify->GetClass(), TEXT("NotifyName")))
			{
				Name = Prop->GetPropertyValue_InContainer(Event.Notify);
			}
		}
		Notes += FString::Printf(TEXT("%s@%.3fs "), *Name.ToString(), Event.GetTime());
	}
	return FString::Printf(TEXT("%s: %s %.2f-%.2f on [%s] %.2fs, additive=%d, notifies [%s], saved %d\n"), *Montage->GetName(), *Anim->GetName(),
		Start, End, *Slots.TrimEnd(), Length, Anim->IsValidAdditive() ? 1 : 0, *Notes.TrimEnd(), bSaved);
#else
	return FString();
#endif
}

#if WITH_EDITOR
namespace BlueprintEditTools
{
	/**
	 * The Designer registers every widget it creates in WidgetVariableNameToGuidMap; widgets added from code must be
	 * registered too, otherwise the widget compiler hits "Widget [X] was added but did not get a GUID".
	 */
	void EnsureWidgetGuids(UWidgetBlueprint* Blueprint)
	{
		Blueprint->WidgetTree->ForEachWidget([Blueprint](UWidget* Widget)
		{
			if (Widget && !Blueprint->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
			{
				Blueprint->OnVariableAdded(Widget->GetFName());
			}
		});
	}
}
#endif

FString UBlueprintEditTools::AddWidget(const FString& WidgetBlueprintPath, FName ParentName, const FString& WidgetClassPath, FName NewName, FName AfterChild)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = LoadObject<UWidgetBlueprint>(nullptr, *WidgetBlueprintPath);
	UClass* WidgetClass = LoadObject<UClass>(nullptr, *WidgetClassPath);
	if (!Blueprint || !Blueprint->WidgetTree || !WidgetClass || !WidgetClass->IsChildOf<UWidget>())
	{
		return FString::Printf(TEXT("ERROR: cannot load %s or %s\n"), *WidgetBlueprintPath, *WidgetClassPath);
	}
	if (Blueprint->WidgetTree->FindWidget(NewName))
	{
		return FString::Printf(TEXT("ERROR: %s already has a widget named %s\n"), *WidgetBlueprintPath, *NewName.ToString());
	}
	UPanelWidget* Parent = Cast<UPanelWidget>(Blueprint->WidgetTree->FindWidget(ParentName));
	if (!Parent)
	{
		FString Panels;
		Blueprint->WidgetTree->ForEachWidget([&Panels](UWidget* Widget)
		{
			if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
			{
				Panels += FString::Printf(TEXT(" %s(%s:"), *Panel->GetName(), *Panel->GetClass()->GetName());
				for (UWidget* Child : Panel->GetAllChildren())
				{
					Panels += TEXT(" ") + Child->GetName();
				}
				Panels += TEXT(")");
			}
		});
		return FString::Printf(TEXT("ERROR: no panel %s; panels:%s\n"), *ParentName.ToString(), *Panels);
	}

	Blueprint->Modify();
	UWidget* Widget = Blueprint->WidgetTree->ConstructWidget<UWidget>(WidgetClass, NewName);
	// "Is Variable", so graphs can bind its events (boundevent:) and read it.
	Widget->bIsVariable = true;
	const int32 After = AfterChild.IsNone() ? INDEX_NONE : Parent->GetChildIndex(Blueprint->WidgetTree->FindWidget(AfterChild));
	if (After == INDEX_NONE)
	{
		Parent->AddChild(Widget);
	}
	else
	{
		Parent->InsertChildAt(After + 1, Widget);
	}
	BlueprintEditTools::EnsureWidgetGuids(Blueprint);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetRootWidget(const FString& WidgetBlueprintPath, const FString& WidgetClassPath, FName NewName)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = LoadObject<UWidgetBlueprint>(nullptr, *WidgetBlueprintPath);
	UClass* WidgetClass = LoadObject<UClass>(nullptr, *WidgetClassPath);
	if (!Blueprint || !Blueprint->WidgetTree || !WidgetClass || !WidgetClass->IsChildOf<UWidget>())
	{
		return FString::Printf(TEXT("ERROR: cannot load %s or %s\n"), *WidgetBlueprintPath, *WidgetClassPath);
	}
	if (Blueprint->WidgetTree->RootWidget)
	{
		return FString::Printf(TEXT("ERROR: %s already has root widget %s; not replaced\n"), *Blueprint->GetName(), *Blueprint->WidgetTree->RootWidget->GetName());
	}
	Blueprint->Modify();
	Blueprint->WidgetTree->Modify();
	UWidget* Widget = Blueprint->WidgetTree->ConstructWidget<UWidget>(WidgetClass, NewName);
	Blueprint->WidgetTree->RootWidget = Widget;
	BlueprintEditTools::EnsureWidgetGuids(Blueprint);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s: root widget %s (%s)\n"), *Blueprint->GetName(), *NewName.ToString(), *WidgetClass->GetName())
		+ BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetWidgetProperty(const FString& WidgetBlueprintPath, FName WidgetName, const FString& PropertyPath, const FString& Value)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = LoadObject<UWidgetBlueprint>(nullptr, *WidgetBlueprintPath);
	UWidget* Widget = Blueprint && Blueprint->WidgetTree ? Blueprint->WidgetTree->FindWidget(WidgetName) : nullptr;
	if (!Widget)
	{
		return FString::Printf(TEXT("ERROR: %s has no widget %s\n"), *WidgetBlueprintPath, *WidgetName.ToString());
	}

	// "Slot.X" edits the panel slot (anchors, offsets, alignment...); anything else edits the widget itself.
	TArray<FString> Segments;
	PropertyPath.ParseIntoArray(Segments, TEXT("."));
	UObject* Target = Widget;
	if (Segments.Num() > 1 && Segments[0] == TEXT("Slot"))
	{
		Target = Widget->Slot;
		Segments.RemoveAt(0);
	}
	if (!Target || Segments.Num() == 0)
	{
		return FString::Printf(TEXT("ERROR: %s has no slot / empty property path\n"), *WidgetName.ToString());
	}

	const UStruct* Struct = Target->GetClass();
	void* Container = Target;
	FProperty* Property = nullptr;
	for (int32 Index = 0; Index < Segments.Num(); ++Index)
	{
		Property = Struct ? Struct->FindPropertyByName(*Segments[Index]) : nullptr;
		if (!Property)
		{
			return FString::Printf(TEXT("ERROR: %s has no property %s\n"), *Target->GetClass()->GetName(), *PropertyPath);
		}
		if (Index < Segments.Num() - 1)
		{
			const FStructProperty* Inner = CastField<FStructProperty>(Property);
			if (!Inner)
			{
				return FString::Printf(TEXT("ERROR: %s is not a struct\n"), *Segments[Index]);
			}
			Container = Inner->ContainerPtrToValuePtr<void>(Container);
			Struct = Inner->Struct;
		}
	}

	Target->Modify();
	void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Container);
	if (!Property->ImportText_Direct(*Value, ValuePtr, Target, PPF_None))
	{
		return FString::Printf(TEXT("ERROR: could not parse '%s' for %s (%s)\n"), *Value, *PropertyPath, *Property->GetCPPType());
	}
	FString Now;
	Property->ExportTextItem_Direct(Now, ValuePtr, nullptr, Target, PPF_None);
	BlueprintEditTools::EnsureWidgetGuids(Blueprint);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s.%s.%s = %s\n"), *Blueprint->GetName(), *WidgetName.ToString(), *PropertyPath, *Now.Left(160));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

bool UBlueprintEditTools::SlatePressKey(FName KeyName)
{
	const FKey Key(KeyName);
	if (!Key.IsValid() || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	FSlateApplication& Slate = FSlateApplication::Get();
	if (Key.IsGamepadKey())
	{
		// The same entry point a real controller uses, so CommonInput sees a gamepad.
		const IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
		const FPlatformUserId User = Mapper.GetPrimaryPlatformUser();
		const FInputDeviceId Device = Mapper.GetDefaultInputDevice();
		Slate.OnControllerButtonPressed(KeyName, User, Device, false);
		Slate.OnControllerButtonReleased(KeyName, User, Device, false);
		return true;
	}
	const FKeyEvent Event(Key, FSlateApplication::Get().GetModifierKeys(), 0, false, 0, 0);
	Slate.ProcessKeyDownEvent(Event);
	Slate.ProcessKeyUpEvent(Event);
	return true;
}

void UBlueprintEditTools::SlateStick(float X, float Y)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	FSlateApplication& Slate = FSlateApplication::Get();
	const IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
	const FPlatformUserId User = Mapper.GetPrimaryPlatformUser();
	const FInputDeviceId Device = Mapper.GetDefaultInputDevice();
	Slate.OnControllerAnalog(FGamepadKeyNames::LeftAnalogX, User, Device, X);
	Slate.OnControllerAnalog(FGamepadKeyNames::LeftAnalogY, User, Device, Y);
	Slate.OnControllerAnalog(FGamepadKeyNames::LeftAnalogX, User, Device, 0.f);
	Slate.OnControllerAnalog(FGamepadKeyNames::LeftAnalogY, User, Device, 0.f);
}

void UBlueprintEditTools::SlateMoveMouse(float DX, float DY)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	FSlateApplication& Slate = FSlateApplication::Get();
	const FVector2D From = Slate.GetCursorPos();
	const FVector2D To = From + FVector2D(DX, DY);
	Slate.SetCursorPos(To);
	const FPointerEvent Event(0, 0, To, From, TSet<FKey>(), EKeys::Invalid, 0.f, Slate.GetModifierKeys());
	Slate.ProcessMouseMoveEvent(Event);
}

FString UBlueprintEditTools::SlateFocusedWidget()
{
	const TSharedPtr<SWidget> Focused = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUserFocusedWidget(0) : nullptr;
	if (!Focused.IsValid())
	{
		return TEXT("none");
	}
	for (TObjectIterator<UWidget> It; It; ++It)
	{
		if (It->GetCachedWidget() == Focused)
		{
			const UUserWidget* Owner = It->GetTypedOuter<UUserWidget>();
			return FString::Printf(TEXT("%s.%s"), Owner ? *Owner->GetClass()->GetName() : TEXT("?"), *It->GetName());
		}
	}
	return Focused->GetTypeAsString();
}

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

FString UBlueprintEditTools::DescribeTree(AAIController* Controller)
{
	const UBehaviorTreeComponent* Tree = Controller ? Cast<UBehaviorTreeComponent>(Controller->GetBrainComponent()) : nullptr;
	return Tree ? Tree->DescribeActiveTasks() + TEXT(" | ") + Tree->GetDebugInfoString().Replace(TEXT("\n"), TEXT(" / ")) : TEXT("no tree");
}

#if WITH_EDITOR
#include "Kismet2/CompilerResultsLog.h"
#include "Logging/TokenizedMessage.h"

namespace BlueprintEditTools
{
	/** "Old=New" lines -> map keyed by the normalized old name. */
	TMap<FString, FString> ParsePairs(const TArray<FString>& Pairs)
	{
		TMap<FString, FString> Map;
		for (const FString& Pair : Pairs)
		{
			FString A, B;
			if (Pair.Split(TEXT("="), &A, &B))
			{
				Map.Add(Normalize(A.TrimStartAndEnd()), B.TrimStartAndEnd());
			}
		}
		return Map;
	}

	/** Compiles and returns the error/warning lines; OutErrorNodes gets every source node flagged with an error. */
	FString CompileWithLog(UBlueprint* Blueprint, TArray<UEdGraphNode*>* OutErrorNodes = nullptr)
	{
		FCompilerResultsLog Log;
		Log.bSilentMode = true;
		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, &Log);
		FString Report;
		for (const TSharedRef<FTokenizedMessage>& Message : Log.Messages)
		{
			const EMessageSeverity::Type Severity = Message->GetSeverity();
			if (Severity <= EMessageSeverity::Error || Severity == EMessageSeverity::Warning)
			{
				Report += FString::Printf(TEXT("  %s %s\n"), Severity <= EMessageSeverity::Error ? TEXT("ERR") : TEXT("WARN"), *Message->ToText().ToString());
			}
		}
		if (OutErrorNodes)
		{
			TArray<UEdGraph*> Graphs;
			Blueprint->GetAllGraphs(Graphs);
			for (const UEdGraph* Graph : Graphs)
			{
				for (UEdGraphNode* Node : Graph->Nodes)
				{
					if (Node && Node->bHasCompilerMessage && Node->ErrorType <= EMessageSeverity::Error)
					{
						OutErrorNodes->AddUnique(Node);
					}
				}
			}
		}
		return Report;
	}

	/** Drops orphaned pins (kept by the editor because they still had links); returns how many. */
	int32 RemoveOrphanedPins(UEdGraphNode* Node)
	{
		int32 Removed = 0;
		for (UEdGraphPin* Pin : TArray<UEdGraphPin*>(Node->Pins))
		{
			if (Pin && Pin->bOrphanedPin)
			{
				Pin->BreakAllPinLinks();
				Node->RemovePin(Pin);
				++Removed;
			}
		}
		return Removed;
	}
}
#endif

FString UBlueprintEditTools::CompileReport(const FString& BlueprintPath)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	Report = BlueprintEditTools::CompileWithLog(Blueprint);
	return FString::Printf(TEXT("%s: %s\n%s"), *Blueprint->GetName(), Blueprint->Status == BS_Error ? TEXT("ERRORS") : TEXT("OK"), *Report);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RepairBlueprint(const FString& BlueprintPath, const TArray<FString>& FunctionRenames, const TArray<FString>& PinRenames,
	int32 MaxPasses, bool bSaveEvenIfErrors)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	const TMap<FString, FString> Renames = ParsePairs(FunctionRenames);
	const TMap<FString, FString> PinMap = ParsePairs(PinRenames);
	Report = Blueprint->GetName() + TEXT(":\n");

	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	FToolEdit Edit(Blueprint, nullptr, TEXT("Repair Blueprint"), true);

	// 1. Renamed functions: point the call at the new name, then carry links across renamed pins.
	for (UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : TArray<UEdGraphNode*>(Graph->Nodes))
		{
			UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Node);
			if (!Call || Call->GetTargetFunction())
			{
				continue;
			}
			const FString OldName = Call->FunctionReference.GetMemberName().ToString();
			const FString* NewName = Renames.Find(Normalize(OldName));
			if (!NewName)
			{
				continue;
			}
			UClass* Owner = Call->FunctionReference.GetMemberParentClass();
			if (Call->FunctionReference.IsSelfContext() || !Owner)
			{
				Call->FunctionReference.SetSelfMember(FName(**NewName));
			}
			else
			{
				Call->FunctionReference.SetExternalMember(FName(**NewName), Owner);
			}
			Call->ReconstructNode();

			int32 Moved = 0;
			for (UEdGraphPin* Orphan : TArray<UEdGraphPin*>(Call->Pins))
			{
				const FString* Mapped = Orphan && Orphan->bOrphanedPin ? PinMap.Find(Normalize(Orphan->PinName.ToString())) : nullptr;
				UEdGraphPin* Target = Mapped ? FindPin(Call, Orphan->Direction, Orphan->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec, *Mapped) : nullptr;
				if (Target)
				{
					for (UEdGraphPin* Linked : TArray<UEdGraphPin*>(Orphan->LinkedTo))
					{
						Orphan->BreakLinkTo(Linked);
						Target->MakeLinkTo(Linked);
						++Moved;
					}
				}
			}
			RemoveOrphanedPins(Call);
			Report += FString::Printf(TEXT("  retargeted %s -> %s in %s (%s, %d link(s) moved)\n"), *OldName, **NewName, *Graph->GetName(),
				Call->GetTargetFunction() ? TEXT("resolved") : TEXT("STILL UNRESOLVED"), Moved);
		}
	}

	// 2. Refresh every node and drop links on pins that no longer exist.
	FBlueprintEditorUtils::RefreshAllNodes(Blueprint);
	for (UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (const int32 Count = Node ? RemoveOrphanedPins(Node) : 0)
			{
				Report += FString::Printf(TEXT("  %s/%s: dropped %d stale pin(s)\n"), *Graph->GetName(), *Title(Node), Count);
			}
		}
	}

	// 3. Whatever still fails to compile is cut out: impure nodes bypassed, pure/event nodes removed.
	for (int32 Pass = 0; Pass < MaxPasses; ++Pass)
	{
		TArray<UEdGraphNode*> Bad;
		CompileWithLog(Blueprint, &Bad);
		Bad.RemoveAll([](const UEdGraphNode* Node)
		{
			return Node->IsA<UK2Node_FunctionEntry>() || Node->IsA<UK2Node_FunctionResult>() || Node->IsA<UK2Node_Tunnel>();
		});
		if (Bad.Num() == 0)
		{
			break;
		}
		for (UEdGraphNode* Node : Bad)
		{
			UEdGraph* Graph = Node->GetGraph();
			const FString What = FString::Printf(TEXT("%s/%s [%s]"), *Graph->GetName(), *Title(Node), *Node->ErrorMsg.Replace(TEXT("\n"), TEXT(" ")).Left(160));
			if (FindPin(Node, EGPD_Input, true))
			{
				Bypass(Blueprint, Node, Graph->GetFName());
				Report += TEXT("  bypassed ") + What + TEXT("\n");
			}
			else
			{
				Node->BreakAllNodeLinks();
				FBlueprintEditorUtils::RemoveNode(Blueprint, Node, /*bDontRecompile=*/ true);
				Report += TEXT("  removed ") + What + TEXT("\n");
			}
		}
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	const FString Remaining = CompileWithLog(Blueprint);
	const bool bClean = Blueprint->Status != BS_Error;
	Report += Remaining;
	if (bClean || bSaveEvenIfErrors)
	{
		const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages({ Blueprint->GetOutermost() }, false);
		Report += FString::Printf(TEXT("  => %s, %s\n"), bClean ? TEXT("compiles clean") : TEXT("STILL HAS ERRORS"), bSaved ? TEXT("saved") : TEXT("ERROR: save failed"));
	}
	else
	{
		Report += TEXT("  => STILL HAS ERRORS, not saved\n");
	}
	return Report;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

#if WITH_EDITOR
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Engine/InheritableComponentHandler.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "AssetRegistry/AssetRegistryModule.h"

namespace BlueprintEditTools
{
	UClass* LoadClassByPath(const FString& Path)
	{
		UClass* Class = LoadObject<UClass>(nullptr, *Path);
		if (!Class && !Path.EndsWith(TEXT("_C")))
		{
			// "/Game/X/BP_Y" or "/Game/X/BP_Y.BP_Y" -> generated class.
			FString Package = Path, Name;
			Path.Split(TEXT("."), &Package, &Name);
			Class = LoadObject<UClass>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package) + TEXT("_C")));
		}
		return Class;
	}

	bool ImportInto(FProperty* Property, void* Container, UObject* Owner, const FString& Value, FString& OutNow)
	{
		void* Address = Property->ContainerPtrToValuePtr<void>(Container);
		if (!Property->ImportText_Direct(*Value, Address, Owner, PPF_None))
		{
			return false;
		}
		Property->ExportTextItem_Direct(OutNow, Address, nullptr, Owner, PPF_None);
		return true;
	}
}
#endif

FString UBlueprintEditTools::ReparentBlueprint(const FString& BlueprintPath, const FString& NewParentClassPath)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	UClass* NewParent = LoadClassByPath(NewParentClassPath);
	if (!Blueprint || !NewParent)
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: class %s not found\n"), *NewParentClassPath) : Report;
	}
	UClass* OldParent = Blueprint->ParentClass;
	if (OldParent && !NewParent->IsChildOf(OldParent) && !OldParent->IsChildOf(NewParent))
	{
		Report = FString::Printf(TEXT("WARNING: %s is not related to the old parent %s\n"), *NewParent->GetName(), *OldParent->GetName());
	}
	Blueprint->ParentClass = NewParent;
	FBlueprintEditorUtils::RefreshAllNodes(Blueprint);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Report + FString::Printf(TEXT("%s: parent %s -> %s\n"), *Blueprint->GetName(), *GetNameSafe(OldParent), *NewParent->GetName())
		+ BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::AddInterface(const FString& BlueprintPath, const FString& InterfaceClassPath)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	UClass* Interface = LoadClassByPath(InterfaceClassPath);
	if (!Blueprint || !Interface)
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: interface %s not found\n"), *InterfaceClassPath) : Report;
	}
	for (const FBPInterfaceDescription& Existing : Blueprint->ImplementedInterfaces)
	{
		if (Existing.Interface == Interface)
		{
			return FString::Printf(TEXT("%s: already implements %s\n"), *Blueprint->GetName(), *Interface->GetName());
		}
	}
	if (!FBlueprintEditorUtils::ImplementNewInterface(Blueprint, Interface->GetClassPathName()))
	{
		return FString::Printf(TEXT("ERROR: %s could not implement %s\n"), *Blueprint->GetName(), *Interface->GetName());
	}
	TArray<FString> Graphs;
	for (const FBPInterfaceDescription& Desc : Blueprint->ImplementedInterfaces)
	{
		if (Desc.Interface == Interface)
		{
			for (const UEdGraph* Graph : Desc.Graphs)
			{
				Graphs.Add(Graph->GetName());
			}
		}
	}
	return FString::Printf(TEXT("%s: implements %s; function graphs [%s] (events go in the event graph)\n"), *Blueprint->GetName(),
		*Interface->GetName(), *FString::Join(Graphs, TEXT(", ")));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::AddComponent(const FString& BlueprintPath, const FString& ComponentClassPath, FName ComponentName)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	UClass* Class = LoadClassByPath(ComponentClassPath);
	if (!Blueprint || !Blueprint->SimpleConstructionScript || !Class || !Class->IsChildOf<UActorComponent>())
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: not an actor Blueprint, or %s is no component class\n"), *ComponentClassPath) : Report;
	}
	USimpleConstructionScript* SCS = Blueprint->SimpleConstructionScript;
	if (SCS->FindSCSNode(ComponentName))
	{
		return FString::Printf(TEXT("%s: already has component %s\n"), *Blueprint->GetName(), *ComponentName.ToString());
	}
	USCS_Node* Node = SCS->CreateNode(Class, ComponentName);
	SCS->AddNode(Node);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s: added component %s (%s)\n"), *Blueprint->GetName(), *Node->GetVariableName().ToString(), *Class->GetName());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::CreateBlueprint(const FString& NewBlueprintPath, const FString& ParentClassPath)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UClass* Parent = LoadClassByPath(ParentClassPath);
	if (!Parent || !FKismetEditorUtilities::CanCreateBlueprintOfClass(Parent))
	{
		return FString::Printf(TEXT("ERROR: cannot derive a Blueprint from %s\n"), *ParentClassPath);
	}
	FString PackageName = NewBlueprintPath, Ignored;
	NewBlueprintPath.Split(TEXT("."), &PackageName, &Ignored);
	if (FindPackage(nullptr, *PackageName) || FPackageName::DoesPackageExist(PackageName))
	{
		return FString::Printf(TEXT("ERROR: %s already exists\n"), *PackageName);
	}
	UPackage* Package = CreatePackage(*PackageName);
	// A UserWidget parent needs a Widget Blueprint (Designer + widget tree), not a plain Blueprint.
	const bool bIsWidget = Parent->IsChildOf(UUserWidget::StaticClass());
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, Package, FName(*FPackageName::GetShortName(PackageName)),
		BPTYPE_Normal,
		bIsWidget ? UWidgetBlueprint::StaticClass() : UBlueprint::StaticClass(),
		bIsWidget ? UWidgetBlueprintGeneratedClass::StaticClass() : UBlueprintGeneratedClass::StaticClass());
	if (!Blueprint)
	{
		return FString::Printf(TEXT("ERROR: could not create %s\n"), *PackageName);
	}
	FAssetRegistryModule::AssetCreated(Blueprint);
	Package->MarkPackageDirty();
	return FString::Printf(TEXT("%s: created from %s\n"), *PackageName, *Parent->GetName()) + BlueprintEditTools::CompileAndSave(Blueprint);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetVariableFlag(const FString& BlueprintPath, FName VariableName, const FString& Flag, bool bValue)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	const int32 Index = FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VariableName);
	if (Index == INDEX_NONE)
	{
		return FString::Printf(TEXT("ERROR: %s has no variable %s\n"), *Blueprint->GetName(), *VariableName.ToString());
	}
	FBPVariableDescription& Variable = Blueprint->NewVariables[Index];
	const FString Key = BlueprintEditTools::Normalize(Flag);
	if (Key == TEXT("exposeonspawn"))
	{
		bValue ? Variable.SetMetaData(FBlueprintMetadata::MD_ExposeOnSpawn, TEXT("true")) : Variable.RemoveMetaData(FBlueprintMetadata::MD_ExposeOnSpawn);
	}
	else
	{
		uint64 Bits = 0;
		if (Key == TEXT("savegame")) Bits = CPF_SaveGame;
		else if (Key == TEXT("transient")) Bits = CPF_Transient;
		else if (Key == TEXT("instanceeditable"))
		{
			// Instance-editable = editable and not "disable edit on instance".
			bValue ? (Variable.PropertyFlags &= ~CPF_DisableEditOnInstance) : (Variable.PropertyFlags |= CPF_DisableEditOnInstance);
			Bits = CPF_Edit;
		}
		if (Bits == 0)
		{
			return FString::Printf(TEXT("ERROR: unknown flag %s\n"), *Flag);
		}
		bValue ? (Variable.PropertyFlags |= Bits) : (Variable.PropertyFlags &= ~Bits);
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s.%s: %s = %s\n"), *Blueprint->GetName(), *VariableName.ToString(), *Flag, bValue ? TEXT("on") : TEXT("off"));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetComponentDefault(const FString& BlueprintPath, FName ComponentName, FName Property, const FString& Value)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	UActorComponent* Template = nullptr;
	if (USCS_Node* Node = Blueprint->SimpleConstructionScript ? Blueprint->SimpleConstructionScript->FindSCSNode(ComponentName) : nullptr)
	{
		Template = Node->ComponentTemplate;
	}
	// A component added by a parent Blueprint is overridden through the inheritable component handler.
	for (UBlueprint* ParentBP = Template ? nullptr : UBlueprint::GetBlueprintFromClass(Blueprint->ParentClass); ParentBP && !Template;
		ParentBP = UBlueprint::GetBlueprintFromClass(ParentBP->ParentClass))
	{
		if (USCS_Node* Node = ParentBP->SimpleConstructionScript ? ParentBP->SimpleConstructionScript->FindSCSNode(ComponentName) : nullptr)
		{
			UInheritableComponentHandler* Handler = Blueprint->GetInheritableComponentHandler(true);
			const FComponentKey Key(Node);
			Template = Handler->GetOverridenComponentTemplate(Key);
			Template = Template ? Template : Handler->CreateOverridenComponentTemplate(Key);
		}
	}
	if (!Template && Blueprint->GeneratedClass)
	{
		// Native component on the C++ parent: edit it on the class default object.
		Template = Cast<UActorComponent>(Blueprint->GeneratedClass->GetDefaultObject()->GetDefaultSubobjectByName(ComponentName));
	}
	FProperty* Found = Template ? Template->GetClass()->FindPropertyByName(Property) : nullptr;
	if (!Found)
	{
		return FString::Printf(TEXT("ERROR: %s has no component %s with property %s\n"), *Blueprint->GetName(), *ComponentName.ToString(), *Property.ToString());
	}
	Template->Modify();
	FString Now;
	if (!BlueprintEditTools::ImportInto(Found, Template, Template, Value, Now))
	{
		return FString::Printf(TEXT("ERROR: %s.%s does not take '%s'\n"), *ComponentName.ToString(), *Property.ToString(), *Value);
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s: %s.%s = %s\n"), *Blueprint->GetName(), *ComponentName.ToString(), *Property.ToString(), *Now);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetClassDefault(const FString& BlueprintPath, FName Property, const FString& Value)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	UObject* CDO = Blueprint && Blueprint->GeneratedClass ? Blueprint->GeneratedClass->GetDefaultObject() : nullptr;
	FProperty* Found = CDO ? CDO->GetClass()->FindPropertyByName(Property) : nullptr;
	if (!Found)
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: no class default %s\n"), *Property.ToString()) : Report;
	}
	CDO->Modify();
	FString Now;
	if (!BlueprintEditTools::ImportInto(Found, CDO, CDO, Value, Now))
	{
		return FString::Printf(TEXT("ERROR: %s does not take '%s'\n"), *Property.ToString(), *Value);
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("%s: default %s = %s\n"), *Blueprint->GetName(), *Property.ToString(), *Now);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RemoveComponent(const FString& BlueprintPath, FName ComponentName)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	USimpleConstructionScript* SCS = Blueprint ? Blueprint->SimpleConstructionScript : nullptr;
	USCS_Node* Node = SCS ? SCS->FindSCSNode(ComponentName) : nullptr;
	if (!Node)
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: no component %s added by this Blueprint\n"), *ComponentName.ToString()) : Report;
	}
	SCS->RemoveNodeAndPromoteChildren(Node);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s: removed component %s\n"), *Blueprint->GetName(), *ComponentName.ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RemoveInterface(const FString& BlueprintPath, const FString& InterfaceClassPath)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	FString Report;
	UBlueprint* Blueprint = Load(BlueprintPath, Report);
	UClass* Interface = LoadClassByPath(InterfaceClassPath);
	if (!Blueprint || !Interface)
	{
		return Report.IsEmpty() ? FString::Printf(TEXT("ERROR: interface %s not found\n"), *InterfaceClassPath) : Report;
	}
	FBlueprintEditorUtils::RemoveInterface(Blueprint, Interface->GetClassPathName(), /*bPreserveFunctions=*/ false);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return FString::Printf(TEXT("%s: removed interface %s\n"), *Blueprint->GetName(), *Interface->GetName());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

// ---------------------------------------------------------------------------------------------------------------------
// Live-editing additions: reroutes, comments, whole-graph auto layout, refresh.
// BP equivalent of the layout: "select all, then tidy" - done by a layered pass (exec flow left->right, pure nodes left
// of their consumer), because the engine has no built-in graph layout for Blueprint graphs.
// ---------------------------------------------------------------------------------------------------------------------
#if WITH_EDITOR
namespace BlueprintEditTools
{
	using namespace BlueprintGraphMetrics;

	/** Reroutes made by AutoLayout carry this comment text, so the next AutoLayout can remove and redo them. */
	static const TCHAR* AutoKnotTag = TEXT("hv_auto_reroute");

	bool IsExecPin(const UEdGraphPin* Pin)
	{
		return Pin && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec;
	}

	bool HasExecPins(const UEdGraphNode* Node)
	{
		return Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return IsExecPin(Pin); });
	}

	UEdGraphNode_Comment* MakeComment(UEdGraph* Graph, const FString& Text, const FLinearColor& Color, const FBox2D& Box)
	{
		UEdGraphNode_Comment* Comment = NewObject<UEdGraphNode_Comment>(Graph);
		Comment->CreateNewGuid();
		Comment->NodePosX = FMath::RoundToInt(Box.Min.X);
		Comment->NodePosY = FMath::RoundToInt(Box.Min.Y);
		Comment->NodeWidth = FMath::RoundToInt(Box.GetSize().X);
		Comment->NodeHeight = FMath::RoundToInt(Box.GetSize().Y);
		Comment->NodeComment = Text;
		Comment->CommentColor = Color;
		Graph->AddNode(Comment, false, false);
		return Comment;
	}

	/** Box around Rects with padding, plus room for the comment's title bar on top. */
	FBox2D PaddedBox(const FBox2D& Content, int32 Padding)
	{
		const double TitleBar = 36.0;
		return FBox2D(Content.Min - FVector2D(Padding, Padding + TitleBar), Content.Max + FVector2D(Padding, Padding));
	}

	/** Out -> Knot -> In. If In wasn't linked to Out the knot just links both. On failure: knot removed, link restored, null returned. */
	UK2Node_Knot* SpliceKnot(UEdGraph* Graph, UEdGraphPin* Out, UEdGraphPin* In, int32 X, int32 Y, FString& Report)
	{
		UK2Node_Knot* Knot = Spawn<UK2Node_Knot>(Graph, UK2Node_Knot::StaticClass(), X, Y, [](UK2Node_Knot*) {});
		const bool bWasLinked = Out->LinkedTo.Contains(In);
		if (bWasLinked)
		{
			Out->BreakLinkTo(In);
		}
		if (Link(Out, Knot->GetInputPin(), Report) && Link(Knot->GetOutputPin(), In, Report))
		{
			return Knot;
		}
		Knot->BreakAllNodeLinks();
		Graph->RemoveNode(Knot);
		if (bWasLinked)
		{
			Link(Out, In, Report);
		}
		return nullptr;
	}

	/** One node as the layout sees it. Positions are relative to the lane's top-left until the end. */
	struct FLayoutNode
	{
		UEdGraphNode* Node = nullptr;
		FVector2D Size = FVector2D::ZeroVector;
		bool bExec = false;
		bool bPlaced = false;
		int32 Lane = INDEX_NONE;
		int32 Col = 0;
		TArray<int32> PureKids;   // pure nodes stacked to the left of this node
		double LeftExtent = -1.0; // width needed left of this node for its pure kids (-1 = not computed)
		double X = 0.0;
		double Y = 0.0;
	};

	/** Layered layout of one K2 graph. Lane = everything reachable from one event/entry node. */
	struct FGraphLayout
	{
		static constexpr double ColGap = 120.0;
		static constexpr double PureGap = 60.0;
		static constexpr double RowGap = 50.0;
		static constexpr double PureRowGap = 24.0;
		static constexpr double LaneGap = 120.0;
		static constexpr double GutterRow = 36.0;
		static constexpr int32 Grid = 16;

		TArray<FLayoutNode> Nodes;
		TMap<const UEdGraphNode*, int32> Index;
		TArray<double> LaneBottom; // relative to lane top

		static int32 Snap(double Value) { return FMath::RoundToInt(FMath::GridSnap(Value, static_cast<double>(Grid))); }

		/** Pure (no exec pin) nodes feeding this node's data inputs, in pin order. */
		TArray<int32> PureInputs(int32 Idx) const
		{
			TArray<int32> Result;
			for (const UEdGraphPin* Pin : Nodes[Idx].Node->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Input || IsExecPin(Pin))
				{
					continue;
				}
				for (const UEdGraphPin* Linked : Pin->LinkedTo)
				{
					const int32* Found = Index.Find(Linked->GetOwningNode());
					if (Found && !Nodes[*Found].bExec)
					{
						Result.AddUnique(*Found);
					}
				}
			}
			return Result;
		}

		/** Stacks unplaced pure inputs of Consumer downwards from Cursor; Cursor ends below the stack. */
		void PlacePure(int32 Consumer, double& Cursor, int32 Lane)
		{
			for (const int32 P : PureInputs(Consumer))
			{
				if (Nodes[P].bPlaced)
				{
					continue;
				}
				Nodes[P].bPlaced = true;
				Nodes[P].Lane = Lane;
				Nodes[P].Y = Cursor;
				Nodes[Consumer].PureKids.Add(P);
				double ChildCursor = Cursor;
				PlacePure(P, ChildCursor, Lane);
				Cursor = FMath::Max(Cursor + Nodes[P].Size.Y + PureRowGap, ChildCursor);
			}
		}

		/** Places Idx at (Col, Y); first exec child continues on the same row, further children go below. Returns the bottom. */
		double PlaceExec(int32 Idx, int32 Col, double Y, int32 Lane)
		{
			Nodes[Idx].bPlaced = true;
			Nodes[Idx].Lane = Lane;
			Nodes[Idx].Col = Col;
			Nodes[Idx].Y = Y;
			double Cursor = Y;
			PlacePure(Idx, Cursor, Lane);
			double Used = FMath::Max(Y + Nodes[Idx].Size.Y, Cursor - PureRowGap);

			bool bFirst = true;
			double ChildY = Y;
			for (const UEdGraphPin* Pin : Nodes[Idx].Node->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Output || !IsExecPin(Pin))
				{
					continue;
				}
				for (const UEdGraphPin* Linked : Pin->LinkedTo)
				{
					const int32* Child = Index.Find(Linked->GetOwningNode());
					if (!Child || Nodes[*Child].bPlaced || !Nodes[*Child].bExec)
					{
						continue;
					}
					if (!bFirst)
					{
						ChildY = Used + RowGap;
					}
					Used = FMath::Max(Used, PlaceExec(*Child, Col + 1, ChildY, Lane));
					bFirst = false;
				}
			}
			return Used;
		}

		double LeftExtent(int32 Idx)
		{
			if (Nodes[Idx].LeftExtent < 0.0)
			{
				double Extent = 0.0;
				for (const int32 Kid : Nodes[Idx].PureKids)
				{
					Extent = FMath::Max(Extent, PureGap + Nodes[Kid].Size.X + LeftExtent(Kid));
				}
				Nodes[Idx].LeftExtent = Extent;
			}
			return Nodes[Idx].LeftExtent;
		}

		void AssignX(int32 Idx, double X)
		{
			Nodes[Idx].X = X;
			for (const int32 Kid : Nodes[Idx].PureKids)
			{
				AssignX(Kid, X - PureGap - Nodes[Kid].Size.X);
			}
		}

		bool ExecInputLinked(int32 Idx) const
		{
			return Nodes[Idx].Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin)
			{
				return Pin && Pin->Direction == EGPD_Input && IsExecPin(Pin) && Pin->LinkedTo.Num() > 0;
			});
		}
	};
}

static FString BlueprintEditTools_RunAutoLayout(UBlueprint* Blueprint, UEdGraph* Graph)
{
	using namespace BlueprintEditTools;

	FString Report;
	const FString Label = FString::Printf(TEXT("%s/%s"), *Blueprint->GetName(), *Graph->GetName());

	// 1. Take out the reroutes a previous AutoLayout made, so a re-run doesn't pile them up.
	int32 Cleared = 0;
	for (UEdGraphNode* Node : TArray<UEdGraphNode*>(Graph->Nodes))
	{
		UK2Node_Knot* Knot = Cast<UK2Node_Knot>(Node);
		if (!Knot || Knot->NodeComment != AutoKnotTag)
		{
			continue;
		}
		const TArray<UEdGraphPin*> Sources = Knot->GetInputPin()->LinkedTo;
		const TArray<UEdGraphPin*> Targets = Knot->GetOutputPin()->LinkedTo;
		Knot->BreakAllNodeLinks();
		for (UEdGraphPin* Source : Sources)
		{
			for (UEdGraphPin* Target : Targets)
			{
				Link(Source, Target, Report);
			}
		}
		FBlueprintEditorUtils::RemoveNode(Blueprint, Knot, /*bDontRecompile=*/ true);
		++Cleared;
	}

	// 2. Collect nodes; remember which nodes each comment box covers (by geometry, before anything moves).
	FGraphLayout Layout;
	TArray<TPair<UEdGraphNode_Comment*, TArray<UEdGraphNode*>>> Comments;
	double OriginX = TNumericLimits<double>::Max(), OriginY = TNumericLimits<double>::Max();
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (!Node)
		{
			continue;
		}
		if (UEdGraphNode_Comment* Comment = Cast<UEdGraphNode_Comment>(Node))
		{
			Comments.Add({ Comment, CommentMembers(Graph, Comment) });
			continue;
		}
		FLayoutNode Entry;
		Entry.Node = Node;
		Entry.Size = EstimateSize(Node);
		Entry.bExec = HasExecPins(Node);
		Layout.Index.Add(Node, Layout.Nodes.Num());
		Layout.Nodes.Add(Entry);
		OriginX = FMath::Min<double>(OriginX, Node->NodePosX);
		OriginY = FMath::Min<double>(OriginY, Node->NodePosY);
	}
	if (Layout.Nodes.Num() == 0)
	{
		return Label + TEXT(": no nodes to lay out\n");
	}
	OriginX = FGraphLayout::Snap(OriginX);
	OriginY = FGraphLayout::Snap(OriginY);

	// 3. Lanes: one per entry node (impure node with no linked exec input), in the order they sit now (top to bottom).
	TArray<int32> Roots;
	for (int32 i = 0; i < Layout.Nodes.Num(); ++i)
	{
		if (Layout.Nodes[i].bExec && !Layout.ExecInputLinked(i))
		{
			Roots.Add(i);
		}
	}
	Roots.Sort([&Layout](int32 A, int32 B)
	{
		const UEdGraphNode* NA = Layout.Nodes[A].Node;
		const UEdGraphNode* NB = Layout.Nodes[B].Node;
		return NA->NodePosY != NB->NodePosY ? NA->NodePosY < NB->NodePosY : (NA->NodePosX != NB->NodePosX ? NA->NodePosX < NB->NodePosX : A < B);
	});
	auto AddLane = [&Layout](int32 Root)
	{
		const int32 Lane = Layout.LaneBottom.Num();
		Layout.LaneBottom.Add(0.0);
		Layout.LaneBottom[Lane] = Layout.PlaceExec(Root, 0, 0.0, Lane);
	};
	for (const int32 Root : Roots)
	{
		if (!Layout.Nodes[Root].bPlaced)
		{
			AddLane(Root);
		}
	}
	for (int32 i = 0; i < Layout.Nodes.Num(); ++i)
	{
		// Exec loops with no entry node at all.
		if (Layout.Nodes[i].bExec && !Layout.Nodes[i].bPlaced)
		{
			AddLane(i);
		}
	}
	const int32 LaneCount = Layout.LaneBottom.Num();

	// 4. X per lane: each column is as wide as its widest node plus the room its pure nodes need on the left.
	for (int32 Lane = 0; Lane < LaneCount; ++Lane)
	{
		int32 MaxCol = 0;
		for (const FLayoutNode& N : Layout.Nodes)
		{
			if (N.bExec && N.Lane == Lane)
			{
				MaxCol = FMath::Max(MaxCol, N.Col);
			}
		}
		TArray<double> MaxWidth, MaxLeft, ColX;
		MaxWidth.Init(0.0, MaxCol + 1);
		MaxLeft.Init(0.0, MaxCol + 1);
		ColX.Init(0.0, MaxCol + 1);
		for (int32 i = 0; i < Layout.Nodes.Num(); ++i)
		{
			if (Layout.Nodes[i].bExec && Layout.Nodes[i].Lane == Lane)
			{
				const int32 Col = Layout.Nodes[i].Col;
				MaxWidth[Col] = FMath::Max(MaxWidth[Col], Layout.Nodes[i].Size.X);
				MaxLeft[Col] = FMath::Max(MaxLeft[Col], Layout.LeftExtent(i));
			}
		}
		ColX[0] = MaxLeft[0];
		for (int32 Col = 1; Col <= MaxCol; ++Col)
		{
			ColX[Col] = ColX[Col - 1] + MaxWidth[Col - 1] + FGraphLayout::ColGap + MaxLeft[Col];
		}
		for (int32 i = 0; i < Layout.Nodes.Num(); ++i)
		{
			if (Layout.Nodes[i].bExec && Layout.Nodes[i].Lane == Lane)
			{
				Layout.AssignX(i, ColX[Layout.Nodes[i].Col]);
			}
		}
	}

	// 5. Long backward wires (target left of source, same lane): routed through two reroutes in a gutter under the lane.
	struct FBack
	{
		UEdGraphPin* Out;
		UEdGraphPin* In;
		int32 Lane;
	};
	TArray<FBack> Backs;
	for (int32 i = 0; i < Layout.Nodes.Num(); ++i)
	{
		const FLayoutNode& Source = Layout.Nodes[i];
		if (Source.Lane == INDEX_NONE || Source.Node->IsA<UK2Node_Knot>())
		{
			continue;
		}
		for (UEdGraphPin* Pin : Source.Node->Pins)
		{
			if (!Pin || Pin->Direction != EGPD_Output)
			{
				continue;
			}
			for (UEdGraphPin* Linked : Pin->LinkedTo)
			{
				const int32* Found = Layout.Index.Find(Linked->GetOwningNode());
				if (!Found || *Found == i)
				{
					continue;
				}
				const FLayoutNode& Target = Layout.Nodes[*Found];
				if (Target.Lane == Source.Lane && !Target.Node->IsA<UK2Node_Knot>() && Target.X < Source.X + Source.Size.X + 20.0)
				{
					Backs.Add({ Pin, Linked, Source.Lane });
				}
			}
		}
	}
	TArray<int32> LaneRows;
	LaneRows.Init(0, LaneCount);
	TMap<UEdGraphPin*, int32> RowOf;
	for (const FBack& Back : Backs)
	{
		if (!RowOf.Contains(Back.Out))
		{
			RowOf.Add(Back.Out, LaneRows[Back.Lane]++);
		}
	}

	// 6. Lane tops, then write the node positions.
	TArray<double> LaneTop;
	double Top = OriginY;
	for (int32 Lane = 0; Lane < LaneCount; ++Lane)
	{
		LaneTop.Add(Top);
		Top += Layout.LaneBottom[Lane] + (LaneRows[Lane] > 0 ? 30.0 + LaneRows[Lane] * FGraphLayout::GutterRow : 0.0) + FGraphLayout::LaneGap;
	}
	for (FLayoutNode& N : Layout.Nodes)
	{
		if (N.Lane != INDEX_NONE)
		{
			N.Node->NodePosX = FGraphLayout::Snap(OriginX + N.X);
			N.Node->NodePosY = FGraphLayout::Snap(LaneTop[N.Lane] + N.Y);
		}
	}

	// Orphans (not wired to any entry node): a shelf under the last lane.
	int32 Orphans = 0;
	double ShelfX = OriginX, ShelfRowHeight = 0.0;
	for (FLayoutNode& N : Layout.Nodes)
	{
		if (N.Lane != INDEX_NONE)
		{
			continue;
		}
		if (ShelfX > OriginX && ShelfX + N.Size.X > OriginX + 1800.0)
		{
			ShelfX = OriginX;
			Top += ShelfRowHeight + FGraphLayout::RowGap;
			ShelfRowHeight = 0.0;
		}
		N.Node->NodePosX = FGraphLayout::Snap(ShelfX);
		N.Node->NodePosY = FGraphLayout::Snap(Top);
		ShelfX += N.Size.X + FGraphLayout::ColGap;
		ShelfRowHeight = FMath::Max(ShelfRowHeight, N.Size.Y);
		++Orphans;
	}

	// 7. Reroutes for the backward wires. One knot beside the source output (shared by its backward wires), one before each target.
	int32 Reroutes = 0, Failed = 0;
	TMap<UEdGraphPin*, UK2Node_Knot*> FirstKnot;
	for (const FBack& Back : Backs)
	{
		const UEdGraphNode* SourceNode = Back.Out->GetOwningNode();
		const UEdGraphNode* TargetNode = Back.In->GetOwningNode();
		const int32 GutterY = FGraphLayout::Snap(LaneTop[Back.Lane] + Layout.LaneBottom[Back.Lane] + 30.0 + RowOf[Back.Out] * FGraphLayout::GutterRow);
		const int32 AX = SourceNode->NodePosX + FMath::RoundToInt(EstimateSize(SourceNode).X) + 50;
		const int32 BX = TargetNode->NodePosX - 70;

		UK2Node_Knot* A = FirstKnot.FindRef(Back.Out);
		if (!A)
		{
			A = SpliceKnot(Graph, Back.Out, Back.In, AX, GutterY, Report);
			if (!A)
			{
				++Failed;
				continue;
			}
			A->NodeComment = AutoKnotTag;
			FirstKnot.Add(Back.Out, A);
			++Reroutes;
		}
		else
		{
			Back.Out->BreakLinkTo(Back.In);
		}
		UK2Node_Knot* B = SpliceKnot(Graph, A->GetOutputPin(), Back.In, BX, GutterY, Report);
		if (B)
		{
			B->NodeComment = AutoKnotTag;
			++Reroutes;
		}
		else
		{
			++Failed;
			Link(Back.Out, Back.In, Report); // the wire must survive
		}
	}

	// 8. Comment boxes: re-fit around the nodes they covered before.
	int32 Refit = 0;
	for (const TPair<UEdGraphNode_Comment*, TArray<UEdGraphNode*>>& Entry : Comments)
	{
		if (Entry.Value.Num() == 0)
		{
			continue;
		}
		FBox2D Content(ForceInit);
		for (const UEdGraphNode* Member : Entry.Value)
		{
			Content += NodeRect(Member);
		}
		const FBox2D Box = PaddedBox(Content, 40);
		Entry.Key->NodePosX = FMath::RoundToInt(Box.Min.X);
		Entry.Key->NodePosY = FMath::RoundToInt(Box.Min.Y);
		Entry.Key->NodeWidth = FMath::RoundToInt(Box.GetSize().X);
		Entry.Key->NodeHeight = FMath::RoundToInt(Box.GetSize().Y);
		++Refit;
	}

	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Report + FString::Printf(TEXT("%s: laid out %d node(s) in %d lane(s); %d reroute(s) added (%d old auto-reroute(s) cleared%s); %d comment(s) re-fitted; %d orphan(s)\n"),
		*Label, Layout.Nodes.Num(), LaneCount, Reroutes, Cleared, Failed > 0 ? *FString::Printf(TEXT(", %d wire(s) could not be rerouted"), Failed) : TEXT(""), Refit, Orphans);
}
#endif // WITH_EDITOR

FString UBlueprintEditTools::AddReroute(const FString& BlueprintPath, FName GraphName, const FString& FromRef, const FString& FromPin,
	const FString& ToRef, const FString& ToPin, int32 X, int32 Y, bool bAutoPlace)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* From;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, FromRef, Blueprint, Graph, From, Report))
	{
		return Report;
	}
	UEdGraphNode* To = Resolve(Graph, ToRef);
	UEdGraphPin* Out = ResolvePin(From, EGPD_Output, FromPin);
	UEdGraphPin* In = To ? ResolvePin(To, EGPD_Input, ToPin) : nullptr;
	if (!To || !Out || !In)
	{
		return FString::Printf(TEXT("ERROR: need an output pin '%s' on %s and an input pin '%s' on %s\n"), *FromPin, *FromRef, *ToPin, *ToRef);
	}

	// Auto place: halfway between the two nodes.
	if (bAutoPlace)
	{
		X = (From->NodePosX + FMath::RoundToInt(BlueprintGraphMetrics::EstimateSize(From).X) + To->NodePosX) / 2 - 8;
		Y = (From->NodePosY + To->NodePosY) / 2 + 40;
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Add Reroute"));
	UK2Node_Knot* Knot = SpliceKnot(Graph, Out, In, X, Y, Report);
	if (!Knot)
	{
		Edit.Cancel();
		return Report;
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("OK %s\n"), *Knot->NodeGuid.ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::SetNodeComment(const FString& BlueprintPath, FName GraphName, const FString& Ref, const FString& Text, bool bShowBubble)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	UEdGraphNode* Node;
	FString Report;
	if (!OpenNode(BlueprintPath, GraphName, Ref, Blueprint, Graph, Node, Report))
	{
		return Report;
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Set Node Comment"));
	Node->NodeComment = Text;
	Node->bCommentBubbleVisible = bShowBubble && !Text.IsEmpty();
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("comment set on %s\n"), *Title(Node));
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::WrapInComment(const FString& BlueprintPath, FName GraphName, const TArray<FString>& NodeRefs, const FString& Text,
	const FString& Purpose, int32 Padding)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	FString Report;
	if (!Open(BlueprintPath, GraphName, Blueprint, Graph, Report))
	{
		return Report;
	}
	FLinearColor Color;
	if (!BlueprintGraphMetrics::PurposeToColor(Purpose, Color))
	{
		TArray<FString> Names;
		for (const BlueprintGraphMetrics::FPurpose& Entry : BlueprintGraphMetrics::Purposes())
		{
			Names.Add(Entry.Name);
		}
		return FString::Printf(TEXT("ERROR: unknown purpose '%s' (use %s)\n"), *Purpose, *FString::Join(Names, TEXT("/")));
	}
	FBox2D Content(ForceInit);
	for (const FString& Ref : NodeRefs)
	{
		const UEdGraphNode* Node = Resolve(Graph, Ref);
		if (!Node)
		{
			return FString::Printf(TEXT("ERROR: %s has no node %s\n"), *Graph->GetName(), *Ref);
		}
		Content += BlueprintGraphMetrics::NodeRect(Node);
	}
	if (!Content.bIsValid)
	{
		return TEXT("ERROR: no nodes given\n");
	}

	FToolEdit Edit(Blueprint, Graph, TEXT("Wrap In Comment"));
	const UEdGraphNode_Comment* Comment = MakeComment(Graph, Text, Color, PaddedBox(Content, Padding));
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return FString::Printf(TEXT("OK %s\n"), *Comment->NodeGuid.ToString());
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::AutoLayout(const FString& BlueprintPath, FName GraphName)
{
#if WITH_EDITOR
	using namespace BlueprintEditTools;
	UBlueprint* Blueprint;
	UEdGraph* Graph;
	FString Report;
	if (!Open(BlueprintPath, GraphName, Blueprint, Graph, Report))
	{
		return Report;
	}
	// Exactly the K2 schema: AnimGraphs and state machines use subclasses and wire differently.
	if (!Graph->GetSchema() || Graph->GetSchema()->GetClass() != UEdGraphSchema_K2::StaticClass())
	{
		return FString::Printf(TEXT("ERROR: %s/%s is not an event/function/macro graph (AnimGraph and state machines are not laid out)\n"),
			*Blueprint->GetName(), *Graph->GetName());
	}
	FToolEdit Edit(Blueprint, Graph, TEXT("Auto Layout"));
	return BlueprintEditTools_RunAutoLayout(Blueprint, Graph);
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintEditTools::RefreshGraph(const FString& BlueprintPath)
{
#if WITH_EDITOR
	FString Report;
	UBlueprint* Blueprint = BlueprintEditTools::Load(BlueprintPath, Report);
	if (!Blueprint)
	{
		return Report;
	}
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		Graph->NotifyGraphChanged();
	}
	// An open Blueprint editor redraws its tabs and details too.
	bool bOpen = false;
	if (GEditor)
	{
		if (UAssetEditorSubsystem* Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
		{
			if (FBlueprintEditor* Editor = static_cast<FBlueprintEditor*>(Editors->FindEditorForAsset(Blueprint, false)))
			{
				Editor->RefreshEditors();
				bOpen = true;
			}
		}
	}
	return FString::Printf(TEXT("%s: refreshed %d graph(s), editor tab %s\n"), *Blueprint->GetName(), Graphs.Num(), bOpen ? TEXT("open") : TEXT("not open"));
#else
	return TEXT("ERROR: editor only\n");
#endif
}
