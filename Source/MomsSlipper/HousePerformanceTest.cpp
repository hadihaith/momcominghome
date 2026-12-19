#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/SkeletalMesh.h"
#include "HouseGameInstance.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Rendering/SkeletalMeshRenderData.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHousePerformanceTest, "MomsSlipper.Performance.MeshesMaterialsAndPresets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHousePerformanceTest::RunTest(const FString& Parameters)
{
    // The engine's own reduction once left vertices far outside the baby, drawn as long sticks on Low.
    const USkeletalMesh* Baby = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/House/Characters/Baby/BabyDiapered/SkeletalMeshes/BabyDiapered"));
    const FSkeletalMeshRenderData* Render = Baby ? Baby->GetResourceForRendering() : nullptr;
    if (!TestNotNull(TEXT("The baby mesh loads"), Render))
    {
        return false;
    }
    TestEqual(TEXT("The baby has a source mesh and three lighter levels"), Render->LODRenderData.Num(), 4);
    TestEqual(TEXT("The source mesh is never drawn"), Baby->GetMinLod().GetDefault(), 1);
    const auto Body = [Render](const int32 Level)
    {
        FBox3f Box(ForceInit);
        const FPositionVertexBuffer& Positions = Render->LODRenderData[Level].StaticVertexBuffers.PositionVertexBuffer;
        for (uint32 Index = 0; Index < Positions.GetNumVertices(); ++Index) { Box += Positions.VertexPosition(Index); }
        return Box;
    };
    const FBox3f Limits = Body(0).ExpandBy(0.02f * Body(0).GetSize().Z);
    int32 Last = 40000;
    for (int32 Level = 1; Level < Render->LODRenderData.Num(); ++Level)
    {
        const FBox3f Box = Body(Level);
        TestTrue(FString::Printf(TEXT("Level %d has no vertex outside the body"), Level), Limits.IsInside(Box.Min) && Limits.IsInside(Box.Max));
        const int32 Vertices = Render->LODRenderData[Level].GetNumVertices();
        TestTrue(FString::Printf(TEXT("Level %d is lighter than the one before (%d vertices)"), Level, Vertices), Vertices > 1000 && Vertices < Last);
        Last = Vertices;
    }

    // Without this flag a packaged game shows the grey default material, on GPUs that cannot run Nanite.
    for (const TCHAR* Name : {TEXT("MI_WarmPlaster"), TEXT("MI_BlueWallpaper"), TEXT("MI_HoneyOak"), TEXT("MI_HallRunner"), TEXT("MI_RoseDrape")})
    {
        const UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/House/Materials/Surfaces/%s"), Name));
        TestTrue(FString::Printf(TEXT("%s can draw on instanced meshes"), Name), Surface && Surface->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
    }

    FString Value;
    TestTrue(TEXT("Low keeps its textures"), GConfig->GetString(TEXT("TextureQuality@0"), TEXT("r.Streaming.MipBias"), Value, GScalabilityIni) && Value == TEXT("0"));

    // What a fresh install has, before the first launch measures the PC.
    Scalability::FQualityLevels Levels;
    Levels.SetFromSingleQualityLevel(3);
    Levels.ResolutionQuality = 0.f;
    TestEqual(TEXT("A fresh install counts as untouched Epic"), UHouseGameInstance::GetVideoPreset(Levels), 3);
    Levels.SetFromSingleQualityLevel(0);
    Levels.ResolutionQuality = UHouseGameInstance::PresetResolutionScales[0];
    TestEqual(TEXT("Options can name the preset it applied"), UHouseGameInstance::GetVideoPreset(Levels), 0);
    Levels.ShadowQuality = 2;
    TestEqual(TEXT("A mix has no preset"), UHouseGameInstance::GetVideoPreset(Levels), INDEX_NONE);
    return true;
}
#endif
