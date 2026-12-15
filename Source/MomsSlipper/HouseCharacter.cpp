#include "HouseCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HouseGameState.h"
#include "HouseLighting.h"
#include "HouseSpringArmComponent.h"
#include "HouseTalker.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AHouseCharacter::AHouseCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0, 650, 0);
    GetCharacterMovement()->AirControl = 0.48f;

    Boom = CreateDefaultSubobject<UHouseSpringArmComponent>(TEXT("CameraBoom"));
    Boom->SetupAttachment(RootComponent);
    Boom->bUsePawnControlRotation = true;
    Boom->ProbeSize = 10;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);

    CharacterVisual = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterVisual"));
    CharacterVisual->SetupAttachment(GetMesh());
    CharacterVisual->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    CharacterVisual->SetGenerateOverlapEvents(false);
    CharacterVisual->PrimaryComponentTick.TickGroup = TG_PostPhysics;
    CharacterVisual->bUseAttachParentBound = true;

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    static ConstructorHelpers::FClassFinder<UAnimInstance> Unarmed(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
    if (Manny.Succeeded())
    {
        GetMesh()->SetSkeletalMeshAsset(Manny.Object);
    }
    if (Unarmed.Succeeded())
    {
        GetMesh()->SetAnimInstanceClass(Unarmed.Class);
    }

    static ConstructorHelpers::FObjectFinder<UInputMappingContext> MoveContextAsset(TEXT("/Game/Input/IMC_Default"));
    static ConstructorHelpers::FObjectFinder<UInputMappingContext> MouseContextAsset(TEXT("/Game/Input/IMC_MouseLook"));
    static ConstructorHelpers::FObjectFinder<UInputAction> MoveAsset(TEXT("/Game/Input/Actions/IA_Move"));
    static ConstructorHelpers::FObjectFinder<UInputAction> LookAsset(TEXT("/Game/Input/Actions/IA_Look"));
    static ConstructorHelpers::FObjectFinder<UInputAction> MouseLookAsset(TEXT("/Game/Input/Actions/IA_MouseLook"));
    static ConstructorHelpers::FObjectFinder<UInputAction> JumpAsset(TEXT("/Game/Input/Actions/IA_Jump"));
    MovementContext = MoveContextAsset.Object;
    MouseContext = MouseContextAsset.Object;
    MoveAction = MoveAsset.Object;
    LookAction = LookAsset.Object;
    MouseLookAction = MouseLookAsset.Object;
    JumpAction = JumpAsset.Object;

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SkinMatAsset(TEXT("/Game/House/Materials/M_SkinSolid"));
    SkinSolidMaterial = SkinMatAsset.Object;
}

void AHouseCharacter::SetBodySize(float Size, float Speed)
{
    BaseMeshRelativeLocation = FVector(0, 0, -96 * Size);
    BaseMeshRelativeRotation = FRotator(0, -90, 0);
    BaseMeshScale = Size;

    GetCapsuleComponent()->InitCapsuleSize(42 * Size, 96 * Size);
    GetMesh()->SetRelativeLocation(BaseMeshRelativeLocation);
    GetMesh()->SetRelativeRotation(BaseMeshRelativeRotation);
    GetMesh()->SetRelativeScale3D(FVector(Size));

    UCharacterMovementComponent* Move = GetCharacterMovement();
    const bool bHeavy = Size > 1.4f;
    Move->MaxWalkSpeed = Speed;
    Move->GravityScale = bHeavy ? 1.85f : 1.65f;
    Move->JumpZVelocity = bHeavy ? 640.f : 620.f;
    Move->AirControl = bHeavy ? 0.35f : 0.62f;
    Move->AirControlBoostMultiplier = 2.0f;
    Move->FallingLateralFriction = 1.2f;
    Move->MaxAcceleration = bHeavy ? 1650.f : 2400.f;
    Move->GroundFriction = bHeavy ? 6.5f : 7.2f;
    Move->bUseSeparateBrakingFriction = true;
    Move->BrakingFrictionFactor = 1.4f;
    Move->BrakingDecelerationWalking = bHeavy ? 1400.f : 1600.f;
    Move->RotationRate = FRotator(0.f, bHeavy ? 540.f : 760.f, 0.f);
    Move->SetWalkableFloorAngle(48.f);
    Move->MaxStepHeight = 45.f * Size;
    Move->PerchRadiusThreshold = 10.f * Size;

    Move->bEnablePhysicsInteraction = true;
    Move->bPushForceUsingZOffset = true;
    Move->PushForceFactor = bHeavy ? 95000.f : 42000.f;
    Move->TouchForceFactor = bHeavy ? 2.5f : 1.2f;
    Move->InitialPushForceFactor = 600.f;
    Move->StandingDownwardForceScale = bHeavy ? 2.0f : 0.8f;

    BaseEyeHeight = 64.f * Size;
    BaseBoomZ = 44.f * Size;
    Boom->SetRelativeLocation(FVector(0, 0, BaseBoomZ));
    Boom->TargetArmLength = bHeavy ? 440.f : 340.f;
    Boom->ProbeSize = bHeavy ? 14.f : 12.f;
    TargetCameraFov = HouseMovementTuning::BaseCameraFov;
    CurrentCameraFov = HouseMovementTuning::BaseCameraFov;
    if (Camera)
    {
        Camera->SetFieldOfView(CurrentCameraFov);
    }
}

