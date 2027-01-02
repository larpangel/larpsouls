using UnrealBuildTool;
public class LarpsoulsSettingsLab : ModuleRules
{
    public LarpsoulsSettingsLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "UMG", "SlateCore", "Slate", "InputCore", "EnhancedInput" });
    }
}

