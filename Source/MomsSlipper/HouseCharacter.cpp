#include "HouseCharacter.h"
#include "HousePlayerState.h"
#include "HouseCharacterMovement.h"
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
#include "GameFramework/PlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HouseGameState.h"
#include "HouseCutscene.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
#include "HouseLighting.h"
#include "HouseSenses.h"
#include "HouseSpringArmComponent.h"
#include "HouseTalker.h"
#include "HouseBindings.h"
#include "HouseControlSettings.h"
#include "HouseInputSubsystem.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** Coming down any slower is only a step. */
    constexpr double LandingSquashSpeed = 300.0;
}

AHouseCharacter::AHouseCharacter()
    : Super(FObjectInitializer::Get().SetDefaultSubobjectClass<UHouseCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    // The house is small, and a cutscene or a rescue must never wait for somebody's body to turn up.
    bAlwaysRelevant = true;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0, 650, 0);
    GetCharacterMovement()->AirControl = 0.48f;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;

    Boom = CreateDefaultSubobject<UHouseSpringArmComponent>(TEXT("CameraBoom"));
    Boom->SetupAttachment(RootComponent);
    Boom->bUsePawnControlRotation = true;
    Boom->ProbeSize = 10;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);

    Voice = CreateDefaultSubobject<UHouseVoiceComponent>(TEXT("Voice"));
    Voice->SetSpeaker(*this);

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

    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchIdleAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchWalkAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Fwd_Loop"));
    CrouchIdle = CrouchIdleAsset.Object;
    CrouchWalk = CrouchWalkAsset.Object;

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
    CameraFovBoost = 0.f;
    CurrentCameraFov = FHouseControlSettings::Get().FieldOfView;
    if (Camera)
    {
        Camera->SetFieldOfView(CurrentCameraFov);
    }
}

void AHouseCharacter::WearBodyOf(const AHouseCharacter& Other)
{
    check(!HasActorBegunPlay());
    CharacterVisualMesh = Other.CharacterVisualMesh;
    CharacterVisualAnimation = Other.CharacterVisualAnimation;
    CharacterVisualYaw = Other.CharacterVisualYaw;
    GetMesh()->SetSkeletalMeshAsset(Other.GetMesh()->GetSkeletalMeshAsset());
    EmoteFloorFlop = Other.EmoteFloorFlop;
    StepWoodSound = Other.StepWoodSound;
    StepCarpetSound = Other.StepCarpetSound;
    StepTileSound = Other.StepTileSound;
    StepStairsSound = Other.StepStairsSound;
    StepGrassSound = Other.StepGrassSound;
    StepConcreteSound = Other.StepConcreteSound;
    StepWaterSound = Other.StepWaterSound;
}

void AHouseCharacter::BeginPlay()
{
    Super::BeginPlay();
    HouseLighting::ReceiveAllFloors(*this);
    if (HasRetargetedBody())
    {
        InitializeRetargetedBody(*GetMesh(), *CharacterVisual);
        VisualScale = CharacterVisual->GetRelativeScale3D();
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        HeadBobHandle = GetVisibleBody()->RegisterOnBoneTransformsFinalizedDelegate(
            FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::ApplyVoiceHeadBob));
    }
    // Footprints are for the floor, not for the legs standing in them.
    GetMesh()->SetReceivesDecals(false);
    CharacterVisual->SetReceivesDecals(false);
    PreviousYaw = GetActorRotation().Yaw;
    PreviousVelocity = GetVelocity();
    RegisterVoice();
    RefreshSkin();
    UpdateIntroHold();
}

