using UnrealBuildTool;

public class LarpsoulsDodge : ModuleRules
{
    public LarpsoulsDodge(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings" });
    }
}
