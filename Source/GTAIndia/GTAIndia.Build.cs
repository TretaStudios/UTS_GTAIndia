// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class GTAIndia : ModuleRules
{
	public GTAIndia(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"AIModule", "NavigationSystem", "GameplayTasks",
			"PhysicsCore", "Niagara",
			"UMG", "Slate", "SlateCore",
			"EngineCameras", // wave-oscillator camera shake pattern (HVCameraShakes)
			"RHI", "RenderCore", // dev menu frame timings (GGameThreadTime, RHIGetGPUFrameCycles)
			"DeveloperSettings", // UHVDevMenuSettings (Project Settings page, saved to DefaultGame.ini)
			"ALSV4_CPP"
		});

		// Editor-only: the "Dev Menu" entry in the editor menu bar (Main/DevMenu/HVDevMenuEditorMenu, WITH_EDITOR).
		// Never linked into game/Android/Shipping builds.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "ToolMenus", "Settings" });
		}

		// All game code lives under Source/GTAIndia/Main/<System>/; allow includes relative to Main.
		PublicIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "Main"));

		// Android manifest fix (no "Permission Required: Storage" block on Android 13+). See Main/Android/GTAIndia_Android_UPL.xml.
		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "Main", "Android", "GTAIndia_Android_UPL.xml"));
		}

		PrivateDependencyModuleNames.AddRange(new string[] {  });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
