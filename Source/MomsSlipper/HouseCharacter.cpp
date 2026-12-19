#include "HouseCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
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
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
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

    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> LaughAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_PointAndLaugh"));
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> DanceAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_VictoryDance"));
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> TPoseAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_SpinTPose"));
    EmotePointAndLaugh = LaughAsset.Get();
    EmoteVictoryDance = DanceAsset.Get();
    EmoteSpinTPose = TPoseAsset.Get();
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
    if (GetNetMode() != NM_DedicatedServer)
    {
        HeadBobHandle = GetVisibleBody()->RegisterOnBoneTransformsFinalizedDelegate(
            FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::ApplyVoiceHeadBob));
    }
    PreviousYaw = GetActorRotation().Yaw;
    PreviousVelocity = GetVelocity();
    RegisterVoice();
    RefreshSkin();
}

void AHouseCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HeadBobHandle.IsValid())
    {
        GetVisibleBody()->UnregisterOnBoneTransformsFinalizedDelegate(HeadBobHandle);
        HeadBobHandle.Reset();
    }
    Super::EndPlay(Reason);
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
    UpdateFootsteps(DeltaSeconds);
    UpdateVoiceBob(DeltaSeconds);
    UpdateEmote();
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
    const float VoiceBob = VoiceLevel * HouseVoiceTuning::BodyBobHeight * FMath::Abs(FMath::Sin(VoiceBobPhase));
    GetMesh()->SetRelativeLocation(BaseMeshRelativeLocation + FVector(0, 0, CrouchAdjustment + VoiceBob));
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
    if (!Axis.IsNearlyZero())
    {
        // The player's own screen drops the emote on the key press, before any speed builds up.
        StopEmoteSlot(HouseEmoteTuning::CancelSeconds);
    }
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
        StopEmoteSlot(HouseEmoteTuning::CancelSeconds);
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

UAnimSequence* AHouseCharacter::GetEmoteAnim(const EHouseEmote Emote) const
{
    switch (Emote)
    {
    case EHouseEmote::PointAndLaugh: return EmotePointAndLaugh;
    case EHouseEmote::FloorFlop: return EmoteFloorFlop;
    case EHouseEmote::VictoryDance: return EmoteVictoryDance;
    case EHouseEmote::SpinTPose: return EmoteSpinTPose;
    default: return nullptr;
    }
}

bool AHouseCharacter::CanEmote() const
{
    return !bIsCrouched && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().SizeSquared2D() <= 100.f;
}

void AHouseCharacter::PlayEmote(const EHouseEmote Emote)
{
    UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    UAnimSequence* Sequence = GetEmoteAnim(Emote);
    if (GetNetMode() == NM_DedicatedServer || !Anim || !Sequence || !CanEmote())
    {
        return;
    }
    ActiveEmoteMontage = Anim->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"),
        HouseEmoteTuning::BlendInSeconds, HouseEmoteTuning::BlendOutSeconds);
    ActiveEmote = ActiveEmoteMontage ? Emote : EHouseEmote::None;
}

void AHouseCharacter::StopEmoteSlot(const float BlendOutSeconds)
{
    if (ActiveEmoteMontage)
    {
        if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
        {
            Anim->Montage_Stop(BlendOutSeconds, ActiveEmoteMontage);
        }
        ActiveEmoteMontage = nullptr;
        ActiveEmote = EHouseEmote::None;
    }
}

void AHouseCharacter::UpdateEmote()
{
    if (!ActiveEmoteMontage)
    {
        return;
    }
    const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    if (!Anim || !Anim->Montage_IsPlaying(ActiveEmoteMontage))
    {
        ActiveEmoteMontage = nullptr;
        ActiveEmote = EHouseEmote::None;
    }
    else if (!CanEmote())
    {
        // Movement is replicated, so every other screen cancels here as soon as the body moves or jumps.
        StopEmoteSlot(HouseEmoteTuning::CancelSeconds);
    }
}

void AHouseCharacter::UpdateVoiceBob(const float DeltaSeconds)
{
    float Target = 0.f;
    if (Talker)
    {
        if (Talker->IsBabyVoice() != WantsBabyVoice())
        {
            Talker->SetBabyVoice(WantsBabyVoice());
        }
        Target = Talker->UpdateLevel(*this);
    }
    // Snap open on a shout, settle a little slower between words.
    VoiceLevel = FMath::FInterpTo(VoiceLevel, Target, DeltaSeconds, Target > VoiceLevel ? 22.f : 11.f);
    if (VoiceLevel < 0.005f)
    {
        VoiceLevel = 0.f;
        VoiceBobPhase = 0.f;
        return;
    }
    VoiceBobPhase = FMath::Fmod(VoiceBobPhase + DeltaSeconds * (11.f + 9.f * VoiceLevel), UE_TWO_PI * 2.f);
}

