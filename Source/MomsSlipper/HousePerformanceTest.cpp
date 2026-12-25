#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "HouseGameInstance.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Rendering/SkeletalMeshRenderData.h"

class FHousePerformanceTestBase : public FAutomationTestBase
{
public:
    using FAutomationTestBase::FAutomationTestBase;

protected:
    /**
     * A surface whose material lacks the flag for how it is drawn turns grey in a packaged game. It happened to every wall and
     * floor downstairs once. Scripts/upgrade_house_art.py sets the flags.
     */
    void CheckLevelArt()
    {
        if (!TestTrue(TEXT("The house loads"), FEditorFileUtils::LoadMap(TEXT("/Game/House/L_House"), false, false))) { return; }
        int32 Surfaces = 0, Floors = 0, Columns = 0, Clocks = 0;
        for (TActorIterator<AActor> Actor(GEditor->GetEditorWorldContext().World()); Actor; ++Actor)
        {
            for (const UActorComponent* Component : Actor->GetComponents())
            {
                const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
                if (!Mesh || !Mesh->GetStaticMesh()) { continue; }
                if (Actor->GetActorLabel() == TEXT("Cute Grandfather Clock"))
                {
                    ++Clocks;
                    CheckSolid(*Mesh);
                }
                if (Actor->ActorHasTag(TEXT("PropBlocker")))
                {
                    // Scripts/solidify_props.py. They stop bodies and slippers, never the camera or a sight line.
                    ++Columns;
                    TestTrue(FString::Printf(TEXT("%s keeps kids out and the view clear"), *Actor->GetActorLabel()),
                        Mesh->IsQueryCollisionEnabled() && Mesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block &&
                        Mesh->GetCollisionResponseToChannel(ECC_WorldDynamic) == ECR_Block &&
                        Mesh->GetCollisionResponseToChannel(ECC_Camera) == ECR_Ignore && Mesh->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Ignore);
                }
                for (const FName& Tag : Actor->Tags)
                {
                    FString Surface = Tag.ToString();
                    if (!Surface.RemoveFromStart(TEXT("StepSurface."))) { continue; }
                    ++Floors;
                    const UPhysicalMaterial* Physical = Mesh->BodyInstance.GetSimplePhysicalMaterial();
                    TestTrue(FString::Printf(TEXT("%s sounds like %s by its physical material too"), *Actor->GetActorLabel(), *Surface),
                        Physical && Physical->GetName() == TEXT("PM_") + Surface);
                }
                // Invisible ramps and counter tops are walked on, but nobody sees them.
                if (Actor->IsHidden() || !Mesh->IsVisible()) { continue; }
                for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
                {
                    const UMaterialInterface* Material = Mesh->GetMaterial(Slot);
                    const bool bFits = Material && (!Mesh->IsA<UInstancedStaticMeshComponent>() || Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes)) &&
                        (Mesh->Mobility != EComponentMobility::Static || Material->GetUsageByFlag(MATUSAGE_StaticLighting)) &&
                        (!Mesh->GetStaticMesh()->IsNaniteEnabled() || Material->GetUsageByFlag(MATUSAGE_Nanite));
                    ++Surfaces;
                    if (!bFits && (!Material || !Material->GetPathName().StartsWith(TEXT("/Engine/"))))
                    {
                        AddError(FString::Printf(TEXT("%s would be grey in a packaged game: %s"), *Actor->GetActorLabel(), *GetNameSafe(Material)));
                    }
                }
            }
        }
        TestTrue(FString::Printf(TEXT("Checked the whole house (%d surfaces, %d floors)"), Surfaces, Floors), Surfaces > 700 && Floors > 50);
        TestTrue(FString::Printf(TEXT("No plant, lamp or loose chair can be stood inside (%d)"), Columns), Columns >= 25);
        TestEqual(TEXT("The clock by the television is one of them"), Clocks, 1);
    }

    /** No kid fits in anywhere, standing or crouching. */
    void CheckSolid(const UStaticMeshComponent& Mesh)
    {
        const FBox Box = Mesh.Bounds.GetBox();
        for (const double Along : {0.1, 0.5, 0.9})
        {
            for (const double Across : {0.1, 0.5, 0.9})
            {
                const FVector Feet(FMath::Lerp(Box.Min.X, Box.Max.X, Along), FMath::Lerp(Box.Min.Y, Box.Max.Y, Across), Box.Min.Z + 4.0);
                TestTrue(FString::Printf(TEXT("%s keeps kids out at %s"), *Mesh.GetOwner()->GetActorLabel(), *Feet.ToCompactString()),
                    Mesh.GetWorld()->OverlapBlockingTestByChannel(Feet + FVector(0, 0, 22), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(12.f, 20.f)));
            }
        }
    }
};

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FHousePerformanceTest, FHousePerformanceTestBase, "MomsSlipper.Performance.MeshesMaterialsAndPresets",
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

    CheckLevelArt();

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
