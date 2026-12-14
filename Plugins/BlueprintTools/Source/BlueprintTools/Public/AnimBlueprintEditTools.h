#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AnimBlueprintEditTools.generated.h"

/**
 * Editor-only Animation Blueprint tools, called from Python as unreal.AnimBlueprintEditTools.*.
 *
 * Generic: nothing here knows about any game module, skeleton or plugin, so the class works in any UE 5.6+ project.
 * The existing UBlueprintEditTools works on exec (K2) graphs; this class adds what AnimGraphs need:
 * pose-link bypass, inner FAnimNode_* property edits, state machine state/transition removal and an AnimBP export.
 *
 * Conventions (same as UBlueprintEditTools):
 * - Every function returns a report; a line starting with "ERROR" means nothing was changed.
 * - Node refs are "N<index>" (the order used by the text export of that graph) or a node GUID.
 * - Graph names are the exported spellings, e.g. "AnimGraph", "Locomotion", "Grounded/(state) Idle". Use the export to find them.
 * - Edits mark the Blueprint dirty but do not save. Finish with UBlueprintEditTools::CompileAndSave (it refuses to save on errors).
 */
UCLASS()
class BLUEPRINTTOOLS_API UAnimBlueprintEditTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Writes <OutputDir>/<AnimBP>/_summary.txt (skeleton, parent, flags, slots, state machines, costly nodes, graphs)
	 * and one <Graph>.txt per graph (nodes with their non-default FAnimNode properties, pose and value links).
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString ExportAnimBlueprint(const FString& AnimBlueprintPath, const FString& OutputDir);

	/** One line per Slot node: "<graph>\tN<i>\t<slot name>". */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString ListSlotNames(const FString& AnimBlueprintPath);

	/**
	 * Removes a pose node from the chain: its linked source pose input is connected straight to every consumer of
	 * its pose output, then the node (and value nodes that only fed it) is removed.
	 * Fails without changes if the source and consumer pose spaces differ (local vs component).
	 * InputPinName picks which pose input becomes the pass-through (empty = the first linked pose input).
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString BypassPoseNode(const FString& AnimBlueprintPath, FName GraphName, const FString& NodeRef, const FString& InputPinName = TEXT(""));

	/**
	 * Sets a property of the node's inner FAnimNode_* struct, by dotted path ("Alpha", "AlphaBoolBlend.BlendInTime",
	 * "SlotName"), using UE text import ("0.0", "True", "(X=1,Y=0,Z=0)"). If the property is also an exposed pin,
	 * the pin default is set too; a pin linked to a variable is reported, since the link wins at runtime.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString SetAnimNodeProperty(const FString& AnimBlueprintPath, FName GraphName, const FString& NodeRef, const FString& PropertyPath, const FString& Value);

	/** Removes a state or conduit (by its display name) from a state machine graph, with every transition into or out of it. */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString RemoveState(const FString& AnimBlueprintPath, FName StateMachineGraph, const FString& StateName);

	/** Removes the transition(s) FromState -> ToState in a state machine graph. */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString RemoveTransition(const FString& AnimBlueprintPath, FName StateMachineGraph, const FString& FromState, const FString& ToState);

	/** Sets the AnimBP class settings "Use Multi Threaded Animation Update" and "Warn About Blueprint Usage". */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString SetAnimBlueprintFlags(const FString& AnimBlueprintPath, bool bUseMultiThreadedAnimationUpdate, bool bWarnAboutBlueprintUsage);

	/**
	 * Duplicates any asset (typically an AnimBP) to DestPackagePath ("/Game/Main/Anims/ABP_X") and saves it.
	 * Fails if the destination exists, so a re-run never overwrites edits.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString DuplicateAsset(const FString& SourceObjectPath, const FString& DestPackagePath);

	/**
	 * Turns a whole animation around the vertical axis by YawDegrees (e.g. +90: authored facing +X -> faces +Y like the
	 * UE4/ALS mannequin). Reads the keys from Source and writes them to Target (a duplicate of Source), so re-running is
	 * safe. Works with root motion ON or off:
	 *   - root: position turned, rotation turned "in place" (Q*R*Q^-1), so the root still starts unrotated and the
	 *     extracted root motion moves the capsule in the turned direction;
	 *   - every direct child of the root (pelvis, ik_foot_root, ik_hand_root...): turned by Q, so the VISIBLE pose turns
	 *     even when root lock pins the root to its ref pose (turning only the root does nothing with root motion on).
	 * Optionally switches root motion on (root lock = ref pose). Marks dirty; save with EditorAssetLibrary.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|AnimBlueprint")
	static FString RotateSequenceYaw(class UAnimSequence* Source, class UAnimSequence* Target, float YawDegrees, bool bEnableRootMotion);
};
