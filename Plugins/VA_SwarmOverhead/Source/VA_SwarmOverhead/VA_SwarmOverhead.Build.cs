// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmOverhead : ModuleRules
{
	public VA_SwarmOverhead(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"RenderCore",
			"Renderer",
			"RHI",
			"Projects",
			"DeveloperSettings",
			"MassEntity",
			"MassCommon",
			"MassCore",
			"VA_SwarmCore",
		});
	}
}
