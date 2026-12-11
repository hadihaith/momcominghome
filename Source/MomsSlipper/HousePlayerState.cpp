#include "HousePlayerState.h"
#include "Net/UnrealNetwork.h"

void AHousePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHousePlayerState, HouseRole);
    DOREPLIFETIME(AHousePlayerState, bCaught);
}
