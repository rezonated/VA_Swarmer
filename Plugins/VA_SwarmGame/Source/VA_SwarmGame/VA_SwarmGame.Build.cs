// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmGame : ModuleRules
{
	public VA_SwarmGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"EnhancedInput",
			"UMG",
			"NetCore",
			"MassEntity",
			"VA_SwarmCore",
			"VA_SwarmHorde",
			"VA_FlowField",
			"VA_Tracer",
			"VA_ComboSequencer",
			"VA_ComboSequencerGAS",
			"VA_ComboSequencerTracer",
		});

		PublicDependencyModuleNames.Add("DeveloperSettings");
		PrivateDependencyModuleNames.AddRange(new string[] { "EngineSettings", "InputCore", "Niagara" });

		SetupIrisSupport(Target);
	}
}
