#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Algo/AnyOf.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/Light.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "FileHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/SpringArmComponent.h"
#include "HouseBankShot.h"
#include "HouseDisguise.h"
#include "HouseMapAudit.h"
#include "HouseMischief.h"
#include "HouseProp.h"
#include "HousePlayTest.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "Materials/MaterialInstance.h"
#include "NavMesh/RecastNavMesh.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"

/** The house as Scripts/settle_house.py and Scripts/optimize_house_performance.py leave it. */
class FHouseMapAuditBase : public FAutomationTestBase
{
public:
    using FAutomationTestBase::FAutomationTestBase;

protected:
    void CheckFloors(const UWorld& World)
    {
        int32 Drops = 0;
        for (const FHouseFloorHole& Hole : HouseMapAudit::FindHoles(World, 10.0, Drops))
        {
            AddError(FString::Printf(TEXT("A hole in the floor at %.0f: x %.0f to %.0f, y %.0f to %.0f"), Hole.Storey, Hole.Area.Min.X, Hole.Area.Max.X,
                Hole.Area.Min.Y, Hole.Area.Max.Y));
        }
        TestTrue(FString::Printf(TEXT("Dropped a line through every room (%d)"), Drops), Drops > 500000);

        int32 Slabs = 0, Seams = 0;
        for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
        {
            const bool bSlab = It->ActorHasTag(HouseFooting::SafetySlabTag), bSeam = It->ActorHasTag(TEXT("FloorSeam"));
            if (!bSlab && !bSeam) { continue; }
            const UStaticMeshComponent& Block = *It->GetStaticMeshComponent();
            const UBodySetup* Body = Block.GetStaticMesh() ? Block.GetStaticMesh()->GetBodySetup() : nullptr;
            TestTrue(FString::Printf(TEXT("%s is solid, unseen and a simple box"), *It->GetActorLabel()), It->IsHidden() &&
                Block.GetCollisionProfileName() == TEXT("BlockAll") && Body && Body->AggGeom.BoxElems.Num() == 1 && Body->CollisionTraceFlag != CTF_UseComplexAsSimple);
            const FVector Size = Block.Bounds.BoxExtent * 2.0;
            if (bSlab) { TestTrue(FString::Printf(TEXT("%s is half a metre thick"), *It->GetActorLabel()), FMath::IsNearlyEqual(Size.Z, 50.0, 0.1)); }
            else { TestTrue(FString::Printf(TEXT("%s overlaps both floors"), *It->GetActorLabel()), FMath::Min(Size.X, Size.Y) >= 49.9); }
            ++(bSlab ? Slabs : Seams);
        }
        TestTrue(FString::Printf(TEXT("The slabs under the house are there (%d) and the seams are covered (%d)"), Slabs, Seams), Slabs >= 8 && Seams >= 25);
    }

    void CheckStanding(const UWorld& World)
    {
        const FHouseSurfaces Surfaces(World);
        TMap<FName, TArray<const AActor*>> Groups;
        TArray<const AActor*> Others;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            const FName* Tag = It->Tags.FindByPredicate([](const FName& Each) { return Each.ToString().StartsWith(TEXT("Stands.")); });
            if (Tag) { Groups.FindOrAdd(*Tag).Add(*It); }
            else if (const AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(*It); Mesh && !Mesh->IsHidden()) { Others.Add(Mesh); }
        }
        for (const TPair<FName, TArray<const AActor*>>& Group : Groups)
        {
            const TOptional<FHouseSurfaces::FStand> Stand = Surfaces.Measure(Group.Value);
            if (!Stand || !Stand->On || FMath::Abs(Stand->Gap) > 1.0)
            {
                AddError(FString::Printf(TEXT("%s is %.1f cm off %s"), *Group.Key.ToString(), Stand ? Stand->Gap : 0.0,
                    Stand && Stand->On ? *Stand->On->GetActorLabel() : TEXT("anything")));
            }
        }
        TestTrue(FString::Printf(TEXT("Weighed all the furniture (%d)"), Groups.Num()), Groups.Num() > 200);
        // Some are only there to be bumped into, and draw nothing.
        Others.RemoveAll([&Surfaces](const AActor* Each) { return !Surfaces.Measure({Each}); });
        for (const AActor* Each : Others)
        {
            if (!Surfaces.IsTouching({Each}, 3.0)) { AddError(FString::Printf(TEXT("%s hangs in the air at %s"), *Each->GetActorLabel(), *Each->GetActorLocation().ToCompactString())); }
        }
        TestTrue(FString::Printf(TEXT("Looked at everything that hangs or is built in (%d)"), Others.Num()), Others.Num() > 200);
    }

    /** Invisible boxes make the furniture solid. Where the furniture is gone, people would bump into nothing. */
    void CheckObstacles(const UWorld& World)
    {
        TArray<FBox> Drawn;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (It->IsHidden()) { continue; }
            // An appliance only gets its model in the game.
            if (It->IsA<AHouseAppliance>()) { Drawn.Add(FBox::BuildAABB(It->GetActorLocation() + FVector(0, 0, 80), FVector(60.0))); }
            TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
            for (const UStaticMeshComponent* Part : Parts)
            {
                if (!Part->IsVisible() || !Part->GetStaticMesh()) { continue; }
                const FBox Whole = Part->GetStaticMesh()->GetBoundingBox();
                const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
                for (int32 Index = 0; Many && Index < Many->GetInstanceCount(); ++Index)
                {
                    FTransform Place;
                    Many->GetInstanceTransform(Index, Place, true);
                    Drawn.Add(Whole.TransformBy(Place));
                }
                if (!Many) { Drawn.Add(Whole.TransformBy(Part->GetComponentTransform())); }
            }
        }
        int32 Boxes = 0;
        for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
        {
            const UStaticMeshComponent* Part = It->GetStaticMeshComponent();
            const FBox Box = Part->Bounds.GetBox();
            if (!It->IsHidden() || !Part->IsCollisionEnabled() || Part->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || Box.GetSize().GetMin() < 20.0 ||
                It->ActorHasTag(HouseFooting::SafetySlabTag) || It->GetActorLabel().Contains(TEXT("Boundary"))) { continue; }
            ++Boxes;
            double Filled = 0.0;
            for (const FBox& Each : Drawn) { if (Box.Intersect(Each)) { Filled += Box.Overlap(Each).GetVolume(); } }
            if (Filled < 0.1 * Box.GetVolume())
            {
                AddError(FString::Printf(TEXT("%s blocks the way, but nothing is there at %s"), *It->GetActorLabel(), *Box.GetCenter().ToCompactString()));
            }
        }
        TestTrue(FString::Printf(TEXT("Looked into every invisible obstacle (%d)"), Boxes), Boxes > 100);
    }

    void CheckLabels(const UWorld& World)
    {
        // The game itself has no use for the module it lives in.
        const UClass* Widget = FindObject<UClass>(nullptr, TEXT("/Script/UMG.WidgetComponent"));
        TestNotNull(TEXT("Knows what a widget in the world is"), Widget);
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            TInlineComponentArray<USceneComponent*> Parts(*It);
            for (const USceneComponent* Part : Parts)
            {
                if ((Part->IsA<UTextRenderComponent>() || (Widget && Part->IsA(Widget))) && !It->IsHidden() && Part->IsVisible() && !Part->bHiddenInGame)
                {
                    AddError(FString::Printf(TEXT("%s carries a label: %s"), *It->GetActorLabel(), *Part->GetName()));
                }
            }
        }
    }

    void CheckCost(const UWorld& World)
    {
        int32 Lights = 0, Shadows = 0, Culled = 0, Instances = 0;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            TInlineComponentArray<USceneComponent*> Parts(*It);
            for (const USceneComponent* Part : Parts)
            {
                if (const ULocalLightComponent* Light = Cast<ULocalLightComponent>(Part))
                {
                    ++Lights;
                    Shadows += Light->CastShadows ? 1 : 0;
                    TestTrue(FString::Printf(TEXT("%s fades out with distance"), *It->GetActorLabel()), Light->MaxDrawDistance > 0.f && Light->MaxDistanceFadeRange > 0.f);
                }
                else if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Part))
                {
                    Culled += Mesh->LDMaxDrawDistance > 0.f ? 1 : 0;
                    const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Mesh);
                    Instances += Many ? Many->GetInstanceCount() : 0;
                }
            }
        }
        TestTrue(FString::Printf(TEXT("One room light at most casts a shadow (%d of %d)"), Shadows, Lights), Lights > 30 && Shadows <= 1);
        TestTrue(FString::Printf(TEXT("Small things disappear far away (%d) and trim is drawn in batches (%d)"), Culled, Instances), Culled > 400 && Instances > 100);
    }
};

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FHouseMapAuditTest, FHouseMapAuditBase, "MomsSlipper.Map.FloorGroundingAndLabelAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseMapAuditTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("The house loads"), FEditorFileUtils::LoadMap(TEXT("/Game/House/L_House"), false, false))) { return false; }
    UWorld* World = GEditor->GetEditorWorldContext().World();
    CheckFloors(*World);
    CheckStanding(*World);
    CheckObstacles(*World);
    CheckLabels(*World);
    CheckCost(*World);
    return true;
}

/** The house as Scripts/enclose_house.py leaves it: from no room and through no door does anybody see out past the walls. */
namespace HouseEnclosure
{
    enum EWall : uint8 { NoWall = 0, West = 1, East = 2, South = 4, North = 8, AllWalls = 15 };

