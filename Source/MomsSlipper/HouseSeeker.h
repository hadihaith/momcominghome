#pragma once

#include "HouseCharacter.h"
#include "HouseSeeker.generated.h"

class AHouseFixture;
class UHouseNannyMonitor;
enum class EHouseBedTell : uint8;
enum class EHouseCamAlert : uint8;

class AHouseAppliance;
class AHouseEventPhone;
class AHouseLaundryChute;
class USpotLightComponent;
class AHouseSlipper;
class AHouseHider;
class AHouseSpot;
class UHouseBankShotPreview;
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

/** What a nanny cam told this seeker last, on their own machine. */
struct FHouseCamPing
{
    /** CAM 1 · KITCHEN */
    FString Label;
    FVector Center = FVector::ZeroVector;
    /** In this machine's world time. */
    double Until = 0.0;
    bool bPanic = false;
    int32 Heard = 0;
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

    /** Server time until which Mom is slowed by a fart cloud. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stink")
    double StinkSlowUntil = 0.0;

    /** Authored by Scripts/create_emotes.py. */
    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> LegoHopAnim;

    /** Server time until which Mom hops about clutching her foot. */
    UPROPERTY(ReplicatedUsing = OnRep_LegoHop, BlueprintReadOnly, Category = "Mischief")
    double LegoHopUntil = 0.0;

    /** Server time until which Mom sneaks away from a bed, so as not to wake anybody. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Bedtime")
    double TiptoeUntil = 0.0;

    bool IsTiptoeing(double ServerNow) const { return ServerNow < TiptoeUntil; }
    /** Server: she has looked under a blanket. With nothing to tell on them, whoever is in there is asleep. */
    void FinishBedCheck(EHouseBedTell Tell, const FVector& Where);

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
    /** The laundry chute she is standing at. She does not fit, but she will try. */
    AHouseLaundryChute* FindChute() const;
    /** Server. */
    bool AnswerPhone(AHouseEventPhone* Phone);

    /** Mom's own screen only: the room the nearest kid is in. */
    UFUNCTION(Client, Reliable)
    void ClientSonarPing(const FString& Room, FVector_NetQuantize Center);

    /** Mom's own screen only: she fell for a decoy here. */
    UFUNCTION(Client, Reliable)
    void ClientBamboozled(FVector_NetQuantize Where);

    /** Server, Toy Prop Hunt: she threw at something that really was just a lamp. Stings for a second instead of flooring her. */
    void Recoil(const FString& PropName, const FVector& Where);

    /** Mom's own screen only. */
    UFUNCTION(Client, Reliable)
    void ClientJustAProp(const FString& PropName, FVector_NetQuantize Where);

    UFUNCTION(Client, Reliable)
    void ClientBedCheck(EHouseBedTell Tell, FVector_NetQuantize Where);

    /** Midnight Snack Run: a noise from the kitchen has woken her. */
    UFUNCTION(Client, Reliable)
    void ClientWhoIsAwake();

    /** What the pop-up at BamboozledAt says. */
    FString BamboozledLine;
    FVector BamboozledAt = FVector::ZeroVector;
    /** In this machine's world time. */
    double BamboozledUntil = 0.0;

    FString SonarRoom;
    FVector SonarCenter = FVector::ZeroVector;
    /** In this machine's world time. */
    double SonarUntil = 0.0;

    /** This seeker's own screen only: a nanny cam went off, and in or near which room. */
    UFUNCTION(Client, Reliable)
    void ClientCamAlert(uint8 Cam, EHouseCamAlert Kind, const FString& Room, FVector_NetQuantize Center);
    const FHouseCamPing& GetCamPing(const int32 Index) const { return CamPings[Index]; }

    /** Puts a cam where she looks, or shows the next one while the monitor is up. */
    void UseCamKey();
    /** The point she looks at, if a cam would hold there. */
    bool FindCamPoint(FVector& OutPoint) const;
    /** On her feet with her hands free. */
    bool HasHandsFree() const { return !CarriedKid && !bPassedOut && AllowsMovementInput(); }

