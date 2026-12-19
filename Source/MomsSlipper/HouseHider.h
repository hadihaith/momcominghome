#pragma once

#include "HouseCharacter.h"
#include "Engine/NetSerialization.h"
#include "HouseHider.generated.h"

class AHouseLegoBucket;
class AHouseProp;
class AHouseSpot;
class AHouseSeeker;
class UHouseSugarFx;
class UAnimMontage;
class UAnimSequence;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMotionWarpingComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

UENUM()
enum class EHouseBabyMotion : uint8
{
    None, Lift, Place, Wriggle, Rescue, Recover
};

UENUM()
enum class EHouseHidePhase : uint8
{
    None, Entering, Hidden, Exiting
};

USTRUCT()
struct FHouseBabyMotion
{
    GENERATED_BODY()

    UPROPERTY()
    FVector_NetQuantize From;

    UPROPERTY()
    FVector_NetQuantize OverRail;

    UPROPERTY()
    float SetDownYaw = 0.f;

    UPROPERTY()
    double StartedAt = 0.0;

    UPROPERTY()
    EHouseBabyMotion Kind = EHouseBabyMotion::None;
};

USTRUCT()
struct FHouseHideMotion
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseHidePhase Phase = EHouseHidePhase::None;

    UPROPERTY()
    FVector_NetQuantize FromLocation;

    UPROPERTY()
    FVector_NetQuantize ToLocation;

    UPROPERTY()
    float FromYaw = 0.f;

    UPROPERTY()
    float ToYaw = 0.f;

    UPROPERTY()
    double StartedAt = 0.0;

    UPROPERTY()
    float Duration = 0.f;
};

USTRUCT()
struct FHouseRollMotion
{
    GENERATED_BODY()

    UPROPERTY()
    FVector_NetQuantizeNormal Direction = FVector_NetQuantizeNormal(FVector::ForwardVector);

    UPROPERTY()
    double StartedAt = -10.0;

    UPROPERTY()
    uint8 Sequence = 0;
};

UENUM()
enum class EHouseFartContext : uint8
{
    OnFoot, Carried, Hidden
};

/** One fart, replicated to everyone by bumping Sequence. */
USTRUCT()
struct FHouseFartEvent
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 Sequence = 0;

    UPROPERTY()
    EHouseFartContext Context = EHouseFartContext::OnFoot;

    /** Index into AHouseHider::FartVariants, picked on the server so every client hears the same toot. */
    UPROPERTY()
    uint8 Variant = 0;

    /** Pitch multiplier quantized to 1/200 steps around 1.0. */
    UPROPERTY()
    uint8 PitchByte = 100;

    UPROPERTY()
    FVector_NetQuantize Origin;

    /** Where the puff drifts, usually away from the kid's hips. */
    UPROPERTY()
    FVector_NetQuantizeNormal Direction = FVector_NetQuantizeNormal(FVector::ForwardVector);

    UPROPERTY()
    double ServerTime = 0.0;
};

struct FHouseMantlePlan
{
    FVector Floor = FVector::ZeroVector;
    FRotator Facing = FRotator::ZeroRotator;
    TWeakObjectPtr<UPrimitiveComponent> Obstacle;
    EHouseMantleTier Tier = EHouseMantleTier::None;
    bool bEndCrouched = false;
    float CarrySpeed = 0.f;
};

UCLASS(Blueprintable)
class AHouseHider : public AHouseCharacter
{
    GENERATED_BODY()

public:
    AHouseHider();

    UFUNCTION(BlueprintCallable, Category = "Parkour")
    void ToggleRagdoll();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Parkour")
    TObjectPtr<UMotionWarpingComponent> MotionWarping;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Parkour")
    TObjectPtr<UAnimMontage> MantleMontage;

    UPROPERTY(ReplicatedUsing = OnRep_Ragdoll, BlueprintReadOnly, Category = "Parkour")
    bool bRagdoll = false;

