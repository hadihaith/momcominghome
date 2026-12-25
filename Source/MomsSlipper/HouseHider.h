#pragma once

#include "HouseCharacter.h"
#include "HouseCharacterMovement.h"
#include "HouseFootprints.h"
#include "Engine/NetSerialization.h"
#include "HouseHider.generated.h"

class AHouseLegoBucket;
class AHouseLaundryChute;
class AHouseProp;
class AHouseSpot;
class AHouseSeeker;
class UHouseDisguiseComponent;
class UHouseTummyComponent;
class UHouseSugarFx;
class UHouseBonkStars;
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
struct FHousePose
{
    GENERATED_BODY()

    static constexpr uint8 FirstLasting = 5;

    /** 0 for none, 1 to 4 for a quick one, from FirstLasting for one that lasts until the kid moves. */
    UPROPERTY()
    uint8 Index = 0;

    UPROPERTY()
    uint8 Sequence = 0;

    /** Server time. */
    UPROPERTY()
    double StartedAt = 0.0;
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

/** A ride down the laundry chute. Every machine works out where the kid is from the server's clock. */
USTRUCT()
struct FHouseChuteRide
{
    GENERATED_BODY()

    UPROPERTY()
    TObjectPtr<AHouseLaundryChute> Chute;

    UPROPERTY()
    double StartedAt = 0.0;

    /** Where the last ride ended. */
    UPROPERTY()
    FVector_NetQuantize10 Exit = FVector_NetQuantize10(FVector::ZeroVector);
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
    /** Server time. */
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

UCLASS(Blueprintable)
class AHouseHider : public AHouseCharacter
{
    GENERATED_BODY()

public:
    AHouseHider();

    UFUNCTION(BlueprintCallable, Category = "Parkour")
    void ToggleRagdoll();

    /** A gamepad's D-pad: a note for the Lullaby Lock or an answer to a sneeze, 1 to 3, or 0 for backing out. False when neither is on. */
    bool AnswerCue(uint8 Cue);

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
    TObjectPtr<UAnimSequence> TossAnim;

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

    AHouseSpot* FindNearbySpot() const;
    /** Free, close enough and in plain sight. The server passes some slack for the distance covered while a request travels. */
    bool CanReachSpot(const AHouseSpot& Spot, float Slack, double& OutDistanceSq) const;
    AHouseProp* FindNearbyProp() const;
    /** The Lego bucket or ready appliance E would use right now, or null when a hiding spot is closer. */
    AActor* FindNearbyMischief() const;
    /** Server: takes a Lego bucket or switches on an appliance. */
    bool UseMischief(AActor* Target);
    void SetHasLegos(bool bHas);

    /** Server: sends this kid down the laundry chute. Nothing can reach them on the way. */
    bool RideChute(AHouseLaundryChute& Chute);
    bool IsRidingChute() const { return ChuteRide.Chute != nullptr; }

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
    /** The slipper has just hit this kid going Way: the hit-stop, the squash, the stars and the knock to their camera. On every machine. */
    void PlayBonk(const FVector& Way);
    /** Toy Prop Hunt. Always there; only that mode lets it do anything. */
    UHouseDisguiseComponent* GetDisguise() const { return Disguise; }
    /** Midnight Snack Run, likewise. */
    UHouseTummyComponent* GetTummy() const { return Tummy; }
    virtual float GetRushLean() const override { return IsSugarRushing() ? HouseFeel::SugarRushLean : 0.f; }
    /** While the kids scramble and during the hunt. */
    bool IsInPlay() const;
    /** Server: reaches out for something, on every machine. */
    void ReachOut() { MulticastPlayActionAnim(4); }
    bool IsFreeOnFoot() const { return AllowsProceduralMeshPhysics() && Detention == EHouseDetention::Free; }

    /** Server: this kid has stepped in something, and leaves tracks for a while. */
    void CoatSoles(EHouseSpillKind Kind);
    /** Server time runs this long until the soles are clean. */
    float GetCoatedSeconds() const;
    const FHouseSoles& GetSoles() const { return Soles; }

    /** True while this kid carries a decoy plushie. Set through SetHasDecoy. */
    UPROPERTY(ReplicatedUsing = OnRep_HasDecoy, BlueprintReadOnly, Category = "Slapstick")
    bool bHasDecoy = false;

    void SetHasDecoy(bool bHas);
    bool CanPlaceDecoy() const;
    /** Server: tucks the decoy into a spot, or stands it on the floor ahead when there is none. */
    bool PlaceDecoyAuthority(AHouseSpot* Spot);