void AHouseCharacter::UpdateIntroHold()
{
    // Everybody is let go by the server's clock, not when word of it gets here.
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const bool bHold = State && State->Round.Phase == EHousePhase::IntroCutscene &&
        (State->Round.PhaseEndServerTime <= 0.0 || State->GetServerWorldTimeSeconds() < State->Round.PhaseEndServerTime);
    if (bHold != bHeldForIntro)
    {
        bHeldForIntro = bHold;
        if (bHold)
        {
            // Down onto the floor first: gravity is off until the intro is over.
            if (HasAuthority()) { AddActorWorldOffset(FVector(0, 0, -200), true); }
        }
        else if (GetLocalRole() != ROLE_SimulatedProxy)
        {
            GetCharacterMovement()->SetDefaultMovementMode();
        }
    }
    // Every frame, because a body starts walking again when its player takes it over.
    if (bHold && GetCharacterMovement()->MovementMode != MOVE_None) { GetCharacterMovement()->DisableMovement(); }
    const UHouseIntroCutsceneDirector* Intro = bHold ? UHouseIntroCutsceneDirector::Get(GetWorld()) : nullptr;
    const bool bUnseen = bHold && (!Intro || Intro->GetTime() < HouseIntro::HandOff);
    if (bUnseen != bUnseenForIntro)
    {
        bUnseenForIntro = bUnseen;
        SetActorHiddenInGame(bUnseen);
    }
}

void AHouseCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    FHouseBindings::Get().OnChanged.RemoveAll(this);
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
    UpdateIntroHold();
    if (HasAuthority())
    {
        WatchFooting(DeltaSeconds);
    }
    if (AHousePlayerState* Player = HasAuthority() && GetCharacterMovement()->IsMovingOnGround() ? GetPlayerState<AHousePlayerState>() : nullptr)
    {
        Player->DistanceWalked += Player->bAutoPilot ? 0.f : GetVelocity().Size2D() * DeltaSeconds;
    }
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
        Camera->SetRelativeRotation(FRotator(0.f, 0.f, ExtraCameraRollDeg) + CameraKick.Update(DeltaSeconds));
        CurrentCameraFov = FMath::FInterpTo(CurrentCameraFov, FHouseControlSettings::Get().FieldOfView + CameraFovBoost, DeltaSeconds, 9.f);
        Camera->SetFieldOfView(CurrentCameraFov);
    }
    UpdateSquash(DeltaSeconds);
    if (!AllowsProceduralMeshPhysics())
    {
        CurrentLeanPitch = 0.f;
        CurrentLeanRoll = 0.f;
        TurnRate = 0.f;
        PreviousYaw = GetActorRotation().Yaw;
        PreviousVelocity = GetVelocity();
        return;
    }

    const FVector Vel = GetVelocity();
    const float MaxSpeed = FMath::Max(1.f, GetCharacterMovement()->GetMaxSpeed());
    const float SpeedRatio = FMath::Clamp(Vel.Size2D() / MaxSpeed, 0.f, 1.f);
    const float ActorYaw = GetActorRotation().Yaw;
    const float YawDelta = FMath::FindDeltaAngleDegrees(PreviousYaw, ActorYaw);
    // Smoothed, because another player's body turns in the steps the network sends.
    TurnRate = FMath::FInterpTo(TurnRate, DeltaSeconds > UE_KINDA_SMALL_NUMBER ? YawDelta / DeltaSeconds : 0.f, DeltaSeconds, 14.f);
    PreviousYaw = ActorYaw;

    const FVector Accel = DeltaSeconds > KINDA_SMALL_NUMBER ? (Vel - PreviousVelocity) / DeltaSeconds : FVector::ZeroVector;
    PreviousVelocity = Vel;
    const float ForwardAccel = FVector::DotProduct(Accel, GetActorForwardVector());
    const bool bSmall = BaseMeshScale < 1.4f;
    const float CrouchLean = (bSmall && bIsCrouched) ? 5.f : 0.f;
    const float TargetPitch = FMath::Clamp(SpeedRatio * (bSmall ? 2.5f : 2.f) + ForwardAccel * 0.0015f + CrouchLean, -5.f, 7.f) + GetRushLean() * SpeedRatio;
    const float TargetRoll = FMath::Clamp(TurnRate * 0.022f * (0.15f + 0.85f * SpeedRatio), -HouseFeel::TurnLean, HouseFeel::TurnLean);

    CurrentLeanPitch = FMath::FInterpTo(CurrentLeanPitch, TargetPitch, DeltaSeconds, 10.f);
    CurrentLeanRoll = FMath::FInterpTo(CurrentLeanRoll, TargetRoll, DeltaSeconds, 10.f);

    const float CrouchAdjustment = bIsCrouched
        ? GetClass()->GetDefaultObject<AHouseCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() -
            GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
        : 0.f;
    GetMesh()->SetRelativeLocation(BaseMeshRelativeLocation + FVector(0, 0, CrouchAdjustment + HeadBob.GetLift()));
    GetMesh()->SetRelativeRotation(FRotator(CurrentLeanRoll, BaseMeshRelativeRotation.Yaw, CurrentLeanPitch));
}

