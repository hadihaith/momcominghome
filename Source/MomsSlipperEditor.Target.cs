using UnrealBuildTool;

public class MomsSlipperEditorTarget : TargetRules
{
    public MomsSlipperEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("MomsSlipper");
    }
}