    /** Server: a bot presses R after a flop, and is on its feet as soon as a player could be. */
    void GetUp();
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
    /** Server. PressedAt is the server's time on the kid's own screen, 0 for now: the kid is hidden when they saw themselves hidden. */
    bool HandleHideInteractRequest(AHouseSpot* Spot, double PressedAt = 0.0);
    /** Server: straight into bed from wherever they are. */
    bool TuckInto(AHouseSpot& Bed);
    /** The head everybody sees. The adult skeleton that drives the baby is twice as tall. */
    FVector GetBabyHead() const;
    bool FlushFromSpot(AHouseSpot& Spot, bool bFromSlipper);
    virtual void SetVoiceTransmitting(bool bTalking) override;
    virtual bool WantsBabyVoice() const override;
    void SyncHiddenVisibility();
    bool KnockDown(const FVector* KnockbackImpulse = nullptr);
    bool PickUp(AHouseSeeker& Mom);
    /** bIgnorePawns: on top of whoever is in there already. They push each other apart from there. */
    bool EnterCage(const FVector& WorldFloor, const FTransform& CageTransform, bool bIgnorePawns = false);
    bool LeaveCage(const FVector& WorldFloor, bool bIgnorePawns = false);
    void RecoverFromBonk();
    bool CanSolveCage() const;
    bool HasJailbreakGrace() const;
    bool HasDodgeRollInvulnerability() const;
    /** Whether a roll that has reached this machine since was already out of reach at that server time. */
    bool WasOutOfReachAt(double ServerTime) const;
    /** Server: this roll began too late to count. */
    void ForfeitDodge() { RollElapsed = HouseMovementTuning::DodgeRollDuration; }
    float GetJailbreakGraceRemaining() const;
    float GetDodgeRollCooldownRemaining() const;
    /** How long each takes under the house rules. */
    float GetDodgeRollCooldown() const;
    float GetFartCooldown() const;
    float GetCryCooldown() const;
    float GetRagdollCooldownRemaining() const;
    bool CanMantleNow() const;
    bool CanFartNow() const;
    float GetFartCooldownRemaining() const;
    /** A carried kid can cry on demand (LMB) to draw everyone's attention; nobody else can. */
    bool CanCryNow() const;
    float GetCryCooldownRemaining() const;
    /** From inside the playpen (LMB): something squeaky, over the rails. */
    bool CanTossToy() const;
    float GetToyCooldown() const;
    float GetToyCooldownRemaining() const;
    /** Server. ThrownAt is the time on the kid's screen, 0 for now. */
    bool TossToyAuthority(const FVector& Way, uint8 TossId = 0, double ThrownAt = 0.0);
    /** True while a cry burst is playing on this machine (sound and tears). */
    bool IsCrying() const { return bCryActive; }
    /** Server: the rest of a kid's keys, each by its own rules. For ServerX requests and for bots. */
    void TriggerFartAuthority();
    /** Starts a cry burst if the kid is carried and off cooldown. Returns whether it started. */
    bool TriggerCryAuthority();
    bool DodgeRollAuthority(const FVector& Direction);
    void AnswerSneezeAuthority(uint8 Key);
    void SabotageAuthority(AHouseProp* Prop);
    void PlayLockPress();
    void ClearDust();
    /** Climbs whatever is in front, if anything can be: the server's own body, or the player's own machine. */
    bool TryMantle();
    virtual void ReceiveMoveAction(const FHouseMoveAction& Wanted) override;
    virtual void PredictInteract(AActor& Target) override;
    virtual void RollBackInteract() override;
    virtual bool HandleInteractRequest(AActor* Target, double PressedAt) override;
    /** On this kid's own machine: on the way into a spot that the server has yet to grant. */
    bool IsAwaitingSpot() const;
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
    virtual void BindKeys(UInputComponent& Input) override;
    virtual void JumpPressed(const FInputActionValue& Value) override;
    virtual void JumpReleased(const FInputActionValue& Value) override;
    virtual void OnJumped_Implementation() override;
    virtual bool CanJumpInternal_Implementation() const override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode) override;
    virtual bool AllowsMovementInput() const override;
    virtual void Move(const FInputActionValue& Value) override;
    virtual bool AllowsProceduralMeshPhysics() const override { return !bRagdoll && !HideSpot && HideMotion.Phase == EHouseHidePhase::None && !bMantling && !bDodgeRolling && !IsRidingChute() && Detention != EHouseDetention::Carried; }
    virtual void PrepareReturn(const FVector& Center) override;
    virtual void RefreshSkin() override;
    virtual void SetBodyVisible(bool bVisible) override;
    virtual bool ShowsCrouch() const override { return !bDodgeRolling && Super::ShowsCrouch(); }

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseSlipperTest;
    friend class FHouseMovementTest;
    friend class FHousePlaypenTest;
    friend struct FHouseSteamTestAccess;
#endif
    void Interact();
    void ReleaseInteract();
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
    /** A note for the Lullaby Lock, or 0 to back away from it. False when the kid is not at the lock. */
    bool AnswerLock(uint8 Note);
    void PadInteract();
    void PadFaint();
    /** Rolls at once. Kept down, the kid stays low afterwards. */
    void PadRoll();
    void PadRollReleased();
    FTimerHandle PadCrouchTimer;
    void DodgeRoll();
    void Fart();
    /** LMB: a snack in the hand is eaten for as long as it is held, and a carried kid cries. */
    void Cry();
    void StopEating();
    void TossToy();
    void RefreshCarryCollision();
    void UpdateCrying(float DeltaSeconds);
    void UpdateFartVisuals(float DeltaSeconds);
    void UpdateStinkCloud();
    /** Server: "Zoomies!", a sugar rush that outran Mom. */
    void UpdateSugarEscape();
    void SpawnFartPuffs(const FHouseFartEvent& Event);
    FVector GetFartOrigin(EHouseFartContext Context, FVector& OutDirection) const;
    void UpdateLocomotionPlayRate(float DeltaSeconds);
    void ResetLocomotionPlayRate();
    virtual bool GetStepProfile(float Speed2D, FHouseStepProfile& OutProfile) const override;
    bool CanCoyoteJump() const;
    bool CanCancelDodgeRoll() const;
    FVector ResolveDodgeRollDirection(const FVector* OverrideDirection = nullptr) const;
    bool StartDodgeRoll(const FVector* OverrideDirection = nullptr, bool bAllowLandingBufferGrace = false);
    /** StartedAt is the server's time. MoveTime as in FHouseMoveAction. */
    void BeginDodgeRollMotion(const FVector& RollDir, double StartedAt, float MoveTime = -1.f);
    /** Server: tells everybody else. */
    void AnnounceDodgeRoll(const FVector& RollDir, double StartedAt);
    bool CanStartDodgeRoll(double At, double CooldownSlack) const;
    /** Server: the player's own word on where a ledge is, as long as it is there and they are at it. */
    bool IsMantlePlausible(const FHouseMantlePlan& Plan) const;
    void UpdateActiveDodgeRoll(float DeltaSeconds);
    void EndDodgeRoll(bool bCanceled);
    void SpawnDustPuff(const FVector& WorldLocation, const FVector& DriftVelocity);
    void UpdateDustPuffs(float DeltaSeconds);
    void SetRagdoll(bool bEnabled, const FVector* OverrideImpulse = nullptr);
    bool FindRagdollRecoveryLocation(FVector& OutLocation) const;
    void UpdateRagdoll(float DeltaSeconds);
    bool FindMantle(FHouseMantlePlan& OutPlan) const;
    void BeginMantle(const FHouseMantlePlan& Plan, float MoveTime = -1.f);
    void UpdateActiveMantle(float DeltaSeconds);
    void FinishMantle(bool bCanceled = false);
    void UpdateDust(float DeltaSeconds);
    void UpdateHidingTells(float DeltaSeconds);
    bool CanStandAt(const FVector& Location, bool bIgnorePawns = false) const;
    /** Room to stand in front of that spot, or the nearest there is when something big has been shoved in front of it. */
    bool FindHidingExit(const AHouseSpot& Spot, FVector& OutLocation) const;
    /** Server: the spot has already let them in. */
    void EnterSpot(AHouseSpot& Spot, double EnteredAt);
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
    void ApplyDetention();

