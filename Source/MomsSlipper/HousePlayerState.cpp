#include "HousePlayerState.h"
#include "Net/UnrealNetwork.h"

void AHousePlayerState::ResetRoundStats()
{
    SlipperBonks = 0;
    FirstBonkSeconds = -1.f;
    KidsRescued = 0;
    PropsYeeted = 0;
    SneezesSuppressed = 0;
    TimeHiddenSeconds = 0.f;
    TimeSurvivedSeconds = 0.f;
    ForceNetUpdate();
}

void AHousePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHousePlayerState, HouseRole);
    DOREPLIFETIME(AHousePlayerState, bCaught);
    DOREPLIFETIME(AHousePlayerState, SlipperBonks);
    DOREPLIFETIME(AHousePlayerState, FirstBonkSeconds);
    DOREPLIFETIME(AHousePlayerState, KidsRescued);
    DOREPLIFETIME(AHousePlayerState, PropsYeeted);
    DOREPLIFETIME(AHousePlayerState, SneezesSuppressed);
    DOREPLIFETIME(AHousePlayerState, TimeHiddenSeconds);
    DOREPLIFETIME(AHousePlayerState, TimeSurvivedSeconds);
}
