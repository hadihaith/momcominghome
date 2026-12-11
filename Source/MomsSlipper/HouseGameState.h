#pragma once

#include "GameFramework/GameStateBase.h"
#include "HouseTypes.h"
#include "HouseGameState.generated.h"

UCLASS()
class AHouseGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    FHouseRound Round;

    UFUNCTION(BlueprintPure, Category = "Round")
    int32 GetSecondsLeft() const;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