void AHouseCharacter::ApplyVoiceHeadBob()
{
    USkeletalMeshComponent* Body = GetVisibleBody();
    const USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
    if (VoiceLevel <= 0.f || !Asset || Body->IsSimulatingPhysics())
    {
        return;
    }
    if (HeadBobMesh.Get() != Asset)
    {
        HeadBobMesh = Asset;
        const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
        const auto Gather = [&Skeleton](const TCHAR* Root, TArray<int32>& OutBones)
        {
            OutBones.Reset();
            const int32 RootIndex = Skeleton.FindBoneIndex(Root);
            for (int32 Index = FMath::Max(0, RootIndex); RootIndex != INDEX_NONE && Index < Skeleton.GetNum(); ++Index)
            {
                // Parents always come first, so one pass finds every descendant.
                if (Index == RootIndex || OutBones.Contains(Skeleton.GetParentIndex(Index)))
                {
                    OutBones.Add(Index);
                }
            }
        };
        Gather(TEXT("head"), HeadBones);
        Gather(TEXT("jaw"), JawBones);
    }
    // The pose was just written and nothing has read it yet: sockets, attached parts and the renderer all update after this.
    TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(Body->GetComponentSpaceTransforms());
    if (HeadBones.IsEmpty() || !Pose.IsValidIndex(HeadBones.Last()) || (!JawBones.IsEmpty() && !Pose.IsValidIndex(JawBones.Last())))
    {
        return;
    }
    const FTransform& ToWorld = Body->GetComponentTransform();
    const FVector Right = ToWorld.InverseTransformVectorNoScale(GetActorRightVector()).GetSafeNormal();
    const FVector Forward = ToWorld.InverseTransformVectorNoScale(GetActorForwardVector()).GetSafeNormal();
    const auto Swing = [&Pose](const TArray<int32>& Bones, const FQuat& Turn, const double Swell)
    {
        const FVector Pivot = Pose[Bones[0]].GetTranslation();
        for (const int32 Bone : Bones)
        {
            FTransform& Transform = Pose[Bone];
            Transform.SetTranslation(Pivot + Turn.RotateVector(Transform.GetTranslation() - Pivot) * Swell);
            Transform.SetRotation((Turn * Transform.GetRotation()).GetNormalized());
            Transform.SetScale3D(Transform.GetScale3D() * Swell);
        }
    };
    const float Flap = 0.5f + 0.5f * FMath::Sin(VoiceBobPhase * 2.f);
    if (!JawBones.IsEmpty())
    {
        Swing(JawBones, FQuat(Right, FMath::DegreesToRadians(HouseVoiceTuning::JawDegrees * VoiceLevel * (0.35f + 0.65f * Flap))), 1.0);
    }
    const float Back = HouseVoiceTuning::HeadBackDegrees * VoiceLevel * (0.45f + 0.55f * Flap);
    const float Wag = HouseVoiceTuning::HeadWagDegrees * VoiceLevel * FMath::Sin(VoiceBobPhase);
    Swing(HeadBones, FQuat(Forward, FMath::DegreesToRadians(Wag)) * FQuat(Right, FMath::DegreesToRadians(-Back)),
        1.0 + HouseVoiceTuning::HeadSwell * VoiceLevel * Flap);
}

void AHouseCharacter::UpdateFootsteps(float DeltaSeconds)
{
    const UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (!Movement || !Movement->IsMovingOnGround())
    {
        FootstepStrideAccum = 0.f;
        return;
    }
    const float Speed2D = GetVelocity().Size2D();
    FHouseStepProfile Profile;
    if (Speed2D < 45.f || !GetStepProfile(Speed2D, Profile))
    {
        // Settle so the first step after stopping lands a little after the character sets off.
        FootstepStrideAccum = FMath::Max(0.f, FootstepStrideAccum - DeltaSeconds * 120.f);
        return;
    }
    FootstepStrideAccum += Speed2D * DeltaSeconds;
    if (FootstepStrideAccum >= Profile.StrideDistance)
    {
        FootstepStrideAccum = FMath::Fmod(FootstepStrideAccum, Profile.StrideDistance);
        PlayFootstep(Profile.Volume, Profile.Pitch);
    }
}

namespace
{
    bool HasStepTag(const AActor& Actor, const TCHAR* Surface)
    {
        return Actor.ActorHasTag(FName(*FString::Printf(TEXT("StepSurface.%s"), Surface)));
    }

    bool NameSaysSurface(const FString& Name, std::initializer_list<const TCHAR*> Words)
    {
        for (const TCHAR* Word : Words)
        {
            if (Name.Contains(Word, ESearchCase::IgnoreCase))
            {
                return true;
            }
        }
        return false;
    }
}

