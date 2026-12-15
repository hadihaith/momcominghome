#pragma once

#include "HouseCharacter.h"
#include "HouseSeeker.generated.h"

class AHouseSlipper;
class AHouseHider;
class AHouseSpot;
class UAnimMontage;
class UAnimSequence;
class UMaterialInstanceDynamic;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

USTRUCT()
struct FHouseCarryGesture
{
    GENERATED_BODY()

    UPROPERTY()
    double StartedAt = -1.0;

    UPROPERTY()
    float FacingYaw = 0.f;

    UPROPERTY()
    bool bSetDown = false;
};

UCLASS(Blueprintable)
class AHouseSeeker : public AHouseCharacter
{
    GENERATED_BODY()

public:
    AHouseSeeker();

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TSubclassOf<AHouseSlipper> SlipperClass;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<AHouseSlipper> Slipper;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Slipper")
    double StunnedUntil = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Slipper")
    double SlipperCooldownUntil = 0.0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Slipper")
    float SlipperCooldownDuration = 0.f;

    UPROPERTY(ReplicatedUsing = OnRep_ChargingSlipper, BlueprintReadOnly, Category = "Slipper")
    bool bIsChargingSlipper = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Hiding")
    double CheckBusyUntil = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_PassedOut, BlueprintReadOnly, Category = "Slipper")
    bool bPassedOut = false;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> ThrowAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> GetUpAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> SpotCheckAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> PassOutSound;

    /** "Ew!" cough when Mom walks into a fart cloud or gets tooted on while carrying. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> StinkCoughSound;

    /** Server time until which Mom is slowed by a fart cloud. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stink")
    double StinkSlowUntil = 0.0;

    /** Server only. Coughs, slows Mom briefly and returns true if the reaction started. */
    bool ReactToStink();
    bool IsStinkSlowed() const;
    /** The first 0.8 s of a stink stagger: Mom fumbles the slipper and can neither charge nor throw. */
    bool IsStinkFumbling(double ServerNow) const;
    /** Stink is ignored while staggered and for a few seconds after, so kids cannot chain-stun Mom. */
    bool IsStinkImmune(double ServerNow) const;

    UFUNCTION(BlueprintCallable, Category = "Slipper")
    void RequestThrow();

    void BeginAimCharge();
    void EndAimCharge();
    void Stun();
    void NotifySlipperOutcome(EHouseSlipperImpact Impact);
    float GetSlipperCooldownRemaining(double ServerNow) const;
    float GetSlipperCooldownRatio(double ServerNow) const;
    float GetChargeAlpha() const;
    bool IsSlipperReady(double ServerNow) const;
    bool ComputeThrowTrajectory(float ChargeAlpha, FVector& OutSpawn, FVector& OutVelocity, float& OutGravityScale) const;

    AHouseHider* FindDownedKid() const;
    AHouseSpot* FindNearbySpot() const;
    bool DetentionCheckAllowed() const;
    void ClearCarriedKid(const AHouseHider& Kid);
    void HandleCarryInteraction();
    void HandleCheckSpotRequest(AHouseSpot* Spot);
    void BeginSpotCheck(const AHouseSpot& Spot, float WindupSeconds);
    void BeginSpotCheckRecovery(float RecoverySeconds);
    void AnimateSetDown(const FVector& Seat);

    UPROPERTY(Replicated)
    TObjectPtr<AHouseHider> CarriedKid;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual bool AllowsMovementInput() const override;
    virtual bool AllowsProceduralMeshPhysics() const override { return !bPassedOut; }
    virtual bool GetStepProfile(float Speed2D, FHouseStepProfile& OutProfile) const override;
    virtual void RefreshSkin() override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseBugFixRegressionTest;
    friend class FHouseSlipperTest;
#endif
    FVector ResolveThrow() const;
    void BeginGetUpFromPassOut();
    void EndStun();
    void RevealSlipperInHand();
    void SetCarryGesture(bool bSetDown, const FVector& Target);
    void UpdateCarryAnimation();
    void UpdateAimChargeState(float DeltaSeconds);
    void HideAimArc();

    UPROPERTY(Replicated)
    FHouseCarryGesture CarryGesture;

    UPROPERTY()
    TObjectPtr<UAnimSequence> LiftAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CarryHoldAnim;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CarryHoldMontage;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> AimArcDots;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> AimArcMaterials;

    double PlayedCarryGestureAt = -1.0;
    double ServerChargeStartedAt = -1.0;
    double LocalChargeStartedAt = -1.0;
    double LocalCooldownUntil = -1.0;
    float ChargeWindupAlpha = 0.f;
    bool bLocalCharging = false;

    void InteractWithKid();

    UFUNCTION(Server, Reliable)
    void ServerInteractWithKid();

    UFUNCTION()
    void OnRep_PassedOut();

    UFUNCTION()
    void OnRep_ChargingSlipper();

    UFUNCTION(Server, Reliable)
    void ServerSetCharging(bool bCharging);

    UFUNCTION(Server, Reliable)
    void ServerThrow(float ClientChargeAlpha);

    UFUNCTION(Client, Unreliable)
    void ClientNotifySlipperFeedback(EHouseSlipperImpact Impact);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayThrowAnim(float ChargeAlpha);

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayGetUpAnim();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayCheckAnim(float FacingYaw);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastStinkReaction();

    void ApplyStinkSpeed();

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> CoughAttenuation;

    UPROPERTY(Replicated)
    FVector_NetQuantize PassOutAnchor;

    UPROPERTY(Replicated)
    FVector_NetQuantize10 PassOutImpulse;

    FVector PassOutOrigin = FVector::ZeroVector;
    bool bApplyPassOut = false;
    FTimerHandle GetUpTimer;
    FTimerHandle StunTimer;
    FTimerHandle SlipperReadyTimer;
};
