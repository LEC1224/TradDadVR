using UnrealBuildTool;

public class TradDadVR : ModuleRules
{
    public TradDadVR(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        if (target.Type == TargetType.Editor) PrivateDependencyModuleNames.Add("RHI");
        PrivateDependencyModuleNames.AddRange(new[] { "EnhancedInput", "HeadMountedDisplay", "XRBase", "ProceduralMeshComponent", "Slate", "SlateCore", "UMG" });
    }
}
