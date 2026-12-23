using UnrealBuildTool;

public class TradDadVR : ModuleRules
{
    public TradDadVR(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "EnhancedInput", "HeadMountedDisplay", "XRBase", "ProceduralMeshComponent", "Slate", "SlateCore", "UMG" });
    }
}