    /** Measured between its walls. The living room and the kitchen are one room, open to the gallery on the north side. */
    struct FRoom { const TCHAR* Name; FBox2D Area; double Floor; double Ceiling; uint8 Walls; };
    const FRoom Rooms[] = {
        {TEXT("living room"), {{-1940.0, -1430.0}, {0.0, 1430.0}}, 0.0, 1350.0, West | South},
        {TEXT("kitchen"), {{0.0, -1430.0}, {1950.0, 1430.0}}, 0.0, 1350.0, East | South},
        {TEXT("hallway"), {{-1940.0, 1530.0}, {1950.0, 2000.0}}, 0.0, 650.0, AllWalls},
        {TEXT("kids' bedroom"), {{-1940.0, 2100.0}, {-600.0, 4380.0}}, 0.0, 650.0, AllWalls},
        {TEXT("bathroom"), {{-500.0, 2100.0}, {600.0, 4380.0}}, 0.0, 650.0, AllWalls},
        {TEXT("master bedroom"), {{700.0, 2100.0}, {1950.0, 4380.0}}, 0.0, 650.0, AllWalls},
        {TEXT("stair hall"), {{-3240.0, 1530.0}, {-2040.0, 2350.0}}, 0.0, 1350.0, AllWalls},
        {TEXT("garage"), {{2050.0, 1530.0}, {4350.0, 3650.0}}, 0.0, 650.0, AllWalls},
        {TEXT("gallery"), {{-1940.0, 1430.0}, {1950.0, 2000.0}}, 700.0, 1350.0, West | East | North},
        {TEXT("top of the stairs"), {{-3240.0, 1530.0}, {-2040.0, 2350.0}}, 700.0, 1350.0, AllWalls},
        {TEXT("playroom"), {{-1940.0, 2100.0}, {-600.0, 4380.0}}, 700.0, 1350.0, AllWalls},
        {TEXT("upstairs bathroom"), {{-500.0, 2100.0}, {600.0, 4380.0}}, 700.0, 1350.0, AllWalls},
        {TEXT("master suite"), {{700.0, 2100.0}, {1950.0, 4380.0}}, 700.0, 1350.0, AllWalls},
        {TEXT("laundry room"), {{700.0, 2100.0}, {2000.0, 3650.0}}, -640.0, -95.0, NoWall},
        {TEXT("storage room"), {{2100.0, 1530.0}, {3650.0, 3150.0}}, -640.0, -95.0, NoWall},
        {TEXT("creaky stairs"), {{2110.0, 3260.0}, {3140.0, 3640.0}}, -640.0, 650.0, NoWall}};

    /** The middle of a doorway at the top of its opening, and the height of the ceiling above it. */
    struct FDoorway { const TCHAR* Name; FVector Top; double Ceiling; };
    const FDoorway Doorways[] = {
        {TEXT("porch and kitchen"), {1180.0, -1480.0, 396.0}, 1350.0}, {TEXT("kitchen and yard"), {2000.0, 900.0, 430.0}, 1350.0},
        {TEXT("living room and hallway"), {-230.0, 1480.0, 430.0}, 650.0}, {TEXT("kitchen and hallway"), {500.0, 1480.0, 430.0}, 650.0},
        {TEXT("hallway and stair hall"), {-1990.0, 1790.0, 430.0}, 650.0}, {TEXT("hallway and garage"), {2000.0, 1750.0, 430.0}, 650.0},
        {TEXT("yard and garage"), {2690.0, 1480.0, 430.0}, 650.0}, {TEXT("hallway and kids' bedroom"), {-1250.0, 2050.0, 430.0}, 650.0},
        {TEXT("hallway and bathroom"), {50.0, 2050.0, 430.0}, 650.0}, {TEXT("hallway and master bedroom"), {1300.0, 2050.0, 430.0}, 650.0},
        {TEXT("kids' bedroom and bathroom"), {-550.0, 3610.0, 430.0}, 650.0}, {TEXT("bathroom and master bedroom"), {650.0, 3610.0, 430.0}, 650.0},
        {TEXT("stairs and gallery"), {-1990.0, 1705.0, 1130.0}, 1350.0}, {TEXT("gallery and balcony"), {2000.0, 1750.0, 1130.0}, 1350.0},
        {TEXT("gallery and playroom"), {-1250.0, 2050.0, 1130.0}, 1350.0}, {TEXT("gallery and upstairs bathroom"), {50.0, 2050.0, 1130.0}, 1350.0},
        {TEXT("gallery and master suite"), {1300.0, 2050.0, 1130.0}, 1350.0}, {TEXT("playroom and upstairs bathroom"), {-550.0, 3610.0, 1130.0}, 1350.0},
        {TEXT("upstairs bathroom and master suite"), {650.0, 3610.0, 1130.0}, 1350.0}};

    /**
     * The only holes in the shell: the back door that stands open, the garage's side door, the balcony door and the steps up from the basement.
     * And the front door, whose leaves are just for show: what stops everybody is an invisible block behind them.
     */
    const FBox WaysOut[] = {FBox(FVector(1930, 630, 0), FVector(2070, 1170, 430)), FBox(FVector(2490, 1420, 0), FVector(2890, 1540, 430)),
        FBox(FVector(1930, 1550, 700), FVector(2070, 1950, 1130)), FBox(FVector(3050, 380, -640), FVector(3500, 1540, 100)),
        FBox(FVector(1000, -1560, -5), FVector(1360, -1400, 400))};
    const FBox WholeHouse(FVector(-3360, -1560, -720), FVector(4470, 4500, 1400));
    /** How far into each other two parts have to reach at the very least, so that no crack can open between them. */
    constexpr double Overlap = 4.9;

    /** Counts how often something fails, and says where the first few times were. */
    struct FTally
    {
        FAutomationTestBase& Test;
        FString What;
        int32 Tried = 0;
        int32 Failed = 0;

        void Add(const bool bGood, const FVector& Where)
        {
            ++Tried;
            if (!bGood && ++Failed <= 3) { Test.AddError(FString::Printf(TEXT("%s at %s"), *What, *Where.ToCompactString())); }
        }
        ~FTally() { Test.TestTrue(FString::Printf(TEXT("%s: %d of %d places"), *What, Failed, Tried), Failed == 0 && Tried > 0); }
    };
}

class FHouseEnclosureBase : public FAutomationTestBase
{
public:
    using FAutomationTestBase::FAutomationTestBase;

protected:
    void CheckCeilings(const FHouseShell& House)
    {
        using namespace HouseEnclosure;
        for (const FRoom& Room : Rooms)
        {
            // Ten metres up do not reach the ceiling of a room two storeys high.
            const double Reach = Room.Ceiling - Room.Floor > 1000.0 ? 1300.0 : 1000.0;
            FTally Sky{*this, FString::Printf(TEXT("Open sky over the %s"), Room.Name)}, Bare{*this, FString::Printf(TEXT("No ceiling in the %s"), Room.Name)};
            for (double X = Room.Area.Min.X + 25.0; X < Room.Area.Max.X; X += 50.0)
            {
                for (double Y = Room.Area.Min.Y + 25.0; Y < Room.Area.Max.Y; Y += 50.0)
                {
                    const FVector Chest(X, Y, Room.Floor + 120.0), Under(X, Y, Room.Ceiling - 30.0);
                    // Nobody stands inside a wardrobe.
                    if (House.CountAround(Chest) == 0) { Sky.Add(House.Look(Chest, Chest + FVector(0, 0, Reach)).IsSet(), Chest); }
                    if (House.CountAround(Under) == 0) { Bare.Add(House.Look(Under, Under + FVector(0, 0, 45)).IsSet(), Under); }
                }
            }
        }
    }

    void CheckJoints(const FHouseShell& House)
    {
        using namespace HouseEnclosure;
        for (const FRoom& Room : Rooms)
        {
            if (Room.Walls == NoWall) { continue; }
            FTally Edge{*this, FString::Printf(TEXT("A wall of the %s stops short of its ceiling"), Room.Name)};
            FTally Corner{*this, FString::Printf(TEXT("Two walls of the %s hardly touch"), Room.Name)};
            const FVector2D Min = Room.Area.Min - FVector2D(Overlap), Max = Room.Area.Max + FVector2D(Overlap);
            const FVector2D MinMax(Min.X, Max.Y), MaxMin(Max.X, Min.Y);
            const auto Along = [&](const uint8 Wall, const FVector2D& From, const FVector2D& To)
            {
                const int32 Steps = Room.Walls & Wall ? FMath::CeilToInt(FVector2D::Distance(From, To) / 25.0) : -1;
                for (int32 Step = 0; Step <= Steps; ++Step)
                {
                    const FVector At(FMath::Lerp(From, To, static_cast<double>(Step) / Steps), Room.Ceiling + Overlap);
                    Edge.Add(House.CountAround(At) >= 2, At);
                }
            };
            Along(West, Min, MinMax);
            Along(East, MaxMin, Max);
            Along(South, Min, MaxMin);
            Along(North, MinMax, Max);
            const auto Up = [&](const uint8 Walls, const FVector2D& Place)
            {
                for (double Height = Room.Floor + 20.0; (Room.Walls & Walls) == Walls && Height < Room.Ceiling; Height += 45.0)
                {
                    Corner.Add(House.CountAround(FVector(Place, Height)) >= 2, FVector(Place, Height));
                }
            };
            Up(West | South, Min);
            Up(East | South, MaxMin);
            Up(West | North, MinMax);
            Up(East | North, Max);
        }
        for (const FDoorway& Door : Doorways)
        {
            FTally Header{*this, FString::Printf(TEXT("A gap over the doorway between %s"), Door.Name)};
            for (FVector At = Door.Top + FVector(0, 0, 5); At.Z < Door.Ceiling; At.Z += 15.0) { Header.Add(House.CountAround(At) >= 1, At); }
            const FVector Joint(Door.Top.X, Door.Top.Y, Door.Ceiling + Overlap);
            Header.Add(House.CountAround(Joint) >= 2, Joint);
        }
    }

