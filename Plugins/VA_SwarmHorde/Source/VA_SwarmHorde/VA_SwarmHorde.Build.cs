// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmHorde : ModuleRules
{
	public VA_SwarmHorde(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"MassEntity",
			"MassCore",
			"MassCommon",
			"MassSimulation",
			"MassLOD",
			"MassNetwork",
			"MassReplication",
			"MassSpawner",
			"NetCore",
			"Niagara",
			"VA_FlowField",
			"VA_SwarmCore",
			"VA_Tracer",
		});

		SetupIrisSupport(Target);
	}
}