void AHouseCharacter::Squash(const float Strength)
{
    SquashAge = 0.f;
    SquashStrength = Strength;
}

void AHouseCharacter::UpdateSquash(const float DeltaSeconds)
{
    if (!IsSquashed())
    {
        return;
    }
    SquashAge += DeltaSeconds;
    USkeletalMeshComponent* Body = GetVisibleBody();
    if (Body->IsSimulatingPhysics())
    {
        // Physics has its own idea of how big a body is.
        SquashAge = HouseFeel::SquashSeconds;
        return;
    }
    const FVector Usual = HasRetargetedBody() ? VisualScale : FVector(BaseMeshScale);
    Body->SetRelativeScale3D(Usual * HouseFeel::GetSquash(SquashAge, SquashStrength));
}

void AHouseCharacter::WatchFooting(const float DeltaSeconds)
{
    const UCharacterMovementComponent& Movement = *GetCharacterMovement();
    const AActor* Under = Movement.IsMovingOnGround() ? Movement.CurrentFloor.HitResult.GetActor() : nullptr;
    const bool bUnderFloor = Under && Under->ActorHasTag(HouseFooting::SafetySlabTag);
    if (bUnderFloor || GetActorLocation().Z < HouseFooting::MapMinPlayableZ)
    {
        ReturnToSafeGround();
        return;
    }
    FootingAge += DeltaSeconds;
    if (Under && FootingAge >= HouseFooting::RememberSeconds && Movement.CurrentFloor.IsWalkableFloor())
    {
        LastValidGroundedLocation = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        FootingAge = 0.f;
    }
}

void AHouseCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
    ReturnToSafeGround();
}

void AHouseCharacter::ReturnToSafeGround()
{
    // Somebody in Mom's arms goes wherever she goes.
    if (!HasAuthority() || GetAttachParentActor())
    {
        return;
    }
    UWorld* World = GetWorld();
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const FVector Up(0, 0, Capsule->GetScaledCapsuleHalfHeight() + 2.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseReturn), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    TOptional<FVector> Feet = LastValidGroundedLocation;
    if (!Feet || World->OverlapBlockingTestByProfile(*Feet + Up, FQuat::Identity, TEXT("Pawn"), Shape, Query))
    {
        const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
        const ANavigationData* Floors = Navigation ? Navigation->GetNavDataForProps(GetNavAgentPropertiesRef(), GetNavAgentLocation()) : nullptr;
        const FVector Near = Feet.Get(GetActorLocation());
        for (const double Reach : {250.0, 1500.0, 8000.0})
        {
            FNavLocation Found;
            if (Floors && Navigation->ProjectPointToNavigation(Near, Found, FVector(Reach), Floors))
            {
                Feet = Found.Location;
                break;
            }
        }
    }
    if (!Feet)
    {
        AGameModeBase* Mode = World->GetAuthGameMode();
        const AActor* Start = Mode ? Mode->FindPlayerStart(GetController()) : nullptr;
        if (!Start)
        {
            return;
        }
        Feet = Start->GetActorLocation() - Up;
    }
    const FVector Center = *Feet + Up;
    UE_LOG(LogTemp, Warning, TEXT("%s fell through the floor at %s and is put back at %s"), *GetName(), *GetActorLocation().ToCompactString(), *Center.ToCompactString());
    ++TimesReturned;
    PrepareReturn(Center);
    TeleportTo(Center, GetActorRotation(), false, true);
    ForceNetUpdate();
}