    void CheckSightlines(const FHouseShell& House)
    {
        using namespace HouseEnclosure;
        // From the porch and from the doorstep, at a kid's eye level and at Mom's.
        FTally Door{*this, TEXT("Through the front door you look out of the house")};
        for (const FVector& Eye : {FVector(1180, -1720, 165), FVector(1180, -1720, 300), FVector(1180, -1500, 165), FVector(1180, -1500, 300)})
        {
            for (double Yaw = -45.0; Yaw <= 45.0; Yaw += 2.5)
            {
                for (double Pitch = -10.0; Pitch <= 25.0; Pitch += 2.5)
                {
                    const FVector Way = FRotator(Pitch, 90.0 + Yaw, 0.0).Vector();
                    const TOptional<FHitResult> Seen = House.Look(Eye, Eye + Way * 100000.0);
                    Door.Add(Seen && WholeHouse.IsInsideOrOn(Seen->ImpactPoint), Eye + Way * 1000.0);
                }
            }
        }
        // And from every room, every way there is.
        constexpr int32 Ways = 1500;
        const double Golden = UE_DOUBLE_PI * (3.0 - FMath::Sqrt(5.0));
        for (const FRoom& Room : Rooms)
        {
            FTally Gap{*this, FString::Printf(TEXT("A gap in the walls seen from the %s"), Room.Name)};
            for (const FVector2D& Part : {FVector2D(0.5, 0.5), FVector2D(0.12, 0.12), FVector2D(0.88, 0.12), FVector2D(0.12, 0.88), FVector2D(0.88, 0.88)})
            {
                for (const double Height : {150.0, 300.0})
                {
                    const FVector Eye(Room.Area.Min + Room.Area.GetSize() * Part, Room.Floor + Height);
                    for (int32 Way = 0; Way < Ways && House.CountAround(Eye) == 0; ++Way)
                    {
                        const double Rise = 1.0 - 2.0 * (Way + 0.5) / Ways, Flat = FMath::Sqrt(1.0 - Rise * Rise);
                        const FVector Along(Flat * FMath::Cos(Golden * Way), Flat * FMath::Sin(Golden * Way), Rise), Far = Eye + Along * 100000.0;
                        const TOptional<FHitResult> Seen = House.Look(Eye, Far);
                        Gap.Add((Seen && WholeHouse.IsInsideOrOn(Seen->ImpactPoint)) ||
                            Algo::AnyOf(WaysOut, [&](const FBox& Hole) { return FMath::LineBoxIntersection(Hole, Eye, Far, Far - Eye); }), Eye + Along * 1000.0);
                    }
                }
            }
        }
    }

    /** Mom is the tallest and her camera hangs highest. Wherever she stands or jumps, no ceiling may push it in. */
    void CheckHeadroom(const UWorld& World)
    {
        using namespace HouseEnclosure;
        const AHouseSeeker& Mom = *GetDefault<AHouseSeeker>();
        const USpringArmComponent* Arm = Mom.FindComponentByClass<USpringArmComponent>();
        if (!TestNotNull(TEXT("Mom has a camera arm"), Arm)) { return; }
        const float Radius = Mom.GetCapsuleComponent()->GetUnscaledCapsuleRadius(), HalfHeight = Mom.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
        const UCharacterMovementComponent& Legs = *Mom.GetCharacterMovement();
        const double Jump = FMath::Square(Legs.JumpZVelocity) / (2.0 * 980.0 * Legs.GravityScale);
        const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius, HalfHeight), Probe = FCollisionShape::MakeSphere(Arm->ProbeSize);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(MomsCamera), false);
        struct FLook { double Lift; double Pitch; };
        for (const FRoom& Room : Rooms)
        {
            // The basement is low on purpose.
            if (Room.Walls == NoWall) { continue; }
            FTally Cramped{*this, FString::Printf(TEXT("The ceiling of the %s pushes Mom's camera in"), Room.Name)};
            for (double X = Room.Area.Min.X + 50.0; X < Room.Area.Max.X; X += 100.0)
            {
                for (double Y = Room.Area.Min.Y + 50.0; Y < Room.Area.Max.Y; Y += 100.0)
                {
                    const FVector Middle(X, Y, Room.Floor + HalfHeight + 3.0);
                    if (World.OverlapBlockingTestByChannel(Middle, FQuat::Identity, ECC_Pawn, Body, Query)) { continue; }
                    for (const FLook& Look : {FLook{0.0, -60.0}, FLook{0.0, -30.0}, FLook{0.0, 0.0}, FLook{0.0, 15.0}, FLook{Jump, -35.0}, FLook{Jump, 0.0}})
                    {
                        for (double Yaw = 0.0; Yaw < 360.0; Yaw += 45.0)
                        {
                            const FVector From = Middle + Arm->GetRelativeLocation() + FVector(0, 0, Look.Lift);
                            FHitResult Hit;
                            const bool bHit = World.SweepSingleByChannel(Hit, From, From - FRotator(Look.Pitch, Yaw, 0.0).Vector() * Arm->TargetArmLength,
                                FQuat::Identity, Arm->ProbeChannel, Probe, Query);
                            Cramped.Add(!bHit || Hit.ImpactNormal.Z > -0.7 || Hit.ImpactPoint.Z < Room.Ceiling - 40.0, Middle);
                        }
                    }
                }
            }
        }
    }

    void CheckLampsAndLid(const UWorld& World)
    {
        using namespace HouseEnclosure;
        for (const FRoom& Room : Rooms)
        {
            bool bLit = false;
            for (TActorIterator<AActor> It(&World); It && !bLit; ++It)
            {
                const FVector At = It->IsA<ALight>() ? It->GetActorLocation() : It->GetComponentsBoundingBox(true).GetCenter();
                bLit = It->ActorHasTag(TEXT("CeilingLight")) && !It->IsHidden() && Room.Area.IsInside(FVector2D(At)) && At.Z > Room.Floor + 300.0 && At.Z < Room.Ceiling + 5.0;
            }
            TestTrue(FString::Printf(TEXT("A lamp hangs in the %s"), Room.Name), bLit);
        }
        // Mom's first look at the house is from above, and its lid comes off for that.
        const FHouseShell Closed(World), Open(World, TEXT("HouseLid"));
        for (TActorIterator<ACameraActor> It(&World); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("GlanceCamera"))) { continue; }
            for (const FVector& Place : {FVector(-600, -900, 0), FVector(-1500, -400, 0), FVector(700, -900, 0), FVector(1500, 600, 0), FVector(-900, 1750, 700)})
            {
                const FVector Eye = It->GetActorLocation(), Past = Place + (Place - Eye).GetSafeNormal() * 50.0;
                const TOptional<FHitResult> Room = Open.Look(Eye, Past), Roof = Closed.Look(Eye, Past);
                TestTrue(FString::Printf(TEXT("The overview looks into the room at %s"), *Place.ToCompactString()), Room && Room->ImpactPoint.Z < Place.Z + 200.0);
                TestTrue(FString::Printf(TEXT("But not through the lid (%s)"), *Place.ToCompactString()), Roof && Roof->ImpactPoint.Z > Place.Z + 200.0);
            }
        }
    }
};

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FHouseEnclosureTest, FHouseEnclosureBase, "MomsSlipper.Map.CeilingAndEnclosureAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseEnclosureTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("The house loads"), FEditorFileUtils::LoadMap(TEXT("/Game/House/L_House"), false, false))) { return false; }
    const UWorld* World = GEditor->GetEditorWorldContext().World();
    const FHouseShell House(*World);
    CheckCeilings(House);
    CheckJoints(House);
    CheckSightlines(House);
    CheckHeadroom(*World);
    CheckLampsAndLid(*World);
    return true;
}

/** What Scripts/build_neighbourhood.py puts around the house. Nobody can touch it, so this looks at the triangles themselves. */
class FHouseVista
{
public:
    static constexpr const TCHAR* SkyLabel = TEXT("Evening sky");

    explicit FHouseVista(const UWorld& World)
    {
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("HouseVista")) || It->GetActorLabel() == SkyLabel) { continue; }
            TInlineComponentArray<const UStaticMeshComponent*> Found(*It);
            for (const UStaticMeshComponent* Part : Found)
            {
                const UStaticMesh* Mesh = Part->GetStaticMesh();
                if (!Mesh || !Mesh->GetRenderData()) { continue; }
                Parts.Add(Part);
                if (!Shapes.Contains(Mesh))
                {
                    const FStaticMeshLODResources& Detail = Mesh->GetRenderData()->LODResources[0];
                    TArray<FVector>& Corners = Shapes.Add(Mesh);
                    for (int32 Index = 0; Index < Detail.IndexBuffer.GetNumIndices(); ++Index)
                    {
                        Corners.Add(FVector(Detail.VertexBuffers.PositionVertexBuffer.VertexPosition(Detail.IndexBuffer.GetIndex(Index))));
                    }
                }
                const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
                for (int32 Index = Many ? Many->GetInstanceCount() : 1; Index-- > 0;)
                {
                    FTransform Place = Part->GetComponentTransform();
                    if (Many) { Many->GetInstanceTransform(Index, Place, true); }
                    Pieces.Add({Mesh, Place});
                }
            }
        }
    }

    /** Whether anything out there covers the sky between the two points. */
    bool Covers(const FVector& From, const FVector& To) const
    {
        for (const FPiece& Piece : Pieces)
        {
            const FVector A = Piece.Place.InverseTransformPosition(From), B = Piece.Place.InverseTransformPosition(To);
            if (!FMath::LineBoxIntersection(Piece.Mesh->GetBoundingBox(), A, B, B - A)) { continue; }
            const TArray<FVector>& Corners = Shapes[Piece.Mesh];
            FVector Point, Normal;
            for (int32 Index = 0; Index + 2 < Corners.Num(); Index += 3)
            {
                if (FMath::SegmentTriangleIntersection(A, B, Corners[Index], Corners[Index + 1], Corners[Index + 2], Point, Normal)) { return true; }
            }
        }
        return false;
    }

    int32 Count(const TCHAR* Name) const
    {
        return Pieces.FilterByPredicate([Name](const FPiece& Piece) { return Piece.Mesh->GetName().StartsWith(Name); }).Num();
    }

    TArray<const UStaticMeshComponent*> Parts;

