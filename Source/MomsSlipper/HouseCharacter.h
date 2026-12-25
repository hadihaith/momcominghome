#pragma once

#include "GameFramework/Character.h"
#include "HouseFeel.h"
#include "HouseTypes.h"
#include "HouseVoice.h"
#include "HouseCharacter.generated.h"

class UCameraComponent;
class UAnimInstance;
class UAnimMontage;
class UAnimSequence;
class UHouseCharacterMovementComponent;
class UHouseTalker;
class UInputAction;
class UInputMappingContext;
class UMaterialInterface;
class USoundAttenuation;
class USoundBase;
class USkeletalMesh;
class USpringArmComponent;
class UStaticMeshComponent;
struct FHouseMoveAction;
struct FInputActionValue;

UCLASS(Abstract, Blueprintable)
class AHouseCharacter : public ACharacter, public IHouseSpeaker
{
    GENERATED_BODY()

public:
    AHouseCharacter();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void OnRep_PlayerState() override;
    virtual void NotifyControllerChanged() override;
    virtual void OnJumped_Implementation() override;
    virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode) override;
    virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    /** Nobody is lost to the void: they are put back in the house. */
    virtual void FellOutOfWorld(const UDamageType& DamageType) override;
    /** Server: puts the body, at rest, where it last stood, or on the nearest floor bots can walk on. */
    void ReturnToSafeGround();
    /** Server: where the feet last stood on a proper floor, up to HouseFooting::RememberSeconds ago. */
    const TOptional<FVector>& GetLastValidGroundedLocation() const { return LastValidGroundedLocation; }
    /** Server: how often this body had to be put back. Not once in a house without holes. */
    int32 GetTimesReturned() const { return TimesReturned; }
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** The sequence for an emote key; FloorFlop differs between kids and Mom. Also used by the lobby and results posers. */
    UAnimSequence* GetEmoteAnim(EHouseEmote Emote) const;
    /** True when the body is free to emote: standing still on the floor and not busy with something else. */
    virtual bool CanEmote() const;
    /** Plays an emote on this machine. The server decides through AHouseController, then AHousePlayerState replicates it. */
    void PlayEmote(EHouseEmote Emote);
    UHouseCharacterMovementComponent& GetHouseMovement() const;
    /** Server: what a remote player says they are doing in the move about to be made. */
    virtual void ReceiveMoveAction(const FHouseMoveAction& Action) {}
    /** On a remote player's own machine: the reach shows at once, and is taken back if the server says no. */
    virtual void PredictInteract(AActor& Target) {}
    virtual void RollBackInteract() {}
    /** Server. False if there is nothing to be had there, or somebody else was first. */
    virtual bool HandleInteractRequest(AActor* Target, double PressedAt) { return false; }
    /** Server: how far behind what they saw this player's requests may be, up to HouseSlipperTuning::MaxGraceSeconds. 0 for the host. */
    double GetGraceSeconds() const;
    /** Where the body would be without lean, bob or squash. */
    FTransform GetUprightMeshTransform() const;
    /** Somebody at this very machine plays this body. Bots are under local control on the host's, but nobody is watching through them. */
    bool IsPlayedHere() const;
    /** Whether a player's own movement keys would do anything now. */
    bool CanMoveNow() const { return AllowsMovementInput(); }
    /** The player's keys go to something else from here on: whatever they are holding ends now. */
    void LetGoOfKeys();
    /** Server: another machine plays this body and predicts its moves. */
    bool IsPlayedRemotely() const;
    /** Off the trampoline. A glide follows its arc exactly, hands off the controls, until it lands. Server and own machine. */
    void Bounce(const FVector& Velocity, bool bGlide);
    EHouseEmote GetActiveEmote() const { return ActiveEmoteMontage ? ActiveEmote : EHouseEmote::None; }
    /** How loud this player's voice is right now (0 to 1); drives the head-bob and the hiding spot's rattle. */
    float GetVoiceLevel() const { return HeadBob.VoiceLevel; }
    UHouseTalker* GetTalker() const { return Talker; }
    UHouseVoiceComponent* GetVoice() const { return Voice; }
    virtual EHouseVoice GetVoiceSpace() const override { return VoiceSpace; }
    virtual const APlayerState* GetSpeakerState() const override { return GetPlayerState(); }
    virtual USkeletalMeshComponent* GetSpeakerBody() const override { return GetVisibleBody(); }
    virtual bool IsLocalSpeaker() const override { return IsPlayedHere(); }
    virtual float GetMouthHeight() const override { return BaseEyeHeight; }
    /** The microphone or a bark, whichever is louder: what the head and the jaw follow. */
    float GetMouthLevel() const { return HeadBob.MouthLevel; }
    /** Server: everybody hears this character say something. A minor remark is dropped while its player holds V. */
    void Bark(EHouseVoiceEvent Event);
    /** Server: the player is holding V. */
    virtual void SetVoiceTransmitting(bool bTalking);
    /** Kids follow the host's baby-voice setting; Mom never does. */
    virtual bool WantsBabyVoice() const override { return false; }

    USkeletalMeshComponent* GetVisibleBody() const;
    virtual bool HasRetargetedBody() const;
    /** Dresses the body for whoever plays it: runs again when the player or their colour changes. */
    virtual void RefreshSkin() {}
    void InitializeRetargetedBody(USkeletalMeshComponent& Source, USkeletalMeshComponent& Target) const;
    /** Scaled away from the size it should be. */
    bool IsSquashed() const { return SquashAge < HouseFeel::SquashSeconds; }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<USpringArmComponent> Boom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<UCameraComponent> Camera;

    /** What is under the feet, and where exactly. */
    EHouseStepSurface FindStepSurface(FVector& OutFoot) const;