    UFUNCTION()
    void OnRep_JailbreakGrace();

    UFUNCTION(Server, Reliable)
    void ServerToggleRagdoll();

    UFUNCTION(Server, Reliable)
    void ServerSabotage(AHouseProp* Prop);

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

    UPROPERTY(VisibleAnywhere, Category = "Slapstick")
    TObjectPtr<UHouseBonkStars> BonkStars;

    FHouseHitStop HitStop;
    /** How every part of the ragdoll was moving when the hit-stop caught it. */
    TArray<TPair<FVector, FVector>> HeldMotion;
    void HoldRagdoll();
    void ReleaseRagdoll();

    UPROPERTY(VisibleAnywhere, Category = "Disguise")
    TObjectPtr<UHouseDisguiseComponent> Disguise;

    UPROPERTY(VisibleAnywhere, Category = "Bedtime")
    TObjectPtr<UHouseTummyComponent> Tummy;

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

    /** Everybody else sees it too. */
    UFUNCTION(NetMulticast, Reliable)
    void MulticastMantle(FVector_NetQuantize Floor, FRotator Facing, UPrimitiveComponent* Obstacle, uint8 TierByte, bool bEndCrouched, float CarrySpeed);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastSneeze(FVector_NetQuantize Origin);

    UFUNCTION(Server, Reliable)
    void ServerPlayEmote(uint8 EmoteIndex);

