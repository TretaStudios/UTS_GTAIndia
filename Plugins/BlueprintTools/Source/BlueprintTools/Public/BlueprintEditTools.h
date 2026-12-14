#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BlueprintEditTools.generated.h"

class UAnimationAsset;
class UAnimMontage;
class UAnimSequenceBase;
class USkeleton;
class APlayerController;
class USkeletalMesh;

/**
 * Editor-only Blueprint edits, called from Python for scripted cleanups and fixes.
 *
 * Nodes are found by graph name and node title (as shown in the editor). Functions that edit
 * graphs don't save; call CompileAndSave afterwards, which refuses to save on compile errors.
 * Every function returns a one-line report; lines starting with "ERROR" mean nothing was changed.
 * Graph edits are undoable (one transaction each) and redraw an open Blueprint tab.
 */
UCLASS()
class BLUEPRINTTOOLS_API UBlueprintEditTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Removes a Blueprint function and every node in that Blueprint that calls it, then compiles and saves. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveFunctionAndCalls(const FString& BlueprintPath, FName FunctionName);

	/** Removes a member variable if no graph still uses it, then compiles and saves. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveUnusedVariable(const FString& BlueprintPath, FName VariableName);

	/** Compiles; saves only if the compile has no errors. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString CompileAndSave(const FString& BlueprintPath);

	/** PIE bots: the behaviour tree's active tasks and debug state of an AI controller (read-only). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString DescribeTree(class AAIController* Controller);

	/**
	 * Removes an impure node (exact title, must be unique in the graph) and reconnects execution
	 * around it. Pure nodes that only fed it are removed too.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString BypassNode(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle);

	/** Inserts a DoOnce between a node's first exec output and whatever it was connected to. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString InsertDoOnceAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle);

	/**
	 * Wraps a node in an Is Valid check on the object from SourceNodeTitle: runs it when valid,
	 * otherwise skips straight to whatever ran after it. Applies to every TargetNodeTitle node fed by SourceNodeTitle.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString GuardWithIsValid(const FString& BlueprintPath, FName GraphName, const FString& TargetNodeTitle, const FString& SourceNodeTitle);

	/** Inserts a call to one of the Blueprint's own functions/events right after a node. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString InsertCallAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, FName FunctionName);

	/**
	 * Inserts "Set <MemberVariable> = Value" on one of the Blueprint's component variables
	 * (e.g. BPC_Health.IsDead = true) right after a node. Value uses editor default-value text.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString InsertSetComponentVariableAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle,
		FName ComponentVariable, FName MemberVariable, const FString& Value);

	/**
	 * At the start of a function graph, calls the bool function PredicateFunction and, when it
	 * returns true, goes straight to the function's existing Return Node.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString EarlyReturnIf(const FString& BlueprintPath, FName FunctionGraphName, FName PredicateFunction);

	/** Sets an unconnected input pin's default value (editor default-value text, e.g. "true", "2", an asset path). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetPinDefault(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, const FString& PinName, const FString& Value);

	/** Feeds a node's int input pin from "LastIndex(<ArrayVariable>)", replacing a hard-coded value. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString LinkArrayLastIndex(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, const FString& PinName, FName ArrayVariable);

	/**
	 * Removes member variables in one compile, skipping any that are still used in this Blueprint or are risky to
	 * remove blind: instance-editable, expose-on-spawn, cinematic-exposed, replicated, or event dispatchers.
	 * Does not save; call CompileAndSave.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveUnusedVariables(const FString& BlueprintPath, const TArray<FName>& VariableNames);

	/**
	 * Removes nodes with no connections at all from event graphs and functions (not anim graphs). Keeps events,
	 * input events, function entry/return, tunnels, comments and collapsed graphs. Does not save.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveDeadNodes(const FString& BlueprintPath);
	/*
	 * Node-index variants: Index is the node's position in the graph, as printed by the text export ("[N12]").
	 * ExpectedTitle must match, so a stale index fails instead of editing the wrong node.
	 * A level Blueprint is addressed as "<map package path>:LevelScript", e.g. "/Game/Maps/Forest:LevelScript".
	 */

	/** Connects FromPin on one node to ToPin on another (exec, data or anim pose). Empty pin name = first non-exec pin. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString LinkPinsAt(const FString& BlueprintPath, FName GraphName, int32 FromIndex, const FString& FromTitle, const FString& FromPin,
		int32 ToIndex, const FString& ToTitle, const FString& ToPin);

	/** BypassNode for a node picked by index (when several nodes share a title). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString BypassNodeAt(const FString& BlueprintPath, FName GraphName, int32 Index, const FString& ExpectedTitle);

	/** Inserts "Unbind all Events from <Dispatcher>" (one of this Blueprint's event dispatchers) right after a node. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString InsertClearDispatcherAfter(const FString& BlueprintPath, FName GraphName, const FString& NodeTitle, FName Dispatcher);
	// Graph primitives for hand-planned edits. A node reference is "N12" (node 12 as numbered by the text export,
	// taken before any node is removed) or the GUID an Add function returned. Pins are found by name or display
	// name; an empty pin name is the node's exec pin. Positions are graph units.

	/**
	 * Adds a node and returns "OK <guid>" (one undo step). Spec forms:
	 * - "call:/Script/Module.Class:Function": a C++ function (async action factories become latent nodes)
	 * - "call:Name": this Blueprint's own function or custom event
	 * - "message:/Game/X/BPI_Y.BPI_Y_C:Function": interface message (e.g. a game instance call)
	 * - "get:Variable" / "set:Variable": self variable or component; "/Game/X/BP_Y.BP_Y_C:Variable" for another class's
	 * - "event:Name": new custom event (event graphs only)
	 * - "input:/Game/_Input/Actions/IA_X": Enhanced Input event; "inputvalue:/Game/_Input/Actions/IA_X": its current value
	 * - "bind:/Game/X/BP_Y.BP_Y_C:Dispatcher": Bind Event to a dispatcher
	 * - "boundevent:Variable:Dispatcher": event of a widget/component variable, e.g. "boundevent:Btn_Load:OnClicked"
	 * - "override:/Game/X/BPI_Y.BPI_Y_C:Event": implement an interface/parent event that has no outputs
	 * - "parent:Function": "Parent: Function" call inside an overridden event/function
	 * - "cast:/Script/Module.Class" or "cast:/Game/X/BP_Y.BP_Y_C": Cast To <Class> (a bare "/Game/X/BP_Y" works too)
	 * - "switch:<enum path>": switch on enum
	 * - "macro:ForEachLoop": standard macro ("macro:/Game/X/Lib.Lib:Name" for a project macro library)
	 * - "array:Array_RemoveItem": array function
	 * - "class:K2Node_IfThenElse": any node class without settings
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddNode(const FString& BlueprintPath, FName GraphName, const FString& Spec, int32 X, int32 Y);

	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString LinkNodes(const FString& BlueprintPath, FName GraphName, const FString& FromRef, const FString& FromPin, const FString& ToRef, const FString& ToPin);

	/** Breaks one link, or every link on FromPin when ToRef is empty. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString UnlinkNodes(const FString& BlueprintPath, FName GraphName, const FString& FromRef, const FString& FromPin, const FString& ToRef, const FString& ToPin);

	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetDefault(const FString& BlueprintPath, FName GraphName, const FString& Ref, const FString& PinName, const FString& Value);

	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString MoveNode(const FString& BlueprintPath, FName GraphName, const FString& Ref, int32 X, int32 Y);

	/** Sets a resizable node's size (comment boxes). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString ResizeNode(const FString& BlueprintPath, FName GraphName, const FString& Ref, int32 Width, int32 Height);

	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveNode(const FString& BlueprintPath, FName GraphName, const FString& Ref);

	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddComment(const FString& BlueprintPath, FName GraphName, const FString& Text, int32 X, int32 Y, int32 Width, int32 Height);

	// --- Live editing (undoable; every graph edit above and below is one Ctrl+Z step and redraws an open tab) ---

	/**
	 * Splices a reroute (K2Node_Knot) into the wire FromRef.FromPin -> ToRef.ToPin and returns "OK <guid>" of the knot.
	 * With bAutoPlace the knot sits halfway between the nodes, otherwise at (X, Y). If the pins weren't linked, the knot just links them.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddReroute(const FString& BlueprintPath, FName GraphName, const FString& FromRef, const FString& FromPin,
		const FString& ToRef, const FString& ToPin, int32 X = 0, int32 Y = 0, bool bAutoPlace = true);

	/** Sets (or clears, with empty text) a node's comment bubble. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetNodeComment(const FString& BlueprintPath, FName GraphName, const FString& Ref, const FString& Text, bool bShowBubble = true);

	/**
	 * Draws a comment box around the nodes (refs "N<i>" or GUIDs) and returns "OK <guid>". Colour follows Purpose:
	 * Input green, Logic blue, Tuning orange, Debug red, Data purple, Misc grey (see Docs/BlueprintTools/CommentColours.md).
	 * Node sizes are estimated, so use a generous Padding (default 40) if the box looks tight.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString WrapInComment(const FString& BlueprintPath, FName GraphName, const TArray<FString>& NodeRefs, const FString& Text,
		const FString& Purpose, int32 Padding = 40);

	/**
	 * Whole-graph layered layout of an event/function/macro graph (not AnimGraphs or state machines): every entry node gets
	 * a lane, exec flow runs left to right, pure nodes sit left of the node they feed, long backward wires get reroutes,
	 * comment boxes are re-fitted to the nodes they covered. Moves EVERYTHING, so snapshot an export first (bp.py does).
	 * One undo step.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AutoLayout(const FString& BlueprintPath, FName GraphName);

	/** Redraws every graph tab of the Blueprint if its editor is open (edits made by these tools don't mark it for recompile). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RefreshGraph(const FString& BlueprintPath);

	/** One line per node: index, title, x, y, width, height, guid (tab separated; read-only, for planning a layout). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString ListNodes(const FString& BlueprintPath, FName GraphName);

	/** Opens the Blueprint editor on that graph and centres the view on the node (open editor only; for layout checks). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString FocusNode(const FString& BlueprintPath, FName GraphName, const FString& Ref);

	/** Opens the Blueprint editor on that graph with the view's top-left corner at (X, Y) and the given zoom (1 = 1:1; open editor only). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString ViewGraph(const FString& BlueprintPath, FName GraphName, int32 X, int32 Y, float Zoom);

	/**
	 * Every on-screen Print String becomes a call to ReplacementFunction (a C++ function path such as
	 * "/Script/MyGame.MyLogComponent:DebugLog"), same wires; the printed string goes to its TextPin input. Compiles and saves.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString ReplacePrintStrings(const FString& BlueprintPath, const FString& ReplacementFunction, FName TextPin = "Text");

	/** For PIE menu bots: a key pressed and released through Slate like a real device: keyboard ("Down", "Enter",
	 * "Escape") or pad ("Gamepad_DPad_Down", "Gamepad_FaceButton_Bottom", "Gamepad_FaceButton_Right"). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static bool SlatePressKey(FName KeyName);

	/** For PIE menu bots: the pad's left stick pushed to (X, Y) and released (one navigation step). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static void SlateStick(float X, float Y);

	/** For PIE menu bots: the mouse moved by (DX, DY) pixels through Slate (switches CommonUI back to mouse). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static void SlateMoveMouse(float DX, float DY);

	/** For PIE menu bots: the focused widget as "WidgetClass.WidgetName", or the Slate type when it is no UMG widget. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SlateFocusedWidget();

	/** For PIE bots: sets a Blueprint bool variable on a live object (Python can't set instance-locked ones, e.g. IsStunned?). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static bool SetBoolVariable(UObject* Object, FName Name, bool bValue);

	/** For PIE bots: sets a Blueprint number variable (float, double or int) on a live object (e.g. an enemy's CurrentHealth). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static bool SetNumberVariable(UObject* Object, FName Name, double Value);

	/** For PIE bots: damage through the victim's own TakeDamage (UGameplayStatics::ApplyDamage); true when any damage was applied. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static bool DealDamage(AActor* Victim, AActor* Causer, float Amount);

	/** For PIE bots: spawns Class in WorldContext's world (Python can't spawn into PIE), with its AI controller. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static AActor* SpawnForBot(AActor* WorldContext, UClass* Class, FVector Location, FRotator Rotation);

	/** For PIE bots: a real key press / release (e.g. "W") into the player controller, as the viewport sends a keyboard key -
	 *  it goes through the input mapping contexts like a person's key. Release every key you press. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static bool PressKeyForBot(APlayerController* Controller, FName Key, bool bDown);

	/** Sets any property of an object (also ones Python can't see, e.g. behaviour tree task settings) from its text form, e.g. "(DefaultValue=0.4)"; marks its package dirty. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetObjectProperty(UObject* Object, FName Property, const FString& Value);

	/**
	 * The skeletal mesh editor's "Create Clothing Data from Section" + "Apply Clothing Data" on one section (LOD 0),
	 * with every vertex free to move MaxDistance cm (painted, as an artist would). For reproducing cloth problems in the
	 * disposable copy; the mesh is left unsaved. Returns a report.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddTestCloth(USkeletalMesh* Mesh, int32 SectionIndex, float MaxDistance);

	/** Points an animation that lost its skeleton (moved while the skeleton was missing) at Skeleton and saves it. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static bool SetAnimSkeleton(UAnimationAsset* Anim, USkeleton* Skeleton);

	/**
	 * Makes a duplicated montage (e.g. of the roll) play Anim from StartTime to EndTime instead; notifies past the end go
	 * and notify states end by StatesEndAt (0 = the montage's end).
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetMontageAnim(UAnimMontage* Montage, UAnimSequenceBase* Anim, float StartTime, float EndTime, float StatesEndAt = 0.f);

	/**
	 * Rebuilds the montage's slot tracks: one track per name in SlotNames, each playing Anim from StartTime to EndTime
	 * (EndTime < 0 = the anim's end). Tracks for other slots are removed (e.g. drop a 'Curves' track). Notifies keep their
	 * montage times (those past the new end go). Saves the montage; the report lists every notify and its time.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetMontageSlotTracks(UAnimMontage* Montage, UAnimSequenceBase* Anim, const TArray<FName>& SlotNames,
		float StartTime = 0.f, float EndTime = -1.f);

	/**
	 * Adds a widget of WidgetClassPath (e.g. "/Script/MyGame.MyWidget") named NewName to the panel ParentName
	 * of a Widget Blueprint (after the child named AfterChild, or last), then compiles and saves. With an unknown parent
	 * the report lists the Blueprint's panels.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddWidget(const FString& WidgetBlueprintPath, FName ParentName, const FString& WidgetClassPath, FName NewName, FName AfterChild);

	/** Sets the root widget of an EMPTY Widget Blueprint (e.g. "/Script/UMG.CanvasPanel"), then compiles and saves. Refuses if a root exists. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetRootWidget(const FString& WidgetBlueprintPath, const FString& WidgetClassPath, FName NewName);

	/**
	 * Sets a property of a designer widget from text. "Slot.<Prop>" targets its panel slot, e.g.
	 * "Slot.LayoutData" = "(Offsets=(Left=60,Top=-60,Right=280,Bottom=280),Anchors=(Minimum=(X=0,Y=1),Maximum=(X=0,Y=1)),Alignment=(X=0,Y=1))";
	 * "Text" = "INVTEXT(\"JUMP\")". Dotted paths step into structs. Does not save - finish with CompileAndSave.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetWidgetProperty(const FString& WidgetBlueprintPath, FName WidgetName, const FString& PropertyPath, const FString& Value);

	/** Compiles (no save) and returns the compiler's errors and warnings, one per line ("OK" when clean). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString CompileReport(const FString& BlueprintPath);

	/** Changes a Blueprint's parent class (C++ "/Script/Module.Class" or Blueprint "/Game/X/BP_Y.BP_Y_C"), refreshes nodes, compiles and saves if clean. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString ReparentBlueprint(const FString& BlueprintPath, const FString& NewParentClassPath);

	/** Adds an interface ("/Game/X/BPI_Y.BPI_Y_C" or "/Script/Module.Interface") to a Blueprint; its functions get empty graphs. Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddInterface(const FString& BlueprintPath, const FString& InterfaceClassPath);

	/** Removes an interface (and its function graphs) from a Blueprint. Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveInterface(const FString& BlueprintPath, const FString& InterfaceClassPath);

	/** Adds a component of ComponentClassPath named ComponentName to an actor Blueprint (root level). Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString AddComponent(const FString& BlueprintPath, const FString& ComponentClassPath, FName ComponentName);

	/** Removes a component this actor Blueprint added (its children move up). Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RemoveComponent(const FString& BlueprintPath, FName ComponentName);

	/** Creates a new Blueprint asset (package path like "/Game/X/BP_New") deriving from ParentClassPath, compiles and saves it. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString CreateBlueprint(const FString& NewBlueprintPath, const FString& ParentClassPath);

	/** Sets or clears a flag on a member variable: "SaveGame", "Transient", "InstanceEditable", "ExposeOnSpawn". Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetVariableFlag(const FString& BlueprintPath, FName VariableName, const FString& Flag, bool bValue);

	/** Sets a property on a component template of an actor Blueprint (SCS or inherited) from text, e.g. "(X=1,Y=2)". Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetComponentDefault(const FString& BlueprintPath, FName ComponentName, FName Property, const FString& Value);

	/** Sets a property on a Blueprint's class default object from text (e.g. a GameMode's PlayerControllerClass). Does not save. */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString SetClassDefault(const FString& BlueprintPath, FName Property, const FString& Value);

	/**
	 * Repairs a Blueprint broken by renamed or deleted functions, variables and components:
	 * 1. calls/messages to a function in FunctionRenames ("Old=New") are retargeted to the new name on the same class,
	 *    moving links from old pins to new ones by PinRenames ("OldPin=NewPin", names without spaces);
	 * 2. every node is refreshed and links on orphaned pins are dropped ("In use pin no longer exists");
	 * 3. up to MaxPasses times: compile, then bypass (impure) or remove (pure/event) every node that still has a compile error.
	 * Saves only if the final compile is clean (unless bSaveEvenIfErrors). Returns a report of every change.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Edit")
	static FString RepairBlueprint(const FString& BlueprintPath, const TArray<FString>& FunctionRenames, const TArray<FString>& PinRenames,
		int32 MaxPasses = 4, bool bSaveEvenIfErrors = false);
};
