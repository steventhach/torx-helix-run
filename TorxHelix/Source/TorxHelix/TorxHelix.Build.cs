using UnrealBuildTool;

public class TorxHelix : ModuleRules
{
    public TorxHelix(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "HeadMountedDisplay", "XRBase",
            "ProceduralMeshComponent"
        });
    }
}
