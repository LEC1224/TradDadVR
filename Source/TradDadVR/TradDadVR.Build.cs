using UnrealBuildTool;

public class TradDadVR : ModuleRules
{
    public TradDadVR(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        if (target.Platform == UnrealTargetPlatform.Android) PrivateDependencyModuleNames.Add("FrameOpenXR");
        if (target.Type == TargetType.Editor) PrivateDependencyModuleNames.AddRange(new[] { "RHI", "ImageCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "EnhancedInput", "GeometryCore", "HeadMountedDisplay", "XRBase", "ProceduralMeshComponent", "Slate", "SlateCore", "UMG" });
    }
}
