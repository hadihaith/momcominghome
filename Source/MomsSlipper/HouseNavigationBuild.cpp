#include "HouseEditorTools.h"

#if WITH_EDITOR
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseContraptions.h"
#include "HouseHider.h"
#include "HouseMidnightSnack.h"
#include "HouseMischief.h"
#include "HouseNavigation.h"
#include "HouseSpot.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "StaticMeshCompiler.h"

namespace
{
    const FName NavigationTag(TEXT("HouseNavigation"));

    void ConfigureNavMesh(ARecastNavMesh& Mesh)
    {
        Mesh.Modify();
        Mesh.TileSizeUU = 1000.f;
        // The house never moves and its furniture does not either; loose props are walked through or shoved aside.
        for (const ENavigationDataResolution Resolution : {ENavigationDataResolution::Low, ENavigationDataResolution::Default, ENavigationDataResolution::High})
        {
            Mesh.SetCellSize(Resolution, 10.f);
            Mesh.SetCellHeight(Resolution, 6.f);
            Mesh.SetAgentMaxStepHeight(Resolution, 44.f);
        }
        Mesh.AgentMaxSlope = 47.f;
        Mesh.MinRegionArea = 2500.f;
        Mesh.bFixedTilePoolSize = false;
    }

    /** A kid's body, for asking the level what it has room for. */
    struct FKidProbe
    {
        const UWorld& World;
        const float Radius = GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleRadius();
        const float HalfHeight = GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const FCollisionQueryParams Query{SCENE_QUERY_STAT(HouseNavigationBuild), false};

        FCollisionShape Body() const { return FCollisionShape::MakeCapsule(Radius - 2.f, HalfHeight - 2.f); }
        FVector Center(const FVector& Floor) const { return Floor + FVector(0, 0, HalfHeight + 4.f); }

        /** Whether a kid at From, facing To, mantles something they can walk off again on the far side. As AHouseHider::FindMantle. */
        bool CanClimbOver(const FVector& From, const FVector& To) const
        {
            const FVector Way = (To - From).GetSafeNormal2D();
            FHitResult Wall;
            bool bFound = false;
            for (const double Height : {35.0, 68.0})
            {
                const FVector Start = From + FVector(0, 0, Height);
                bFound = bFound || (World.LineTraceSingleByChannel(Wall, Start, Start + Way * 125.0, ECC_Visibility, Query) &&
                    FMath::Abs(Wall.ImpactNormal.Z) < 0.35 && Wall.GetActor() && Wall.GetActor()->ActorHasTag(TEXT("MantleSurface")));
            }
            if (!bFound)
            {
                return false;
            }
            const FVector Edge = Wall.ImpactPoint + Way * (Radius + 24.0);
            FHitResult Top;
            if (!World.LineTraceSingleByChannel(Top, FVector(Edge.X, Edge.Y, From.Z + HouseMovementTuning::HighMantleMaxHeight + 45.0),
                FVector(Edge.X, Edge.Y, From.Z + HouseMovementTuning::LowVaultMinHeight), ECC_Visibility, Query) || Top.ImpactNormal.Z < 0.78)
            {
                return false;
            }
            const double Rise = Top.ImpactPoint.Z - From.Z;
            if (Rise < HouseMovementTuning::LowVaultMinHeight + 4.0 || Rise > HouseMovementTuning::HighMantleMaxHeight - 6.0)
            {
                return false;
            }
            const FVector Perch = Center(Top.ImpactPoint);
            const FVector Beyond(To.X, To.Y, Perch.Z);
            const FVector Above(From.X, From.Y, Perch.Z);
            return !World.SweepTestByProfile(Above, Perch, FQuat::Identity, TEXT("Pawn"), Body(), Query) &&
                !World.SweepTestByProfile(Perch, Beyond, FQuat::Identity, TEXT("Pawn"), Body(), Query) &&
                !World.SweepTestByProfile(Beyond, Center(To), FQuat::Identity, TEXT("Pawn"), Body(), Query);
        }
    };

