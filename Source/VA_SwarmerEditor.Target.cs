// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildBase;
using UnrealBuildTool;

public class VA_SwarmerEditorTarget : TargetRules
{
	public VA_SwarmerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("VA_Swarmer");

		if (!Unreal.IsEngineInstalled())
		{
			// MSVC 14.44 reports C4702 in engine source, which V8 settings make an error. Only a source engine compiles engine source.
			CppCompileWarningSettings.UnreachableCodeWarningLevel = WarningLevel.Warning;
			bOverrideBuildEnvironment = true;
		}
	}
}
