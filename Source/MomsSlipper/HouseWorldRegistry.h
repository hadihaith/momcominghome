#pragma once

#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "HouseTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "HouseWorldRegistry.generated.h"

class AHouseAppliance;
class AHouseCage;
class AHouseEventPickup;
class AHouseHider;
class AHouseLegoBucket;
class AHouseProp;
class AHouseSeeker;
class AHouseSpot;

/** A small stack-backed snapshot of live actors; safe to keep iterating while gameplay spawns or destroys more. */
template <typename T>
using THouseActorList = TArray<T*, TInlineAllocator<64>>;

/**
 * Live gameplay actors per world, kept by BeginPlay/EndPlay. Prompts, HUD and playpen lookups run every frame;
 * TActorIterator walks the object hash and allocates on each call, while this hands back a pointer snapshot.
 * Worlds that have not begun play (editor and unit-test worlds) fall back to TActorIterator.
 */
UCLASS()
class UHouseWorldRegistry final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    template <typename T>
    static void Register(T& Actor)
    {
        if (UHouseWorldRegistry* Registry = Find(Actor.GetWorld()))
        {
            Registry->List<T>().AddUnique(&Actor);
        }
    }

    template <typename T>
    static void Unregister(T& Actor)
    {
        if (UHouseWorldRegistry* Registry = Find(Actor.GetWorld()))
        {
            Registry->List<T>().RemoveSingleSwap(&Actor, EAllowShrinking::No);
        }
    }

    template <typename T>
    static THouseActorList<T> Get(const UWorld* World)
    {
        THouseActorList<T> Actors;
        if (!World)
        {
            return Actors;
        }
        if (UHouseWorldRegistry* Registry = World->HasBegunPlay() ? Find(World) : nullptr)
        {
            for (const TObjectPtr<T>& Actor : Registry->List<T>())
            {
                if (IsValid(Actor))
                {
                    Actors.Add(Actor.Get());
                }
            }
            return Actors;
        }
        for (TActorIterator<T> It(const_cast<UWorld*>(World)); It; ++It)
        {
            Actors.Add(*It);
        }
        return Actors;
    }

    /** What a foot at this point stands on or in that has no collision of its own: a rug, or water. Unset for neither. */
    static TOptional<EHouseStepSurface> FindAreaSurface(const UWorld* World, const FVector& Foot);

private:
    struct FSurfaceArea
    {
        FBox Box;
        EHouseStepSurface Surface;

        bool Contains(const FVector& Foot) const;
    };

    static void GatherSurfaceAreas(const UWorld* World, TArray<FSurfaceArea>& OutAreas);

    /** Rugs and pools never move, so their areas are gathered once per world. */
    TArray<FSurfaceArea> SurfaceAreas;
    bool bSurfaceAreasGathered = false;

    static UHouseWorldRegistry* Find(const UWorld* World) { return World ? World->GetSubsystem<UHouseWorldRegistry>() : nullptr; }

    template <typename T>
    TArray<TObjectPtr<T>>& List();

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseAppliance>> Appliances;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseLegoBucket>> LegoBuckets;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseEventPickup>> EventPickups;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseCage>> Cages;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseHider>> Hiders;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseProp>> Props;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseSeeker>> Seekers;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseSpot>> Spots;
};

template <> inline TArray<TObjectPtr<AHouseAppliance>>& UHouseWorldRegistry::List<AHouseAppliance>() { return Appliances; }
template <> inline TArray<TObjectPtr<AHouseLegoBucket>>& UHouseWorldRegistry::List<AHouseLegoBucket>() { return LegoBuckets; }
template <> inline TArray<TObjectPtr<AHouseEventPickup>>& UHouseWorldRegistry::List<AHouseEventPickup>() { return EventPickups; }
template <> inline TArray<TObjectPtr<AHouseCage>>& UHouseWorldRegistry::List<AHouseCage>() { return Cages; }
template <> inline TArray<TObjectPtr<AHouseHider>>& UHouseWorldRegistry::List<AHouseHider>() { return Hiders; }
template <> inline TArray<TObjectPtr<AHouseProp>>& UHouseWorldRegistry::List<AHouseProp>() { return Props; }
template <> inline TArray<TObjectPtr<AHouseSeeker>>& UHouseWorldRegistry::List<AHouseSeeker>() { return Seekers; }
template <> inline TArray<TObjectPtr<AHouseSpot>>& UHouseWorldRegistry::List<AHouseSpot>() { return Spots; }
