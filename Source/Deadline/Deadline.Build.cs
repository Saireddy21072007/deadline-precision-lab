using UnrealBuildTool;

public class Deadline : ModuleRules
{
    public Deadline(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "DeadlineCore", "InputCore",
            "EnhancedInput", "UMG", "Slate", "SlateCore", "Niagara"
        });
    }
}
