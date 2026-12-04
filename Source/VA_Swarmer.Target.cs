// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmerTarget : TargetRules
{
	public VA_SwarmerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("VA_Swarmer");
	}
}
