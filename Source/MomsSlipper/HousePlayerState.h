#pragma once

#include "GameFramework/PlayerState.h"
#include "HouseTypes.h"
#include "HousePlayerState.generated.h"

UCLASS()
class AHousePlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseRole HouseRole = EHouseRole::Waiting;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bCaught = false;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