protected:
    void SetBodySize(float Size, float Speed);
    /** Takes over another character's body, animation, kid emotes and footsteps. Only before BeginPlay builds on them. */
    void WearBodyOf(const AHouseCharacter& Other);
    virtual void SetBodyVisible(bool bVisible);
    EHousePhase GetRoundPhase() const;
    virtual bool AllowsMovementInput() const { return true; }
    virtual bool AllowsProceduralMeshPhysics() const { return true; }
    /** Degrees the body leans forward on top of what running does. */
    virtual float GetRushLean() const { return 0.f; }
    virtual void Move(const FInputActionValue& Value);
    virtual void JumpPressed(const FInputActionValue& Value);
    virtual void JumpReleased(const FInputActionValue& Value);

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    /** The keys Enhanced Input knows nothing of. Runs again whenever the player changes one. */
    virtual void BindKeys(UInputComponent& Input);
    /** Look is a gamepad's, in degrees for this frame. */
    virtual FVector2D AssistAim(const FVector2D& Look, float DeltaSeconds) { return Look; }

    /** Server: the body is about to be put back with its middle at Center, so whatever was moving it stops. */
    virtual void PrepareReturn(const FVector& Center);

    void StartCrouch();
    void StopCrouch();
    /** Out of the crouch at once, if there is headroom. A key still held crouches them again as soon as they can move. */
    void StandUp();
    /** Puts the mesh back where it belongs in the capsule, which is lower down while crouched. */
    void RestMesh();
    /** Keeps the crouched pose going for as long as ShowsCrouch() says so and nothing else moves the body. */
    void UpdateCrouchAnimation();
    virtual bool ShowsCrouch() const { return bIsCrouched && AllowsMovementInput(); }
    /** The crouched walk for wherever the body is heading. */
    virtual UAnimSequence* GetCrouchWalk() const { return CrouchWalk; }

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchIdle;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CrouchWalk;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CrouchPose;

    bool bCrouchKeyHeld = false;

    void SetVoiceSpace(EHouseVoice Space);
    /** Server. */
    bool bVoiceTransmitting = false;

    void StopEmoteSlot(float BlendOutSeconds = HouseEmoteTuning::BlendOutSeconds);

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> ActiveEmoteMontage;

    EHouseEmote ActiveEmote = EHouseEmote::None;

    /** Authored by Scripts/create_emotes.py. */
    UPROPERTY(EditDefaultsOnly, Category = "Emotes")
    TObjectPtr<UAnimSequence> EmotePointAndLaugh;

    UPROPERTY(EditDefaultsOnly, Category = "Emotes")
    TObjectPtr<UAnimSequence> EmoteFloorFlop;

    UPROPERTY(EditDefaultsOnly, Category = "Emotes")
    TObjectPtr<UAnimSequence> EmoteVictoryDance;

    UPROPERTY(EditDefaultsOnly, Category = "Emotes")
    TObjectPtr<UAnimSequence> EmoteSpinTPose;

    /**
     * Footsteps run on every client from replicated movement, so everyone hears everyone.
     * Return false when this character should be silent (hidden, carried, passed out).
     */
    virtual bool GetStepProfile(float Speed2D, FHouseStepProfile& OutProfile) const { return false; }
    /** Traces under the feet, picks the surface's cue and plays it with occlusion-aware 3D attenuation. */
    void PlayFootstep(float Volume, float Pitch);
    /** On every machine, once for each step: where the foot came down. */
    virtual void LandFoot(const FVector& Foot, EHouseStepSurface Surface) {}
    USoundBase* GetStepSound(EHouseStepSurface Surface) const;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepWoodSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepCarpetSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepTileSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepStairsSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepGrassSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepConcreteSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepWaterSound;

    /** Mom: large inner radius and long falloff; kids: short. Both low-pass through walls and floors. */
    float StepInnerRadius = HouseFootstepTuning::KidInnerRadius;
    float StepFalloff = HouseFootstepTuning::KidFalloff;
    /** Worth a visual sound cue, unless they are creeping. */
    bool bHeavySteps = false;

    UPROPERTY(EditDefaultsOnly, Category = "Skin")
    TObjectPtr<UMaterialInterface> SkinSolidMaterial;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> SkinCosmetics;

    FVector BaseMeshRelativeLocation = FVector::ZeroVector;
    FRotator BaseMeshRelativeRotation = FRotator(0.f, -90.f, 0.f);
    float BaseMeshScale = 1.f;
    float CurrentLeanPitch = 0.f;
    float CurrentLeanRoll = 0.f;
    FHouseCameraKick CameraKick;
    /** Bounces the body like jelly for a moment. A negative Strength stretches it first. Looks only: the capsule stays as it is. */
    void Squash(float Strength);
    float BaseBoomZ = 44.f;
    float CameraCrouchLagZ = 0.f;
    float ExtraCameraOffsetZ = 0.f;
    float ExtraCameraRollDeg = 0.f;
    /** Added to the player's field of view by a sugar rush or a burst of speed. */
    float CameraFovBoost = 0.f;
    float CurrentCameraFov = 90.f;

