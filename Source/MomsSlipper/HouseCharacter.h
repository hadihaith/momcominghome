#pragma once

#include "GameFramework/Character.h"
#include "HouseTypes.h"
#include "HouseCharacter.generated.h"

class UCameraComponent;
class UAnimInstance;
class UHouseTalker;
class UInputAction;
class UInputMappingContext;
class UMaterialInterface;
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
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    USkeletalMeshComponent* GetVisibleBody() const;
    virtual bool HasRetargetedBody() const;
    void InitializeRetargetedBody(USkeletalMeshComponent& Source, USkeletalMeshComponent& Target) const;
    float GetBodyScale() const { return BaseMeshScale; }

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
    virtual void RefreshSkin() {}

    void SetVoiceSpace(EHouseVoice Space);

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

    float PreviousYaw = 0.f;
    FVector PreviousVelocity = FVector::ZeroVector;
};
