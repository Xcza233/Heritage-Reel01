using UnrealBuildTool;

public class HeritageBlockout_01EditorTarget : TargetRules
{
	public HeritageBlockout_01EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
		ExtraModuleNames.Add("HeritageGame");
	}
}
