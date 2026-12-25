#include "HouseNavigation.h"
#include "NavLinkComponent.h"

UHouseNavAreaClimb::UHouseNavAreaClimb()
{
    // The mantle costs a moment, so a short way around still wins.
    FixedAreaEnteringCost = 160.f;
    DrawColor = FColor(255, 170, 40);
}

UHouseNavAreaChute::UHouseNavAreaChute()
{
    FixedAreaEnteringCost = 500.f;
    DefaultCost = 0.2f;
    DrawColor = FColor(60, 200, 255);
}

UHouseNavAreaBounce::UHouseNavAreaBounce()
{
    FixedAreaEnteringCost = 500.f;
    DrawColor = FColor(200, 90, 255);
}

UHouseTattletaleNavFilter::UHouseTattletaleNavFilter()
{
    for (const TSubclassOf<UNavArea> Closed : {TSubclassOf<UNavArea>(UHouseNavAreaClimb::StaticClass()),
        TSubclassOf<UNavArea>(UHouseNavAreaChute::StaticClass()), TSubclassOf<UNavArea>(UHouseNavAreaBounce::StaticClass())})
    {
        FNavigationFilterArea& Area = Areas.AddDefaulted_GetRef();
        Area.AreaClass = Closed;
        Area.bIsExcluded = true;
    }
}

AHouseShortcuts::AHouseShortcuts()
{
    Links = CreateDefaultSubobject<UNavLinkComponent>(TEXT("Links"));
    Links->SetMobility(EComponentMobility::Static);
    // The engine starts every link component off with an example.
    Links->Links.Reset();
    RootComponent = Links;
}

void AHouseShortcuts::Add(const FVector& From, const FVector& To, const TSubclassOf<UNavArea> Area, const bool bBothWays)
{
    FNavigationLink& Link = Links->Links.AddDefaulted_GetRef();
    Link.Left = GetActorTransform().InverseTransformPosition(From);
    Link.Right = GetActorTransform().InverseTransformPosition(To);
    Link.Direction = bBothWays ? ENavLinkDirection::BothWays : ENavLinkDirection::LeftToRight;
    Link.SnapRadius = 45.f;
    Link.bUseSnapHeight = true;
    Link.SnapHeight = 60.f;
    Link.SupportedAgents.Empty();
    Link.SupportedAgents.Set(KidAgent);
    Link.SetAreaClass(Area);
}

int32 AHouseShortcuts::Count(const TSubclassOf<UNavArea> Area) const
{
    int32 Result = 0;
    for (const FNavigationLink& Link : Links->Links) { Result += Link.GetAreaClass() == Area ? 1 : 0; }
    return Result;
}
