#pragma once

#include "GameFramework/GameStateBase.h"
#include "HouseTypes.h"
#include "HouseGameState.generated.h"

class UHouseChaosEventComponent;

UCLASS()
class AHouseGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    AHouseGameState();

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    FHouseRound Round;

    /** Host's lobby toggle: raises every kid's proximity voice. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Voice")
    bool bBabyVoicePitch = false;

    UHouseChaosEventComponent* GetChaos() const { return Chaos; }

    virtual void BeginPlay() override;

    UFUNCTION(BlueprintPure, Category = "Round")
    int32 GetSecondsLeft() const;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    /** The mid-round event and Bedtime Overdrive. */
    UPROPERTY(VisibleAnywhere, Category = "Round")
    TObjectPtr<UHouseChaosEventComponent> Chaos;
};
