using UnrealBuildTool;

public class BambooValley : ModuleRules
{
	public BambooValley(ReadOnlyTargetRules Target) : base(Target)
	{
		PrivateDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","ApplicationCore","InputCore","Slate","SlateCore","Niagara","UMG"});
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	}
}
