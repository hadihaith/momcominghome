#include "HouseGameState.h"
#include "HouseChaosEvents.h"
#include "HouseSocialSettings.h"
#include "Net/UnrealNetwork.h"

AHouseGameState::AHouseGameState()
{
    Chaos = CreateDefaultSubobject<UHouseChaosEventComponent>(TEXT("Chaos"));
}

void AHouseGameState::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
    {
        bBabyVoicePitch = FHouseSocialSettings::Get().bBabyVoicePitch;
        Chaos->SetEventsEnabled(FHouseSocialSettings::Get().bChaosEvents);
    }
}

int32 AHouseGameState::GetSecondsLeft() const
{
    return FMath::Max(0, FMath::CeilToInt(Round.EndsAt - GetServerWorldTimeSeconds()));
}

void AHouseGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseGameState, Round);
    DOREPLIFETIME(AHouseGameState, bBabyVoicePitch);
}