private:
    struct FPiece { const UStaticMesh* Mesh; FTransform Place; };
    TArray<FPiece> Pieces;
    TMap<const UStaticMesh*, TArray<FVector>> Shapes;
};

class FHouseWindowsBase : public FAutomationTestBase
{
public:
    using FAutomationTestBase::FAutomationTestBase;

protected:
    template <typename T>
    const T* FindOnly(const UWorld& World)
    {
        const T* Found = nullptr;
        int32 Count = 0;
        for (TActorIterator<T> It(&World); It; ++It, ++Count) { Found = *It; }
        TestEqual(FString::Printf(TEXT("How many of %s there are"), *T::StaticClass()->GetName()), Count, 1);
        return Found;
    }

    void CheckSky(const UWorld& World)
    {
        const ASkyAtmosphere* Air = FindOnly<ASkyAtmosphere>(World);
        const ADirectionalLight* Sun = FindOnly<ADirectionalLight>(World);
        const ASkyLight* Sky = FindOnly<ASkyLight>(World);
        const AExponentialHeightFog* Haze = FindOnly<AExponentialHeightFog>(World);
        if (!Air || !Sun || !Sky || !Haze) { return; }
        const UDirectionalLightComponent* Rays = CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
        const double Height = -Sun->GetActorRotation().Pitch;
        TestTrue(FString::Printf(TEXT("The sun is low (%.0f degrees) and warm (%.0f K)"), Height, Rays->Temperature),
            Height >= 14.0 && Height <= 18.0 && Rays->bUseTemperature && Rays->Temperature >= 3800.f && Rays->Temperature <= 4300.f);
        TestTrue(TEXT("The sun shines, casts shadows and is the sky's own"), Rays->IsRegistered() && Rays->Intensity > 0.f && Rays->CastShadows && Rays->IsUsedAsAtmosphereSunLight());
        TestTrue(TEXT("The air is there"), Air->GetComponent()->IsRegistered());
        const USkyLightComponent* Shade = Sky->GetLightComponent();
        TestTrue(TEXT("The sky's light comes from a finished cubemap, and not from a capture every frame"),
            Shade->IsRegistered() && Shade->SourceType == SLS_SpecifiedCubemap && Shade->Cubemap && !Shade->bRealTimeCapture && !Shade->CastShadows);
        const UExponentialHeightFogComponent* Fog = Haze->GetComponent();
        TestTrue(TEXT("The haze begins outside the house and is a cheap one"),
            Fog->IsRegistered() && Fog->FogDensity > 0.f && Fog->FogMaxOpacity > 0.f && Fog->StartDistance > 4000.f && !Fog->bEnableVolumetricFog);

        const AStaticMeshActor* Dome = nullptr;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            TestFalse(FString::Printf(TEXT("%s is a cloud that needs ray marching"), *It->GetActorLabel()), It->FindComponentByClass<UVolumetricCloudComponent>() != nullptr);
            if (It->GetActorLabel() == FHouseVista::SkyLabel) { Dome = Cast<AStaticMeshActor>(*It); }
        }
        if (!TestNotNull(TEXT("There is a sky"), Dome)) { return; }
        const UStaticMeshComponent* Ball = Dome->GetStaticMeshComponent();
        const UMaterial* Paint = Ball->GetMaterial(0) ? Ball->GetMaterial(0)->GetMaterial() : nullptr;
        TestTrue(TEXT("It is painted as a sky, and weighs nothing"), Paint && Paint->bIsSky && !Ball->CastShadow && Ball->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        TestTrue(TEXT("The haze does not cover it"), Fog->FogCutoffDistance > 0.f && Fog->FogCutoffDistance < Ball->Bounds.BoxExtent.X - 6000.0);
    }

    void CheckNeighbourhood(const FHouseVista& Vista)
    {
        for (const UStaticMeshComponent* Part : Vista.Parts)
        {
            TestTrue(FString::Printf(TEXT("%s is scenery only"), *Part->GetOwner()->GetActorLabel()), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                !Part->CastShadow && !Part->bAffectDynamicIndirectLighting && !Part->GetGenerateOverlapEvents());
        }
        for (const TCHAR* Name : {TEXT("SM_NeighbourHouse"), TEXT("SM_StreetLamp"), TEXT("SM_SuburbFence"), TEXT("SM_SuburbHedge"), TEXT("SM_Treeline"), TEXT("SM_Hill")})
        {
            TestTrue(FString::Printf(TEXT("%s stands all around (%d)"), Name, Vista.Count(Name)), Vista.Count(Name) >= 5);
        }
    }

    void CheckCurtains(const UWorld& World)
    {
        int32 Hung = 0;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("Curtain"))) { continue; }
            TInlineComponentArray<const UStaticMeshComponent*> Parts(*It);
            for (const UStaticMeshComponent* Part : Parts)
            {
                const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
                Hung += Many ? Many->GetInstanceCount() : 1;
                TestTrue(FString::Printf(TEXT("Nobody and no camera catches on %s"), *It->GetActorLabel()),
                    Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->GetGenerateOverlapEvents());
                TestFalse(FString::Printf(TEXT("%s casts a shadow"), *It->GetActorLabel()), Part->CastShadow);
            }
        }
        // A rod and two drapes for each of 19 windows, and two blinds.
        TestTrue(FString::Printf(TEXT("Curtains hang in the windows (%d pieces)"), Hung), Hung >= 59);
    }

    void CheckPanes(const UWorld& World, const FHouseShell& House, const FHouseVista& Vista)
    {
        using namespace HouseEnclosure;
        TArray<const AActor*> Panes;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (It->ActorHasTag(TEXT("WindowGlass"))) { Panes.Add(*It); }
        }
        TestEqual(TEXT("Panes of glass"), Panes.Num(), 25);
        FTally Frame{*this, TEXT("A gap beside a window")}, View{*this, TEXT("The world ends outside a window")}, Clear{*this, TEXT("Something is in front of the glass")};
        for (const AActor* Pane : Panes)
        {
            const FString Label = Pane->GetActorLabel();
            const UStaticMeshComponent* Glass = Pane->FindComponentByClass<UStaticMeshComponent>();
            if (!TestNotNull(*Label, Glass)) { continue; }
            bool bSolid = Glass->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics;
            for (const ECollisionChannel Channel : {ECC_Pawn, ECC_WorldDynamic, ECC_PhysicsBody, ECC_Visibility}) { bSolid &= Glass->GetCollisionResponseToChannel(Channel) == ECR_Block; }
            TestTrue(FString::Printf(TEXT("%s stops kids and slippers"), *Label), bSolid);
            TestTrue(FString::Printf(TEXT("%s lets the light through"), *Label), !Glass->CastShadow && !Glass->bAffectDynamicIndirectLighting);
            const UMaterialInterface* Look = Glass->GetMaterial(0);
            TestTrue(FString::Printf(TEXT("%s is see-through"), *Label), Look && IsTranslucentBlendMode(*Look));

            const FBox Box = Glass->Bounds.GetBox();
            const FVector Half = Box.GetExtent(), Middle = Box.GetCenter();
            const bool bFacesX = Half.X < Half.Y;
            const FVector Across = bFacesX ? FVector(1, 0, 0) : FVector(0, 1, 0), Side = bFacesX ? FVector(0, 1, 0) : FVector(1, 0, 0);
            const bool bRoomAhead = Algo::AnyOf(Rooms, [&](const FRoom& Room)
            {
                const FVector Inside = Middle + Across * 110.0;
                return Room.Area.IsInside(FVector2D(Inside)) && Inside.Z > Room.Floor && Inside.Z < Room.Ceiling;
            });
            const FVector Out = bRoomAhead ? -Across : Across;
            for (const AActor* Other : Panes)
            {
                const FBox Near = FBox(Middle - Side * (Half - 5.0) - FVector(0, 0, Half.Z - 5.0) - Across * 60.0, Middle + Side * (Half - 5.0) + FVector(0, 0, Half.Z - 5.0) + Across * 60.0);
                TestFalse(FString::Printf(TEXT("%s has a second pane behind it"), *Label), Other != Pane && Near.Intersect(Other->GetComponentsBoundingBox(true)));
            }

            // The back door's pane sits in a sliding frame, and not in the wall.
            const double Reach = FMath::Max(Half.X, Half.Y);
            for (double Along = -1.0; Along <= 1.0 && !Label.StartsWith(TEXT("Back door")); Along += 0.1)
            {
                for (const double End : {-1.0, 1.0})
                {
                    for (const FVector& At : {Middle + Side * End * (Reach + 4.0) + FVector(0, 0, Along * Half.Z), Middle + Side * Along * Reach + FVector(0, 0, End * (Half.Z + 4.0))})
                    {
                        Frame.Add(House.CountAround(At) >= 1, At);
                    }
                }
            }
            for (double Yaw = -60.0; Yaw <= 60.0; Yaw += 4.0)
            {
                // From as far back as the wall beside a narrow pane allows.
                const double Back = FMath::Min(90.0, (Reach - 8.0) / FMath::Max(0.01, FMath::Sin(FMath::DegreesToRadians(FMath::Abs(Yaw)))));
                const FVector Way = Out.RotateAngleAxis(Yaw, FVector::UpVector), Eye = Middle - Way * Back, Beyond = Middle + Way * 40.0, Far = Middle + Way * 250000.0;
                const TOptional<FHitResult> First = House.Look(Eye, Beyond);
                Clear.Add(First && First->GetActor() == Pane, Eye);
                View.Add(House.Look(Beyond, Far).IsSet() || Vista.Covers(Beyond, Far), Beyond);
            }
        }
    }
};

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FHouseWindowsTest, FHouseWindowsBase, "MomsSlipper.Map.WindowsAndSkyboxAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseWindowsTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("The house loads"), FEditorFileUtils::LoadMap(TEXT("/Game/House/L_House"), false, false))) { return false; }
    const UWorld* World = GEditor->GetEditorWorldContext().World();
    const FHouseVista Vista(*World);
    CheckSky(*World);
    CheckNeighbourhood(Vista);
    CheckCurtains(*World);
    CheckPanes(*World, FHouseShell(*World), Vista);
    return true;
}

