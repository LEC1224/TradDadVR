using UnrealBuildTool;

public class FrameOpenXR : ModuleRules
{
    public FrameOpenXR(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core", "CoreUObject", "Engine", "HeadMountedDisplay", "XRBase",
            "AugmentedReality", "OpenXRHMD", "RenderCore", "RHI"
        });
    }
}
