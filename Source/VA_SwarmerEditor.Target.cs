// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildTool;

public class VA_SwarmerEditorTarget : TargetRules
{
	public VA_SwarmerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("VA_Swarmer");
	}
}
