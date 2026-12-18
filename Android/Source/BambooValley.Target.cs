using UnrealBuildTool;

public class BambooValleyTarget : TargetRules
{
	public BambooValleyTarget(TargetInfo Target) : base(Target)
	{
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		Type = TargetType.Game;
		ExtraModuleNames.Add("BambooValley");
	}
}
