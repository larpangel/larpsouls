using UnrealBuildTool;

public class LarpsoulsCameraLab : ModuleRules
{
    public LarpsoulsCameraLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings" });
    }
}
