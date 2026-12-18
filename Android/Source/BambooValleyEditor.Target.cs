using UnrealBuildTool;

public class BambooValleyEditorTarget : TargetRules
{
	public BambooValleyEditorTarget(TargetInfo Target) : base(Target)
	{
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		Type = TargetType.Editor;
		ExtraModuleNames.Add("BambooValley");
	}
}