/** The rooms as Scripts/furnish_rooms.py leaves them: millwork without gaps, a floor of their own, and things that stand where they seem to. */
class FHouseRoomsBase : public FHouseMapAuditBase
{
public:
    using FHouseMapAuditBase::FHouseMapAuditBase;

protected:
    /** Every actor with this tag, and that it only decorates: nothing bumps into it, and it costs no shadow. */
    TArray<const AActor*> CheckDecoration(const UWorld& World, const FName Tag)
    {
        TArray<const AActor*> Found;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (!It->ActorHasTag(Tag)) { continue; }
            const UInstancedStaticMeshComponent* Many = It->FindComponentByClass<UInstancedStaticMeshComponent>();
            TestTrue(FString::Printf(TEXT("%s is a batch, solid for nobody and without a shadow"), *It->GetActorLabel()), Many && Many->GetInstanceCount() > 0 &&
                Many->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Many->CastShadow && !Many->GetGenerateOverlapEvents() && !Many->CanEverAffectNavigation());
            if (Many) { Found.Add(*It); }
        }
        return Found;
    }

    static TArray<FBox> BoxesOf(const TConstArrayView<const AActor*> Actors, const TCHAR* Profile)
    {
        TArray<FBox> Boxes;
        for (const AActor* Each : Actors)
        {
            const UInstancedStaticMeshComponent* Many = Each->FindComponentByClass<UInstancedStaticMeshComponent>();
            if (!Each->GetActorLabel().StartsWith(Profile)) { continue; }
            for (int32 Index = 0; Index < Many->GetInstanceCount(); ++Index)
            {
                FTransform Place;
                Many->GetInstanceTransform(Index, Place, true);
                Boxes.Add(Many->GetStaticMesh()->GetBoundingBox().TransformBy(Place));
            }
        }
        return Boxes;
    }

    /** Walks along the walls. Wherever there is wall at this height there has to be a piece of trim on it. */
    void CheckAlongWalls(const FHouseShell& House, const TArray<FBox>& Trim, const TCHAR* Profile, const TCHAR* Room, const FBox2D& Area, const double Height, const uint8 Walls)
    {
        using namespace HouseEnclosure;
        static const struct { EWall Wall; FVector2D Out; } Sides[] = {{West, {-1, 0}}, {East, {1, 0}}, {South, {0, -1}}, {North, {0, 1}}};
        // The front door with its frame, and the door of the cupboard under the stairs.
        const FBox Doors[] = {WaysOut[4].ExpandBy(FVector(16, 0, 200)), FBox(FVector(-2360, 1596, 0), FVector(-2320, 1814, 270))};
        FTally Bare{*this, FString::Printf(TEXT("No %s in the %s"), Profile, Room)};
        for (const auto& Side : Sides)
        {
            if (!(Walls & Side.Wall)) { continue; }
            const FVector2D Along(FMath::Abs(Side.Out.Y), FMath::Abs(Side.Out.X)), Corner = Side.Out.X + Side.Out.Y > 0 ? Area.Max : Area.Min;
            const double Start = Along | Area.Min, End = Along | Area.Max;
            for (double At = Start + 5.0; At < End - 4.0; At += 10.0)
            {
                const FVector2D Face = Along * At + Side.Out * (Side.Out | Corner);
                const TOptional<FHitResult> Wall = House.Look(FVector(Face - Side.Out * 3.0, Height), FVector(Face + Side.Out * 5.0, Height));
                const FVector Spot(Face - Side.Out * 0.9, Height);
                // An opening, or furniture right up against the wall.
                if (!Wall || Wall->bStartPenetrating || Algo::AnyOf(Doors, [&Spot](const FBox& Door) { return Door.IsInside(Spot); })) { continue; }
                Bare.Add(Trim.ContainsByPredicate([&Spot](const FBox& Piece) { return Piece.IsInsideOrOn(Spot); }), Spot);
            }
        }
    }

    void CheckMillwork(const UWorld& World)
    {
        using namespace HouseEnclosure;
        const TArray<const AActor*> Trim = CheckDecoration(World, TEXT("HouseTrim"));
        TestTrue(TEXT("Walls have skins of their own"), CheckDecoration(World, TEXT("RoomSkin")).Num() > 12);
        const FHouseShell House(World);
        const TArray<FBox> Boards = BoxesOf(Trim, TEXT("Trim baseboard")), Crowns = BoxesOf(Trim, TEXT("Trim crown")), Rails = BoxesOf(Trim, TEXT("Trim chair rail"));
        for (const TCHAR* Profile : {TEXT("Trim wainscot"), TEXT("Trim stair skirting"), TEXT("Trim stair wainscot"), TEXT("Trim corner")})
        {
            TestTrue(FString::Printf(TEXT("There is a %s"), Profile), !BoxesOf(Trim, Profile).IsEmpty());
        }
        // The ceiling of the great room and the one over the gallery end at the beam between them.
        const FBox2D GreatTop({-1940.0, -1430.0}, {1950.0, 1400.0}), GalleryTop({-1940.0, 1460.0}, {1950.0, 2000.0});
        const FBox2D Great({-1940.0, -1430.0}, {1950.0, 1430.0}), Hall({-1940.0, 1530.0}, {1950.0, 2000.0}), Gallery({-1940.0, 1430.0}, {1950.0, 2000.0}), Foot({-2339.0, 1530.0}, {-2040.0, 2350.0}),
            Well({-3240.0, 1530.0}, {-2040.0, 2350.0}), KidsRoom({-1940.0, 2100.0}, {-600.0, 4380.0}), Bath({-500.0, 2100.0}, {600.0, 4380.0}), Master({700.0, 2100.0}, {1950.0, 4380.0});
        const struct { const TCHAR* Name; FBox2D Area; double Floor; double Ceiling; uint8 Walls; uint8 Crowned; } Runs[] = {
            {TEXT("great room"), Great, 0.0, 1350.0, AllWalls, NoWall}, {TEXT("top of the great room"), GreatTop, 0.0, 1350.0, NoWall, West | East | South}, {TEXT("hallway"), Hall, 0.0, 650.0, AllWalls, AllWalls},
            {TEXT("kids' bedroom"), KidsRoom, 0.0, 650.0, AllWalls, AllWalls}, {TEXT("bathroom"), Bath, 0.0, 650.0, AllWalls, AllWalls},
            {TEXT("master bedroom"), Master, 0.0, 650.0, AllWalls, AllWalls}, {TEXT("foot of the stairs"), Foot, 0.0, 1350.0, AllWalls, NoWall},
            {TEXT("stairwell"), Well, 0.0, 1350.0, NoWall, AllWalls}, {TEXT("gallery"), Gallery, 700.0, 1350.0, West | East | North, NoWall},
            {TEXT("top of the gallery"), GalleryTop, 700.0, 1350.0, NoWall, West | East | North},
            {TEXT("playroom"), KidsRoom, 700.0, 1350.0, AllWalls, AllWalls}, {TEXT("upstairs bathroom"), Bath, 700.0, 1350.0, AllWalls, AllWalls},
            {TEXT("master suite"), Master, 700.0, 1350.0, AllWalls, AllWalls}};
        for (const auto& Run : Runs)
        {
            if (Run.Walls) { CheckAlongWalls(House, Boards, TEXT("baseboard"), Run.Name, Run.Area, Run.Floor + 12.0, Run.Walls); }
            if (Run.Crowned) { CheckAlongWalls(House, Crowns, TEXT("crown moulding"), Run.Name, Run.Area, Run.Ceiling - 8.0, Run.Crowned); }
        }
        // The first look inside: from the front door along the walls of the hall, and up the stairs.
        CheckAlongWalls(House, Rails, TEXT("chair rail"), TEXT("hallway"), Hall, 176.0, AllWalls);
        CheckAlongWalls(House, Rails, TEXT("chair rail"), TEXT("great room"), Great, 176.0, West);
    }

    void CheckFinishes(const UWorld& World)
    {
        // White paint in Lumen: above this, the light never dies down and every shadow is washed out.
        constexpr float Brightest = 0.82f;
        TSet<const UMaterialInterface*> Seen;
        int32 Aligned = 0;
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
            for (const UStaticMeshComponent* Part : Parts)
            {
                for (const UMaterialInterface* Look : Part->GetMaterials())
                {
                    if (!Look || Seen.Contains(Look) || !Look->GetMaterial()) { continue; }
                    Seen.Add(Look);
                    const bool bAligned = Look->GetMaterial()->GetName() == TEXT("M_HouseWorldAlignedPBR");
                    if (!bAligned && Look->GetMaterial()->GetName() != TEXT("M_HouseFinish")) { continue; }
                    Aligned += bAligned ? 1 : 0;
                    FLinearColor Tint;
                    float Glow = 0.f;
                    Look->GetScalarParameterValue(FName(TEXT("Glow")), Glow);
                    if (Look->GetVectorParameterValue(FName(TEXT("Tint")), Tint) && (bAligned || Glow <= 0.f) && FMath::Max3(Tint.R, Tint.G, Tint.B) > Brightest)
                    {
                        AddError(FString::Printf(TEXT("%s reflects %.2f of the light"), *Look->GetName(), FMath::Max3(Tint.R, Tint.G, Tint.B)));
                    }
                }
            }
        }
        TestTrue(FString::Printf(TEXT("The building has its own library of surfaces (%d)"), Aligned), Aligned > 25);

        // What a foot lands on, all over each room.
        const struct { const TCHAR* Name; FBox2D Area; double Floor; const TCHAR* Surface; } Floors[] = {
            {TEXT("living room"), {{-1900.0, -1400.0}, {-60.0, 1400.0}}, 0.0, TEXT("PM_Wood")}, {TEXT("kitchen"), {{60.0, -1380.0}, {1900.0, 1400.0}}, 0.0, TEXT("PM_Tile")},
            {TEXT("hallway"), {{-1900.0, 1560.0}, {1900.0, 1970.0}}, 0.0, TEXT("PM_Wood")}, {TEXT("kids' bedroom"), {{-1900.0, 2130.0}, {-640.0, 4350.0}}, 0.0, TEXT("PM_Carpet")},
            {TEXT("bathroom"), {{-460.0, 2130.0}, {560.0, 4350.0}}, 0.0, TEXT("PM_Tile")}, {TEXT("master bedroom"), {{740.0, 2130.0}, {1910.0, 4350.0}}, 0.0, TEXT("PM_Carpet")},
            {TEXT("garage"), {{2100.0, 1580.0}, {4300.0, 3200.0}}, 0.0, TEXT("PM_Concrete")}, {TEXT("yard"), {{3100.0, -1300.0}, {5200.0, 200.0}}, 0.0, TEXT("PM_Grass")},
            {TEXT("gallery"), {{-1900.0, 1560.0}, {1900.0, 1970.0}}, 700.0, TEXT("PM_Carpet")}, {TEXT("playroom"), {{-1900.0, 2130.0}, {-640.0, 4350.0}}, 700.0, TEXT("PM_Carpet")},
            {TEXT("upstairs bathroom"), {{-460.0, 2130.0}, {560.0, 4350.0}}, 700.0, TEXT("PM_Tile")}, {TEXT("master suite"), {{740.0, 2130.0}, {1910.0, 4350.0}}, 700.0, TEXT("PM_Carpet")},
            {TEXT("balcony"), {{2100.0, 1560.0}, {3300.0, 1900.0}}, 700.0, TEXT("PM_Wood")}, {TEXT("laundry room"), {{740.0, 2140.0}, {1960.0, 3600.0}}, -640.0, TEXT("PM_Concrete")}};
        FCollisionQueryParams Query;
        Query.bReturnPhysicalMaterial = true;
        for (const auto& Floor : Floors)
        {
            HouseEnclosure::FTally Wrong{*this, FString::Printf(TEXT("The floor is not %s in the %s"), Floor.Surface, Floor.Name)};
            for (double X = Floor.Area.Min.X; X <= Floor.Area.Max.X; X += 70.0)
            {
                for (double Y = Floor.Area.Min.Y; Y <= Floor.Area.Max.Y; Y += 70.0)
                {
                    FHitResult Hit;
                    const FVector Foot(X, Y, Floor.Floor + 15.0);
                    // Not where something stands.
                    if (!World.LineTraceSingleByChannel(Hit, Foot, Foot - FVector(0, 0, 20.0), ECC_Pawn, Query) || Hit.bStartPenetrating || Hit.Distance < 12.0) { continue; }
                    Wrong.Add(Hit.PhysMaterial.IsValid() && Hit.PhysMaterial->GetName() == Floor.Surface, Hit.ImpactPoint);
                }
            }
        }
    }

    void CheckRoomProps(const UWorld& World)
    {
        const FHouseSurfaces Surfaces(World);
        const TActorIterator<ARecastNavMesh> Navigation(&World);
        if (!TestTrue(TEXT("There is a navigation mesh"), bool(Navigation))) { return; }
        int32 Standing = 0, Batched = 0, Solid = 0, Toys = 0;
        const auto Weigh = [this](const AActor& Prop, const FHouseSurfaces::FStand& Stand)
        {
            if (!Stand.On || FMath::Abs(Stand.Gap) > 1.0)
            {
                AddError(FString::Printf(TEXT("%s is %.1f cm off %s, at %.1f"), *Prop.GetActorLabel(), Stand.Gap, Stand.On ? *Stand.On->GetActorLabel() : TEXT("anything"), Stand.Bottom));
            }
        };
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("RoomProp"))) { continue; }
            const FString Name = It->GetActorLabel();
            const UStaticMeshComponent* Part = It->FindComponentByClass<UStaticMeshComponent>();
            if (!TestNotNull(*FString::Printf(TEXT("%s has a model"), *Name), Part)) { continue; }
            const FVector Size = Part->Bounds.BoxExtent * 2.0;
            const bool bBatch = Part->IsA<UInstancedStaticMeshComponent>(), bHangs = Name.StartsWith(TEXT("Hung | ")) || Name.Contains(TEXT("portraits"));
            if (bHangs) { TestTrue(FString::Printf(TEXT("%s hangs on something"), *Name), Surfaces.IsTouching({*It}, 1.0)); }
            else if (bBatch)
            {
                for (const FHouseSurfaces::FStand& Stand : Surfaces.MeasureEach(**It)) { Weigh(**It, Stand); ++Batched; }
            }
            else if (const TOptional<FHouseSurfaces::FStand> Stand = Surfaces.Measure({*It})) { Weigh(**It, *Stand); ++Standing; }

            const double Widest = bBatch ? Part->GetStaticMesh()->GetBoundingBox().GetSize().GetMax() : Size.GetMax();
            const float Allowed = Widest <= 45.0 ? 1400.f : Widest <= 170.0 ? 3000.f : 5500.f;
            TestTrue(FString::Printf(TEXT("%s disappears far away (%.0f)"), *Name, Part->LDMaxDrawDistance), Part->LDMaxDrawDistance > 0.f && Part->LDMaxDrawDistance <= Allowed);
            if (const AHouseProp* Toy = Cast<AHouseProp>(*It))
            {
                TestTrue(FString::Printf(TEXT("A kid can turn into %s"), *Name), Size.GetMax() * 0.5 <= HouseDisguiseTuning::MaxHalfSize);
                ++Toys;
                continue;
            }
            TestFalse(FString::Printf(TEXT("%s does nothing every frame"), *Name), It->PrimaryActorTick.bCanEverTick || Part->PrimaryComponentTick.bCanEverTick);
            if (Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
            {
                TestFalse(FString::Printf(TEXT("%s is only for show, without a shadow"), *Name), Part->CastShadow);
                continue;
            }
            ++Solid;
            const UBodySetup* Body = Part->GetStaticMesh()->GetBodySetup();
            TestTrue(FString::Printf(TEXT("%s is solid in a simple way"), *Name), Part->GetCollisionProfileName() == TEXT("BlockAll") && Body && Body->AggGeom.GetElementCount() > 0 &&
                Body->CollisionTraceFlag != CTF_UseComplexAsSimple);
            FNavLocation Through;
            const FVector Middle(Part->Bounds.Origin.X, Part->Bounds.Origin.Y, Part->Bounds.GetBox().Min.Z);
            TestFalse(FString::Printf(TEXT("The bots walk around %s"), *Name), Navigation->ProjectPoint(Middle, Through, FVector(4.0, 4.0, 30.0)));
        }
        TestTrue(FString::Printf(TEXT("Weighed the things in the rooms (%d and %d in batches)"), Standing, Batched), Standing >= 25 && Batched >= 40);
        TestTrue(FString::Printf(TEXT("Some are in the way (%d) and some can be thrown (%d)"), Solid, Toys), Solid >= 8 && Toys >= 4);

        // Mom's camera would jump forward at each of these in a hallway.
        for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
        {
            const FString Name = It->GetActorLabel();
            const UStaticMeshComponent& Part = *It->GetStaticMeshComponent();
            const bool bOnWall = Algo::AnyOf(TArray<const TCHAR*>{TEXT("photo"), TEXT("picture"), TEXT("mirror"), TEXT("sconce"), TEXT("painting"), TEXT("coat rack"), TEXT("Hung | ")},
                [&Name](const TCHAR* Kind) { return Name.Contains(Kind); });
            if (bOnWall && !It->IsHidden() && Part.IsVisible())
            {
                TestTrue(FString::Printf(TEXT("%s is not in the camera's way"), *Name), !Part.IsCollisionEnabled() || Part.GetCollisionResponseToChannel(ECC_Camera) != ECR_Block);
            }
        }
    }
};

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FHouseRoomsTest, FHouseRoomsBase, "MomsSlipper.Map.TrimMaterialsAndPropsAudit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseRoomsTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("The house loads"), FEditorFileUtils::LoadMap(TEXT("/Game/House/L_House"), false, false))) { return false; }
    const UWorld& World = *GEditor->GetEditorWorldContext().World();
    CheckMillwork(World);
    CheckFinishes(World);
    CheckRoomProps(World);
    CheckLabels(World);
    return true;
}

