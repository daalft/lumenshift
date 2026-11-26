// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class LumenShift : ModuleRules
{
	public LumenShift(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AkAudio" });

		// UMG, Slate and SlateCore: the puzzle console (Source/LumenShift/Puzzle) is built in code.
		PrivateDependencyModuleNames.AddRange(new string[] { "WwiseSoundEngine", "UMG", "Slate", "SlateCore", "Niagara", "ProceduralMeshComponent" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
