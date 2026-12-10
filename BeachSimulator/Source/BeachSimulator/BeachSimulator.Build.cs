// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class BeachSimulator : ModuleRules
{
	public BeachSimulator(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] { "SandGpu", "RenderCore", "Renderer", "RHI", "ProceduralMeshComponent",
			"Slate", "SlateCore", "UMG", "CommonUI", "CommonInput" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
