#include "BlueprintTextExport.h"
#include "BlueprintGraphMetrics.h"

#if WITH_EDITOR
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Engine/InheritableComponentHandler.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "HAL/FileManager.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CreateDelegate.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace BlueprintTextExport
{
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

	/** One line per node plus indented pin lines; node ids (N0, N1...) are local to the graph. */
	FString DescribeGraph(const UEdGraph* Graph)
	{
		TMap<const UEdGraphNode*, int32> Ids;
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (Node)
			{
				Ids.Add(Node, Ids.Num());
			}
		}

		auto LinkName = [&Ids](const UEdGraphPin* Linked)
		{
			const int32* Id = Ids.Find(Linked->GetOwningNode());
			return FString::Printf(TEXT("N%d.%s"), Id ? *Id : -1, *Linked->GetDisplayName().ToString());
		};

		FString Out;
		for (const UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node)
			{
				continue;
			}

			// "Create Event" titles don't say which function they bind, so add it.
			FString Extra;
			if (const UK2Node_CreateDelegate* CreateDelegate = Cast<UK2Node_CreateDelegate>(Node))
			{
				Extra = FString::Printf(TEXT("  fn=%s"), *CreateDelegate->GetFunctionName().ToString());
			}

			// Reroutes read "~knot"; every node line ends with its graph position "@x,y".
			const FString NodeTitle = Node->IsA<UK2Node_Knot>() ? FString(TEXT("~knot"))
				: Node->GetNodeTitle(ENodeTitleType::ListView).ToString().Replace(TEXT("\n"), TEXT(" / "));
			Out += FString::Printf(TEXT("[N%d] %s  (%s)%s @%d,%d\n"), Ids[Node], *NodeTitle, *Node->GetClass()->GetName(), *Extra,
				Node->NodePosX, Node->NodePosY);
			if (!Node->NodeComment.IsEmpty())
			{
				Out += FString::Printf(TEXT("    // %s\n"), *Node->NodeComment.Replace(TEXT("\n"), TEXT(" ")));
			}
			if (const UEdGraphNode_Comment* Comment = Cast<UEdGraphNode_Comment>(Node))
			{
				// Comment boxes: size, colour (and the purpose that colour stands for), and the nodes inside the box.
				TArray<FString> Members;
				for (const UEdGraphNode* Member : BlueprintGraphMetrics::CommentMembers(Graph, Comment))
				{
					Members.Add(FString::Printf(TEXT("N%d"), Ids[Member]));
				}
				const FString Purpose = BlueprintGraphMetrics::ColorToPurpose(Comment->CommentColor);
				Out += FString::Printf(TEXT("    box w=%d h=%d color=#%s%s members=%s\n"), Comment->NodeWidth, Comment->NodeHeight,
					*Comment->CommentColor.ToFColor(true).ToHex().Left(6), Purpose.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" purpose=%s"), *Purpose),
					*FString::Join(Members, TEXT(",")));
			}

			for (const UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin || (Pin->bHidden && Pin->LinkedTo.Num() == 0))
				{
					continue;
				}

				const FString PinName = Pin->GetDisplayName().ToString();
				if (Pin->LinkedTo.Num() > 0)
				{
					TArray<FString> Links;
					for (const UEdGraphPin* Linked : Pin->LinkedTo)
					{
						Links.Add(LinkName(Linked));
					}
					Out += FString::Printf(TEXT("    %s %s %s %s\n"), Pin->Direction == EGPD_Input ? TEXT("in ") : TEXT("out"),
						*PinName, Pin->Direction == EGPD_Input ? TEXT("<-") : TEXT("->"), *FString::Join(Links, TEXT(", ")));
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

	/** File name for a graph, unique within its Blueprint folder: two graphs can share a name (for example a
	 *  collapsed graph inside another function), so a repeat gets its outer graph's name and then a number. */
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
}
#endif // WITH_EDITOR

