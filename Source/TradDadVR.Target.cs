using UnrealBuildTool;

public class TradDadVRTarget : TargetRules
{
    public TradDadVRTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TradDadVR");
        if (target.Platform == UnrealTargetPlatform.Android)
        {
            ExtraModuleNames.Add("FrameOpenXR");
        }
    }
}