/** Runs, rolls, crouches and climbs into every corner of the house, then drops people out of the world. */
namespace HouseMapPlay
{
    using namespace HousePlayTest;

    struct FStation { FVector Feet; FVector Way; FString Name; };

    /** One body and the corners it still has to try. */
    struct FTour
    {
        int32 Id = INDEX_NONE;
        TArray<FStation> Stations;
        int32 Next = 0;
        int32 Rolls = 0;
        int32 Returned = 0;
        int32 Beat = 0;
        double Began = 0.0;
        double Lowest = 0.0;
        FString Where;
    };

    class FDriveMap final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        enum EBeat { Arrive, Run, Roll, Sneak, Climb };

        virtual bool Advance() override
        {
            const int32 Before = Step;
            const bool bDone = Step < 10 ? PlayStart() : Step < 20 ? PlayTours() : PlayFalls();
            if (Step != Before) { bPressed = false; }
            return bDone;
        }

        double Now() const { return FPlatformTime::Seconds() - StepStarted; }

        bool PlayStart()
        {
            if (Step == 0)
            {
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    AddLag({TEXT("Net PktLag=30")});
                    Tours[0].Id = LocalId(Clients[0]);
                    Tours[1].Id = LocalId(Clients[1]);
                    State->GetChaos()->SetEventsEnabled(false);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 2.f;
                    Mode->HuntSeconds = 900.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                return false;
            }
            Waiting = TEXT("the hunt is on and everyone has a body");
            if (State->Round.Phase == EHousePhase::Hunt && Mom && Everywhere([this](UWorld* World) { return Kid(World, Tours[0].Id) && Kid(World, Tours[1].Id); }))
            {
                Plan();
                Step = 10;
            }
            return false;
        }

