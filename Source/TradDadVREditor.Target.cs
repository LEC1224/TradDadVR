using UnrealBuildTool;

public class TradDadVREditorTarget : TargetRules
{
    public TradDadVREditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TradDadVR");
    }
}
