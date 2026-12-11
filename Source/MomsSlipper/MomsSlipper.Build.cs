using UnrealBuildTool;

public class MomsSlipper : ModuleRules
{
    public MomsSlipper(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "MotionWarping", "OnlineSubsystem", "Slate", "SlateCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "OnlineSubsystemUtils", "AudioMixer", "Synthesis", "ApplicationCore", "RHI" });
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
        }
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "BlueprintGraph", "Kismet", "AnimGraph", "AnimationBlueprintLibrary", "IKRig", "IKRigDeveloper" });
        }
    }
}
