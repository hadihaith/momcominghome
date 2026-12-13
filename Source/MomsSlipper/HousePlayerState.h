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

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SlipperBonks = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float FirstBonkSeconds = -1.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 KidsRescued = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 PropsYeeted = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SneezesSuppressed = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float TimeHiddenSeconds = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float TimeSurvivedSeconds = 0.f;

    void ResetRoundStats();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
