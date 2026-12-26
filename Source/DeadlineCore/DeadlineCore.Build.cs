using UnrealBuildTool;

// Engine-independent simulation rules. Public headers use only the C++ standard
// library so Tests/ can compile them without Unreal.
public class DeadlineCore : ModuleRules
{
	public DeadlineCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.Add("Core");
	}
}
