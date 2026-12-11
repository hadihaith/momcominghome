using UnrealBuildTool;

public class MomsSlipperEditorTarget : TargetRules
{
    public MomsSlipperEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("MomsSlipper");
    }
}
