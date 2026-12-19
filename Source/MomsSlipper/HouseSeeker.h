#pragma once

#include "HouseCharacter.h"
#include "HouseSeeker.generated.h"

class AHouseAppliance;
class AHouseEventPhone;
class USpotLightComponent;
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

    /** Mom's "OWWW!" when she treads on a Lego. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> LegoOwSound;

    /** Annoyed grumble when she has to switch off an appliance. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> MutterSound;

    /** Authored by Scripts/create_emotes.py. */
    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> LegoHopAnim;

    /** Server time until which Mom hops about clutching her foot. */
    UPROPERTY(ReplicatedUsing = OnRep_LegoHop, BlueprintReadOnly, Category = "Mischief")
    double LegoHopUntil = 0.0;

    /** Server only. Yelps, hops, slows Mom and fumbles the slipper. False if she is immune or passed out. */
    bool StepOnLego();
    bool IsLegoHopping(double ServerNow) const { return ServerNow < LegoHopUntil; }
    bool IsLegoFumbling(double ServerNow) const;
    bool IsLegoImmune(double ServerNow) const;

    /** A running appliance within reach, which E silences before anything else. */
    AHouseAppliance* FindNoisyAppliance() const;
    /** Server. */
    bool SilenceAppliance(AHouseAppliance* Appliance);
    void Mutter();

    /** The ringing phone, when Mom can reach it. */
    AHouseEventPhone* FindRingingPhone() const;
    /** Server. */
    bool AnswerPhone(AHouseEventPhone* Phone);

    /** Mom's own screen only: the room the nearest kid is in. */
    UFUNCTION(Client, Reliable)
    void ClientSonarPing(const FString& Room, FVector_NetQuantize Center);

    /** Mom's own screen only: she fell for a decoy here. */
    UFUNCTION(Client, Reliable)
    void ClientBamboozled(FVector_NetQuantize Where);

    FVector BamboozledAt = FVector::ZeroVector;
    /** In this machine's world time. */
    double BamboozledUntil = 0.0;

    FString SonarRoom;
    FVector SonarCenter = FVector::ZeroVector;
    /** In this machine's world time. */
    double SonarUntil = 0.0;

    /** Cosmetic, per machine: the flashlight she clicks on in a blackout. It follows her view. */
    void SetFlashlight(bool bOn);
    bool IsFlashlightOn() const;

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
    virtual bool CanEmote() const override;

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

    /** The strongest active slow wins; stink and Lego do not stack. */
    void ApplySlowdowns();
    /** Server: drops a charge in progress, for a stagger. */
    void FumbleCharge();
    void DropLocalCharge();
    void UpdateLegoHop(float DeltaSeconds);

    UFUNCTION()
    void OnRep_LegoHop();

    UFUNCTION(Server, Reliable)
    void ServerSilenceAppliance(AHouseAppliance* Appliance);

    UFUNCTION(Server, Reliable)
    void ServerAnswerPhone(AHouseEventPhone* Phone);

    /** Mom is tall, so this measures along the floor rather than from her middle. */
    bool CanReachPoint(const FVector& Point, const AActor& Target, double& OutDistanceSq) const;
    void AimFlashlight();

    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> Flashlight;

    UPROPERTY()
    TObjectPtr<USoundBase> FlashlightSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SonarSound;

    UFUNCTION(NetMulticast, Reliable)
    void MulticastMutter();

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> CoughAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> ShoutAttenuation;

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