void AHouseCharacter::BeginPlay()
{
    Super::BeginPlay();
    HouseLighting::ReceiveAllFloors(*this);
    if (HasRetargetedBody())
    {
        InitializeRetargetedBody(*GetMesh(), *CharacterVisual);
    }
    PreviousYaw = GetActorRotation().Yaw;
    PreviousVelocity = GetVelocity();
    RegisterVoice();
    RefreshSkin();
}

void AHouseCharacter::InitializeRetargetedBody(USkeletalMeshComponent& Source, USkeletalMeshComponent& Target) const
{
    const FBoxSphereBounds SourceBounds = Source.GetSkeletalMeshAsset()->GetBounds();
    const FBoxSphereBounds TargetBounds = CharacterVisualMesh->GetBounds();
    const double Scale = SourceBounds.BoxExtent.Z / FMath::Max(1.0, TargetBounds.BoxExtent.Z);
    const double FloorOffset = (SourceBounds.Origin.Z - SourceBounds.BoxExtent.Z)
        - (TargetBounds.Origin.Z - TargetBounds.BoxExtent.Z) * Scale;
    Target.SetRelativeTransform(FTransform(
        FRotator(0.f, CharacterVisualYaw, 0.f), FVector(0.f, 0.f, FloorOffset), FVector(Scale)));
    Target.SetSkeletalMeshAsset(CharacterVisualMesh);
    Target.SetAnimInstanceClass(CharacterVisualAnimation);
    Target.AddTickPrerequisiteComponent(&Source);
    Source.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Source.SetVisibility(false);
}

bool AHouseCharacter::HasRetargetedBody() const
{
    return CharacterVisualMesh && CharacterVisualAnimation && GetMesh()->GetSkeletalMeshAsset();
}

USkeletalMeshComponent* AHouseCharacter::GetVisibleBody() const
{
    return HasRetargetedBody() ? CharacterVisual.Get() : GetMesh();
}

void AHouseCharacter::SetBodyVisible(bool bVisible)
{
    GetVisibleBody()->SetVisibility(bVisible, true);
}

void AHouseCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer || !GetMesh())
    {
        return;
    }
    CameraCrouchLagZ = FMath::FInterpTo(CameraCrouchLagZ, 0.f, DeltaSeconds, 14.f);
    if (Boom)
    {
        Boom->SetRelativeLocation(FVector(0.f, 0.f, BaseBoomZ + CameraCrouchLagZ + ExtraCameraOffsetZ));
    }
    if (Camera)
    {
        Camera->SetRelativeRotation(FRotator(0.f, 0.f, ExtraCameraRollDeg));
        CurrentCameraFov = FMath::FInterpTo(CurrentCameraFov, TargetCameraFov, DeltaSeconds, 9.f);
        Camera->SetFieldOfView(CurrentCameraFov);
    }
    if (!AllowsProceduralMeshPhysics())
    {
        CurrentLeanPitch = 0.f;
        CurrentLeanRoll = 0.f;
        SquashAlpha = 0.f;
        PreviousYaw = GetActorRotation().Yaw;
        PreviousVelocity = GetVelocity();
        return;
    }

    const FVector Vel = GetVelocity();
    const float MaxSpeed = FMath::Max(1.f, GetCharacterMovement()->GetMaxSpeed());
    const float SpeedRatio = FMath::Clamp(Vel.Size2D() / MaxSpeed, 0.f, 1.f);
    const float ActorYaw = GetActorRotation().Yaw;
    const float YawDelta = FMath::FindDeltaAngleDegrees(PreviousYaw, ActorYaw);
    const float YawRate = DeltaSeconds > KINDA_SMALL_NUMBER ? (YawDelta / DeltaSeconds) : 0.f;
    PreviousYaw = ActorYaw;

    const FVector Accel = DeltaSeconds > KINDA_SMALL_NUMBER ? (Vel - PreviousVelocity) / DeltaSeconds : FVector::ZeroVector;
    PreviousVelocity = Vel;
    const float ForwardAccel = FVector::DotProduct(Accel, GetActorForwardVector());
    const bool bSmall = BaseMeshScale < 1.4f;
    const float MaxPitch = bSmall ? 8.5f : 7.f;
    const float MaxRoll = bSmall ? 15.f : 11.f;
    const float CrouchLean = (bSmall && bIsCrouched) ? 7.f : 0.f;
    const float TargetPitch = FMath::Clamp(SpeedRatio * (bSmall ? 6.f : 4.5f) + ForwardAccel * 0.002f + CrouchLean, -MaxPitch, MaxPitch);
    const float TargetRoll = FMath::Clamp(YawRate * (bSmall ? 0.032f : 0.025f) * (0.35f + 0.65f * SpeedRatio), -MaxRoll, MaxRoll);

    CurrentLeanPitch = FMath::FInterpTo(CurrentLeanPitch, TargetPitch, DeltaSeconds, 12.f);
    CurrentLeanRoll = FMath::FInterpTo(CurrentLeanRoll, TargetRoll, DeltaSeconds, 12.f);
    SquashAlpha = FMath::FInterpTo(SquashAlpha, 0.f, DeltaSeconds, 12.f);

    const float InvXZ = 1.f - SquashAlpha * 0.55f;
    const float StretchZ = 1.f + SquashAlpha;
    const float CrouchAdjustment = bIsCrouched
        ? GetClass()->GetDefaultObject<AHouseCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() -
            GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
        : 0.f;
    GetMesh()->SetRelativeLocation(BaseMeshRelativeLocation + FVector(0, 0, CrouchAdjustment));
    GetMesh()->SetRelativeRotation(FRotator(CurrentLeanRoll, BaseMeshRelativeRotation.Yaw, -CurrentLeanPitch));
    GetMesh()->SetRelativeScale3D(FVector(BaseMeshScale * InvXZ, BaseMeshScale * InvXZ, BaseMeshScale * StretchZ));
}

