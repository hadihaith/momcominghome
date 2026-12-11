#pragma once

#include "GameFramework/Actor.h"
#include "HouseTypes.h"
#include "HouseSpot.generated.h"

class AHouseHider;
class UBoxComponent;
class UMaterialInterface;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class AHouseSpot : public AActor
{
    GENERATED_BODY()

public:
    AHouseSpot();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
    TObjectPtr<UBoxComponent> HitBox;

    UPROPERTY(VisibleAnywhere, Category = "Hiding")
    TObjectPtr<UTextRenderComponent> Label;

    UPROPERTY(VisibleAnywhere, Category = "Hiding")
    TArray<TObjectPtr<UStaticMeshComponent>> RustlePuffs;

    UPROPERTY(EditDefaultsOnly, Category = "Hiding")
    TObjectPtr<UMaterialInterface> PuffMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    FString SpotName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    bool bDusty = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    EHouseVoice Voice = EHouseVoice::Muffled;

    UPROPERTY(EditAnywhere, Category = "Hiding", meta = (MakeEditWidget = true))
    FVector ExitOffset = FVector(-130, 0, 55);

    AHouseHider* GetOccupant() const { return Occupant.Get(); }
    void SetOccupant(AHouseHider* Hider);
    FVector GetExitLocation() const;
    void TriggerShake(float Intensity = 1.f, float Duration = 0.55f);

    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;

private:
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastTriggerShake(float Intensity, float Duration);

    struct FShakingProp
    {
        TWeakObjectPtr<AActor> Actor;
        FVector BaseLoc = FVector::ZeroVector;
        FRotator BaseRot = FRotator::ZeroRotator;
        float PhaseOffset = 0.f;
    };

    TWeakObjectPtr<AHouseHider> Occupant;
    TArray<FShakingProp> ShakingProps;
    FVector BaseLabelLocation = FVector(-24, 0, 72);
    float ShakeRemaining = 0.f;
    float ShakeDuration = 0.55f;
    float ShakeIntensity = 1.f;
};
