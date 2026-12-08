using UnrealBuildTool;

public class HeritageBlockout_01Target : TargetRules
{
	public HeritageBlockout_01Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
		ExtraModuleNames.Add("HeritageGame");
	}
}