    UHouseNannyMonitor& GetMonitor() const { return *Monitor; }
    bool CanPeek() const { return IsPlayedHere() && HasHandsFree(); }
    bool IsPeeking() const { return bPeeking; }
    /** Watching the monitor slows her down, on her own machine at once and on the server as soon as it hears. */
    void SetPeeking(bool bPeek);

    /** The switch, latch or cam she looks at, unless she looks more at a hiding spot. */
    AHouseFixture* FindFixture() const;
    /** Server. */
    bool UseFixture(AHouseFixture* Fixture);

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

    /** A tattletale is too small to lift anybody, has smaller arms and gets over a miss sooner. */
    virtual bool CanCarry() const { return true; }
    virtual float GetUsualStunSeconds() const { return 3.f; }
    /** How long a miss leaves her on the floor under the house rules: that is the slipper's way back. */
    float GetStunSeconds() const;
    virtual float GetHitCooldownSeconds() const { return HouseSlipperTuning::HitCooldownSeconds; }
    virtual float GetThrowSpeedScale() const { return 1.f; }

    void BeginAimCharge();
    void EndAimCharge();
    void Stun();
    /** Somebody else is about to play this body, which lets go of whatever the last one was holding down. */
    void ChangeHands();
    /** Only once per body. Going back and forth between Mom's player and AI must not stop her in her tracks or get her up off the floor. */
    virtual void Restart() override;
    /** Server. bBanked: it came off a wall first. */
    void NotifySlipperOutcome(EHouseSlipperImpact Impact, bool bBanked = false);
    float GetSlipperCooldownRemaining(double ServerNow) const;
    float GetSlipperCooldownRatio(double ServerNow) const;
    float GetChargeAlpha() const;
    const UHouseBankShotPreview& GetAimPreview() const { return *AimPreview; }
    bool IsSlipperReady(double ServerNow) const;
    bool ComputeThrowTrajectory(float ChargeAlpha, FVector& OutSpawn, FVector& OutVelocity, float& OutGravityScale) const;

    AHouseHider* FindDownedKid() const;
    AHouseSpot* FindNearbySpot() const;
    /** Checkable, close enough and its door in plain sight. Slack as in AHouseHider::CanReachSpot. */
    bool CanReachSpot(const AHouseSpot& Spot, float Slack, double& OutDistanceSq) const;
    bool DetentionCheckAllowed() const;
    void ClearCarriedKid(const AHouseHider& Kid);
    void HandleCarryInteraction();
    bool HandleCheckSpotRequest(AHouseSpot* Spot);
    virtual void PredictInteract(AActor& Target) override;
    virtual void RollBackInteract() override;
    virtual bool HandleInteractRequest(AActor* Target, double PressedAt) override;
    void BeginSpotCheck(const AHouseSpot& Spot, float WindupSeconds);
    void BeginSpotCheckRecovery(float RecoverySeconds);
    void AnimateSetDown(const FVector& Seat);

    UPROPERTY(Replicated)
    TObjectPtr<AHouseHider> CarriedKid;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual bool CanEmote() const override;
    /** Never with a kid in her arms. */
    virtual bool CanCrouch() const override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void BindKeys(UInputComponent& Input) override;
    virtual FVector2D AssistAim(const FVector2D& Look, float DeltaSeconds) override;
    virtual bool AllowsMovementInput() const override;
    virtual bool AllowsProceduralMeshPhysics() const override { return !bPassedOut; }
    virtual bool GetStepProfile(float Speed2D, FHouseStepProfile& OutProfile) const override;
    virtual void PrepareReturn(const FVector& Center) override;
    virtual void RefreshSkin() override;
    virtual bool ShowsCrouch() const override { return !CarriedKid && Super::ShowsCrouch(); }
    /** She faces where she looks, so she creeps sideways and backwards too. */
    virtual UAnimSequence* GetCrouchWalk() const override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseBugFixRegressionTest;
    friend class FHouseSlipperTest;
#endif
    void BeginGetUpFromPassOut();
    void EndStun();
    void RevealSlipperInHand();
    /** Server: the hand stays empty until the cooldown is over. */
    void StartSlipperCooldown(float UsualSeconds);
    void SetCarryGesture(bool bSetDown, const FVector& Target);
    void UpdateCarryAnimation();
    void UpdateAimChargeState(float DeltaSeconds);

