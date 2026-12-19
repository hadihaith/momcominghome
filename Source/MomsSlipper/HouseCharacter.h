#pragma once

#include "GameFramework/Character.h"
#include "HouseTypes.h"
#include "HouseCharacter.generated.h"

class UCameraComponent;
class UAnimInstance;
class UAnimMontage;
class UAnimSequence;
class UHouseTalker;
class UInputAction;
class UInputMappingContext;
class UMaterialInterface;
class USoundAttenuation;
class USoundBase;
class USkeletalMesh;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

UCLASS(Abstract, Blueprintable)
class AHouseCharacter : public ACharacter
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
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** The sequence for an emote key; FloorFlop differs between kids and Mom. Also used by the lobby and results posers. */
    UAnimSequence* GetEmoteAnim(EHouseEmote Emote) const;
    /** True when the body is free to emote: standing still on the floor and not busy with something else. */
    virtual bool CanEmote() const;
    /** Plays an emote on this machine. The server decides through AHouseController, then AHousePlayerState replicates it. */
    void PlayEmote(EHouseEmote Emote);
    EHouseEmote GetActiveEmote() const { return ActiveEmoteMontage ? ActiveEmote : EHouseEmote::None; }
    /** How loud this player's voice is right now (0 to 1); drives the head-bob and the hiding spot's rattle. */
    float GetVoiceLevel() const { return VoiceLevel; }
    UHouseTalker* GetTalker() const { return Talker; }

    USkeletalMeshComponent* GetVisibleBody() const;
    virtual bool HasRetargetedBody() const;
    /** Dresses the body for whoever plays it: runs again when the player or their colour changes. */
    virtual void RefreshSkin() {}
    void InitializeRetargetedBody(USkeletalMeshComponent& Source, USkeletalMeshComponent& Target) const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<USpringArmComponent> Boom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<UCameraComponent> Camera;

protected:
    void SetBodySize(float Size, float Speed);
    virtual void SetBodyVisible(bool bVisible);
    EHousePhase GetRoundPhase() const;
    virtual bool AllowsMovementInput() const { return true; }
    virtual bool AllowsProceduralMeshPhysics() const { return true; }
    virtual void JumpPressed(const FInputActionValue& Value);
    virtual void JumpReleased(const FInputActionValue& Value);

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    void SetVoiceSpace(EHouseVoice Space);
    /** Kids follow the host's baby-voice setting; Mom never does. */
    virtual bool WantsBabyVoice() const { return false; }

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
    EHouseStepSurface FindStepSurface(FVector& OutFoot) const;
    USoundBase* GetStepSound(EHouseStepSurface Surface) const;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepWoodSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepCarpetSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepTileSound;

    UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
    TObjectPtr<USoundBase> StepStairsSound;

    /** Mom: large inner radius and long falloff; kids: short. Both low-pass through walls and floors. */
    float StepInnerRadius = HouseFootstepTuning::KidInnerRadius;
    float StepFalloff = HouseFootstepTuning::KidFalloff;

    UPROPERTY(EditDefaultsOnly, Category = "Skin")
    TObjectPtr<UMaterialInterface> SkinSolidMaterial;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> SkinCosmetics;

    FVector BaseMeshRelativeLocation = FVector::ZeroVector;
    FRotator BaseMeshRelativeRotation = FRotator(0.f, -90.f, 0.f);
    float BaseMeshScale = 1.f;
    float CurrentLeanPitch = 0.f;
    float CurrentLeanRoll = 0.f;
    float SquashAlpha = 0.f;
    float BaseBoomZ = 44.f;
    float CameraCrouchLagZ = 0.f;
    float ExtraCameraOffsetZ = 0.f;
    float ExtraCameraRollDeg = 0.f;
    float TargetCameraFov = HouseMovementTuning::BaseCameraFov;
    float CurrentCameraFov = HouseMovementTuning::BaseCameraFov;

private:
    void UpdateEmote();
    void UpdateVoiceBob(float DeltaSeconds);
    /** Runs after the visible body's pose is final, so the bob shows on top of any animation. */
    void ApplyVoiceHeadBob();

    float VoiceLevel = 0.f;
    float VoiceBobPhase = 0.f;
    FDelegateHandle HeadBobHandle;
    TWeakObjectPtr<const USkeletalMesh> HeadBobMesh;
    TArray<int32> HeadBones;
    TArray<int32> JawBones;

    UPROPERTY(EditDefaultsOnly, Category = "Character Visual")
    TObjectPtr<USkeletalMesh> CharacterVisualMesh;

    UPROPERTY(EditDefaultsOnly, Category = "Character Visual")
    TSubclassOf<UAnimInstance> CharacterVisualAnimation;

    UPROPERTY(EditDefaultsOnly, Category = "Character Visual")
    float CharacterVisualYaw = 0.f;

    UPROPERTY()
    TObjectPtr<USkeletalMeshComponent> CharacterVisual;

    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void GamepadLook(const FInputActionValue& Value);
    void RegisterVoice();

    UFUNCTION()
    void OnRep_VoiceSpace();

    UPROPERTY(ReplicatedUsing = OnRep_VoiceSpace)
    EHouseVoice VoiceSpace = EHouseVoice::Open;

    UPROPERTY(Transient)
    TObjectPtr<UHouseTalker> Talker;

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

    float FootstepStrideAccum = 0.f;
    float PreviousYaw = 0.f;
    FVector PreviousVelocity = FVector::ZeroVector;
};
