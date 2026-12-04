// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmCore : ModuleRules
{
	public VA_SwarmCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"MassCore",
			"MassEntity",
			"GameplayTags",
		});
	}
}
