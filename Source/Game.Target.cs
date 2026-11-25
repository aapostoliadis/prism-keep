using System.IO;
using UnrealBuildTool;

public class GameTarget : TargetRules
{
	public GameTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
		ExtraModuleNames.Add("Game");
		// Prism Keep's own icon (drawn by Tools/make_icon.py) instead of the engine's default
		if (Target.ProjectFile != null)
		{
			WindowsPlatform.ApplicationIcon = Path.Combine(Target.ProjectFile.Directory.FullName, "Resources", "PrismKeep.ico");
		}
	}
}
