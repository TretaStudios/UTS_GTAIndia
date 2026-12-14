#pragma once

// Shared by BlueprintEditTools.cpp (layout, comment wrapping) and BlueprintTextExport.cpp (comment members).
// Editor-only, header-only helpers: estimated node sizes, comment membership and the purpose -> colour table.
// Node sizes are ESTIMATES: the real size only exists in the Slate widget, which a headless run doesn't have.

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphNode_Comment.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_Knot.h"

namespace BlueprintGraphMetrics
{
	/** Comment colours by purpose (see Docs/BlueprintTools/CommentColours.md). */
	struct FPurpose
	{
		const TCHAR* Name;
		FLinearColor Color;
	};

	inline const TArray<FPurpose>& Purposes()
	{
		static const TArray<FPurpose> Table = {
			{ TEXT("Input"),  FLinearColor(0.15f, 0.65f, 0.25f, 1.f) }, // green
			{ TEXT("Logic"),  FLinearColor(0.20f, 0.45f, 0.90f, 1.f) }, // blue
			{ TEXT("Tuning"), FLinearColor(1.00f, 0.55f, 0.10f, 1.f) }, // orange
			{ TEXT("Debug"),  FLinearColor(0.90f, 0.15f, 0.15f, 1.f) }, // red
			{ TEXT("Data"),   FLinearColor(0.60f, 0.30f, 0.85f, 1.f) }, // purple
			{ TEXT("Misc"),   FLinearColor(0.50f, 0.50f, 0.50f, 1.f) }, // grey
		};
		return Table;
	}

	inline bool PurposeToColor(const FString& Purpose, FLinearColor& OutColor)
	{
		for (const FPurpose& Entry : Purposes())
		{
			if (Purpose.Equals(Entry.Name, ESearchCase::IgnoreCase))
			{
				OutColor = Entry.Color;
				return true;
			}
		}
		return false;
	}

	/** The purpose whose colour is closest to Color (within a small tolerance), or an empty string for a custom colour. */
	inline FString ColorToPurpose(const FLinearColor& Color)
	{
		for (const FPurpose& Entry : Purposes())
		{
			if (FMath::Abs(Entry.Color.R - Color.R) + FMath::Abs(Entry.Color.G - Color.G) + FMath::Abs(Entry.Color.B - Color.B) < 0.06f)
			{
				return Entry.Name;
			}
		}
		return FString();
	}

	inline FVector2D EstimateSize(const UEdGraphNode* Node)
	{
		if (const UEdGraphNode_Comment* Comment = Cast<UEdGraphNode_Comment>(Node))
		{
			return FVector2D(Comment->NodeWidth, Comment->NodeHeight);
		}
		if (Node->IsA<UK2Node_Knot>())
		{
			return FVector2D(48.0, 24.0);
		}

		int32 Inputs = 0, Outputs = 0, InLabel = 0, OutLabel = 0;
		for (const UEdGraphPin* Pin : Node->Pins)
		{
			if (!Pin || Pin->bHidden || (Pin->bAdvancedView && Node->AdvancedPinDisplay != ENodeAdvancedPins::Shown))
			{
				continue;
			}
			const int32 Len = Pin->GetDisplayName().ToString().Len();
			if (Pin->Direction == EGPD_Input)
			{
				++Inputs;
				// An unconnected data input shows an inline value box.
				const bool bBox = Pin->LinkedTo.Num() == 0 && Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Exec;
				InLabel = FMath::Max(InLabel, Len + (bBox ? 10 : 0));
			}
			else
			{
				++Outputs;
				OutLabel = FMath::Max(OutLabel, Len);
			}
		}

		TArray<FString> Lines;
		Node->GetNodeTitle(ENodeTitleType::FullTitle).ToString().ParseIntoArrayLines(Lines);
		int32 TitleLen = 0;
		for (const FString& Line : Lines)
		{
			TitleLen = FMath::Max(TitleLen, Line.Len());
		}
		const double Width = FMath::Clamp(FMath::Max(TitleLen * 9.0 + 50.0, (InLabel + OutLabel) * 7.5 + 60.0) * 1.1, 160.0, 520.0);
		const double Height = 30.0 + 14.0 * FMath::Max(Lines.Num(), 1) + 26.0 * FMath::Max(Inputs, Outputs);
		return FVector2D(Width, Height);
	}

	inline FBox2D NodeRect(const UEdGraphNode* Node)
	{
		const FVector2D Size = EstimateSize(Node);
		const FVector2D Min(Node->NodePosX, Node->NodePosY);
		return FBox2D(Min, Min + Size);
	}

	/** Nodes (not comments) whose centre lies inside the comment box. Comment membership isn't stored, only geometry. */
	inline TArray<UEdGraphNode*> CommentMembers(const UEdGraph* Graph, const UEdGraphNode_Comment* Comment)
	{
		const FBox2D Box(FVector2D(Comment->NodePosX, Comment->NodePosY),
			FVector2D(Comment->NodePosX + Comment->NodeWidth, Comment->NodePosY + Comment->NodeHeight));
		TArray<UEdGraphNode*> Members;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (Node && !Node->IsA<UEdGraphNode_Comment>() && Box.IsInside(NodeRect(Node).GetCenter()))
			{
				Members.Add(Node);
			}
		}
		return Members;
	}
}
#endif // WITH_EDITOR