    void AddClimbs(const UWorld& World, UNavigationSystemV1& Navigation, const ANavigationData& Kids, AHouseShortcuts& Shortcuts)
    {
        const FKidProbe Probe{World};
        const FVector Snap(35.0, 35.0, 40.0);
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("MantleSurface")))
            {
                continue;
            }
            const FBox Bounds = It->GetComponentsBoundingBox(false);
            const FVector Middle = Bounds.GetCenter(), Half = Bounds.GetExtent();
            for (int32 Axis = 0; Axis < 2; ++Axis)
            {
                const FVector Across = Axis == 0 ? FVector::ForwardVector : FVector::RightVector;
                const FVector Along = Axis == 0 ? FVector::RightVector : FVector::ForwardVector;
                const double Reach = Half[Axis] + 80.0;
                if (Reach > 260.0)
                {
                    continue;
                }
                // The middle first: that is where people jump over a sofa.
                for (const double Slide : {0.0, 0.4, -0.4, 0.75, -0.75})
                {
                    const FVector Line = FVector(Middle.X, Middle.Y, Bounds.Min.Z + 10.0) + Along * (Slide * Half[1 - Axis]);
                    FNavLocation Near, Far;
                    if (!Navigation.ProjectPointToNavigation(Line - Across * Reach, Near, Snap, &Kids) ||
                        !Navigation.ProjectPointToNavigation(Line + Across * Reach, Far, Snap, &Kids) || FMath::Abs(Near.Location.Z - Far.Location.Z) > 30.0)
                    {
                        continue;
                    }
                    const bool bThere = Probe.CanClimbOver(Near.Location, Far.Location), bBack = Probe.CanClimbOver(Far.Location, Near.Location);
                    if (bThere || bBack)
                    {
                        Shortcuts.Add(bThere ? Near.Location : Far.Location, bThere ? Far.Location : Near.Location, UHouseNavAreaClimb::StaticClass(), bThere && bBack);
                        UE_LOG(LogTemp, Display, TEXT("NAV: over %s%s"), *It->GetActorNameOrLabel(), bThere && bBack ? TEXT("") : TEXT(", one way"));
                        break;
                    }
                }
            }
        }
    }

    void AddContraptions(const UWorld& World, UNavigationSystemV1& Navigation, const ANavigationData& Kids, AHouseShortcuts& Shortcuts)
    {
        const FVector Snap(120.0, 120.0, 160.0);
        const auto Join = [&](const FVector& From, const FVector& To, const TSubclassOf<UNavArea> Area)
        {
            FNavLocation Start, End;
            if (Navigation.ProjectPointToNavigation(From, Start, Snap, &Kids) && Navigation.ProjectPointToNavigation(To, End, Snap, &Kids))
            {
                Shortcuts.Add(Start.Location, End.Location, Area, false);
            }
            else
            {
                UE_LOG(LogTemp, Warning, TEXT("NAV: no floor for the %s shortcut from %s to %s"), *Area->GetName(), *From.ToString(), *To.ToString());
            }
        };
        for (TActorIterator<AHouseLaundryChute> It(&World); It; ++It)
        {
            Join(It->GetInteractPoint() + It->GetActorForwardVector() * 60.0, It->GetRidePoint(1.f), UHouseNavAreaChute::StaticClass());
        }
        for (TActorIterator<AHouseTrampoline> It(&World); It; ++It)
        {
            for (const FVector& Landing : It->Landings)
            {
                // From the side facing away, so running at the mat is already steering for the landing.
                const FVector Goal = It->GetActorTransform().TransformPosition(Landing);
                const FVector Way = (Goal - It->GetActorLocation()).GetSafeNormal2D();
                Join(It->GetActorLocation() - Way * 310.0, Goal, UHouseNavAreaBounce::StaticClass());
            }
        }
    }

    /** Lists whatever a body of this size cannot walk up to from its own front door. */
    void ReportDeadEnds(UWorld& World, UNavigationSystemV1& Navigation, const ANavigationData& Mesh)
    {
        const FName Name = Mesh.GetConfig().Name;
        FVector Home = FVector::ZeroVector;
        for (TActorIterator<APlayerStart> It(&World); It; ++It)
        {
            if (It->PlayerStartTag == Name) { Home = It->GetActorLocation(); }
        }
        // Some things hang on a wall, well above the floor they are used from.
        const FVector Snap(170.0, 170.0, 260.0);
        FNavLocation Start;
        if (!Navigation.ProjectPointToNavigation(Home, Start, Snap, &Mesh))
        {
            UE_LOG(LogTemp, Warning, TEXT("NAV: %s starts off the navmesh"), *Name.ToString());
            return;
        }
        const auto Furthest = [&Navigation](FPathFindingQuery Query)
        {
            Query.SetAllowPartialPaths(true);
            const FPathFindingResult Found = Navigation.FindPathSync(Query);
            return Found.Path.IsValid() ? FVector(Found.Path->GetEndLocation()) : FVector(Query.StartLocation);
        };
        int32 Reached = 0, Asked = 0;
        const auto Visit = [&](const AActor& Place, const FVector& Where)
        {
            ++Asked;
            FNavLocation End;
            FPathFindingQuery Query(&World, Mesh, Start.Location, Where);
            Query.SetAllowPartialPaths(false);
            const bool bFloor = Navigation.ProjectPointToNavigation(Where, End, Snap, &Mesh);
            Query.EndLocation = End.Location;
            if (bFloor && Navigation.TestPathSync(Query, EPathFindingMode::Regular))
            {
                ++Reached;
                return;
            }
            UE_LOG(LogTemp, Warning, TEXT("NAV: %s cannot reach %s in %s, %s"), *Name.ToString(), *Place.GetActorNameOrLabel(), HouseRooms::Find(Where).Name,
                bFloor ? *(FString(TEXT("no way past ")) + Furthest(Query).ToCompactString() + TEXT(" to ") + End.Location.ToCompactString()) : *(FString(TEXT("no floor by ")) + Where.ToCompactString()));
        };
        for (TActorIterator<AActor> It(&World); It; ++It)
        {
            if (const AHouseSpot* Spot = Cast<AHouseSpot>(*It)) { Visit(*Spot, Spot->GetExitLocation()); }
            else if (const AHouseCage* Cage = Cast<AHouseCage>(*It)) { Visit(*Cage, Cage->GetLockWorldLocation()); }
            else if (const AHouseLarder* Larder = Cast<AHouseLarder>(*It)) { Visit(*Larder, Larder->GetFront()); }
            else if (It->IsA<AHouseMischiefActor>() || It->IsA<APlayerStart>()) { Visit(**It, It->GetActorLocation()); }
        }
        UE_LOG(LogTemp, Display, TEXT("NAV: %s reaches %d of %d places"), *Name.ToString(), Reached, Asked);
    }
}
#endif