void AHouseCharacter::PrepareReturn(const FVector& Center)
{
    GetCharacterMovement()->StopMovementImmediately();
}

FTransform AHouseCharacter::GetUprightMeshTransform() const
{
    return FTransform(FRotator(0.0, BaseMeshRelativeRotation.Yaw, 0.0), BaseMeshRelativeLocation, FVector(BaseMeshScale)) * GetActorTransform();
}

void AHouseCharacter::OnJumped_Implementation()
{
    Super::OnJumped_Implementation();
    Squash(-0.6f);
}

UHouseCharacterMovementComponent& AHouseCharacter::GetHouseMovement() const
{
    return *CastChecked<UHouseCharacterMovementComponent>(GetCharacterMovement());
}

double AHouseCharacter::GetGraceSeconds() const
{
    return IsPlayedRemotely() && GetPlayerState() ? FMath::Min(HouseSlipperTuning::MaxGraceSeconds, GetPlayerState()->GetPingInMilliseconds() * 0.001) : 0.0;
}

bool AHouseCharacter::IsPlayedRemotely() const
{
    return HasAuthority() && Controller && !IsLocallyControlled() && GetRemoteRole() == ROLE_AutonomousProxy;
}

void AHouseCharacter::Bounce(const FVector& Velocity, const bool bGlide)
{
    UCharacterMovementComponent* Move = GetCharacterMovement();
    const UCharacterMovementComponent* Usual = GetClass()->GetDefaultObject<AHouseCharacter>()->GetCharacterMovement();
    Move->AirControl = bGlide ? 0.f : Usual->AirControl;
    Move->FallingLateralFriction = bGlide ? 0.f : Usual->FallingLateralFriction;
    LaunchCharacter(Velocity, true, true);
    Squash(1.3f);
}

void AHouseCharacter::OnMovementModeChanged(const EMovementMode PrevMovementMode, const uint8 PreviousCustomMode)
{
    Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
    // Not Landed, which other players' bodies never hear of.
    if (PrevMovementMode == MOVE_Falling && GetCharacterMovement()->IsMovingOnGround() && PreviousVelocity.Z < -LandingSquashSpeed)
    {
        Squash(FMath::GetMappedRangeValueClamped(FVector2D(LandingSquashSpeed, 900.0), FVector2D(0.4, 1.4), -PreviousVelocity.Z));
    }
    // Landing on a trampoline comes with a launch already on its way.
    if (!GetCharacterMovement()->IsFalling() && GetCharacterMovement()->PendingLaunchVelocity.IsZero())
    {
        const UCharacterMovementComponent* Usual = GetClass()->GetDefaultObject<AHouseCharacter>()->GetCharacterMovement();
        GetCharacterMovement()->AirControl = Usual->AirControl;
        GetCharacterMovement()->FallingLateralFriction = Usual->FallingLateralFriction;
    }
}

void AHouseCharacter::BindKeys(UInputComponent& Input)
{
    const FHouseBindings& Keys = FHouseBindings::Get();
    Keys.Bind(Input, EHouseAction::Crouch, IE_Pressed, this, &ThisClass::StartCrouch);
    Keys.Bind(Input, EHouseAction::Crouch, IE_Released, this, &ThisClass::StopCrouch);
}

void AHouseCharacter::StartCrouch()
{
    bCrouchKeyHeld = true;
    Crouch();
}

