#include "HouseWorldRegistry.h"

void UHouseWorldRegistry::GatherCarpetAreas(const UWorld* World, TArray<FBox>& OutAreas)
{
    static const FName CarpetTag(TEXT("StepSurface.Carpet"));
    for (TActorIterator<AActor> It(const_cast<UWorld*>(World)); It; ++It)
    {
        if (It->ActorHasTag(CarpetTag))
        {
            FVector Origin, Extent;
            It->GetActorBounds(false, Origin, Extent);
            OutAreas.Emplace(Origin - Extent - FVector(0.0, 0.0, 12.0), Origin + Extent + FVector(0.0, 0.0, 30.0));
        }
    }
}

bool UHouseWorldRegistry::IsOnCarpet(const UWorld* World, const FVector& Foot)
{
    if (!World)
    {
        return false;
    }
    UHouseWorldRegistry* Registry = World->HasBegunPlay() ? Find(World) : nullptr;
    TArray<FBox> Uncached;
    if (Registry && !Registry->bCarpetAreasGathered)
    {
        GatherCarpetAreas(World, Registry->CarpetAreas);
        Registry->bCarpetAreasGathered = true;
    }
    else if (!Registry)
    {
        GatherCarpetAreas(World, Uncached);
    }
    for (const FBox& Area : Registry ? Registry->CarpetAreas : Uncached)
    {
        if (Area.IsInsideOrOn(Foot))
        {
            return true;
        }
    }
    return false;
}
