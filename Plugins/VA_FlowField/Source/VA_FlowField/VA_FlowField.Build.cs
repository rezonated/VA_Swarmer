// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_FlowField : ModuleRules
{
	public VA_FlowField(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
		});
	}
}
