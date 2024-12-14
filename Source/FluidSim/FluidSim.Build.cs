// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FluidSim : ModuleRules
{
	public FluidSim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "ProceduralMeshComponent" });
	}
}