void AHouseCharacter::StopCrouch()
{
    bCrouchKeyHeld = false;
    UnCrouch();
}

void AHouseCharacter::LetGoOfKeys()
{
    StopCrouch();
    StopJumping();
}

void AHouseCharacter::StandUp()
{
    UnCrouch();
    if (bIsCrouched) { GetCharacterMovement()->UnCrouch(false); }
}

void AHouseCharacter::RestMesh()
{
    FTransform Place = GetClass()->GetDefaultObject<AHouseCharacter>()->GetMesh()->GetRelativeTransform();
    Place.SetLocation(FVector(FVector2D(Place.GetLocation()), GetBaseTranslationOffset().Z));
    GetMesh()->SetRelativeTransform(Place);
}

void AHouseCharacter::UpdateCrouchAnimation()
{
    UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    if (!Anim || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const float Speed2D = GetVelocity().Size2D();
    UAnimSequence* Wanted = !ShowsCrouch() ? nullptr : Speed2D > 15.f ? GetCrouchWalk() : CrouchIdle.Get();
    if (CrouchPose && Wanted != CrouchShown)
    {
        Anim->Montage_Stop(.16f, CrouchPose);
        CrouchPose = nullptr;
    }
    if (Wanted && !Wanted->HasRootMotion() && !Anim->GetCurrentActiveMontage())
    {
        CrouchShown = Wanted;
        CrouchPose = Anim->PlaySlotAnimationAsDynamicMontage(Wanted, TEXT("DefaultSlot"), .15f, .16f);
        if (CrouchPose)
        {
            Anim->Montage_SetNextSection(TEXT("Default"), TEXT("Default"), CrouchPose);
        }
    }
    if (CrouchPose && CrouchShown != CrouchIdle)
    {
        Anim->Montage_SetPlayRate(CrouchPose, FMath::Clamp(Speed2D / FMath::Max(1.f, 250.f * BaseMeshScale), 0.65f, 1.55f));
    }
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

bool AHouseCharacter::IsPlayedHere() const
{
    const AController* Player = GetController();
    return Player && Player->IsLocalPlayerController();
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
        if (UHouseInputSubsystem* Keys = ULocalPlayer::GetSubsystem<UHouseInputSubsystem>(Player->GetLocalPlayer()))
        {
            Keys->Use(MovementContext, MoveAction, JumpAction);
        }
        if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()))
        {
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
    FHouseBindings::Get().OnChanged.RemoveAll(this);
    FHouseBindings::Get().OnChanged.AddUObject(this, &ThisClass::RebindKeys);
    BindKeys(*PlayerInputComponent);
}

void AHouseCharacter::RebindKeys()
{
    if (InputComponent)
    {
        InputComponent->KeyBindings.Reset();
        BindKeys(*InputComponent);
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
    const FVector2D Axis = FHouseControlSettings::Get().ApplyToLook(Value.Get<FVector2D>());
    AddControllerYawInput(Axis.X);
    AddControllerPitchInput(Axis.Y);
}

void AHouseCharacter::GamepadLook(const FInputActionValue& Value)
{
    const float DeltaSeconds = GetWorld()->GetDeltaSeconds();
    const FVector2D Axis = AssistAim(FHouseControlSettings::Get().ApplyToStick(Value.Get<FVector2D>()) * (FHouseControlSettings::StickDegreesPerSecond * DeltaSeconds), DeltaSeconds);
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
    Voice->ApplySpace(VoiceSpace);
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
        if (APlayerState* State = GetPlayerState(); State && !bHeldForIntro && UVOIPStatics::GetVOIPTalkerForPlayer(State->GetUniqueId()) != Talker)
        {
            // A cutscene double has just handed the microphone back.
            Talker->RegisterWithPlayerState(State);
        }
        if (Talker->IsBabyVoice() != WantsBabyVoice())
        {
            Talker->SetBabyVoice(WantsBabyVoice());
        }
        Target = Talker->UpdateLevel(GetPlayerState(), IsPlayedHere());
    }
    Voice->Update();
    HeadBob.Update(Target, Voice->GetLevel(), DeltaSeconds);
}

void AHouseCharacter::SetVoiceTransmitting(const bool bTalking)
{
    if (!HasAuthority())
    {
        return;
    }
    bVoiceTransmitting = bTalking;
    if (bTalking && Voice->IsSpeakingCasually()) { MulticastHushBark(); }
}

void AHouseCharacter::MulticastHushBark_Implementation()
{
    if (Voice->IsSpeakingCasually()) { Voice->Silence(0.1f); }
}

void AHouseCharacter::Bark(const EHouseVoiceEvent Event)
{
    const FHouseVoiceLine* Line = Voice->GetBank() ? Voice->GetBank()->Find(Event) : nullptr;
    if (!HasAuthority() || !Line || (bVoiceTransmitting && !Line->bPlayerPressed && Line->Priority != EHouseVoicePriority::High))
    {
        return;
    }
    MulticastBark(Event, static_cast<uint8>(FMath::RandHelper(256)));
}

void AHouseCharacter::MulticastBark_Implementation(const EHouseVoiceEvent Event, const uint8 Seed)
{
    Voice->Speak(Event, Seed);
}

void AHouseCharacter::ApplyVoiceHeadBob()
{
    if (USkeletalMeshComponent* Body = GetVisibleBody())
    {
        HeadBob.Apply(*Body, GetActorRightVector(), GetActorForwardVector());
    }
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
    if (const TOptional<EHouseStepSurface> Area = UHouseWorldRegistry::FindAreaSurface(World, OutFoot))
    {
        return *Area;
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
        if (HasStepTag(*Floor, TEXT("Grass"))) { return EHouseStepSurface::Grass; }
        if (HasStepTag(*Floor, TEXT("Concrete"))) { return EHouseStepSurface::Concrete; }
    }
    // Untagged floors: the physical material, then the render material's name.
    FString Name = Hit.PhysMaterial.IsValid() ? Hit.PhysMaterial->GetName() : FString();
    static const TPair<const TCHAR*, EHouseStepSurface> Physical[] = {{TEXT("PM_Wood"), EHouseStepSurface::Wood}, {TEXT("PM_Carpet"), EHouseStepSurface::Carpet},
        {TEXT("PM_Tile"), EHouseStepSurface::Tile}, {TEXT("PM_Stairs"), EHouseStepSurface::Stairs}, {TEXT("PM_Grass"), EHouseStepSurface::Grass},
        {TEXT("PM_Concrete"), EHouseStepSurface::Concrete}, {TEXT("PM_Water"), EHouseStepSurface::Water}};
    for (const TPair<const TCHAR*, EHouseStepSurface>& Each : Physical)
    {
        if (Name == Each.Key) { return Each.Value; }
    }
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
    case EHouseStepSurface::Grass: return StepGrassSound ? StepGrassSound.Get() : StepWoodSound.Get();
    case EHouseStepSurface::Concrete: return StepConcreteSound ? StepConcreteSound.Get() : StepWoodSound.Get();
    case EHouseStepSurface::Water: return StepWaterSound ? StepWaterSound.Get() : StepWoodSound.Get();
    default: return StepWoodSound.Get();
    }
}

void AHouseCharacter::PlayFootstep(const float Volume, const float Pitch)
{
    FVector Foot;
    const EHouseStepSurface Surface = FindStepSurface(Foot);
    LandFoot(Foot, Surface);
    USoundBase* Sound = GetNetMode() == NM_DedicatedServer ? nullptr : GetStepSound(Surface);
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
    if (bHeavySteps && !bIsCrouched) { FHouseSoundCues::Report(*this, EHouseSoundCue::Footstep, Foot, Volume, StepAttenuation); }
}