FString UBlueprintTextExport::ExportBlueprintGraphs(const TArray<FString>& BlueprintPaths, const FString& OutputDir)
{
#if WITH_EDITOR
	using namespace BlueprintTextExport;

	FString Report;
	for (const FString& Path : BlueprintPaths)
	{
		const UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr, *Path);
		if (!Blueprint)
		{
			Report += FString::Printf(TEXT("ERROR: could not load %s\n"), *Path);
			continue;
		}

		const FString Folder = FPaths::Combine(OutputDir, SafeFileName(Blueprint->GetName()));
		IFileManager::Get().MakeDirectory(*Folder, true);

		TArray<UEdGraph*> Graphs;
		Blueprint->GetAllGraphs(Graphs);
		TSet<FString> UsedNames;
		for (const UEdGraph* Graph : Graphs)
		{
			const FString File = FPaths::Combine(Folder, UniqueGraphFileName(Graph, UsedNames) + TEXT(".txt"));
			FFileHelper::SaveStringToFile(DescribeGraph(Graph), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		Report += FString::Printf(TEXT("%s: %d graphs\n"), *Blueprint->GetName(), Graphs.Num());
	}
	return Report;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintTextExport::DumpComponentOverrides(const TArray<FString>& BlueprintPaths, const FString& ComponentClassPath)
{
#if WITH_EDITOR
	const UClass* ComponentClass = LoadObject<UClass>(nullptr, *ComponentClassPath);
	if (!ComponentClass)
	{
		return FString::Printf(TEXT("ERROR: could not load class %s\n"), *ComponentClassPath);
	}

	FString Report;
	for (const FString& Path : BlueprintPaths)
	{
		const UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr, *Path);
		if (!Blueprint)
		{
			Report += FString::Printf(TEXT("ERROR: could not load %s\n"), *Path);
			continue;
		}

		TArray<UActorComponent*> Templates;
		if (Blueprint->SimpleConstructionScript)
		{
			for (const USCS_Node* Node : Blueprint->SimpleConstructionScript->GetAllNodes())
			{
				if (Node && Node->ComponentTemplate)
				{
					Templates.Add(Node->ComponentTemplate);
				}
			}
		}
		if (const UInheritableComponentHandler* Handler = const_cast<UBlueprint*>(Blueprint)->GetInheritableComponentHandler(false))
		{
			Handler->GetAllTemplates(Templates);
		}

		Report += FString::Printf(TEXT("== %s\n"), *Blueprint->GetName());
		for (const UActorComponent* Template : Templates)
		{
			if (!Template || !Template->IsA(ComponentClass))
			{
				continue;
			}

			const UObject* Defaults = Template->GetClass()->GetDefaultObject();
			for (TFieldIterator<FProperty> It(Template->GetClass()); It; ++It)
			{
				const FProperty* Property = *It;
				if (Property->GetOwnerClass()->HasAnyClassFlags(CLASS_Native) || Property->Identical_InContainer(Template, Defaults))
				{
					continue;
				}

				FString Value;
				Property->ExportTextItem_Direct(Value, Property->ContainerPtrToValuePtr<void>(Template), nullptr, nullptr, PPF_None);
				if (Value.Len() > 300)
				{
					Value = Value.Left(300) + TEXT("...");
				}
				Report += FString::Printf(TEXT("   %s.%s = %s\n"), *Template->GetName(), *Property->GetName(), *Value);
			}
		}
	}
	return Report;
#else
	return TEXT("ERROR: editor only\n");
#endif
}

FString UBlueprintTextExport::DumpBlueprintSummary(const TArray<FString>& BlueprintPaths)
{
#if WITH_EDITOR
	FString Out;
	for (const FString& Path : BlueprintPaths)
	{
		const UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr, *Path);
		if (!Blueprint)
		{
			Out += FString::Printf(TEXT("ERROR\t%s\n"), *Path);
			continue;
		}

		TArray<FString> Interfaces;
		for (const FBPInterfaceDescription& Interface : Blueprint->ImplementedInterfaces)
		{
			Interfaces.Add(GetNameSafe(Interface.Interface.Get()));
		}
		Out += FString::Printf(TEXT("BP\t%s\t%s\t%s\t%s\n"), *Path, *Blueprint->GetClass()->GetName(),
			*GetNameSafe(Blueprint->ParentClass.Get()), *FString::Join(Interfaces, TEXT(";")));

		for (const FBPVariableDescription& Variable : Blueprint->NewVariables)
		{
			Out += FString::Printf(TEXT("VAR\t%s\t%s\t%s\n"), *Variable.VarName.ToString(),
				*UEdGraphSchema_K2::TypeToText(Variable.VarType).ToString(),
				FBlueprintEditorUtils::IsVariableUsed(Blueprint, Variable.VarName) ? TEXT("used") : TEXT("UNUSED"));
		}

		TArray<UEdGraph*> Graphs;
		Blueprint->GetAllGraphs(Graphs);
		for (const UEdGraph* Graph : Graphs)
		{
			Out += FString::Printf(TEXT("GRAPH\t%s\t%d\n"), *Graph->GetName(), Graph->Nodes.Num());
		}
	}
	return Out;
#else
	return TEXT("ERROR: editor only\n");
#endif
}
FString UBlueprintTextExport::ExportLevelScriptGraphs(const TArray<FString>& MapPaths, const FString& OutputDir)
{
#if WITH_EDITOR
	using namespace BlueprintTextExport;

	FString Report;
	for (const FString& Path : MapPaths)
	{
		const UWorld* World = LoadObject<UWorld>(nullptr, *Path);
		if (!World || !World->PersistentLevel)
		{
			Report += FString::Printf(TEXT("ERROR\t%s\n"), *Path);
			continue;
		}

		// bDontCreate: never add a level Blueprint to a map that has none.
		ULevelScriptBlueprint* LevelBlueprint = World->PersistentLevel->GetLevelScriptBlueprint(true);
		if (!LevelBlueprint)
		{
			Report += FString::Printf(TEXT("NOLEVELBP\t%s\n"), *Path);
			continue;
		}

		const FString Folder = FPaths::Combine(OutputDir, SafeFileName(World->GetName()));
		IFileManager::Get().MakeDirectory(*Folder, true);

		TArray<UEdGraph*> Graphs;
		LevelBlueprint->GetAllGraphs(Graphs);
		int32 Nodes = 0;
		TSet<FString> UsedNames;
		for (const UEdGraph* Graph : Graphs)
		{
			Nodes += Graph->Nodes.Num();
			FFileHelper::SaveStringToFile(DescribeGraph(Graph), *FPaths::Combine(Folder, UniqueGraphFileName(Graph, UsedNames) + TEXT(".txt")),
				FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		Report += FString::Printf(TEXT("%s\t%d\t%d\n"), *Path, Graphs.Num(), Nodes);
	}
	return Report;
#else
	return TEXT("ERROR: editor only\n");
#endif
}
FString UBlueprintTextExport::ExportObjectText(const FString& ObjectPath)
{
	const UObject* Object = LoadObject<UObject>(nullptr, *ObjectPath);
	if (!Object)
	{
		return TEXT("ERROR: not found ") + ObjectPath;
	}
	FString Out;
	for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
	{
		FString Value;
		It->ExportText_InContainer(0, Value, Object, Object, nullptr, PPF_None);
		Out += FString::Printf(TEXT("%s = %s\n"), *It->GetName(), *Value);
	}
	return Out;
}

FString UBlueprintTextExport::DescribeClass(const FString& ClassPath, bool bIncludeSuper)
{
	UClass* Class = LoadObject<UClass>(nullptr, *ClassPath);
	if (!Class)
	{
		return FString::Printf(TEXT("ERROR: class %s not found\n"), *ClassPath);
	}
	const EFieldIteratorFlags::SuperClassFlags Super = bIncludeSuper ? EFieldIteratorFlags::IncludeSuper : EFieldIteratorFlags::ExcludeSuper;
	FString Out = FString::Printf(TEXT("CLASS %s : %s\n"), *Class->GetPathName(), *GetNameSafe(Class->GetSuperClass()));
	for (const FImplementedInterface& Interface : Class->Interfaces)
	{
		Out += FString::Printf(TEXT("INTERFACE %s\n"), *GetPathNameSafe(Interface.Class));
	}
	for (TFieldIterator<UFunction> It(Class, Super); It; ++It)
	{
		const UFunction* Function = *It;
		if (Function->GetName().StartsWith(TEXT("ExecuteUbergraph")))
		{
			continue;
		}
		TArray<FString> Params;
		for (TFieldIterator<FProperty> P(Function); P && P->HasAnyPropertyFlags(CPF_Parm); ++P)
		{
			const bool bOut = P->HasAnyPropertyFlags(CPF_ReturnParm) || (P->HasAnyPropertyFlags(CPF_OutParm) && !P->HasAnyPropertyFlags(CPF_ReferenceParm));
			Params.Add(FString::Printf(TEXT("%s%s %s"), bOut ? TEXT("out ") : TEXT(""), *P->GetCPPType(), *P->GetName()));
		}
		Out += FString::Printf(TEXT("FUNC %s(%s)%s%s\n"), *Function->GetName(), *FString::Join(Params, TEXT(", ")),
			Function->HasAnyFunctionFlags(FUNC_BlueprintEvent) ? TEXT(" [event]") : TEXT(""),
			Function->HasAnyFunctionFlags(FUNC_BlueprintPure) ? TEXT(" [pure]") : TEXT(""));
	}
	const UObject* CDO = Class->GetDefaultObject();
	for (TFieldIterator<FProperty> It(Class, Super); It; ++It)
	{
		FString Value;
		It->ExportTextItem_Direct(Value, It->ContainerPtrToValuePtr<void>(CDO), nullptr, const_cast<UObject*>(CDO), PPF_None);
		Out += FString::Printf(TEXT("PROP %s %s%s = %s\n"), *It->GetCPPType(), *It->GetName(),
			It->HasAnyPropertyFlags(CPF_SaveGame) ? TEXT(" [SaveGame]") : TEXT(""), *Value.Left(160));
	}
	return Out;
}
