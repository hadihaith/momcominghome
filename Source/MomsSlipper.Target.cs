using UnrealBuildTool;

public class MomsSlipperTarget : TargetRules
{
    public MomsSlipperTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("MomsSlipper");
    }
}
