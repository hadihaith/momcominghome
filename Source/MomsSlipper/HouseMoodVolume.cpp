#include "HouseMoodVolume.h"
#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"

AHouseMoodVolume::AHouseMoodVolume()
{
    Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
    SetRootComponent(Box);
    Box->SetMobility(EComponentMobility::Static);
    // Touches nothing, but the grade measures its distance from the box's physics shape, so there has to be one.
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionObjectType(ECC_WorldStatic);
    Box->SetCollisionResponseToAllChannels(ECR_Ignore);
    Box->SetGenerateOverlapEvents(false);
    // A grade attached to a shape only applies inside it.
    Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
    Grade->SetupAttachment(Box);
    Grade->bUnbound = false;
    Grade->BlendRadius = 180.f;
    // Over the house's own unbound grade.
    Grade->Priority = 1.f;
}