        // -----------------------------------------------------------------------------------------------------------
        // Every corner
        // -----------------------------------------------------------------------------------------------------------

        void Plan()
        {
            const FVector Ways[] = {{1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {-1, 1, 0}, {-1, 0, 0}, {-1, -1, 0}, {0, -1, 0}, {1, -1, 0}};
            TArray<FStation> All;
            const auto Add = [this, &All](const FString& Name, const FVector& Feet, const FVector& Way)
            {
                if (CanStand(Feet)) { All.Add({Feet, Way.GetSafeNormal2D(), Name}); }
            };
            static const struct { const TCHAR* Name; FVector Middle; } Rooms[] = {
                {TEXT("living room"), {-900, -300, 0}}, {TEXT("kitchen"), {1200, -300, 0}}, {TEXT("hallway"), {-230, 1700, 0}}, {TEXT("kids bedroom"), {-900, 2900, 0}},
                {TEXT("bathroom"), {150, 3300, 0}}, {TEXT("master bedroom"), {1500, 3000, 0}}, {TEXT("stair hall"), {-2200, 1700, 0}}, {TEXT("garage"), {3000, 2600, 0}},
                {TEXT("west yard"), {2600, -600, 0}}, {TEXT("east yard"), {4800, -300, 0}}, {TEXT("patio"), {2500, 900, 0}}, {TEXT("laundry room"), {1200, 2600, -640}},
                {TEXT("storage room"), {3000, 2600, -640}}, {TEXT("treehouse"), {4700, 600, 420}}, {TEXT("gallery"), {-300, 1750, 700}}, {TEXT("playroom"), {-1300, 3000, 700}},
                {TEXT("upstairs bathroom"), {100, 3300, 700}}, {TEXT("master suite"), {1300, 3000, 700}}, {TEXT("balcony"), {3300, 1650, 700}}};
            for (const auto& Room : Rooms)
            {
                const TOptional<FVector> Middle = FindRoom(Room.Middle);
                if (!Test->TestTrue(FString::Printf(TEXT("There is room to stand in the %s"), Room.Name), Middle.IsSet())) { continue; }
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(Ways); ++Index)
                {
                    const FVector Way = Ways[Index].GetSafeNormal();
                    FHitResult Wall;
                    const FVector From = *Middle + FVector(0, 0, 90);
                    const double Far = Server->SweepSingleByChannel(Wall, From, From + Way * 1400.0, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Everybody())
                        ? Wall.Distance : 1400.0;
                    Add(FString::Printf(TEXT("%s, corner %d"), Room.Name, Index), *Middle + Way * FMath::Max(0.0, Far - 110.0), Way);
                }
            }
            for (TActorIterator<AHouseSpot> Spot(Server); Spot; ++Spot)
            {
                const FVector Exit = Spot->GetExitLocation();
                Add(Spot->SpotName, FloorUnder(Exit), Spot->GetActorLocation() - Exit);
            }
            const AHouseCage& Cage = *AHouseCage::FindAny(Server);
            for (const FVector& Way : Ways) { Add(TEXT("playpen edge"), FloorUnder(Cage.GetActorTransform().TransformPosition(Way.GetSafeNormal() * 330.0)), -Cage.GetActorQuat().RotateVector(Way)); }
            for (TActorIterator<AStaticMeshActor> Seam(Server); Seam; ++Seam)
            {
                if (!Seam->ActorHasTag(TEXT("FloorSeam"))) { continue; }
                // Doorways: across the seam wherever the wall above it leaves room to stand.
                const FBox Box = Seam->GetStaticMeshComponent()->Bounds.GetBox();
                const bool bAlongX = Box.GetSize().X > Box.GetSize().Y;
                const FVector Along = bAlongX ? FVector::ForwardVector : FVector::RightVector, Across = bAlongX ? FVector::RightVector : FVector::ForwardVector;
                const double Half = Box.GetExtent().Dot(Along);
                int32 Found = 0;
                for (double At = -Half + 40.0; At < Half - 30.0 && Found < 2; At += 45.0)
                {
                    const FVector Feet = FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z + 0.5) + Along * At;
                    if (!CanStand(Feet) || !CanStand(Feet - Across * 70.0)) { continue; }
                    Add(Seam->GetActorLabel(), Feet - Across * 70.0, Across);
                    ++Found;
                    At += 400.0;
                }
            }
            static const FStation Steps[] = {
                {{-2250, 2175, 0}, {-1, 0, 0}, TEXT("foot of the stairs")}, {{-2850, 2175, 350}, {1, 0, 0}, TEXT("landing, down")}, {{-2900, 1700, 350}, {1, 0, 0}, TEXT("landing, up")},
                {{-2150, 1700, 700}, {-1, 0, 0}, TEXT("top of the stairs")}, {{3275, 300, 0}, {0, 1, 0}, TEXT("bulkhead steps")}, {{3275, 1500, -640}, {0, -1, 0}, TEXT("bulkhead steps, up")},
                {{3260, 3450, 0}, {-1, 0, 0}, TEXT("creaky stairs")}, {{1980, 3450, -640}, {1, 0, 0}, TEXT("creaky stairs, up")}};
            for (const FStation& Each : Steps) { Add(Each.Name, Each.Feet, Each.Way); }
            Test->TestTrue(FString::Printf(TEXT("Enough corners to try (%d)"), All.Num()), All.Num() > 130);
            // The kids share them; Mom takes every other one after them.
            for (int32 Index = 0; Index < All.Num(); ++Index)
            {
                Tours[Index % 2].Stations.Add(All[Index]);
                if (Index % 4 < 2) { Tours[2].Stations.Add(All[(Index + All.Num() / 2) % All.Num()]); }
            }
        }

        FCollisionQueryParams Everybody() const
        {
            FCollisionQueryParams Query;
            for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Query.AddIgnoredActor(*Body); }
            return Query;
        }

        bool CanStand(const FVector& Feet) const
        {
            FHitResult Floor;
            // As wide and high as Mom, who is the biggest.
            const UCapsuleComponent& Capsule = *Mom->GetCapsuleComponent();
            const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
            return Server->LineTraceSingleByChannel(Floor, Feet + FVector(0, 0, 60), Feet - FVector(0, 0, 30), ECC_Pawn, Everybody()) && FMath::Abs(Floor.ImpactPoint.Z - Feet.Z) < 12.0 &&
                !Server->OverlapBlockingTestByChannel(Feet + FVector(0, 0, Capsule.GetScaledCapsuleHalfHeight() + 13.0), FQuat::Identity, ECC_Pawn, Shape, Everybody());
        }

        TOptional<FVector> FindRoom(const FVector& Middle) const
        {
            for (double Reach = 0.0; Reach < 320.0; Reach += 40.0)
            {
                for (double Turn = 0.0; Turn < UE_DOUBLE_TWO_PI; Turn += UE_DOUBLE_PI / 6.0)
                {
                    const FVector Feet = Middle + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0) * Reach;
                    if (CanStand(Feet)) { return Feet; }
                }
            }
            return {};
        }

        FVector FloorUnder(const FVector& At) const
        {
            FHitResult Floor;
            return Server->LineTraceSingleByChannel(Floor, At + FVector(0, 0, 40), At - FVector(0, 0, 300), ECC_Pawn, Everybody()) ? Floor.ImpactPoint : At;
        }

        bool PlayTours()
        {
            Waiting = TEXT("everyone tries every corner");
            const bool bFirst = Walk(Tours[0], *Kid(Server, Tours[0].Id), *Kid(ClientOf(Tours[0].Id), Tours[0].Id), *Player(Tours[0].Id));
            const bool bSecond = Walk(Tours[1], *Kid(Server, Tours[1].Id), *Kid(ClientOf(Tours[1].Id), Tours[1].Id), *Player(Tours[1].Id));
            const bool bMom = Walk(Tours[2], *Mom, *Mom, *Host);
            if (!bFirst || !bSecond || !bMom) { return false; }
            for (const FTour& Tour : Tours)
            {
                Test->TestTrue(FString::Printf(TEXT("Tried its corners (%d, %d rolls)"), Tour.Stations.Num(), Tour.Rolls), Tour.Stations.Num() > 60 && (Tour.Id == INDEX_NONE || Tour.Rolls > 20));
            }
            Step = 20;
            return false;
        }

        /** Runs at the corner, rolls into it, sneaks and climbs, then goes on to the next. */
        bool Walk(FTour& Tour, AHouseCharacter& Body, AHouseCharacter& Here, AHouseController& Controller)
        {
            const double Time = FPlatformTime::Seconds() - Tour.Began;
            AHouseHider* Child = Cast<AHouseHider>(&Body);
            if (Body.GetTimesReturned() > Tour.Returned)
            {
                Tour.Returned = Body.GetTimesReturned();
                Test->AddError(FString::Printf(TEXT("%s fell through the floor at the %s"), Child ? TEXT("A kid") : TEXT("Mom"), *Tour.Where));
            }
            if (Tour.Beat == Arrive)
            {
                if (Tour.Next == Tour.Stations.Num())
                {
                    Release(Controller, EKeys::W);
                    return true;
                }
                // Whoever flopped off the balcony gets up first.
                if (Child && !Child->IsFreeOnFoot()) { return false; }
                const FStation& To = Tour.Stations[Tour.Next++];
                Tour.Where = To.Name;
                StepStarted = FPlatformTime::Seconds();
                Tour.Began = StepStarted;
                if (Child) { PlaceKid(Tour.Id, To.Feet); }
                else { Place(Body, To.Feet); }
                Controller.SetControlRotation(To.Way.Rotation());
                Press(Controller, EKeys::W);
                Tour.Beat = Run;
            }
            else if (Tour.Beat == Run && Time > 0.3)
            {
                Tour.Beat = Roll;
                if (Child && Child->GetDodgeRollCooldownRemaining() <= 0.f && Child->IsFreeOnFoot())
                {
                    Press(Controller, EKeys::C);
                    ++Tour.Rolls;
                }
            }
            else if (Tour.Beat == Roll && Time > 0.7)
            {
                Release(Controller, EKeys::C);
                Press(Controller, EKeys::LeftControl);
                Tour.Beat = Sneak;
            }
            else if (Tour.Beat == Sneak && Time > 0.85)
            {
                Release(Controller, EKeys::LeftControl);
                Press(Controller, EKeys::SpaceBar);
                Tour.Beat = Climb;
            }
            else if (Tour.Beat == Climb && Time > 1.15)
            {
                Release(Controller, EKeys::SpaceBar);
                Tour.Beat = Arrive;
            }
            return false;
        }

        // -----------------------------------------------------------------------------------------------------------
        // Out of the world
        // -----------------------------------------------------------------------------------------------------------

        /** Stands Body on the lawn until it has been remembered, then puts it where nobody should be. True once it is back and at rest. */
        bool Lose(AHouseCharacter& Body, const TFunctionRef<void()> Drop, const FVector& Home, const double Reach)
        {
            const AHouseHider* Child = Cast<AHouseHider>(&Body);
            if (!bPressed)
            {
                if (!bHome)
                {
                    if (Child) { PlaceKid(Child->GetPlayerState()->GetPlayerId(), Home); }
                    else { Place(Body, Home); }
                    bHome = true;
                }
                const TOptional<FVector>& Known = Body.GetLastValidGroundedLocation();
                if (Now() < 1.2 || !Known || FVector::Dist2D(*Known, Home) > 60.0) { return false; }
                Returned = Body.GetTimesReturned();
                bPressed = true;
                Drop();
                return false;
            }
            const auto IsBack = [&Home, Reach](const AHouseCharacter& Who)
            {
                const double Up = Who.GetActorLocation().Z - Home.Z;
                const AHouseHider* Lying = Cast<AHouseHider>(&Who);
                const bool bOnFloor = Lying && Lying->bRagdoll ? Up > 0.0 && Up < 150.0 : FMath::Abs(Up - Who.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) < 15.0;
                return FVector::Dist2D(Who.GetActorLocation(), Home) < Reach && bOnFloor && Who.GetVelocity().Size() < 20.0;
            };
            if (Body.GetTimesReturned() == Returned || !IsBack(Body)) { return false; }
            if (Child && !Everywhere([&](UWorld* World) { const AHouseHider* Seen = Kid(World, Child->GetPlayerState()->GetPlayerId()); return Seen && IsBack(*Seen); })) { return false; }
            Test->TestEqual(TEXT("Put back once and for good"), Body.GetTimesReturned(), Returned + 1);
            bHome = false;
            ++Step;
            return true;
        }

        AStaticMeshActor* MakeBlock(const FVector& Middle, const FVector& Size) const
        {
            AStaticMeshActor* Block = Server->SpawnActor<AStaticMeshActor>(Middle, FRotator::ZeroRotator);
            Block->SetMobility(EComponentMobility::Movable);
            Block->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
            Block->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
            Block->SetActorScale3D(Size / 100.0);
            return Block;
        }

        bool PlayFalls()
        {
            const int32 Id = Tours[0].Id;
            AHouseHider& Child = *Kid(Server, Id);
            const FVector Lawn(3600, -800, 0), Under(3600, -800, -1200);
            switch (Step)
            {
            case 20:
                Waiting = TEXT("a kid under the map is put back on the lawn on every machine");
                Lose(Child, [&] { PlaceKid(Id, Under); }, Lawn, 80.0);
                break;
            case 21:
                Waiting = TEXT("a kid the engine calls lost is put back");
                Lose(Child, [&] { static_cast<AActor&>(Child).FellOutOfWorld(*GetDefault<UDamageType>()); }, Lawn, 80.0);
                break;
            case 22:
                Waiting = TEXT("a kid standing on the slab under the floors is put back");
                Lose(Child, [&]
                {
                    Slab = MakeBlock(FVector(3600, -800, 1500), FVector(400, 400, 50));
                    Slab->Tags.Add(HouseFooting::SafetySlabTag);
                    PlaceKid(Id, FVector(3600, -800, 1527));
                }, Lawn, 80.0);
                break;
            case 23:
                Waiting = TEXT("a kid whose last place is taken is put on the floor nearby");
                if (Slab.IsValid()) { Slab->Destroy(); }
                Lose(Child, [&]
                {
                    Boulder = MakeBlock(Lawn + FVector(0, 0, 100), FVector(160, 160, 200));
                    PlaceKid(Id, Under);
                }, Lawn, 1600.0);
                break;
            case 24:
                Waiting = TEXT("Mom under the map is put back");
                if (Boulder.IsValid()) { Boulder->Destroy(); }
                Lose(*Mom, [&] { Place(*Mom, Under); }, Lawn, 80.0);
                break;
            case 25:
                Waiting = TEXT("a bonked kid who sinks through the floor is put back");
                Lose(Child, [&]
                {
                    Test->TestTrue(TEXT("The kid is bonked"), Mode->Catch(&Child));
                    Child.SetActorLocation(Under, false, nullptr, ETeleportType::TeleportPhysics);
                    Child.GetMesh()->SetAllPhysicsPosition(Under);
                }, Lawn, 350.0);
                break;
            case 26:
                Test->TestTrue(TEXT("Still in the round, bonked and not lost"), Child.bRagdoll && !Child.IsActorBeingDestroyed() && State->Round.Phase == EHousePhase::Hunt);
                Place(*Mom, FVector(-1100, -520, 0));
                ++Step;
                break;
            case 27:
                return PlayWindow();
            }
            return false;
        }

        /** Mom's slipper comes back off the living room window, where her preview said it would. */
        bool PlayWindow()
        {
            Waiting = TEXT("the slipper bounces off the window on every machine");
            AHouseSlipper& Slipper = *Mom->Slipper;
            if (!bPressed)
            {
                if (Now() < 1.0) { return false; }
                const FVector Hand(-1500, -520, 400), Way = FVector(-1.0, 0.1, 0.1).GetSafeNormal();
                UHouseBankShotPreview* Preview = NewObject<UHouseBankShotPreview>(Mom);
                Preview->RegisterComponent();
                Preview->Show(Slipper, Hand, Way * Slipper.GetLaunchSpeed(0.f), Slipper.GetLaunchGravityScale(0.f), 0.f);
                const FHouseBankShot& Shot = Preview->GetShot();
                if (Test->TestTrue(TEXT("Her preview turns at the window"), Shot.TurnCount > 0 && Shot.Turns[0].bBank)) { Foretold = Shot.Turns[0].Location; }
                Preview->DestroyComponent();
                Slipper.Throw(Way, 0.f, &Hand);
                bPressed = true;
                return false;
            }
            Everywhere([&](UWorld* World)
            {
                for (TActorIterator<AHouseSeeker> It(World); It; ++It)
                {
                    const FSlipperBounceState* Seen = It->Slipper ? &It->Slipper->GetBounce() : nullptr;
                    if (Seen && Seen->ThrowId == Slipper.GetFlight().ThrowId && Seen->Count == 1 && !Echoes.Contains(World)) { Echoes.Add(World, *Seen); }
                }
                return true;
            });
            if (Echoes.Num() < 3) { return false; }
            for (const TPair<UWorld*, FSlipperBounceState>& Each : Echoes)
            {
                Test->TestTrue(TEXT("It rings like glass"), Each.Value.Hit == EHouseSlipperHit::Glass);
                Test->TestTrue(TEXT("It comes back into the room"), Each.Value.ImpactNormal.X > 0.9);
                Test->TestTrue(FString::Printf(TEXT("It turned where the preview said (%s, %s)"), *Foretold.ToCompactString(), *Each.Value.ImpactLocation.ToCompactString()),
                    FVector::Dist(Foretold, Each.Value.ImpactLocation) < 40.0);
            }
            return true;
        }

        FTour Tours[3];
        TWeakObjectPtr<AStaticMeshActor> Slab, Boulder;
        TMap<UWorld*, FSlipperBounceState> Echoes;
        FVector Foretold = FVector::ZeroVector;
        int32 Returned = 0;
        bool bHome = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseMapPlayTest, "MomsSlipper.Map.NobodyFallsThrough", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseMapPlayTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseMapPlay::FDriveMap>(this));
    return true;
}

#endif
