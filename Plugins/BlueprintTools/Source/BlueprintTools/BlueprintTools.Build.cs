using UnrealBuildTool;

public class BlueprintTools : ModuleRules
{
	public BlueprintTools(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"ApplicationCore",
			"Slate",
			"SlateCore",
			"UMG",
			"AIModule",
			"EnhancedInput",
			"InputBlueprintNodes",
			"UnrealEd",
			"AssetRegistry",
			"BlueprintGraph",
			"Kismet",
			"GraphEditor",
			"UMGEditor",
			"ClothingSystemRuntimeCommon",
			"ClothingSystemRuntimeInterface",
			"ClothingSystemEditorInterface",
			// AnimBlueprintEditTools: AnimGraph editor nodes/schema, runtime anim node structs, asset duplication.
			"AnimGraph",
			"AnimGraphRuntime",
			"AssetTools",
		});
	}
}
