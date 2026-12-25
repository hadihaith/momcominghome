#pragma once

#include "GameFramework/Actor.h"
#include "HouseMoodVolume.generated.h"

class UBoxComponent;
class UPostProcessComponent;

/** A box with a look of its own: golden hour in the backyard, bulb light in the basement. See refine_house_presentation.py. */
UCLASS()
class AHouseMoodVolume : public AActor
{
    GENERATED_BODY()

public:
    AHouseMoodVolume();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mood")
    TObjectPtr<UBoxComponent> Box;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mood")
    TObjectPtr<UPostProcessComponent> Grade;
};
