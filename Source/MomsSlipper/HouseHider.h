#pragma once

#include "HouseCharacter.h"
#include "HouseHider.generated.h"

class AHouseProp;
class AHouseSpot;
class AHouseSeeker;
class UAnimMontage;
class UAnimSequence;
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

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SneezeAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> ActiveEmoteMontage;

    double SneezeVisibleUntil = 0;
    AHouseSpot* FindNearbySpot() const;
    AHouseProp* FindNearbyProp() const;
    bool IsHiding() const { return HideSpot != nullptr && HideMotion.Phase != EHouseHidePhase::Exiting && HideMotion.Phase != EHouseHidePhase::None; }
    bool IsTransitioningHide() const { return HideMotion.Phase == EHouseHidePhase::Entering || HideMotion.Phase == EHouseHidePhase::Exiting; }
    void HandleHideInteractRequest(AHouseSpot* Spot);
    bool FlushFromSpot(AHouseSpot& Spot, bool bFromSlipper);
    void SetVoiceTransmitting(bool bTalking);
    void SyncHiddenVisibility();
    bool KnockDown();
    bool PickUp(AHouseSeeker& Mom);
    bool EnterCage(const FVector& WorldFloor, const FTransform& CageTransform);
    bool LeaveCage(const FVector& WorldFloor, bool bIgnorePawns = false);
    void RecoverFromBonk();
    bool CanSolveCage() const;
    bool HasJailbreakGrace() const;
    float GetJailbreakGraceRemaining() const;
    float GetDodgeRollCooldownRemaining() const;
    float GetRagdollCooldownRemaining() const;
    bool CanMantleNow() const;
    void PlayLockPress();
    void ClearDust();
    virtual bool CanCrouch() const override;

    UPROPERTY(ReplicatedUsing = OnRep_Detention)
    EHouseDetention Detention = EHouseDetention::Free;

    UPROPERTY(Replicated)
    double KnockdownEndsAt = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_JailbreakGrace, BlueprintReadOnly, Category = "Playpen")
    double JailbreakGraceEndsAt = 0.0;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void Destroyed() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void JumpPressed(const FInputActionValue& Value) override;
    virtual bool CanJumpInternal_Implementation() const override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode) override;
    virtual bool AllowsMovementInput() const override;
    virtual bool AllowsProceduralMeshPhysics() const override { return !bRagdoll && !HideSpot && HideMotion.Phase == EHouseHidePhase::None && !bMantling && HideAnimTimer <= 0.f && Detention != EHouseDetention::Carried; }
    virtual void RefreshSkin() override;
    virtual void SetBodyVisible(bool bVisible) override;

private:
    bool IsInPlay() const;
    void Interact();
    void Sabotage();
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
    void StartCrouch();
    void StopCrouch();
    void UpdateCrouchAnimation();
    void UpdateLocomotionPlayRate(float DeltaSeconds);
    bool StartDodgeRoll();
    void OnDodgeRollEnded(UAnimMontage* Montage, bool bInterrupted);
    void StopEmoteSlot();
    void SetRagdoll(bool bEnabled, const FVector* OverrideImpulse = nullptr);
    bool FindRagdollRecoveryLocation(FVector& OutLocation) const;
    void UpdateRagdoll(float DeltaSeconds);
    bool FindMantle(FHitResult& Wall, FVector& Floor) const;
    void FinishMantle();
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
    void ServerSneezeResponse(uint8 Key);

    UFUNCTION(Server, Reliable)
    void ServerTryMantle();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastMantle(FVector_NetQuantize Floor, FRotator Facing, UPrimitiveComponent* Obstacle);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastSneeze(FVector_NetQuantize Origin);

    UFUNCTION(Server, Reliable)
    void ServerPlayEmote(uint8 EmoteIndex);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayEmote(uint8 EmoteIndex);

    UFUNCTION(Server, Reliable)
    void ServerDodgeRoll();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastDodgeRoll();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastStopDodgeRoll();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayActionAnim(uint8 ActionType);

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

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> ActiveDodgeRollMontage;

    UPROPERTY(Replicated)
    FHouseBabyMotion BabyMotion;

    UPROPERTY(ReplicatedUsing = OnRep_HideMotion)
    FHouseHideMotion HideMotion;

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

    double PlayedBabyMotionAt = -1.0;

    TWeakObjectPtr<UPrimitiveComponent> MantleObstacle;
    TWeakObjectPtr<AHouseSeeker> Carrier;
    FVector MantleFloor = FVector::ZeroVector;
    FVector LastStandingLocation = FVector::ZeroVector;
    TOptional<FVector> LastGroundedLocation;
    FVector HideAnimStartOffset = FVector::ZeroVector;
    double RagdollUntil = 0;
    double RagdollWobbleUntil = 0;
    double DodgeRollUntil = 0;
    double BufferedDodgeTime = -1.0;
    double LocalJailbreakGraceUntil = -1.0;
    double LocalDodgeRollUntil = -1.0;
    double LocalRagdollCooldownUntil = -1.0;
    float LocomotionRate = 1.f;
    int32 AppliedSkinIndex = INDEX_NONE;
    float DustSeconds = 0;
    float HideAnimTimer = 0.f;
    float HideAnimDuration = 0.26f;
    bool bHideAnimEntering = false;
    bool bMantling = false;
    bool bApplyRagdoll = false;
    bool bHardLandingPending = false;
    FTimerHandle MantleTimer;
    FTimerHandle KnockdownTimer;
    FTimerHandle JailbreakGraceTimer;
};
