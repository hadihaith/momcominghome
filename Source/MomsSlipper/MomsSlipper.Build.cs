using UnrealBuildTool;

public class MomsSlipper : ModuleRules
{
    public MomsSlipper(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "PhysicsCore", "AIModule", "NavigationSystem", "InputCore", "EnhancedInput", "MotionWarping", "OnlineSubsystem", "Slate", "SlateCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "OnlineSubsystemUtils", "AudioCaptureCore", "AudioExtensions", "AudioMixer", "SignalProcessing", "Synthesis", "ApplicationCore", "ImageCore", "RenderCore", "RHI", "NetCore", "UMG", "MoviePlayer" });
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
        }
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "BlueprintGraph", "Kismet", "AnimGraph", "AnimationBlueprintLibrary", "AnimationCore", "IKRig", "IKRigDeveloper", "MeshDescription", "StaticMeshDescription" });
        }
    }
}