bool UHouseEditorTools::BuildHouseNavigation(UWorld* World, const FVector& Min, const FVector& Max)
{
#if WITH_EDITOR
    if (!World)
    {
        return false;
    }
    TArray<AActor*> Old;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(NavigationTag) || It->IsA<ANavigationData>() || It->IsA<AHouseShortcuts>()) { Old.Add(*It); }
    }
    for (AActor* Each : Old) { World->EditorDestroyActor(Each, true); }

    FStaticMeshCompilingManager::Get().FinishAllCompilation();
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ANavMeshBoundsVolume* Bounds = World->SpawnActor<ANavMeshBoundsVolume>((Min + Max) * 0.5, FRotator::ZeroRotator, Spawn);
    UCubeBuilder* Cube = NewObject<UCubeBuilder>();
    Cube->X = Max.X - Min.X;
    Cube->Y = Max.Y - Min.Y;
    Cube->Z = Max.Z - Min.Z;
    UActorFactory::CreateBrushForVolumeActor(Bounds, Cube);
    AHouseShortcuts* Shortcuts = World->SpawnActor<AHouseShortcuts>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    for (AActor* Each : TArray<AActor*>{Bounds, Shortcuts})
    {
        Each->Tags.Add(NavigationTag);
        Each->SetFolderPath(TEXT("Navigation"));
    }
    Bounds->SetActorLabel(TEXT("House navmesh bounds"));
    Shortcuts->SetActorLabel(TEXT("House shortcuts"));

    FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::EditorMode);
    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if (!Navigation)
    {
        return false;
    }
    // The editor holds this one for a few ticks after a level opens. Everything has been waited for above.
    Navigation->RemoveNavigationBuildLock(ENavigationBuildLock::AsyncLoadLock, UNavigationSystemV1::ELockRemovalRebuildAction::NoRebuild);
    Navigation->OnNavigationBoundsUpdated(Bounds);
    // The first pass makes the two meshes. The second fits them to the house, and the third takes in the shortcuts found on them.
    FNavigationSystem::Build(*World);
    TArray<ARecastNavMesh*> Meshes;
    for (TActorIterator<ARecastNavMesh> It(World); It; ++It)
    {
        ConfigureNavMesh(**It);
        Meshes.Add(*It);
    }
    FNavigationSystem::Build(*World);
    const ANavigationData* Kids = Navigation->GetNavDataForAgentName(TEXT("Kid"));
    if (Meshes.Num() != Navigation->GetSupportedAgents().Num() || !Kids)
    {
        UE_LOG(LogTemp, Error, TEXT("NAV: %d navmeshes for %d sizes of body"), Meshes.Num(), Navigation->GetSupportedAgents().Num());
        return false;
    }
    AddClimbs(*World, *Navigation, *Kids, *Shortcuts);
    AddContraptions(*World, *Navigation, *Kids, *Shortcuts);
    Shortcuts->ReregisterAllComponents();
    FNavigationSystem::Build(*World);

    for (const ARecastNavMesh* Mesh : Meshes)
    {
        UE_LOG(LogTemp, Display, TEXT("NAV: %s, radius %.0f, %d tiles, %s"), *Mesh->GetConfig().Name.ToString(), Mesh->GetConfig().AgentRadius,
            Mesh->GetNavMeshTilesCount(), *UEnum::GetValueAsString(Mesh->GetRuntimeGenerationMode()));
        ReportDeadEnds(*World, *Navigation, *Mesh);
    }
    UE_LOG(LogTemp, Display, TEXT("NAV: %d climbs, %d chutes, %d bounces"), Shortcuts->Count(UHouseNavAreaClimb::StaticClass()),
        Shortcuts->Count(UHouseNavAreaChute::StaticClass()), Shortcuts->Count(UHouseNavAreaBounce::StaticClass()));
    World->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}