    UPROPERTY(Replicated)
    FHouseCarryGesture CarryGesture;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchBack;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchLeft;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchRight;

    UPROPERTY()
    TObjectPtr<UAnimSequence> LiftAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CarryHoldAnim;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CarryHoldMontage;

    /** Mom's own machine only: where the slipper would go. */
    UPROPERTY(VisibleAnywhere, Category = "Slipper")
    TObjectPtr<UHouseBankShotPreview> AimPreview;

    double PlayedCarryGestureAt = -1.0;
    double ServerChargeStartedAt = -1.0;
    double LocalChargeStartedAt = -1.0;
    float ChargeWindupAlpha = 0.f;
    bool bLocalCharging = false;
    bool bStarted = false;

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
    void ServerThrow(float ClientChargeAlpha, FVector_NetQuantize10 Spawn, FVector_NetQuantizeNormal Direction, double ThrownAt, uint8 ThrowId);

    /** The slipper never left the server's hand, so it goes back into this one. */
    UFUNCTION(Client, Reliable)
    void ClientRefuseThrow(uint8 ThrowId);

    /** Server: where the thrower says it left from, if Mom could have had her hand there. */
    bool IsThrowPlausible(const FVector& Spawn) const;
    void PlayThrowAnim(float ChargeAlpha);

    UFUNCTION(Client, Unreliable)
    void ClientNotifySlipperFeedback(EHouseSlipperImpact Impact, bool bBanked);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayThrowAnim(float ChargeAlpha);

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayGetUpAnim();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayCheckAnim(float FacingYaw);
    void PlayCheckAnim(float FacingYaw);

    /** Server time. On a remote Mom's own machine: bent over a spot the server has yet to hear about. */
    double PredictedCheckUntil = 0.0;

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
    void ServerTryChute(AHouseLaundryChute* Chute);

    double NextChuteTryAt = 0.0;

    void MonitorPressed();
    void MonitorReleased();

    UFUNCTION(Server, Reliable)
    void ServerPlaceCam(FVector_NetQuantize10 Point, FVector_NetQuantizeNormal Aim);

    UFUNCTION(Server, Reliable)
    void ServerUseFixture(AHouseFixture* Fixture);

    UFUNCTION(Server, Reliable)
    void ServerSetPeeking(bool bPeek);

    UPROPERTY(VisibleAnywhere, Category = "Cams")
    TObjectPtr<UHouseNannyMonitor> Monitor;

    UPROPERTY()
    TObjectPtr<USoundBase> CamChimeSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CamPanicSound;

    FHouseCamPing CamPings[HouseNannyCamTuning::MaxActiveCams];
    double NextCamAt = 0.0;
    bool bPeeking = false;

    UFUNCTION(Server, Reliable)
    void ServerAnswerPhone(AHouseEventPhone* Phone);

    /** Mom is tall, so this measures along the floor rather than from her middle. */
    bool CanReachPoint(const FVector& Point, const AActor& Target, float Slack, double& OutDistanceSq) const;
    void AimFlashlight();

    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> Flashlight;

    UPROPERTY()
    TObjectPtr<USoundBase> FlashlightSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SonarSound;

    /** For the thrower alone: a hit, and one that came off a wall first. */
    UPROPERTY()
    TObjectPtr<USoundBase> HitPopSound;

    UPROPERTY()
    TObjectPtr<USoundBase> BankChimeSound;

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
