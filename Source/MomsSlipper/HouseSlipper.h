#pragma once

#include "GameFramework/Actor.h"
#include "HouseTypes.h"
#include "HouseSlipper.generated.h"

class AHouseSeeker;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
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

    UPROPERTY(VisibleAnywhere, Category = "Slipper")
    TArray<TObjectPtr<UStaticMeshComponent>> BurstSparks;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UProjectileMovementComponent> Projectile;

    UPROPERTY(ReplicatedUsing = OnRep_InFlight, BlueprintReadOnly, Category = "Slipper")
    bool bInFlight = false;

    UPROPERTY(Replicated)
    FVector_NetQuantize10 LaunchVelocity = FVector::ZeroVector;

    UPROPERTY(Replicated)
    float LaunchGravityScale = HouseSlipperTuning::BaseGravityScale;

    UPROPERTY(Replicated)
    float LaunchChargeAlpha = 0.f;

    UPROPERTY(ReplicatedUsing = OnRep_BounceCount, BlueprintReadOnly, Category = "Slipper")
    uint8 BounceCount = 0;

    UPROPERTY(ReplicatedUsing = OnRep_HandHidden, BlueprintReadOnly, Category = "Slipper")
    bool bHandHidden = false;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float ThrowSpeed = HouseSlipperTuning::BaseThrowSpeed;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float FlightGravityScale = HouseSlipperTuning::BaseGravityScale;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float FlightLimit = 5.f;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TObjectPtr<UMaterialInterface> TrailMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TObjectPtr<UMaterialInterface> SparkMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> ThrowSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> FlightWhooshSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> CatchBonkSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> CatchCrackSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> MissHitSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> EmptySpotSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> PropHitSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> ReadyClickSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SlipperAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> FlightAudioComp;

    void PlayFlightWhoosh(float Volume, float Pitch, USoundAttenuation* Attenuation);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> SparkMaterials;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> FireMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> FirePaint;

    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> FireLight;

    bool bIsFiery = false;

    void ReturnToHand(bool bStartCooldownHide = false);
    void SetHandHidden(bool bNewHidden);
    void Throw(const FVector& Direction, float ChargeAlpha = 0.f, const FVector* SpawnOverride = nullptr);
    void PlayLocalReadyFeedback();

    /** Cosmetic, per machine: Bedtime Overdrive's golden, flickering slipper. */
    void SetFiery(bool bFiery);
    bool IsFiery() const { return bIsFiery; }

    /** Launch speed for a throw, scaled from the editable ThrowSpeed. */
    float GetLaunchSpeed(float ChargeAlpha) const;

    /** Projectile gravity for a throw, scaled from the editable FlightGravityScale. */
    float GetLaunchGravityScale(float ChargeAlpha) const;

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnBounced(const FHitResult& ImpactResult, const FVector& ImpactVelocity);

    UFUNCTION()
    void OnStopped(const FHitResult& Hit);

    UFUNCTION()
    void OnRep_InFlight();

    UFUNCTION()
    void OnRep_BounceCount();

    UFUNCTION()
    void OnRep_HandHidden();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastSlipperEvent(uint8 EventType, FVector_NetQuantize Location, FVector_NetQuantizeNormal Normal);

    void HandleImpact(const FHitResult& Hit, const FVector& ImpactVelocity, bool bFromStop);
    void FinishMiss();
    void OnFlightExpired();
    void ApplyHandVisibility();
    void TriggerBurst(const FVector& Origin, const FVector& Normal, bool bGold);
    void UpdateTickState();
    void ResetTrail();

    FTimerHandle ReturnTimer;
    float FlightTime = 0.f;
    float SpinAngle = 0.f;
    float TrailSampleTimer = 0.f;
    float EquipPopRemaining = 0.f;
    float BurstRemaining = 0.f;
    float BurstDuration = 0.34f;
    bool bCaughtTargetThisThrow = false;
    bool bWasHandHiddenLocal = false;
    FVector BurstOrigin = FVector::ZeroVector;
    FVector BurstNormal = FVector::UpVector;
    TArray<FVector> TrailHistory;
};