private:
    /** What CrouchPose was made from. */
    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> CrouchShown;

    /** Off their feet while the round's intro plays, and out of sight until its cameras come home. */
    void UpdateIntroHold();
    /** Server: remembers good footing, and catches whoever has got under the floors. */
    void WatchFooting(float DeltaSeconds);
    void UpdateEmote();
    void UpdateVoiceBob(float DeltaSeconds);
    /** Runs after the visible body's pose is final, so the bob shows on top of any animation. */
    void ApplyVoiceHeadBob();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastBark(EHouseVoiceEvent Event, uint8 Seed);

    /** The player has started to talk, so the character stops mumbling. */
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastHushBark();

    FHouseHeadBob HeadBob;
    FDelegateHandle HeadBobHandle;
    bool bHeldForIntro = false;
    bool bUnseenForIntro = false;

    UPROPERTY(EditDefaultsOnly, Category = "Character Visual")
    TObjectPtr<USkeletalMesh> CharacterVisualMesh;

    UPROPERTY(EditDefaultsOnly, Category = "Character Visual")
    TSubclassOf<UAnimInstance> CharacterVisualAnimation;

    UPROPERTY(EditDefaultsOnly, Category = "Character Visual")
    float CharacterVisualYaw = 0.f;

    UPROPERTY()
    TObjectPtr<USkeletalMeshComponent> CharacterVisual;

    void Look(const FInputActionValue& Value);
    void GamepadLook(const FInputActionValue& Value);
    void RebindKeys();
    void RegisterVoice();

    UFUNCTION()
    void OnRep_VoiceSpace();

    UPROPERTY(ReplicatedUsing = OnRep_VoiceSpace)
    EHouseVoice VoiceSpace = EHouseVoice::Open;

    UPROPERTY(Transient)
    TObjectPtr<UHouseTalker> Talker;

    UPROPERTY(VisibleAnywhere, Category = "Voice")
    TObjectPtr<UHouseVoiceComponent> Voice;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> MovementContext;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> MouseContext;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputAction> MoveAction;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputAction> MouseLookAction;

    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<UInputAction> JumpAction;

    void UpdateFootsteps(float DeltaSeconds);

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> StepAttenuation;

    TOptional<FVector> LastValidGroundedLocation;
    float FootingAge = HouseFooting::RememberSeconds;
    int32 TimesReturned = 0;

    float FootstepStrideAccum = 0.f;
    float PreviousYaw = 0.f;
    /** Degrees a second. */
    float TurnRate = 0.f;
    float SquashAge = HouseFeel::SquashSeconds;
    float SquashStrength = 0.f;
    /** What the visible body is scaled by when nothing squashes it. */
    FVector VisualScale = FVector::OneVector;
    void UpdateSquash(float DeltaSeconds);
    FVector PreviousVelocity = FVector::ZeroVector;
};
