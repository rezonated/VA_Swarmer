// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

// The primary game module. A monolithic game executable needs one to define its globals (spike S6). All game code lives in plugins.
public class VA_Swarmer : ModuleRules
{
	public VA_Swarmer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
	}
}