void AHouseCharacter::OnJumped_Implementation()
{
    Super::OnJumped_Implementation();
    SquashAlpha = 0.16f;
}

void AHouseCharacter::Landed(const FHitResult& Hit)
{
    const float Impact = FMath::Clamp(-GetVelocity().Z / 720.f, 0.14f, 0.34f);
    Super::Landed(Hit);
    SquashAlpha = -Impact;
}

void AHouseCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    CameraCrouchLagZ += ScaledHalfHeightAdjust;
}

void AHouseCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    CameraCrouchLagZ -= ScaledHalfHeightAdjust;
}

void AHouseCharacter::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);
    RegisterVoice();
    RefreshSkin();
}

void AHouseCharacter::OnRep_PlayerState()
{
    Super::OnRep_PlayerState();
    RegisterVoice();
    RefreshSkin();
}

void AHouseCharacter::NotifyControllerChanged()
{
    Super::NotifyControllerChanged();
    if (APlayerController* Player = Cast<APlayerController>(GetController()))
    {
        if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()))
        {
            if (MovementContext)
            {
                Input->AddMappingContext(MovementContext, 0);
            }
            if (MouseContext)
            {
                Input->AddMappingContext(MouseContext, 0);
            }
        }
    }
}

void AHouseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        if (MoveAction)
        {
            Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
        }
        if (LookAction)
        {
            Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::GamepadLook);
        }
        if (MouseLookAction)
        {
            Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
        }
        if (JumpAction)
        {
            Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ThisClass::JumpPressed);
            Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ThisClass::JumpReleased);
        }
    }
}

void AHouseCharacter::Move(const FInputActionValue& Value)
{
    if (!Controller || !AllowsMovementInput())
    {
        return;
    }
    const FVector2D Axis = Value.Get<FVector2D>();
    const FRotationMatrix Facing(FRotator(0, Controller->GetControlRotation().Yaw, 0));
    AddMovementInput(Facing.GetUnitAxis(EAxis::X), Axis.Y);
    AddMovementInput(Facing.GetUnitAxis(EAxis::Y), Axis.X);
}

void AHouseCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();
    AddControllerYawInput(Axis.X);
    AddControllerPitchInput(Axis.Y);
}

void AHouseCharacter::GamepadLook(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>() * (130.f * GetWorld()->GetDeltaSeconds());
    AddControllerYawInput(Axis.X);
    AddControllerPitchInput(Axis.Y);
}

void AHouseCharacter::JumpPressed(const FInputActionValue& Value)
{
    if (AllowsMovementInput())
    {
        Jump();
    }
}

void AHouseCharacter::JumpReleased(const FInputActionValue& Value)
{
    StopJumping();
}

EHousePhase AHouseCharacter::GetRoundPhase() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return State ? State->Round.Phase : EHousePhase::Lobby;
}

void AHouseCharacter::RegisterVoice()
{
    APlayerState* State = GetPlayerState();
    if (Talker || !State || !State->GetUniqueId().IsValid() || IsNetMode(NM_DedicatedServer))
    {
        return;
    }
    Talker = NewObject<UHouseTalker>(this);
    Talker->RegisterComponent();
    Talker->RegisterWithPlayerState(State);
    OnRep_VoiceSpace();
}

void AHouseCharacter::SetVoiceSpace(EHouseVoice Space)
{
    VoiceSpace = Space;
    OnRep_VoiceSpace();
    ForceNetUpdate();
}

void AHouseCharacter::OnRep_VoiceSpace()
{
    if (Talker)
    {
        Talker->Configure(GetRootComponent(), VoiceSpace);
    }
}

void AHouseCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseCharacter, VoiceSpace);
}
