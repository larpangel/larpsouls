using UnrealBuildTool;
using System.IO;
public class LarpsoulsCombatLab : ModuleRules
{
    public LarpsoulsCombatLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "DeveloperSettings", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new[] { "LarpsoulsSettingsLab", "UMG", "Slate", "SlateCore", "AIModule", "PhysicsCore" });
        // Use the same model compiled by the portable cloud tests, no duplicate implementation.
        PrivateIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory,"..","..","..","..","CombatLab","include")));
    }
}



