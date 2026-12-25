#pragma once

#include "GameFramework/Actor.h"
#include "NavAreas/NavArea.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "HouseNavigation.generated.h"

class UNavLinkComponent;

/** Over a sofa: a kid mantles up and drops off the far side. */
UCLASS()
class UHouseNavAreaClimb : public UNavArea
{
    GENERATED_BODY()

public:
    UHouseNavAreaClimb();
};

/** Down the laundry chute. */
UCLASS()
class UHouseNavAreaChute : public UNavArea
{
    GENERATED_BODY()

public:
    UHouseNavAreaChute();
};

/** Off the trampoline and onto the balcony or the treehouse. */
UCLASS()
class UHouseNavAreaBounce : public UNavArea
{
    GENERATED_BODY()

public:
    UHouseNavAreaBounce();
};

/** A tattletale is as small as a kid, but keeps both feet on the floor. */
UCLASS()
class UHouseTattletaleNavFilter : public UNavigationQueryFilter
{
    GENERATED_BODY()

public:
    UHouseTattletaleNavFilter();
};

/**
 * The shortcuts through the house that are more than walking. One of these is in the level, filled in along with the
 * navmesh by Scripts/build_navigation.py. Only the kids' navmesh has them.
 */
UCLASS()
class AHouseShortcuts : public AActor
{
    GENERATED_BODY()

public:
    AHouseShortcuts();

    /** Must match the first of the SupportedAgents in DefaultEngine.ini. */
    static constexpr int32 KidAgent = 0;

    /** From and To are on the floor, in world space. */
    void Add(const FVector& From, const FVector& To, TSubclassOf<UNavArea> Area, bool bBothWays);
    int32 Count(TSubclassOf<UNavArea> Area) const;
    const UNavLinkComponent& GetLinks() const { return *Links; }

private:
    UPROPERTY(VisibleAnywhere, Category = "Navigation")
    TObjectPtr<UNavLinkComponent> Links;
};