    UFUNCTION()
    void OnRep_Pose();

    void ApplyPose();

    /** The server could not go along with a roll or a mantle this player has already begun. */
    UFUNCTION(Client, Reliable)
    void ClientRefuseMoveAction(uint8 Id, double RollReadyAt);

    UFUNCTION(Server, Reliable)
    void ServerTriggerFart();

    UFUNCTION(Server, Reliable)
    void ServerCry();

    UFUNCTION(Server, Reliable)
    void ServerTossToy(FVector_NetQuantizeNormal Way, uint8 TossId, double ThrownAt);

    /** By the server's clock, on the server and on the kid's own machine, each for itself. */
    double ToyReadyAt = 0.0;
    uint8 ToyTosses = 0;
    /** 0 is no toss at all. */
    uint8 NextTossId() const { return ToyTosses == 255 ? 1 : ToyTosses + 1; }

    UFUNCTION()
    void OnRep_CryBurst();

    UFUNCTION()
    void OnRep_FartEvent();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastStopDodgeRoll();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayActionAnim(uint8 ActionType);
    void PlayActionAnim(uint8 ActionType);
    /** The reach this machine has shown ahead of the server, and when. */
    virtual void LandFoot(const FVector& Foot, EHouseStepSurface Surface) override;
    /** Server: soles dry faster on a rug. */
    void WipeSoles();

    UFUNCTION()
    void OnRep_Soles();

    UPROPERTY(ReplicatedUsing = OnRep_Soles)
    FHouseSoles Soles;

    UPROPERTY()
    TObjectPtr<USoundBase> SplatSound;

    double NextSplatAt = 0.0;
    double NextSoleWipeAt = 0.0;
    bool bLeftFoot = false;

    uint8 PredictedAction = 0;
    double PredictedActionAt = -10.0;

    UFUNCTION()
    void OnRep_RollMotion();

    UFUNCTION()
    void OnRep_Ragdoll();

    UFUNCTION()
    void OnRep_Hiding();

    UFUNCTION()
    void OnRep_HideMotion();

    UFUNCTION()
    void OnRep_ChuteRide();

    void UpdateChuteRide();
    void FinishChuteRide();

    /** A hidden kid pressing the movement keys: leaves give them away. */
    UFUNCTION(Server, Unreliable)
    void ServerWiggleInSpot();

    UPROPERTY(Replicated)
    FVector_NetQuantize RagdollAnchor;

    UPROPERTY(Replicated)
    FVector_NetQuantize10 RagdollImpulse;

    /** Lying about playing dead lasts, so it is state: somebody who joins sees it too. */
    UPROPERTY(ReplicatedUsing = OnRep_Pose)
    FHousePose EmotePose;

    UPROPERTY(ReplicatedUsing = OnRep_RollMotion)
    FHouseRollMotion RollMotion;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> ActiveDodgeRollMontage;

    UPROPERTY(Replicated)
    FHouseBabyMotion BabyMotion;

    UPROPERTY(ReplicatedUsing = OnRep_HideMotion)
    FHouseHideMotion HideMotion;

    UPROPERTY(ReplicatedUsing = OnRep_ChuteRide)
    FHouseChuteRide ChuteRide;

    FTimerHandle ChuteRideTimer;
    bool bInChute = false;
    double NextWiggleAt = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_FartEvent)
    FHouseFartEvent FartEvent;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> FartAudio;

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
        ECollisionResponse Pawn = ECR_Block;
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
    /** Server: Mom came close during this sugar rush. */
    bool bSugarChased = false;
    bool bWasSugarRushing = false;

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
    /** Server time. */
    double DodgeRollUntil = 0;
    /** Server: the last one a remote player reported. */
    FHouseMoveAction ReceivedAction;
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
    double LocalRagdollCooldownUntil = -1.0;
    float LocomotionRate = 1.f;
    int32 AppliedSkinIndex = INDEX_NONE;
    float DustSeconds = 0;
    bool bMantling = false;
    bool bApplyRagdoll = false;
    bool bHardLandingPending = false;
    /** Asked for in the air, and due now that the move that landed is over. */
    bool bRollDue = false;
    bool bJumpDue = false;
    FTimerHandle MantleTimer;
    FTimerHandle DodgeRollTimer;
    FTimerHandle KnockdownTimer;
    FTimerHandle JailbreakGraceTimer;
};
