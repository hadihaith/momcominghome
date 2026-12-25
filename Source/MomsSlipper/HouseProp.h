#pragma once

#include "GameFramework/Actor.h"
#include "HouseProp.generated.h"

class USoundBase;
class UStaticMeshComponent;

namespace HouseProps
{
    /** "Mom's fancy lamp" becomes "a fancy lamp". */
    FString WithArticle(const FString& PropName);
}

UCLASS()
class AHouseProp : public AActor
{
    GENERATED_BODY()

public:
    AHouseProp();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sabotage")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage")
    FString PropName;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> YeetSound;

    bool Sabotage(const FVector& Direction);
    bool ApplySlipperImpact(const FVector& Impulse, const FVector& ImpactPoint);
    void ResetProp();
    /** Where the level put it, however far it has been thrown since. */
    const FTransform& GetCleanTransform() const { return CleanTransform; }
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;

private:
    void StartTumbling();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayYeetSound();
    FTransform CleanTransform;
    bool bSabotaged = false;
    float PhysicsActiveSeconds = 0.f;
};