EHouseStepSurface AHouseCharacter::FindStepSurface(FVector& OutFoot) const
{
    const UWorld* World = GetWorld();
    const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Start = GetActorLocation();
    OutFoot = Start - FVector(0.f, 0.f, HalfHeight);
    if (!World)
    {
        return EHouseStepSurface::Wood;
    }
    // The Pawn channel sees what feet stand on, including the invisible stair ramps.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseFootstep), false, this);
    Query.bReturnPhysicalMaterial = true;
    TArray<AActor*> Attached;
    GetAttachedActors(Attached, true, true);
    Query.AddIgnoredActors(Attached);
    FHitResult Hit;
    const bool bHit = World->LineTraceSingleByChannel(Hit, Start, OutFoot - FVector(0.f, 0.f, 45.f), ECC_Pawn, Query);
    if (bHit)
    {
        OutFoot = Hit.ImpactPoint;
    }
    if (UHouseWorldRegistry::IsOnCarpet(World, OutFoot))
    {
        return EHouseStepSurface::Carpet;
    }
    if (!bHit)
    {
        return EHouseStepSurface::Wood;
    }
    if (const AActor* Floor = Hit.GetActor())
    {
        if (HasStepTag(*Floor, TEXT("Stairs"))) { return EHouseStepSurface::Stairs; }
        if (HasStepTag(*Floor, TEXT("Tile"))) { return EHouseStepSurface::Tile; }
        if (HasStepTag(*Floor, TEXT("Carpet"))) { return EHouseStepSurface::Carpet; }
        if (HasStepTag(*Floor, TEXT("Wood"))) { return EHouseStepSurface::Wood; }
    }
    // Untagged floors: the physical material, then the render material's name.
    FString Name = Hit.PhysMaterial.IsValid() ? Hit.PhysMaterial->GetName() : FString();
    if (const UPrimitiveComponent* Component = Hit.GetComponent())
    {
        if (const UMaterialInterface* Material = Component->GetMaterial(0))
        {
            Name += TEXT(" ") + Material->GetName();
        }
    }
    if (NameSaysSurface(Name, {TEXT("Rug"), TEXT("Carpet"), TEXT("Fabric"), TEXT("Textile"), TEXT("Cloth")}))
    {
        return EHouseStepSurface::Carpet;
    }
    if (NameSaysSurface(Name, {TEXT("Tile"), TEXT("Ceramic"), TEXT("Stone"), TEXT("Marble")}))
    {
        return EHouseStepSurface::Tile;
    }
    return EHouseStepSurface::Wood;
}

USoundBase* AHouseCharacter::GetStepSound(const EHouseStepSurface Surface) const
{
    switch (Surface)
    {
    case EHouseStepSurface::Carpet: return StepCarpetSound ? StepCarpetSound.Get() : StepWoodSound.Get();
    case EHouseStepSurface::Tile: return StepTileSound ? StepTileSound.Get() : StepWoodSound.Get();
    case EHouseStepSurface::Stairs: return StepStairsSound ? StepStairsSound.Get() : StepWoodSound.Get();
    default: return StepWoodSound.Get();
    }
}

void AHouseCharacter::PlayFootstep(const float Volume, const float Pitch)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    FVector Foot;
    USoundBase* Sound = GetStepSound(FindStepSurface(Foot));
    if (!Sound)
    {
        return;
    }
    if (!StepAttenuation)
    {
        StepAttenuation = NewObject<USoundAttenuation>(this);
        FSoundAttenuationSettings& Settings = StepAttenuation->Attenuation;
        Settings.bAttenuate = true;
        Settings.bSpatialize = true;
        Settings.AttenuationShape = EAttenuationShape::Sphere;
        Settings.AttenuationShapeExtents = FVector(StepInnerRadius, 0.f, 0.f);
        Settings.FalloffDistance = StepFalloff;
        Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
        Settings.dBAttenuationAtMax = -50.f;
        // Distance dulls the highs; a wall or floor in the way muffles and quietens the step.
        Settings.bAttenuateWithLPF = true;
        Settings.LPFRadiusMin = StepInnerRadius;
        Settings.LPFRadiusMax = StepFalloff;
        Settings.LPFFrequencyAtMin = 20000.f;
        Settings.LPFFrequencyAtMax = 3500.f;
        Settings.bEnableOcclusion = true;
        Settings.OcclusionTraceChannel = ECC_Visibility;
        Settings.OcclusionLowPassFilterFrequency = HouseFootstepTuning::OcclusionLowPassHz;
        Settings.OcclusionVolumeAttenuation = HouseFootstepTuning::OcclusionVolume;
        Settings.OcclusionInterpolationTime = 0.1f;
    }
    UGameplayStatics::PlaySoundAtLocation(this, Sound, Foot, Volume, Pitch, 0.f, StepAttenuation);
}