    UPROPERTY(ReplicatedUsing = OnRep_Hiding, BlueprintReadOnly, Category = "Hiding")
    TObjectPtr<AHouseSpot> HideSpot;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Hiding")
    uint8 DustPercent = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Hiding")
    uint8 SneezeKey = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Hiding")
    double SneezeDeadline = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Sabotage")
    bool bUsedSabotage = false;

    UPROPERTY(EditDefaultsOnly, Category = "Hiding")
    TObjectPtr<USoundBase> SneezeSound;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> EmoteAirKiss;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> EmoteSnack;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> EmoteKick;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> EmoteLevitate;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> PoseDeadLieA;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> PoseDeadLieB;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> PoseDeadSit;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> SabotageKickAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> DodgeRollAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> SpotOpenAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> GetUpAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> DiveHideAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> HideEnterSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> HideExitSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> DodgeRollSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> RollLandSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> MantleSound;

    /** Randomized crying cue that loops while Mom carries this baby. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> CrySound;

    /** Fart variations. The server picks one so every client hears the same sound. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TArray<TObjectPtr<USoundBase>> FartVariants;

    /** Random-no-repeat fart cue, used when FartVariants is empty. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> FartSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SneezeAttenuation;

    /** True while this kid carries a bucket of Lego. Set through SetHasLegos. */
    UPROPERTY(ReplicatedUsing = OnRep_HasLegos, BlueprintReadOnly, Category = "Mischief")
    bool bHasLegos = false;

    double SneezeVisibleUntil = 0;
    AHouseSpot* FindNearbySpot() const;
    AHouseProp* FindNearbyProp() const;
    /** The Lego bucket or ready appliance E would use right now, or null when a hiding spot is closer. */
    AActor* FindNearbyMischief() const;
    /** Server: takes a Lego bucket or switches on an appliance. */
    bool UseMischief(AActor* Target);
    void SetHasLegos(bool bHas);

    /** Sugar Rush or a successful phone prank. */
    UPROPERTY(ReplicatedUsing = OnRep_SpeedBoost)
    FHouseSpeedBoost SpeedBoost;

    /** Server: starts a burst of speed, with its sound on every machine. */
    void GiveSpeedBoost(EHouseBoost Kind);
    float GetSpeedBoostRemaining() const;
    bool IsSugarRushing() const { return SpeedBoost.Kind == EHouseBoost::SugarRush && GetSpeedBoostRemaining() > 0.f; }
    /** Seconds left of the slump that follows every Sugar Rush. */
    float GetSugarCrashRemaining() const;
    const UHouseSugarFx* GetSugarFx() const { return SugarFx; }
    bool IsFreeOnFoot() const { return AllowsProceduralMeshPhysics() && Detention == EHouseDetention::Free; }

    /** True while this kid carries a decoy plushie. Set through SetHasDecoy. */
    UPROPERTY(ReplicatedUsing = OnRep_HasDecoy, BlueprintReadOnly, Category = "Slapstick")
    bool bHasDecoy = false;

    void SetHasDecoy(bool bHas);
    bool CanPlaceDecoy() const;
    /** Server: tucks the decoy into a spot, or stands it on the floor ahead when there is none. */
    bool PlaceDecoyAuthority(AHouseSpot* Spot);

