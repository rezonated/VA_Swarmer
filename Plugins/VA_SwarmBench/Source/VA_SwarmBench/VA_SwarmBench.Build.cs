// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmBench : ModuleRules
{
	public VA_SwarmBench(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"NetCore",
			"MassEntity",
			"Niagara",
			"VA_SwarmGame",
			"VA_SwarmHorde",
			"VA_Tracer",
		});

		// Frame timings and the RHI name for the bench CSV
		PrivateDependencyModuleNames.AddRange(new string[] { "RHI", "RenderCore" });
	}
}
