// Copyright (c) 2026 Vanan Andreas.

using UnrealBuildBase;
using UnrealBuildTool;

public class VA_SwarmerTarget : TargetRules
{
	public VA_SwarmerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("VA_Swarmer");

		// A source engine builds the game in a build environment of its own, so Shipping can keep the console. The Launcher engine builds it in
		// UnrealGame's shared environment, where both settings stay at their defaults.
		if (!Unreal.IsEngineInstalled())
		{
			bUseConsoleInShipping = true;
			BuildEnvironment = TargetBuildEnvironment.Unique;
			// MSVC 14.44 reports C4702 in engine source, which V8 settings make an error. Only a source engine compiles engine source.
			CppCompileWarningSettings.UnreachableCodeWarningLevel = WarningLevel.Warning;
		}
	}
}
