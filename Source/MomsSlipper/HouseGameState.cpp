#include "HouseGameState.h"
#include "Net/UnrealNetwork.h"

int32 AHouseGameState::GetSecondsLeft() const
{
    return FMath::Max(0, FMath::CeilToInt(Round.EndsAt - GetServerWorldTimeSeconds()));
}

void AHouseGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseGameState, Round);
}
