#pragma once

#include "GameFramework/Actor.h"
#include "HouseSlipper.generated.h"

class AHouseSeeker;
class UMaterialInterface;
class UProjectileMovementComponent;
class USoundAttenuation;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class AHouseSlipper : public AActor
{
    GENERATED_BODY()

public:
    AHouseSlipper();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<USphereComponent> Contact;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UStaticMeshComponent> Sole;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UStaticMeshComponent> Strap;

    UPROPERTY(VisibleAnywhere, Category = "Slipper")
    TArray<TObjectPtr<UStaticMeshComponent>> TrailBeads;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UProjectileMovementComponent> Projectile;

    UPROPERTY(ReplicatedUsing = OnRep_InFlight, BlueprintReadOnly, Category = "Slipper")
    bool bInFlight = false;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float ThrowSpeed = 1750.f;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float FlightGravityScale = 0.45f;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float FlightLimit = 5.f;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TObjectPtr<UMaterialInterface> TrailMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> ThrowSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> FlightWhooshSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> CatchBonkSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> MissHitSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SlipperAttenuation;

    void ReturnToHand();
    void Throw(const FVector& Direction);

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnStopped(const FHitResult& Hit);

    UFUNCTION()
    void OnRep_InFlight();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlaySlipperSound(uint8 SoundType, FVector_NetQuantize Location);

    void ResetTrail();

    FTimerHandle ReturnTimer;
    float FlightTime = 0.f;
    float TrailSampleTimer = 0.f;
    TArray<FVector> TrailHistory;
};