    /** Bonked and still rolling. */
    bool IsTumbling() const { return bRagdoll && !Tumble.bSettled; }
    /** Cosmetic, per machine: how strongly the clothes glow in the dark, 0 to 1. */
    void SetClothGlow(float Strength);
    /** Dyes any copy of the kid's body in a player's colour. Also used by the lobby stage and the victory screen. */
    void DressBody(USkeletalMeshComponent& Body, int32 ColorIndex) const;
    float GetClothGlow() const { return ClothGlow; }
    bool CanDropLegos() const;
    /** Server: empties the bucket at the kid's feet. */
    bool DropLegosAuthority();
    bool IsHiding() const { return HideSpot != nullptr && HideMotion.Phase != EHouseHidePhase::Exiting && HideMotion.Phase != EHouseHidePhase::None; }
    void HandleHideInteractRequest(AHouseSpot* Spot);
    bool FlushFromSpot(AHouseSpot& Spot, bool bFromSlipper);
    void SetVoiceTransmitting(bool bTalking);
    void SyncHiddenVisibility();
    bool KnockDown(const FVector* KnockbackImpulse = nullptr);
    bool PickUp(AHouseSeeker& Mom);
    bool EnterCage(const FVector& WorldFloor, const FTransform& CageTransform);
    bool LeaveCage(const FVector& WorldFloor, bool bIgnorePawns = false);
    void RecoverFromBonk();
    bool CanSolveCage() const;
    bool HasJailbreakGrace() const;
    bool HasDodgeRollInvulnerability() const;
    float GetJailbreakGraceRemaining() const;
    float GetDodgeRollCooldownRemaining() const;
    float GetRagdollCooldownRemaining() const;
    bool CanMantleNow() const;
    bool CanFartNow() const;
    float GetFartCooldownRemaining() const;
    /** A carried kid can cry on demand (LMB) to draw everyone's attention; nobody else can. */
    bool CanCryNow() const;
    float GetCryCooldownRemaining() const;
    /** True while a cry burst is playing on this machine (sound and tears). */
    bool IsCrying() const { return bCryActive; }
    void PlayLockPress();
    void ClearDust();
    virtual bool CanCrouch() const override;
    virtual bool CanEmote() const override;

    UPROPERTY(ReplicatedUsing = OnRep_Detention)
    EHouseDetention Detention = EHouseDetention::Free;

    UPROPERTY(Replicated)
    double KnockdownEndsAt = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_JailbreakGrace, BlueprintReadOnly, Category = "Playpen")
    double JailbreakGraceEndsAt = 0.0;

    /** Server time when the next fart is allowed. Sent to the owner for the HUD cooldown. */
    UPROPERTY(Replicated)
    double FartReadyAt = 0.0;

    /** Bumped by the server for each cry burst; every client plays the burst when it changes. */
    UPROPERTY(ReplicatedUsing = OnRep_CryBurst)
    uint8 CryBurstSequence = 0;

    /** Server time of the latest cry burst: drives the cooldown and keeps late joiners from replaying it. */
    UPROPERTY(Replicated)
    double CryBurstStartedAt = -100.0;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void Destroyed() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void JumpPressed(const FInputActionValue& Value) override;
    virtual void JumpReleased(const FInputActionValue& Value) override;
    virtual void OnJumped_Implementation() override;
    virtual bool CanJumpInternal_Implementation() const override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode) override;
    virtual bool AllowsMovementInput() const override;
    virtual bool WantsBabyVoice() const override;
    virtual bool AllowsProceduralMeshPhysics() const override { return !bRagdoll && !HideSpot && HideMotion.Phase == EHouseHidePhase::None && !bMantling && !bDodgeRolling && Detention != EHouseDetention::Carried; }
    virtual void RefreshSkin() override;
    virtual void SetBodyVisible(bool bVisible) override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseSlipperTest;
    friend class FHouseMovementTest;
    friend class FHousePlaypenTest;
