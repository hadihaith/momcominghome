#include "HouseWorldRegistry.h"

void UHouseWorldRegistry::GatherSurfaceAreas(const UWorld* World, TArray<FSurfaceArea>& OutAreas)
{
    static const FName CarpetTag(TEXT("StepSurface.Carpet")), WaterTag(TEXT("StepSurface.Water"));
    for (TActorIterator<AActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        const bool bWater = It->ActorHasTag(WaterTag);
        if (bWater || It->ActorHasTag(CarpetTag))
        {
            FVector Origin, Extent;
            It->GetActorBounds(false, Origin, Extent);
            // Feet stand a little above a rug, and well below the surface of the water.
            const FVector Below(0.0, 0.0, bWater ? 60.0 : 12.0);
            OutAreas.Add({FBox(Origin - Extent - Below, Origin + Extent + FVector(0.0, 0.0, bWater ? 4.0 : 30.0)),
                bWater ? EHouseStepSurface::Water : EHouseStepSurface::Carpet});
        }
    }
}

bool UHouseWorldRegistry::FSurfaceArea::Contains(const FVector& Foot) const
{
    // The paddling pool is round.
    const FVector Out = (Foot - Box.GetCenter()) / Box.GetExtent();
    return Box.IsInsideOrOn(Foot) && (Surface != EHouseStepSurface::Water || Out.SizeSquared2D() <= 1.0);
}

TOptional<EHouseStepSurface> UHouseWorldRegistry::FindAreaSurface(const UWorld* World, const FVector& Foot)
{
    if (!World)
    {
        return {};
    }
    UHouseWorldRegistry* Registry = World->HasBegunPlay() ? Find(World) : nullptr;
    TArray<FSurfaceArea> Uncached;
    if (Registry && !Registry->bSurfaceAreasGathered)
    {
        GatherSurfaceAreas(World, Registry->SurfaceAreas);
        Registry->bSurfaceAreasGathered = true;
    }
    else if (!Registry)
    {
        GatherSurfaceAreas(World, Uncached);
    }
    for (const FSurfaceArea& Area : Registry ? Registry->SurfaceAreas : Uncached)
    {
        if (Area.Contains(Foot))
        {
            return Area.Surface;
        }
    }
    return {};
}
