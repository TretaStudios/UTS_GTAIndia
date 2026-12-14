#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BlueprintTextExport.generated.h"

/**
 * Editor-only inspection tools, called from Python. They only read assets, never modify or save them.
 */
UCLASS()
class BLUEPRINTTOOLS_API UBlueprintTextExport : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Writes every graph of each Blueprint as a compact text listing (nodes, pin defaults, links):
	 * <OutputDir>/<BlueprintName>/<GraphName>.txt
	 * Each node line ends with "@x,y" (graph position); reroutes read "~knot"; comment boxes add a
	 * "box w= h= color=#RRGGBB [purpose=...] members=N1,N2" line (members = nodes inside the box).
	 * @return report; lines starting with "ERROR" are Blueprints that failed to load
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Export")
	static FString ExportBlueprintGraphs(const TArray<FString>& BlueprintPaths, const FString& OutputDir);

	/**
	 * Same listing as ExportBlueprintGraphs, for the level Blueprint of each map
	 * (map object paths like /Game/Maps/Forest.Forest): <OutputDir>/<MapName>/<GraphName>.txt
	 * @return one line per map: "<map>\t<graphs>\t<nodes>", or "ERROR..." / "NOLEVELBP..."
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Export")
	static FString ExportLevelScriptGraphs(const TArray<FString>& MapPaths, const FString& OutputDir);

	/**
	 * One tab-separated block per Blueprint, for the project scan:
	 *   BP <path> <blueprint type> <parent class> <interfaces ;-separated>
	 *   VAR <name> <type> <used|UNUSED>
	 *   GRAPH <name> <node count>
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Export")
	static FString DumpBlueprintSummary(const TArray<FString>& BlueprintPaths);

	/**
	 * Lists, for each Blueprint, the variables its components of ComponentClassPath set to something
	 * other than the component class default (i.e. per-Blueprint overrides).
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Export")
	static FString DumpComponentOverrides(const TArray<FString>& BlueprintPaths, const FString& ComponentClassPath);

	/** Read-only: every property of an asset as text (e.g. a contextual anim scene's sections, tracks and warp points). */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Export")
	static FString ExportObjectText(const FString& ObjectPath);

	/**
	 * Read-only reflection dump of a class ("/Script/Module.Class" or "/Game/X/BP_Y.BP_Y_C"): parent, interfaces,
	 * functions/events with parameters, and properties with flags and class-default values. bIncludeSuper adds inherited members.
	 */
	UFUNCTION(BlueprintCallable, Category = "Tools|Blueprint Export")
	static FString DescribeClass(const FString& ClassPath, bool bIncludeSuper = false);
};