#endif
    bool IsInPlay() const;
    void Interact();
    void Sabotage();
    void DropLegos();
    bool CanUseMischief(const AActor& Target, float Slack, double& OutDistanceSq) const;
    void UpdateLegoPack();
    void SneezeF();
    void SneezeG();
    void SneezeH();
    void Emote1();
    void Emote2();
    void Emote3();
    void Emote4();
    void Emote5();
    void CancelRescue();
    void GamepadRescueNote1();
    void GamepadRescueNote2();
    void GamepadRescueNote3();
    void SubmitGamepadRescue(uint8 Note);
    void DodgeRoll();
    void Fart();
    void Cry();
    void RefreshCarryCollision();
    void UpdateCrying(float DeltaSeconds);
    void UpdateFartVisuals(float DeltaSeconds);
    void UpdateStinkCloud();
    void SpawnFartPuffs(const FHouseFartEvent& Event);
    FVector GetFartOrigin(EHouseFartContext Context, FVector& OutDirection) const;
    void StartCrouch();
    void StopCrouch();
    void UpdateCrouchAnimation();
    void UpdateLocomotionPlayRate(float DeltaSeconds);
    virtual bool GetStepProfile(float Speed2D, FHouseStepProfile& OutProfile) const override;
    bool CanCoyoteJump() const;
    bool CanCancelDodgeRoll() const;
    FVector ResolveDodgeRollDirection(const FVector* OverrideDirection = nullptr) const;
    bool StartDodgeRoll(const FVector* OverrideDirection = nullptr, bool bAllowLandingBufferGrace = false);
    void BeginDodgeRollMotion(const FVector& RollDir, double StartTime);
    void UpdateActiveDodgeRoll(float DeltaSeconds);
    void EndDodgeRoll(bool bCanceled);
    void SpawnDustPuff(const FVector& WorldLocation, const FVector& DriftVelocity);
    void UpdateDustPuffs(float DeltaSeconds);
    void SetRagdoll(bool bEnabled, const FVector* OverrideImpulse = nullptr);
    bool FindRagdollRecoveryLocation(FVector& OutLocation) const;
    void UpdateRagdoll(float DeltaSeconds);
    bool FindMantle(FHouseMantlePlan& OutPlan) const;
    void BeginMantle(const FHouseMantlePlan& Plan);
    void UpdateActiveMantle(float DeltaSeconds);
    void FinishMantle(bool bCanceled = false);
    void UpdateDust(float DeltaSeconds);
    void UpdateHidingTells(float DeltaSeconds);
    bool CanStandAt(const FVector& Location, bool bIgnorePawns = false) const;
    bool FindHidingExit(const AHouseSpot& Spot, FVector& OutLocation, bool bAllowPawnOverlapFallback = false) const;
    void CompleteHideEnter();
    void CompleteHideExit();
    void UpdateHideAnimation();
    void SetDetention(EHouseDetention NewState);
    void ApplyMovementSpeed();
    void EndJailbreakGrace();
    void QueueBabyMotion(EHouseBabyMotion Kind, const FVector& From, const FVector& OverRail = FVector::ZeroVector);
    FVector GetBabyVisualCenter() const;
    void UpdatePlaypenAnimation();

    UFUNCTION()
    void OnRep_Detention();

    UFUNCTION()
    void OnRep_JailbreakGrace();

    UFUNCTION(Server, Reliable)
    void ServerToggleRagdoll();

    UFUNCTION(Server, Reliable)
    void ServerInteract(AHouseSpot* Spot);

    UFUNCTION(Server, Reliable)
    void ServerSabotage(AHouseProp* Prop);

    UFUNCTION(Server, Reliable)
    void ServerUseMischief(AActor* Target);

    UFUNCTION(Server, Reliable)
    void ServerDropLegos();

    UFUNCTION()
    void OnRep_HasLegos();

    UFUNCTION()
    void OnRep_SpeedBoost();

    UFUNCTION(Server, Reliable)
    void ServerPlaceDecoy(AHouseSpot* Spot);

    UFUNCTION()
    void OnRep_HasDecoy();

    UFUNCTION()
    void OnRep_Tumble();

    void UpdateDecoyPack();
    /** Server: sends a bonked kid rolling, down the nearest stairs if there are any. */
    void StartTumble(const FVector& Impulse, const FVector& ClearFrom);
    void UpdateTumble();
    void SettleTumble();
    /** Where a kid could not walk, a tumbling one does not go either. Ignores other characters. */
    bool TraceAsKid(FHitResult& Hit, const FVector& From, const FVector& To) const;
    bool FindTumbleDrop(const FVector& From, const FVector& Preferred, FVector& OutDirection) const;
    bool FindStandingPlace(const FVector& Center, double HighestFloorZ, float Depth, FVector& OutLocation, bool bOpenAir = true, float Reach = 0.f) const;

    UPROPERTY(ReplicatedUsing = OnRep_Tumble)
    FHouseTumble Tumble;

    /** Server: the last place the rolling kid had open air back to where they were hit. */
    FVector TumbleClear = FVector::ZeroVector;
    /** Server: towards the nearest drop, or zero on open floor. */
    FVector TumbleWay = FVector::ZeroVector;
    double TumbleStartZ = 0.0;

    UPROPERTY()
    TObjectPtr<USoundBase> TumbleSound;

    UPROPERTY(VisibleAnywhere, Category = "Slapstick")
    TObjectPtr<UHouseSugarFx> SugarFx;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> DecoyPack;

    UPROPERTY()
    TObjectPtr<USoundBase> SugarRushSound;

    UPROPERTY()
    TObjectPtr<USoundBase> PhonePrankSound;

    /** Overlay that lights up cloth but not skin or hair. */
    UPROPERTY()
    TObjectPtr<UMaterialInterface> ClothGlowMaterial;

    /** Built by Scripts/create_kid_outfit.py. */
    UPROPERTY()
    TObjectPtr<UMaterialInterface> KidOutfitMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ClothGlowPaint;

    float ClothGlow = 0.f;

    UFUNCTION(Server, Reliable)
    void ServerSneezeResponse(uint8 Key);

    UFUNCTION(Server, Reliable)
    void ServerTryMantle();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastMantle(FVector_NetQuantize Floor, FRotator Facing, UPrimitiveComponent* Obstacle, uint8 TierByte, bool bEndCrouched, float CarrySpeed);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastSneeze(FVector_NetQuantize Origin);

    UFUNCTION(Server, Reliable)
    void ServerPlayEmote(uint8 EmoteIndex);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayEmote(uint8 EmoteIndex);

    UFUNCTION(Server, Reliable)
    void ServerDodgeRoll();

    UFUNCTION(Server, Reliable)
    void ServerTriggerFart();

    UFUNCTION(Server, Reliable)
    void ServerCry();

    UFUNCTION()
    void OnRep_CryBurst();

    UFUNCTION()
    void OnRep_FartEvent();

    void TriggerFartAuthority();
    /** Server: starts a cry burst if the kid is carried and off cooldown. Returns whether it started. */
    bool TriggerCryAuthority();

    UFUNCTION(Server, Reliable)
    void ServerDodgeRollDirected(FVector_NetQuantizeNormal RollDirection);

    UFUNCTION(NetMulticast, Reliable)
    void MulticastStopDodgeRoll();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayActionAnim(uint8 ActionType);

    UFUNCTION()
    void OnRep_RollMotion();

    UFUNCTION()
    void OnRep_Ragdoll();

    UFUNCTION()
    void OnRep_Hiding();

    UFUNCTION()
    void OnRep_HideMotion();

    UPROPERTY(Replicated)
    FVector_NetQuantize RagdollAnchor;

    UPROPERTY(Replicated)
    FVector_NetQuantize10 RagdollImpulse;

    UPROPERTY(ReplicatedUsing = OnRep_RollMotion)
    FHouseRollMotion RollMotion;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> ActiveDodgeRollMontage;

    UPROPERTY(Replicated)
    FHouseBabyMotion BabyMotion;

    UPROPERTY(ReplicatedUsing = OnRep_HideMotion)
    FHouseHideMotion HideMotion;

    UPROPERTY(ReplicatedUsing = OnRep_FartEvent)
    FHouseFartEvent FartEvent;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> CryAudio;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> FartAudio;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> CryAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> FartAttenuation;

    UPROPERTY()
    TObjectPtr<USoundBase> LegoGrabSound;

    /** The Lego tub worn on the back, built the first time this kid picks one up. */
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> LegoPack;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> TearDrops;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> FartPuffs;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> FartPuffMaterials;

    struct FFartPuffState
    {
        bool bActive = false;
        float Age = 0.f;
        float Lifetime = 0.f;
        float PeakScale = 0.f;
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
    };
    TArray<FFartPuffState> FartPuffStates;

    struct FSavedCarryResponses
    {
        ECollisionResponse Camera = ECR_Block;
        ECollisionResponse Visibility = ECR_Block;
    };
    TMap<TWeakObjectPtr<UPrimitiveComponent>, FSavedCarryResponses> CarryCollisionBackup;
    bool bCarryCollisionApplied = false;
    bool bCryActive = false;
    float CryVisualTime = 0.f;
    uint8 SeenFartSequence = 0;
    uint8 LastFartVariant = 255;
    double FartWiggleStartedAt = -10.0;
    uint8 SeenCryBurstSequence = 0;
    /** Local time when the current cry burst's tears stop. */
    double CryBurstUntil = 0.0;
    FVector StinkCloudOrigin = FVector::ZeroVector;
    double StinkCloudUntil = 0.0;
    bool bStinkCloudSpent = true;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> HidePoseMontage;

    double PlayedHideMotionAt = -1.0;
    EHouseHidePhase PlayedHidePhase = EHouseHidePhase::None;
    FVector PendingExitLocation = FVector::ZeroVector;
    TWeakObjectPtr<AHouseSpot> PendingExitSpot;
    float ContinuousHideSeconds = 0.f;
    float NextRestlessTellAt = HouseHidingTiming::RestlessStartSeconds;
    FTimerHandle HideEnterTimer;
    FTimerHandle HideExitTimer;

    UPROPERTY()
    TObjectPtr<UAnimSequence> RescueHop;

    UPROPERTY()
    TObjectPtr<UAnimSequence> LockPressAnim;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CarryPose;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchIdle;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchWalk;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CrouchPose;

    bool bCrouchWalking = false;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BonkSparkles;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> RollDustPuffs;

    struct FDustPuffState
    {
        bool bActive = false;
        float Age = 0.f;
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
    };
    TArray<FDustPuffState> DustPuffStates;
    int32 NextDustPuffIndex = 0;

    double PlayedBabyMotionAt = -1.0;

    TWeakObjectPtr<UPrimitiveComponent> MantleObstacle;
    TWeakObjectPtr<AHouseSeeker> Carrier;
    FVector MantleFloor = FVector::ZeroVector;
    EHouseMantleTier ActiveMantleTier = EHouseMantleTier::None;
    bool bMantleEndCrouched = false;
    float MantleCarrySpeed = 0.f;
    float MantleDuration = 0.25f;
    double MantleStartedAt = -1.0;
    uint16 MantleRootMotionId = 0;
    FVector LastStandingLocation = FVector::ZeroVector;
    TOptional<FVector> LastGroundedLocation;
    double RagdollUntil = 0;
    double RagdollWobbleUntil = 0;
    double DodgeRollUntil = 0;
    double DodgeRollStartedAt = -10.0;
    double BufferedDodgeTime = -1.0;
    FVector BufferedDodgeDirection = FVector::ZeroVector;
    FVector ActiveRollDirection = FVector::ForwardVector;
    float RollElapsed = 0.f;
    uint16 RollRootMotionId = 0;
    uint8 PlayedRollSequence = 0;
    bool bDodgeRolling = false;
    double LastGroundedTime = -1.0;
    double BufferedJumpUntil = -1.0;
    bool bJumpedSinceGrounded = false;
    bool bJumpKeyHeld = false;
    bool bCrouchKeyHeld = false;
    double LocalJailbreakGraceUntil = -1.0;
    double LocalDodgeRollUntil = -1.0;
    double LocalRagdollCooldownUntil = -1.0;
    float LocomotionRate = 1.f;
    int32 AppliedSkinIndex = INDEX_NONE;
    float DustSeconds = 0;
    bool bMantling = false;
    bool bApplyRagdoll = false;
    bool bHardLandingPending = false;
    FTimerHandle MantleTimer;
    FTimerHandle DodgeRollTimer;
    FTimerHandle KnockdownTimer;
    FTimerHandle JailbreakGraceTimer;
};
