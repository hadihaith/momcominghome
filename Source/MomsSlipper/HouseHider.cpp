#include "HouseHider.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSkins.h"
#include "HouseSpot.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "MotionWarpingComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName Pelvis(TEXT("pelvis"));
    const FName MantleTarget(TEXT("MantleLedge"));
    constexpr double DodgeBufferSeconds = 0.15;
    constexpr double DustThreshold = 12.0;
    constexpr float InteractRange = 245.f;

    template <typename T>
    T* FindReachable(const AHouseHider& Hider)
    {
        UWorld* World = Hider.GetWorld();
        T* Best = nullptr;
        double BestDistance = FMath::Square(InteractRange);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseInteract), false, &Hider);
        for (TActorIterator<T> It(World); It; ++It)
        {
            const double Distance = FVector::DistSquared(Hider.GetActorLocation(), It->GetActorLocation());
            if (Distance >= BestDistance)
            {
                continue;
            }
            FHitResult Hit;
            if (!World->LineTraceSingleByChannel(Hit, Hider.GetActorLocation(), It->GetActorLocation(), ECC_Visibility, Query) ||
                Hit.GetActor() == *It)
            {
                Best = *It;
                BestDistance = Distance;
            }
        }
        return Best;
    }
}

AHouseHider::AHouseHider()
{
    SetBodySize(1.08f, 520.f);
    GetCapsuleComponent()->InitCapsuleSize(39.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(54.f);
    GetCharacterMovement()->MaxWalkSpeedCrouched = 190.f;
    CrouchedEyeHeight = 35.f;
    PrimaryActorTick.bCanEverTick = true;
    SetNetUpdateFrequency(30.f);

    MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));

    static ConstructorHelpers::FObjectFinder<UAnimSequence> KissAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_AirKiss"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SnackAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_EatingOnParty"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> KickEmoteAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_RightLegKick2"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> LevitateAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_FlyingUp"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadLieAAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Lie_05"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadLieBAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Lie_12"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadSitAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Sit_03"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SabotageKickAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Door/AS_KickDoor"));
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> DodgeRollAsset(TEXT("/Game/House/Animation/A_DodgeRoll"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SpotOpenAsset(TEXT("/Game/FreeSampleAnimationSet/Animations/StorageUnitsSet/Mannequin/LockerSingleKnob/Idle/A_LockerSingleKnob_100cm_Open_R"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GetUpAsset(TEXT("/Game/FreeAnimationLibrary/Animations/UnarmedProne/anim_Prone_To_Stand"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DiveHideAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Slide/anim_Slide_L"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> RescueHopAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Jump/anim_InPlace_Jump_L"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> LockPressAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Interaction/anim_PushButton_R"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchIdleAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchWalkAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Fwd_Loop"));

    EmoteAirKiss = KissAsset.Object;
    EmoteSnack = SnackAsset.Object;
    EmoteKick = KickEmoteAsset.Object;
    EmoteLevitate = LevitateAsset.Object;
    PoseDeadLieA = DeadLieAAsset.Object;
    PoseDeadLieB = DeadLieBAsset.Object;
    PoseDeadSit = DeadSitAsset.Object;
    SabotageKickAnim = SabotageKickAsset.Object;
    DodgeRollAnim = DodgeRollAsset.Get();
    SpotOpenAnim = SpotOpenAsset.Object;
    GetUpAnim = GetUpAsset.Object;
    DiveHideAnim = DiveHideAsset.Object;
    RescueHop = RescueHopAsset.Object;
    LockPressAnim = LockPressAsset.Object;
    CrouchIdle = CrouchIdleAsset.Object;
    CrouchWalk = CrouchWalkAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> EnterSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_and_Door_Creak_01_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ExitSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Door_Close_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RollSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_4-1_Cue"));

    HideEnterSound = EnterSoundAsset.Object;
    HideExitSound = ExitSoundAsset.Object;
    DodgeRollSound = RollSoundAsset.Object;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SparkMesh(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SparkMaterial(TEXT("/Game/House/Materials/M_Yellow"));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FName Name(*FString::Printf(TEXT("BonkSparkle%d"), Index));
        UStaticMeshComponent* Spark = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Spark->SetupAttachment(GetCapsuleComponent());
        Spark->SetStaticMesh(SparkMesh.Object);
        Spark->SetMaterial(0, SparkMaterial.Object);
        Spark->SetCollisionProfileName(TEXT("NoCollision"));
        Spark->SetCastShadow(false);
        Spark->SetVisibility(false);
        BonkSparkles.Add(Spark);
    }
}

void AHouseHider::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ThisClass::Interact);
    PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ThisClass::Sabotage);
    PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ThisClass::SneezeF);
    PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ThisClass::SneezeG);
    PlayerInputComponent->BindKey(EKeys::H, IE_Pressed, this, &ThisClass::SneezeH);
    PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ThisClass::Emote1);
    PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ThisClass::Emote2);
    PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ThisClass::Emote3);
    PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ThisClass::Emote4);
    PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ThisClass::Emote5);
    PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ThisClass::CancelRescue);
    PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &ThisClass::CancelRescue);
    PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &ThisClass::GamepadRescueNote1);
    PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &ThisClass::GamepadRescueNote1);
    PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &ThisClass::GamepadRescueNote2);
    PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &ThisClass::GamepadRescueNote2);
    PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &ThisClass::GamepadRescueNote3);
    PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &ThisClass::GamepadRescueNote3);
    PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ThisClass::DodgeRoll);
    PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ThisClass::StartCrouch);
    PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &ThisClass::StopCrouch);
    PlayerInputComponent->BindKey(EKeys::Gamepad_RightThumbstick, IE_Pressed, this, &ThisClass::StartCrouch);
    PlayerInputComponent->BindKey(EKeys::Gamepad_RightThumbstick, IE_Released, this, &ThisClass::StopCrouch);
}

bool AHouseHider::CanCrouch() const
{
    return AllowsMovementInput() && GetCharacterMovement()->IsMovingOnGround() && Super::CanCrouch();
}

void AHouseHider::StartCrouch()
{
    Crouch();
}

void AHouseHider::StopCrouch()
{
    UnCrouch();
}

void AHouseHider::UpdateCrouchAnimation()
{
    UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    if (!Anim || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const bool bShowCrouch = bIsCrouched && AllowsMovementInput();
    const float Speed2D = GetVelocity().Size2D();
    const bool bMoving = Speed2D > 15.f;
    if (CrouchPose && (!bShowCrouch || bMoving != bCrouchWalking))
    {
        Anim->Montage_Stop(.16f, CrouchPose);
        CrouchPose = nullptr;
    }
    if (bShowCrouch && !Anim->GetCurrentActiveMontage())
    {
        UAnimSequence* Sequence = bMoving ? CrouchWalk.Get() : CrouchIdle.Get();
        if (Sequence && !Sequence->HasRootMotion())
        {
            bCrouchWalking = bMoving;
            CrouchPose = Anim->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), .15f, .16f);
            if (CrouchPose)
            {
                Anim->Montage_SetNextSection(TEXT("Default"), TEXT("Default"), CrouchPose);
            }
        }
    }
    if (CrouchPose && bCrouchWalking)
    {
        const float CrouchRate = FMath::Clamp(Speed2D / FMath::Max(1.f, 250.f * BaseMeshScale), 0.65f, 1.55f);
        Anim->Montage_SetPlayRate(CrouchPose, CrouchRate);
    }
}

void AHouseHider::UpdateLocomotionPlayRate(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer || !GetMesh())
    {
        return;
    }
    const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    const UAnimMontage* ActiveMontage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
    if (!AllowsMovementInput() || !GetCharacterMovement()->IsMovingOnGround() ||
        (ActiveMontage && ActiveMontage != CrouchPose) || bIsCrouched)
    {
        LocomotionRate = 1.f;
        GetMesh()->GlobalAnimRateScale = 1.f;
        return;
    }
    const float Speed2D = GetVelocity().Size2D();
    const float RefSpeed = FMath::Max(1.f, 460.f * BaseMeshScale);
    const float TargetRate = Speed2D > 12.f ? FMath::Clamp(Speed2D / RefSpeed, 0.72f, 1.85f) : 1.f;
    LocomotionRate = FMath::FInterpTo(LocomotionRate, TargetRate, DeltaSeconds, 10.f);
    GetMesh()->GlobalAnimRateScale = LocomotionRate;
}

bool AHouseHider::IsInPlay() const
{
    const EHousePhase Phase = GetRoundPhase();
    return Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt;
}

bool AHouseHider::AllowsMovementInput() const
{
    if (!IsInPlay() || bRagdoll || HideSpot || bMantling || ActiveDodgeRollMontage)
    {
        return false;
    }
    if (Detention == EHouseDetention::Caged)
    {
        const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
        return BabyMotion.Kind != EHouseBabyMotion::Place ||
            !State || State->GetServerWorldTimeSeconds() >= BabyMotion.StartedAt + HousePlaypenTiming::Place;
    }
    return Detention == EHouseDetention::Free;
}

bool AHouseHider::CanSolveCage() const
{
    return GetRoundPhase() == EHousePhase::Hunt && Detention == EHouseDetention::Free && AllowsMovementInput();
}

bool AHouseHider::HasJailbreakGrace() const
{
    if (HasAuthority())
    {
        const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
        const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
        return JailbreakGraceEndsAt > 0.0 && Now < JailbreakGraceEndsAt;
    }
    return LocalJailbreakGraceUntil > 0.0 && GetWorld() && GetWorld()->GetTimeSeconds() < LocalJailbreakGraceUntil;
}

float AHouseHider::GetJailbreakGraceRemaining() const
{
    if (!HasJailbreakGrace() || !GetWorld())
    {
        return 0.f;
    }
    if (HasAuthority())
    {
        const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
        const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
        return FMath::Max(0.f, static_cast<float>(JailbreakGraceEndsAt - Now));
    }
    return FMath::Max(0.f, static_cast<float>(LocalJailbreakGraceUntil - GetWorld()->GetTimeSeconds()));
}

float AHouseHider::GetDodgeRollCooldownRemaining() const
{
    if (!GetWorld())
    {
        return 0.f;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const double Until = HasAuthority() ? DodgeRollUntil : LocalDodgeRollUntil;
    return FMath::Max(0.f, static_cast<float>(Until - Now));
}

float AHouseHider::GetRagdollCooldownRemaining() const
{
    if (!GetWorld())
    {
        return 0.f;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const double Until = HasAuthority() ? RagdollUntil : LocalRagdollCooldownUntil;
    return FMath::Max(0.f, static_cast<float>(Until - Now));
}

bool AHouseHider::CanMantleNow() const
{
    FHitResult Wall;
    FVector Floor;
    return AllowsMovementInput() && FindMantle(Wall, Floor);
}

bool AHouseHider::FindHidingExit(const AHouseSpot& Spot, FVector& OutLocation, bool bAllowPawnOverlapFallback) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const float HalfHeight = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Capsule->GetShapeScale();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FVector Origin = Spot.GetExitLocation();
    const FVector Outward = Spot.GetOutwardDirection();
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Outward);
    FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(HouseSpotExit), false, this);
    FloorQuery.AddIgnoredActor(&Spot);
    FCollisionResponseParams FloorResponse(Capsule->GetCollisionResponseToChannels());
    FloorResponse.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    const FCollisionQueryParams FitQuery(SCENE_QUERY_STAT(HouseSpotExitFit), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    const FVector Candidates[] = {Origin, Origin + Outward * Radius, Origin + Outward * (2.f * Radius),
        Origin + (Outward + Side) * Radius, Origin + (Outward - Side) * Radius,
        Origin + Outward * (3.f * Radius)};

    const auto TryCandidates = [&](bool bIgnorePawns)
    {
        for (const FVector& Base : Candidates)
        {
            FHitResult Floor;
            if (GetWorld()->LineTraceSingleByChannel(Floor, Base + FVector(0, 0, 45), Base - FVector(0, 0, 220),
                Capsule->GetCollisionObjectType(), FloorQuery, FloorResponse) && !Floor.bStartPenetrating &&
                GetCharacterMovement()->IsWalkable(Floor))
            {
                const FVector Center = Floor.ImpactPoint + FVector(0, 0, HalfHeight + 3.0);
                const bool bBlocked = bIgnorePawns
                    ? GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_WorldStatic, Shape, FitQuery)
                    : GetWorld()->OverlapBlockingTestByProfile(Center, FQuat::Identity, TEXT("Pawn"), Shape, FitQuery);
                if (!bBlocked)
                {
                    OutLocation = Center;
                    return true;
                }
            }
        }
        return false;
    };

    return TryCandidates(false) || (bAllowPawnOverlapFallback && TryCandidates(true));
}

bool AHouseHider::CanStandAt(const FVector& Location, bool bIgnorePawns) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseKidPlacement), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    if (bIgnorePawns)
    {
        return !GetWorld()->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_WorldStatic, Shape, Query);
    }
    return !GetWorld()->OverlapBlockingTestByProfile(Location, FQuat::Identity, TEXT("Pawn"), Shape, Query);
}

void AHouseHider::ApplyMovementSpeed()
{
    const AHouseHider* Defaults = GetClass()->GetDefaultObject<AHouseHider>();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    const float BaseSpeed = Defaults->GetCharacterMovement()->MaxWalkSpeed;
    if (Detention == EHouseDetention::Caged)
    {
        Movement->MaxWalkSpeed = 235.f;
    }
    else if (Detention == EHouseDetention::Free && HasJailbreakGrace())
    {
        Movement->MaxWalkSpeed = BaseSpeed * HousePlaypenTiming::JailbreakSpeedMultiplier;
    }
    else
    {
        Movement->MaxWalkSpeed = BaseSpeed;
    }
}

void AHouseHider::OnRep_JailbreakGrace()
{
    if (GetWorld())
    {
        if (JailbreakGraceEndsAt > 0.0)
        {
            const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
            const double ServerNow = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
            const float Left = FMath::Clamp(static_cast<float>(JailbreakGraceEndsAt - ServerNow), 0.f, HousePlaypenTiming::JailbreakGrace);
            LocalJailbreakGraceUntil = Left > 0.f ? GetWorld()->GetTimeSeconds() + Left : -1.0;
        }
        else
        {
            LocalJailbreakGraceUntil = -1.0;
        }
    }
    ApplyMovementSpeed();
}

void AHouseHider::EndJailbreakGrace()
{
    if (!HasAuthority())
    {
        return;
    }
    JailbreakGraceEndsAt = 0.0;
    OnRep_JailbreakGrace();
    ForceNetUpdate();
}

void AHouseHider::SetDetention(EHouseDetention NewState)
{
    Detention = NewState;
    if (NewState == EHouseDetention::Downed || NewState == EHouseDetention::Carried)
    {
        UnCrouch();
        if (bIsCrouched)
        {
            GetCharacterMovement()->bWantsToCrouch = false;
            GetCharacterMovement()->UnCrouch(false);
        }
    }
    if (AHousePlayerState* State = GetPlayerState<AHousePlayerState>())
    {
        State->bCaught = NewState == EHouseDetention::Caged;
        State->ForceNetUpdate();
    }
    OnRep_Detention();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Detention()
{
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    ApplyMovementSpeed();
    if (Detention != EHouseDetention::Free)
    {
        HideAnimTimer = 0.f;
        SetBodyVisible(true);
        if (bMantling)
        {
            GetWorldTimerManager().ClearTimer(MantleTimer);
            if (UPrimitiveComponent* Obstacle = MantleObstacle.Get())
            {
                GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, false);
            }
            MantleObstacle.Reset();
            MotionWarping->RemoveWarpTarget(MantleTarget);
            bMantling = false;
        }
    }
    const bool bImmobilized = bRagdoll || HideSpot ||
        Detention == EHouseDetention::Downed || Detention == EHouseDetention::Carried;
    GetCapsuleComponent()->SetCollisionEnabled(bImmobilized ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (bImmobilized)
    {
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
    }
    else if (Movement->MovementMode == MOVE_None)
    {
        Movement->SetMovementMode(MOVE_Falling);
    }
}

bool AHouseHider::FlushFromSpot(AHouseSpot& Spot, bool bFromSlipper)
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || Detention != EHouseDetention::Free || HasJailbreakGrace())
    {
        return false;
    }
    if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
    {
        ActiveCage->CancelPuzzle(this);
    }

    GetWorldTimerManager().ClearTimer(HideEnterTimer);
    GetWorldTimerManager().ClearTimer(HideExitTimer);
    PendingExitSpot.Reset();
    PendingExitLocation = FVector::ZeroVector;
    if (Spot.GetOccupant() == this)
    {
        Spot.ClearOccupantImmediate(this);
    }
    HideSpot = nullptr;
    HideMotion = FHouseHideMotion();
    ContinuousHideSeconds = 0.f;
    ClearDust();
    SetVoiceSpace(EHouseVoice::Open);

    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr; AnimInst && HidePoseMontage)
    {
        AnimInst->Montage_Stop(0.08f, HidePoseMontage);
        HidePoseMontage = nullptr;
    }
    MulticastStopDodgeRoll();
    BufferedDodgeTime = -1.0;
    StopEmoteSlot();

    FVector Exit;
    if (!FindHidingExit(Spot, Exit, true))
    {
        Exit = Spot.GetExitLocation();
    }
    const FVector OutDir = Spot.GetOutwardDirection();
    const FVector LaunchOrigin = FMath::Lerp(Spot.GetHiddenPoseLocation(), Exit, 0.55f);
    SetActorLocationAndRotation(LaunchOrigin, OutDir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
    GetMesh()->SetRelativeTransform(GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform());
    SetBodyVisible(true);
    LastStandingLocation = Exit;

    OnRep_HideMotion();

    const FVector FlushImpulse = OutDir * (bFromSlipper ? 350.f : 280.f) + FVector(0.f, 0.f, 185.f);
    if (!bRagdoll)
    {
        SetRagdoll(true, &FlushImpulse);
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    KnockdownEndsAt = Now + HousePlaypenTiming::Knockdown;
    SetDetention(EHouseDetention::Downed);
    GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, HousePlaypenTiming::Knockdown);
    ForceNetUpdate();
    return true;
}

bool AHouseHider::KnockDown()
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || Detention != EHouseDetention::Free || HasJailbreakGrace())
    {
        return false;
    }
    if (HideSpot)
    {
        return FlushFromSpot(*HideSpot, true);
    }
    if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
    {
        ActiveCage->CancelPuzzle(this);
    }
    MulticastStopDodgeRoll();
    BufferedDodgeTime = -1.0;
    StopEmoteSlot();
    if (!bRagdoll)
    {
        LastStandingLocation = GetActorLocation();
        SetRagdoll(true);
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    KnockdownEndsAt = Now + HousePlaypenTiming::Knockdown;
    SetDetention(EHouseDetention::Downed);
    GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, HousePlaypenTiming::Knockdown);
    return true;
}

bool AHouseHider::PickUp(AHouseSeeker& Mom)
{
    const FVector From = GetBabyVisualCenter();
    if (!HasAuthority() || Detention != EHouseDetention::Downed ||
        !AttachToActor(&Mom, FAttachmentTransformRules::KeepWorldTransform))
    {
        return false;
    }
    Carrier = &Mom;
    SetDetention(EHouseDetention::Carried);
    if (bIsCrouched)
    {
        GetCharacterMovement()->UnCrouch();
    }
    bRagdoll = false;
    OnRep_Ragdoll();
    SetActorRelativeLocation({116, 24, 16}, false, nullptr, ETeleportType::TeleportPhysics);
    SetActorRelativeRotation({0, 65, 0});
    QueueBabyMotion(EHouseBabyMotion::Lift, From);
    ForceNetUpdate();
    return true;
}

bool AHouseHider::EnterCage(const FVector& WorldFloor, const FTransform& CageTransform)
{
    const FVector Center = WorldFloor + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2);
    if (!HasAuthority() || Detention != EHouseDetention::Carried || !CanStandAt(Center))
    {
        return false;
    }
    const FVector From = GetBabyVisualCenter();
    FVector RailClearance = CageTransform.InverseTransformPosition(From);
    RailClearance.X = FMath::Max(RailClearance.X, 170.0 + GetCapsuleComponent()->GetScaledCapsuleRadius());
    RailClearance.Z = FMath::Max(RailClearance.Z,
        HousePlaypenGeometry::RailTop + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 12.0);
    const FRotator LandingFacing = CageTransform.GetRotation().Rotator();
    const float StartYaw = static_cast<float>(FMath::FindDeltaAngleDegrees(LandingFacing.Yaw, GetActorRotation().Yaw));
    GetWorldTimerManager().ClearTimer(KnockdownTimer);
    KnockdownEndsAt = 0;
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (AHouseSeeker* Mom = Carrier.Get())
    {
        Mom->ClearCarriedKid(*this);
    }
    Carrier.Reset();
    SetActorLocationAndRotation(Center, LandingFacing, false, nullptr, ETeleportType::TeleportPhysics);
    QueueBabyMotion(EHouseBabyMotion::Place, From, CageTransform.TransformPosition(RailClearance));
    BabyMotion.SetDownYaw = StartYaw;
    SetDetention(EHouseDetention::Caged);
    return true;
}

bool AHouseHider::LeaveCage(const FVector& WorldFloor, bool bIgnorePawns)
{
    if (!HasAuthority() || Detention != EHouseDetention::Caged)
    {
        return false;
    }
    if (bIsCrouched)
    {
        UnCrouch();
        GetCharacterMovement()->bWantsToCrouch = false;
        GetCharacterMovement()->UnCrouch(false);
    }
    const float HalfHeight = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Center = WorldFloor + FVector(0, 0, HalfHeight + 2);
    if (!CanStandAt(Center, bIgnorePawns))
    {
        return false;
    }
    const FVector From = GetBabyVisualCenter();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
    QueueBabyMotion(EHouseBabyMotion::Rescue, From);
    SetDetention(EHouseDetention::Free);
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    JailbreakGraceEndsAt = Now + HousePlaypenTiming::JailbreakGrace;
    OnRep_JailbreakGrace();
    GetWorldTimerManager().SetTimer(JailbreakGraceTimer, this, &ThisClass::EndJailbreakGrace, HousePlaypenTiming::JailbreakGrace);
    ForceNetUpdate();
    return true;
}

void AHouseHider::RecoverFromBonk()
{
    if (!HasAuthority() || (Detention != EHouseDetention::Downed && Detention != EHouseDetention::Carried))
    {
        return;
    }
    const bool bWasCarried = Detention == EHouseDetention::Carried;
    const FVector From = GetBabyVisualCenter();
    if (bWasCarried)
    {
        FVector Stand = LastStandingLocation;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseDrop), false, this);
        AHouseSeeker* Mom = Carrier.Get();
        if (Mom)
        {
            Query.AddIgnoredActor(Mom);
            for (const FVector& Dir : {Mom->GetActorRightVector(), -Mom->GetActorRightVector(),
                -Mom->GetActorForwardVector(), Mom->GetActorForwardVector()})
            {
                const FVector Side = Mom->GetActorLocation() + Dir * 104.f;
                FHitResult Floor;
                if (GetWorld()->LineTraceSingleByChannel(Floor, Side + FVector(0, 0, 20), Side - FVector(0, 0, 230), ECC_Visibility, Query) &&
                    Floor.ImpactNormal.Z >= 0.65)
                {
                    const FVector Candidate = Floor.ImpactPoint + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3);
                    if (CanStandAt(Candidate))
                    {
                        Stand = Candidate;
                        break;
                    }
                }
            }
        }
        if (!CanStandAt(Stand))
        {
            GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, 0.25f);
            return;
        }
        DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        if (Mom)
        {
            Mom->ClearCarriedKid(*this);
        }
        Carrier.Reset();
        SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
    }
    else if (bRagdoll)
    {
        SetRagdoll(false);
        if (bRagdoll)
        {
            GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, 0.25f);
            return;
        }
    }
    GetWorldTimerManager().ClearTimer(KnockdownTimer);
    KnockdownEndsAt = 0;
    QueueBabyMotion(bWasCarried ? EHouseBabyMotion::Wriggle : EHouseBabyMotion::Recover, From);
    SetDetention(EHouseDetention::Free);
}

void AHouseHider::QueueBabyMotion(EHouseBabyMotion Kind, const FVector& From, const FVector& OverRail)
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    BabyMotion.From = From;
    BabyMotion.OverRail = OverRail;
    BabyMotion.SetDownYaw = 0.f;
    BabyMotion.StartedAt = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    BabyMotion.Kind = Kind;
}

FVector AHouseHider::GetBabyVisualCenter() const
{
    if (bRagdoll)
    {
        return GetMesh()->GetSocketLocation(Pelvis);
    }
    const FVector MeshOffset = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeLocation();
    return GetMesh()->GetComponentLocation() - GetActorTransform().TransformVector(MeshOffset);
}

void AHouseHider::UpdatePlaypenAnimation()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const bool bBonked = Detention == EHouseDetention::Downed;
    const FVector SparkCenter = bBonked ? GetMesh()->GetSocketLocation(TEXT("head")) + FVector(0, 0, 26) : FVector::ZeroVector;
    for (int32 Index = 0; Index < BonkSparkles.Num(); ++Index)
    {
        UStaticMeshComponent* Spark = BonkSparkles[Index];
        if (Spark->IsVisible() != bBonked)
        {
            Spark->SetVisibility(bBonked);
        }
        if (bBonked)
        {
            const double Angle = Now * 3.6 + Index * 2.0 * PI / BonkSparkles.Num();
            const double Pulse = 0.84 + 0.16 * FMath::Sin(Angle * 2);
            Spark->SetWorldLocation(SparkCenter + FVector(29 * FMath::Cos(Angle), 29 * FMath::Sin(Angle), 7 * FMath::Sin(Angle)));
            Spark->SetWorldScale3D(FVector(.085, .085, .125) * Pulse);
        }
    }

    USkeletalMeshComponent* BodyMesh = GetMesh();
    UAnimInstance* Anim = BodyMesh->GetAnimInstance();
    const bool bCarried = Detention == EHouseDetention::Carried && !bRagdoll;
    const double Elapsed = FMath::Max(0.0, Now - BabyMotion.StartedAt);
    const bool bPlacing = BabyMotion.Kind == EHouseBabyMotion::Place && Elapsed < HousePlaypenTiming::Place - .14;
    const bool bFolded = bCarried || (bPlacing && Detention == EHouseDetention::Caged);
    if (Anim && bFolded && PoseDeadSit && (!CarryPose || !Anim->Montage_IsActive(CarryPose)))
    {
        CarryPose = Anim->PlaySlotAnimationAsDynamicMontage(PoseDeadSit, TEXT("DefaultSlot"), .18f, .16f,
            1.f, 1, -1.f, PoseDeadSit->GetPlayLength() * .5f);
        if (CarryPose)
        {
            Anim->Montage_Pause(CarryPose);
        }
    }
    else if (Anim && !bFolded && CarryPose)
    {
        Anim->Montage_Stop(.16f, CarryPose);
        CarryPose = nullptr;
    }

    if (HideSpot || bRagdoll || (BabyMotion.Kind == EHouseBabyMotion::None && !bCarried))
    {
        return;
    }

    double Duration = 0.0;
    double StartDelay = 0.0;
    double Height = 0.0;
    double Roll = 0.0;
    switch (BabyMotion.Kind)
    {
    case EHouseBabyMotion::Lift: Duration = HousePlaypenTiming::Lift; Height = 7; Roll = -9; break;
    case EHouseBabyMotion::Place: Duration = HousePlaypenTiming::Place; Roll = 13; break;
    case EHouseBabyMotion::Wriggle: Duration = HousePlaypenTiming::Wriggle; Height = 27; Roll = -27; break;
    case EHouseBabyMotion::Rescue:
        StartDelay = HousePlaypenTiming::GateRise;
        Duration = HousePlaypenTiming::Rescue;
        Height = 25;
        Roll = 8;
        break;
    case EHouseBabyMotion::Recover: Duration = .24; Height = 0; break;
    default: break;
    }

    const FTransform Rest = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform();
    FVector To = GetActorLocation();
    FRotator Rotation = Rest.Rotator();
    bool bHasCradle = false;
    if (bCarried)
    {
        Rotation.Pitch -= 12;
        Rotation.Roll += 11.0 * FMath::Sin(Now * 11.5);
        Rotation.Pitch += 6.0 * FMath::Sin(Now * 15.2 + 0.8);
        Rotation.Yaw += 9.0 * FMath::Sin(Now * 8.4);
        const AHouseSeeker* Mom = Cast<AHouseSeeker>(GetAttachParentActor());
        const USkeletalMeshComponent* Body = Mom ? Mom->GetVisibleBody() : nullptr;
        if (Body)
        {
            const FName Left = Mom->HasRetargetedBody() ? FName(TEXT("LeftHand")) : FName(TEXT("hand_l"));
            const FName Right = Mom->HasRetargetedBody() ? FName(TEXT("RightHand")) : FName(TEXT("hand_r"));
            if (Body->DoesSocketExist(Left) && Body->DoesSocketExist(Right))
            {
                const FVector Hands = (Body->GetSocketLocation(Left) + Body->GetSocketLocation(Right)) * .5;
                const FVector Cradle = Hands + Mom->GetActorForwardVector() * HousePlaypenTiming::CarryForward + FVector(0, 0, HousePlaypenTiming::CarryUp);
                const USkeletalMeshComponent* BabyBody = GetVisibleBody();
                const FVector Torso = BabyBody != BodyMesh && BabyBody->DoesSocketExist(TEXT("Spine01"))
                    ? BabyBody->GetRelativeTransform().TransformPosition(
                        (BabyBody->GetSocketTransform(TEXT("Hips"), RTS_Component).GetLocation() +
                            BabyBody->GetSocketTransform(TEXT("Spine01"), RTS_Component).GetLocation()) * .5)
                    : (BodyMesh->GetSocketTransform(Pelvis, RTS_Component).GetLocation() +
                        BodyMesh->GetSocketTransform(TEXT("spine_03"), RTS_Component).GetLocation()) * .5;
                const FTransform Pose(Rotation, Rest.GetLocation(), BodyMesh->GetRelativeScale3D());
                const FVector TorsoAtRoot = GetActorTransform().TransformPosition(Pose.TransformPosition(Torso));
                To += Cradle - TorsoAtRoot;
                bHasCradle = true;
            }
        }
        if (!bHasCradle)
        {
            To.Z += 2.4 * FMath::Sin(Now * 9.0);
        }
    }
    if (Duration > 0.0 && Elapsed < StartDelay + Duration)
    {
        const double Fraction = (Elapsed - StartDelay) / Duration;
        const double Progress = BabyMotion.Kind == EHouseBabyMotion::Lift && bHasCradle
            ? FMath::SmoothStep(.06, .55, Fraction) : FMath::SmoothStep(0.0, 1.0, Fraction);
        const double Arc = FMath::Sin(PI * Progress);
        const FVector From(BabyMotion.From);
        if (BabyMotion.Kind == EHouseBabyMotion::Place)
        {
            const FVector OverRail(BabyMotion.OverRail);
            const double Lifted = FMath::SmoothStep(0.0, .32, Fraction);
            const double Across = FMath::SmoothStep(.32, .70, Fraction);
            const double Lowered = FMath::SmoothStep(.70, 1.0, Fraction);
            FVector AboveSeat = FMath::Lerp(OverRail, To, Across);
            AboveSeat.Z = FMath::Lerp(OverRail.Z, To.Z, Lowered);
            To = FMath::Lerp(From, AboveSeat, Lifted);
            Rotation.Pitch -= 12 * (1.0 - Lowered);
            Rotation.Yaw += BabyMotion.SetDownYaw * (1.0 - Across);
        }
        else
        {
            To = FMath::Lerp(From, To, Progress) + FVector(0, 0, Height * Arc);
        }
        Rotation.Roll += Roll * Arc;
        if (Anim && BabyMotion.Kind == EHouseBabyMotion::Rescue && Elapsed >= StartDelay &&
            PlayedBabyMotionAt != BabyMotion.StartedAt && RescueHop && !RescueHop->HasRootMotion())
        {
            PlayedBabyMotionAt = BabyMotion.StartedAt;
            Anim->PlaySlotAnimationAsDynamicMontage(RescueHop, TEXT("DefaultSlot"), .13f, .16f,
                RescueHop->GetPlayLength() / HousePlaypenTiming::Rescue);
        }
    }
    else if (!bCarried)
    {
        return;
    }
    const FVector Offset = GetActorTransform().InverseTransformVector(To - GetActorLocation());
    BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + Offset, Rotation);
}

void AHouseHider::RefreshSkin()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const int32 SkinIdx = GetPlayerState() ? GetPlayerState()->GetPlayerId() : 0;
    if (HasRetargetedBody())
    {
        SyncHiddenVisibility();
        return;
    }
    if (AppliedSkinIndex != SkinIdx || SkinCosmetics.IsEmpty())
    {
        AppliedSkinIndex = SkinIdx;
        HouseSkins::ApplyKidSkin(GetMesh(), SkinIdx, SkinSolidMaterial, SkinCosmetics);
        SyncHiddenVisibility();
    }
}

void AHouseHider::SetBodyVisible(bool bVisible)
{
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetMesh()->SetVisibility(false);
    if (HasRetargetedBody())
    {
        GetVisibleBody()->SetVisibility(bVisible);
    }
    for (UStaticMeshComponent* Part : SkinCosmetics)
    {
        if (IsValid(Part))
        {
            Part->SetVisibility(bVisible);
        }
    }
}

void AHouseHider::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (HasAuthority() && !bRagdoll && !HideSpot && Detention == EHouseDetention::Free &&
        Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor())
    {
        LastGroundedLocation = GetActorLocation();
    }

    if (ActiveEmoteMontage)
    {
        if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
        {
            if (!AnimInst->Montage_IsPlaying(ActiveEmoteMontage))
            {
                ActiveEmoteMontage = nullptr;
            }
            else if (GetVelocity().SizeSquared2D() > 100.f || bRagdoll || HideSpot || bMantling)
            {
                StopEmoteSlot();
            }
        }
    }
    if (bRagdoll)
    {
        HideAnimTimer = 0.f;
        UpdateRagdoll(DeltaSeconds);
    }
    if (HideMotion.Phase != EHouseHidePhase::None || HideSpot)
    {
        UpdateHideAnimation();
    }
    else
    {
        UpdatePlaypenAnimation();
    }
    if (HasAuthority() && HideSpot && HideMotion.Phase == EHouseHidePhase::Hidden && IsInPlay())
    {
        UpdateHidingTells(DeltaSeconds);
    }
    if (HasAuthority())
    {
        if (AHousePlayerState* PS = GetPlayerState<AHousePlayerState>())
        {
            const EHousePhase Phase = GetRoundPhase();
            if (Phase == EHousePhase::Hunt && Detention != EHouseDetention::Caged)
            {
                PS->TimeSurvivedSeconds += DeltaSeconds;
            }
            if ((Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt) && HideSpot != nullptr)
            {
                PS->TimeHiddenSeconds += DeltaSeconds;
            }
        }
    }
    UpdateCrouchAnimation();
    UpdateLocomotionPlayRate(DeltaSeconds);
    if (HasAuthority() && JailbreakGraceEndsAt > 0.0 && !HasJailbreakGrace())
    {
        EndJailbreakGrace();
    }
    else if (!HasAuthority() && LocalJailbreakGraceUntil > 0.0 && GetWorld()->GetTimeSeconds() >= LocalJailbreakGraceUntil)
    {
        LocalJailbreakGraceUntil = -1.0;
        ApplyMovementSpeed();
    }
}

void AHouseHider::EndPlay(EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearAllTimersForObject(this);
    if (HasAuthority())
    {
        if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
        {
            ActiveCage->CancelPuzzle(this);
        }
        if (AHouseSeeker* Mom = Carrier.Get())
        {
            Mom->ClearCarriedKid(*this);
        }
    }
    if (HasAuthority() && HideSpot)
    {
        HideSpot->ClearOccupantImmediate(this);
    }
    Super::EndPlay(Reason);
}

void AHouseHider::Destroyed()
{
    if (HasAuthority() && HideSpot)
    {
        HideSpot->ClearOccupantImmediate(this);
    }
    Super::Destroyed();
}

void AHouseHider::ToggleRagdoll()
{
    if (IsLocallyControlled())
    {
        ServerToggleRagdoll();
    }
}

void AHouseHider::ServerToggleRagdoll_Implementation()
{
    if (IsInPlay() && Detention == EHouseDetention::Free && !HideSpot && !bMantling && GetWorld()->GetTimeSeconds() >= RagdollUntil)
    {
        SetRagdoll(!bRagdoll);
    }
}

void AHouseHider::SetRagdoll(bool bEnabled, const FVector* OverrideImpulse)
{
    if (bEnabled)
    {
        if (!GetMesh()->GetPhysicsAsset())
        {
            return;
        }
        if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
        {
            ActiveCage->CancelPuzzle(this);
        }
        MulticastStopDodgeRoll();
        BufferedDodgeTime = -1.0;
        if (bIsCrouched)
        {
            UnCrouch();
            GetCharacterMovement()->bWantsToCrouch = false;
            GetCharacterMovement()->UnCrouch(false);
        }
        StopEmoteSlot();
        LastStandingLocation = GetActorLocation();
        RagdollAnchor = LastStandingLocation;
        RagdollImpulse = OverrideImpulse ? *OverrideImpulse : (GetVelocity() + GetActorForwardVector() * 145 + FVector(0, 0, 150));
        RagdollUntil = GetWorld()->GetTimeSeconds() + 0.45;
    }
    else
    {
        FVector StandLocation;
        if (!FindRagdollRecoveryLocation(StandLocation))
        {
            return;
        }

        RagdollAnchor = StandLocation;
        RagdollUntil = GetWorld()->GetTimeSeconds() + 0.25;
    }

    bRagdoll = bEnabled;
    OnRep_Ragdoll();
    ForceNetUpdate();
}

bool AHouseHider::FindRagdollRecoveryLocation(FVector& OutLocation) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const UCapsuleComponent* DefaultCapsule = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent();
    const float StandingHalfHeight = DefaultCapsule->GetUnscaledCapsuleHalfHeight() * Capsule->GetShapeScale();
    const float CurrentHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, StandingHalfHeight);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseStand), false, this);
    FCollisionResponseParams FloorResponse(Capsule->GetCollisionResponseToChannels());
    FloorResponse.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

    const auto TryFloor = [&](const FVector& Sample, double HighestFloorZ)
    {
        FHitResult Floor;
        const FVector TraceStart(Sample.X, Sample.Y, HighestFloorZ);
        if (!GetWorld()->LineTraceSingleByChannel(Floor, TraceStart, Sample - FVector(0, 0, 165),
            Capsule->GetCollisionObjectType(), Query, FloorResponse) || Floor.bStartPenetrating ||
            !GetCharacterMovement()->IsWalkable(Floor))
        {
            return false;
        }
        const FVector Feet = Floor.ImpactPoint + FVector(0, 0, 3);
        if (GetWorld()->OverlapBlockingTestByProfile(Feet + FVector(0, 0, StandingHalfHeight),
            FQuat::Identity, TEXT("Pawn"), Shape, Query))
        {
            return false;
        }
        OutLocation = Feet + FVector(0, 0, CurrentHalfHeight);
        return true;
    };

    const auto SearchAround = [&](const FVector& Center, double HighestFloorZ)
    {
        if (TryFloor(Center, HighestFloorZ))
        {
            return true;
        }
        for (const float Distance : {Radius + 12.f, Radius * 2.f + 20.f, Radius * 3.f + 28.f})
        {
            for (int32 Direction = 0; Direction < 8; ++Direction)
            {
                double Sin, Cos;
                FMath::SinCos(&Sin, &Cos, Direction * (UE_DOUBLE_PI / 4.0));
                if (TryFloor(Center + FVector(Cos, Sin, 0) * Distance, HighestFloorZ))
                {
                    return true;
                }
            }
        }
        return false;
    };

    const FVector PelvisLocation = GetMesh()->GetSocketLocation(Pelvis);
    return SearchAround(PelvisLocation, PelvisLocation.Z + 24.0) ||
        SearchAround(LastStandingLocation, LastStandingLocation.Z - CurrentHalfHeight + 36.0) ||
        (LastGroundedLocation.IsSet() && SearchAround(LastGroundedLocation.GetValue(), LastGroundedLocation->Z - CurrentHalfHeight + 36.0));
}

void AHouseHider::OnRep_Ragdoll()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (GetWorld())
    {
        LocalRagdollCooldownUntil = GetWorld()->GetTimeSeconds() + (bRagdoll ? 0.45 : 0.25);
    }
    if (bRagdoll)
    {
        RagdollWobbleUntil = GetWorld()->GetTimeSeconds() + 1.1;
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BodyMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
        BodyMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
        BodyMesh->SetLinearDamping(0.45f);
        BodyMesh->SetAngularDamping(0.85f);
        BodyMesh->SetSimulatePhysics(true);
        BodyMesh->SetUseCCD(true, Pelvis);
        BodyMesh->WakeAllRigidBodies();
        BodyMesh->SetAllPhysicsLinearVelocity(RagdollImpulse);
        BodyMesh->AddAngularImpulseInDegrees(FVector(
            FMath::FRandRange(-240.f, 240.f),
            FMath::FRandRange(220.f, 360.f),
            FMath::FRandRange(-200.f, 200.f)), Pelvis, true);
        bApplyRagdoll = true;
        return;
    }

    if (bApplyRagdoll)
    {
        BodyMesh->SetSimulatePhysics(false);
        BodyMesh->SetCollisionProfileName(TEXT("CharacterMesh"));
        const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh();
        if (Detention != EHouseDetention::Carried && Detention != EHouseDetention::Caged)
        {
            SetActorLocation(RagdollAnchor, false, nullptr, ETeleportType::TeleportPhysics);
        }
        BodyMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        BodyMesh->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
        OnRep_Detention();
        bApplyRagdoll = false;
        if (Detention != EHouseDetention::Carried && Detention != EHouseDetention::Caged && GetNetMode() != NM_DedicatedServer && GetUpAnim)
        {
            StopEmoteSlot();
            if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
            {
                AnimInst->PlaySlotAnimationAsDynamicMontage(GetUpAnim, TEXT("DefaultSlot"), 0.08f, 0.28f, 2.55f, 1);
            }
        }
    }
}

void AHouseHider::UpdateRagdoll(float DeltaSeconds)
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    const FVector PelvisLocation = BodyMesh->GetSocketLocation(Pelvis);
    if (HasAuthority())
    {
        RagdollAnchor = PelvisLocation;
    }
    else
    {
        const FVector Error = FVector(RagdollAnchor) - PelvisLocation;
        if (Error.SizeSquared() > FMath::Square(18.0))
        {
            const FVector Vel = BodyMesh->GetPhysicsLinearVelocity(Pelvis);
            BodyMesh->AddForce((Error * 45.f - Vel * 4.5f).GetClampedToMaxSize(9000.f), Pelvis, true);
        }
    }
    if (!GetActorLocation().Equals(RagdollAnchor, 1.0))
    {
        SetActorLocation(RagdollAnchor, false, nullptr, ETeleportType::TeleportPhysics);
    }
    const double Time = GetWorld()->GetTimeSeconds();
    if (Time < RagdollWobbleUntil && GetNetMode() != NM_DedicatedServer && BodyMesh->IsSimulatingPhysics(Pelvis))
    {
        const float WobbleStrength = Detention == EHouseDetention::Downed ? 3600.f : 1100.f;
        const FVector Torque(
            FMath::Sin(Time * (Detention == EHouseDetention::Downed ? 8.2 : 2.6)) * WobbleStrength,
            FMath::Cos(Time * (Detention == EHouseDetention::Downed ? 6.9 : 2.1)) * WobbleStrength,
            0.f);
        BodyMesh->AddTorqueInRadians(Torque, Pelvis, true);
    }
}

void AHouseHider::Landed(const FHitResult& Hit)
{
    if (HasAuthority())
    {
        bHardLandingPending = GetVelocity().Z < -780.f || (GetVelocity().Size2D() > 440.f && Hit.ImpactNormal.Z < 0.8);
    }
    Super::Landed(Hit);
}

void AHouseHider::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
    Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
    if (!HasAuthority())
    {
        return;
    }

    const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
    if (!bGrounded && ActiveDodgeRollMontage)
    {
        MulticastStopDodgeRoll();
    }
    if (PrevMovementMode != MOVE_Falling)
    {
        return;
    }

    const bool bHardLanding = bHardLandingPending;
    bHardLandingPending = false;
    const bool bBufferedRoll = BufferedDodgeTime >= 0.0 && GetWorld()->GetTimeSeconds() - BufferedDodgeTime <= DodgeBufferSeconds;
    BufferedDodgeTime = -1.0;
    if (!bGrounded || Detention != EHouseDetention::Free || !AllowsMovementInput() || (bBufferedRoll && StartDodgeRoll()))
    {
        return;
    }
    if (bHardLanding)
    {
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]
        {
            if (Detention == EHouseDetention::Free && AllowsMovementInput())
            {
                SetRagdoll(true);
            }
        }));
    }
}

void AHouseHider::JumpPressed(const FInputActionValue& Value)
{
    if (Detention != EHouseDetention::Free || !AllowsMovementInput())
    {
        return;
    }
    FHitResult Wall;
    FVector Floor;
    if (FindMantle(Wall, Floor))
    {
        ServerTryMantle();
        return;
    }
    Super::JumpPressed(Value);
}

bool AHouseHider::CanJumpInternal_Implementation() const
{
    return Detention == EHouseDetention::Free && !bIsCrouched && Super::CanJumpInternal_Implementation();
}

bool AHouseHider::FindMantle(FHitResult& Wall, FVector& Floor) const
{
    if (Detention != EHouseDetention::Free || bIsCrouched || !MantleMontage || !GetCharacterMovement()->IsMovingOnGround())
    {
        return false;
    }
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const FVector Up(0, 0, 1);
    const FVector Forward = GetActorForwardVector();
    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const double Radius = Capsule->GetScaledCapsuleRadius();
    const FVector Feet = GetActorLocation() - Up * HalfHeight;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMantle), false, this);
    if (!GetWorld()->LineTraceSingleByChannel(Wall, Feet + Up * 35, Feet + Up * 35 + Forward * 135,
        ECC_Visibility, Query) || FMath::Abs(Wall.ImpactNormal.Z) > 0.28 ||
        !Wall.GetActor() || !Wall.GetActor()->ActorHasTag(TEXT("MantleSurface")))
    {
        return false;
    }

    const FVector Edge = Wall.ImpactPoint + Forward * (Radius + 24);
    FHitResult Top;
    if (!GetWorld()->LineTraceSingleByChannel(Top, FVector(Edge.X, Edge.Y, Feet.Z + 170),
        FVector(Edge.X, Edge.Y, Feet.Z + 38), ECC_Visibility, Query) ||
        Top.ImpactNormal.Z < 0.8 || Top.GetComponent() != Wall.GetComponent())
    {
        return false;
    }

    Floor = Top.ImpactPoint + Up * 3;
    return !GetWorld()->OverlapBlockingTestByProfile(Floor + Up * HalfHeight, FQuat::Identity, TEXT("Pawn"),
        FCollisionShape::MakeCapsule(Radius, HalfHeight), Query);
}

void AHouseHider::ServerTryMantle_Implementation()
{
    FHitResult Wall;
    FVector Floor;
    if (AllowsMovementInput() && FindMantle(Wall, Floor))
    {
        MulticastMantle(Floor, GetActorRotation(), Wall.GetComponent());
    }
}

void AHouseHider::MulticastMantle_Implementation(FVector_NetQuantize Floor, FRotator Facing, UPrimitiveComponent* Obstacle)
{
    if (!MantleMontage)
    {
        return;
    }
    bMantling = true;
    MantleFloor = Floor;
    MantleObstacle = Obstacle;
    MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(MantleTarget, Floor, Facing);
    if (Obstacle)
    {
        GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, true);
    }
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(MOVE_Flying);
    const float Duration = PlayAnimMontage(MantleMontage, 1.15f) / 1.15f;
    GetWorldTimerManager().SetTimer(MantleTimer, this, &ThisClass::FinishMantle, FMath::Max(Duration, 0.2f));
}

void AHouseHider::FinishMantle()
{
    UPrimitiveComponent* Obstacle = MantleObstacle.Get();
    if (Obstacle)
    {
        GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, false);
    }
    MantleObstacle.Reset();
    MotionWarping->RemoveWarpTarget(MantleTarget);
    bMantling = false;
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);

    if (HasAuthority() && !bRagdoll)
    {
        const UCapsuleComponent* Capsule = GetCapsuleComponent();
        const FVector Standing = MantleFloor + FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight());
        const FVector Current = GetActorLocation();
        if (FVector::DistSquared(Current, Standing) <= FMath::Square(12.0))
        {
            return;
        }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMantleLanding), false, this);
        if (Obstacle)
        {
            Query.AddIgnoredComponent(Obstacle);
        }
        const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
        const FVector Crossing(Current.X, Current.Y, FMath::Max(Current.Z, Standing.Z));
        if (FVector::DistSquared2D(Current, Standing) < FMath::Square(220.0) && CanStandAt(Standing) &&
            !GetWorld()->SweepTestByProfile(Crossing, Standing, FQuat::Identity, TEXT("Pawn"), Shape, Query))
        {
            GetCharacterMovement()->StopMovementImmediately();
            SetActorLocation(Standing, false, nullptr, ETeleportType::TeleportPhysics);
            ForceNetUpdate();
        }
        else if (FVector::DistSquared(Current, Standing) > FMath::Square(65.0))
        {
            SetRagdoll(true);
        }
    }
}

AHouseSpot* AHouseHider::FindNearbySpot() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }
    AHouseSpot* Best = nullptr;
    double BestDistance = FMath::Square(InteractRange);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseInteract), false, this);
    for (TActorIterator<AHouseSpot> It(World); It; ++It)
    {
        AHouseSpot* Spot = *It;
        if (!IsValid(Spot) || !Spot->CanEnter(*this))
        {
            continue;
        }
        const double Distance = FVector::DistSquared(GetActorLocation(), Spot->GetActorLocation());
        if (Distance >= BestDistance)
        {
            continue;
        }
        FHitResult Hit;
        if (!World->LineTraceSingleByChannel(Hit, GetActorLocation(), Spot->GetActorLocation(), ECC_Visibility, Query) ||
            Hit.GetActor() == Spot)
        {
            Best = Spot;
            BestDistance = Distance;
        }
    }
    return Best;
}

AHouseProp* AHouseHider::FindNearbyProp() const { return FindReachable<AHouseProp>(*this); }

void AHouseHider::Interact()
{
    if (HideSpot)
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController()))
        {
            PC->RequestHideInteract(HideSpot.Get());
        }
        else
        {
            ServerInteract(HideSpot.Get());
        }
        return;
    }
    if (CanSolveCage())
    {
        if (AHouseCage* Cage = AHouseCage::FindReachable(*this); Cage && Cage->HasPrisoner())
        {
            if (AHouseController* PC = Cast<AHouseController>(GetController()))
            {
                PC->RequestStartRescue();
            }
            return;
        }
    }
    AHouseSpot* NearbySpot = FindNearbySpot();
    if (AHouseController* PC = Cast<AHouseController>(GetController()))
    {
        PC->RequestHideInteract(NearbySpot);
    }
    else
    {
        ServerInteract(NearbySpot);
    }
}

void AHouseHider::ServerInteract_Implementation(AHouseSpot* Spot)
{
    HandleHideInteractRequest(Spot);
}

void AHouseHider::HandleHideInteractRequest(AHouseSpot* Spot)
{
    if (!HasAuthority() || !IsInPlay() || Detention != EHouseDetention::Free || bRagdoll || bMantling || ActiveDodgeRollMontage)
    {
        return;
    }

    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();

    if (HideSpot)
    {
        if (HideMotion.Phase == EHouseHidePhase::Exiting)
        {
            return;
        }
        FVector Exit;
        if (!FindHidingExit(*HideSpot, Exit, false) && !FindHidingExit(*HideSpot, Exit, true))
        {
            return;
        }
        GetWorldTimerManager().ClearTimer(HideEnterTimer);

        FVector CurrentFrom = GetActorLocation();
        if (HideMotion.Phase == EHouseHidePhase::Entering && HideMotion.Duration > 0.f)
        {
            const float Alpha = FMath::Clamp(static_cast<float>((Now - HideMotion.StartedAt) / HideMotion.Duration), 0.f, 1.f);
            CurrentFrom = FMath::Lerp(FVector(HideMotion.FromLocation), FVector(HideMotion.ToLocation), FMath::SmoothStep(0.f, 1.f, Alpha));
        }

        PendingExitLocation = Exit;
        PendingExitSpot = HideSpot;
        HideSpot->BeginExit(*this);
        ClearDust();
        ContinuousHideSeconds = 0.f;
        SetVoiceSpace(EHouseVoice::Open);

        HideMotion.Phase = EHouseHidePhase::Exiting;
        HideMotion.FromLocation = CurrentFrom;
        HideMotion.ToLocation = Exit;
        HideMotion.FromYaw = GetActorRotation().Yaw;
        HideMotion.ToYaw = HideSpot->GetOutwardDirection().Rotation().Yaw;
        HideMotion.StartedAt = Now;
        HideMotion.Duration = HouseHidingTiming::ExitDuration;
        OnRep_HideMotion();
        ForceNetUpdate();

        GetWorldTimerManager().SetTimer(HideExitTimer, this, &ThisClass::CompleteHideExit,
            HouseHidingTiming::ExitDuration, false);
        return;
    }

    if (AHouseCage* Cage = AHouseCage::FindReachable(*this); CanSolveCage() && Cage && Cage->HasPrisoner())
    {
        Cage->StartPuzzle(*this);
        return;
    }
    if (!IsValid(Spot) || Spot != FindNearbySpot() || !Spot->CanEnter(*this))
    {
        return;
    }
    if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
    {
        ActiveCage->CancelPuzzle(this);
    }
    if (bIsCrouched)
    {
        UnCrouch();
        GetCharacterMovement()->bWantsToCrouch = false;
        GetCharacterMovement()->UnCrouch(false);
    }

    if (!Spot->BeginEnter(*this))
    {
        return;
    }
    const FVector FromLoc = GetActorLocation();
    const float FromYaw = GetActorRotation().Yaw;
    const FVector ToLoc = Spot->GetHiddenPoseLocation();
    const float ToYaw = Spot->GetHiddenPoseRotation().Yaw;

    HideSpot = Spot;
    PendingExitLocation = FVector::ZeroVector;
    PendingExitSpot.Reset();
    ContinuousHideSeconds = 0.f;
    NextRestlessTellAt = HouseHidingTiming::RestlessStartSeconds;

    HideMotion.Phase = EHouseHidePhase::Entering;
    HideMotion.FromLocation = FromLoc;
    HideMotion.ToLocation = ToLoc;
    HideMotion.FromYaw = FromYaw;
    HideMotion.ToYaw = ToYaw;
    HideMotion.StartedAt = Now;
    HideMotion.Duration = HouseHidingTiming::EnterDuration;

    SetActorLocationAndRotation(ToLoc, FRotator(0.f, ToYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
    OnRep_Hiding();
    OnRep_HideMotion();
    ForceNetUpdate();

    GetWorldTimerManager().SetTimer(HideEnterTimer, this, &ThisClass::CompleteHideEnter,
        HouseHidingTiming::EnterDuration, false);
}

void AHouseHider::CompleteHideEnter()
{
    if (!HasAuthority() || !HideSpot || HideMotion.Phase != EHouseHidePhase::Entering)
    {
        return;
    }
    if (Detention != EHouseDetention::Free || bRagdoll)
    {
        HideSpot->ClearOccupantImmediate(this);
        HideSpot = nullptr;
        HideMotion = FHouseHideMotion();
        OnRep_Hiding();
        OnRep_HideMotion();
        ForceNetUpdate();
        return;
    }
    HideMotion.Phase = EHouseHidePhase::Hidden;
    SetVoiceSpace(HideSpot->Voice);
    HideSpot->FinishEnter(this);
    OnRep_HideMotion();
    ForceNetUpdate();
}

void AHouseHider::CompleteHideExit()
{
    if (!HasAuthority() || HideMotion.Phase != EHouseHidePhase::Exiting)
    {
        return;
    }
    AHouseSpot* ExitingSpot = PendingExitSpot.Get() ? PendingExitSpot.Get() : HideSpot.Get();
    const FVector OutDir = ExitingSpot ? ExitingSpot->GetOutwardDirection() : GetActorForwardVector().GetSafeNormal2D();
    const FVector FinalExit = PendingExitLocation.IsNearlyZero() && ExitingSpot ? ExitingSpot->GetExitLocation() : PendingExitLocation;

    if (ExitingSpot)
    {
        ExitingSpot->FinishExit(this);
    }
    HideSpot = nullptr;
    PendingExitSpot.Reset();
    PendingExitLocation = FVector::ZeroVector;
    HideMotion = FHouseHideMotion();

    SetActorLocationAndRotation(FinalExit, OutDir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
    if (USkeletalMeshComponent* BodyMesh = GetMesh())
    {
        const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh();
        BodyMesh->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
    }
    OnRep_Hiding();
    OnRep_HideMotion();
    LaunchCharacter(OutDir * 145.f + FVector(0.f, 0.f, 95.f), true, false);
    ForceNetUpdate();
}

void AHouseHider::OnRep_Hiding()
{
    if (Detention != EHouseDetention::Free || bRagdoll)
    {
        return;
    }
    const bool bInsideSpot = HideSpot != nullptr;
    GetCapsuleComponent()->SetCollisionEnabled(bInsideSpot ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (bInsideSpot)
    {
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
        StopEmoteSlot();
    }
    else
    {
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    SyncHiddenVisibility();
}

void AHouseHider::OnRep_HideMotion()
{
    SyncHiddenVisibility();
    if (GetNetMode() == NM_DedicatedServer || !GetMesh())
    {
        return;
    }
    if (HideMotion.Phase == EHouseHidePhase::None)
    {
        if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance(); AnimInst && HidePoseMontage)
        {
            AnimInst->Montage_Stop(0.14f, HidePoseMontage);
            HidePoseMontage = nullptr;
        }
        if (!bRagdoll)
        {
            const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh();
            GetMesh()->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
        }
        return;
    }
    UpdateHideAnimation();
}

void AHouseHider::SyncHiddenVisibility()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!HideSpot)
    {
        SetBodyVisible(true);
        return;
    }
    const bool bShow = HideMotion.Phase == EHouseHidePhase::Entering ||
        HideMotion.Phase == EHouseHidePhase::Exiting ||
        HideSpot->IsDoorVisuallyOpen();
    SetBodyVisible(bShow);
}

void AHouseHider::UpdateHideAnimation()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    if (!BodyMesh || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    SyncHiddenVisibility();

    const FTransform Rest = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform();
    UAnimInstance* AnimInst = BodyMesh->GetAnimInstance();
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);

    if (HideMotion.Phase == EHouseHidePhase::Entering)
    {
        const float Fraction = HideMotion.Duration > 0.f
            ? FMath::Clamp(static_cast<float>((Now - HideMotion.StartedAt) / HideMotion.Duration), 0.f, 1.f)
            : 1.f;
        const float Smooth = FMath::SmoothStep(0.f, 1.f, Fraction);
        const FVector WorldPos = FMath::Lerp(FVector(HideMotion.FromLocation), FVector(HideMotion.ToLocation), Smooth)
            + FVector(0.0, 0.0, FMath::Sin(PI * Smooth) * 14.0);
        const float YawDelta = static_cast<float>(FMath::FindDeltaAngleDegrees(HideMotion.FromYaw, HideMotion.ToYaw)) * (1.f - Smooth);
        const FVector Offset = GetActorTransform().InverseTransformVector(WorldPos - GetActorLocation());
        FRotator Rot = Rest.Rotator();
        Rot.Yaw -= YawDelta;
        Rot.Pitch -= 16.f * FMath::Sin(PI * Smooth);
        BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + Offset + FVector(0.f, 0.f, 18.f * Smooth), Rot);

        if (AnimInst && PlayedHidePhase != EHouseHidePhase::Entering && DiveHideAnim && !DiveHideAnim->HasRootMotion())
        {
            PlayedHidePhase = EHouseHidePhase::Entering;
            PlayedHideMotionAt = HideMotion.StartedAt;
            StopEmoteSlot();
            HidePoseMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(DiveHideAnim, TEXT("DefaultSlot"), 0.06f, 0.14f, 1.85f, 1);
        }
        return;
    }

    if (HideMotion.Phase == EHouseHidePhase::Hidden)
    {
        FRotator Rot = Rest.Rotator();
        Rot.Pitch -= 14.f;
        BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + FVector(0.f, 0.f, 22.f), Rot);
        if (AnimInst && CrouchIdle && !CrouchIdle->HasRootMotion() &&
            (!HidePoseMontage || !AnimInst->Montage_IsActive(HidePoseMontage) || PlayedHidePhase != EHouseHidePhase::Hidden))
        {
            PlayedHidePhase = EHouseHidePhase::Hidden;
            HidePoseMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(CrouchIdle, TEXT("DefaultSlot"), 0.12f, 0.14f, 1.f, 1);
            if (HidePoseMontage)
            {
                AnimInst->Montage_SetNextSection(TEXT("Default"), TEXT("Default"), HidePoseMontage);
            }
        }
        return;
    }

    if (HideMotion.Phase == EHouseHidePhase::Exiting)
    {
        const float Fraction = HideMotion.Duration > 0.f
            ? FMath::Clamp(static_cast<float>((Now - HideMotion.StartedAt) / HideMotion.Duration), 0.f, 1.f)
            : 1.f;
        const float Smooth = FMath::SmoothStep(0.f, 1.f, Fraction);
        const FVector WorldPos = FMath::Lerp(FVector(HideMotion.FromLocation), FVector(HideMotion.ToLocation), Smooth)
            + FVector(0.0, 0.0, FMath::Sin(PI * Smooth) * 24.0);
        const FVector Offset = GetActorTransform().InverseTransformVector(WorldPos - GetActorLocation());
        FRotator Rot = Rest.Rotator();
        Rot.Pitch += 10.f * FMath::Sin(PI * Smooth);
        BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + Offset, Rot);

        if (AnimInst && (PlayedHidePhase != EHouseHidePhase::Exiting || PlayedHideMotionAt != HideMotion.StartedAt))
        {
            PlayedHidePhase = EHouseHidePhase::Exiting;
            PlayedHideMotionAt = HideMotion.StartedAt;
            StopEmoteSlot();
            if (RescueHop && !RescueHop->HasRootMotion())
            {
                HidePoseMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(RescueHop, TEXT("DefaultSlot"), 0.06f, 0.14f,
                    RescueHop->GetPlayLength() / HouseHidingTiming::ExitDuration, 1);
            }
        }
        return;
    }

    PlayedHidePhase = EHouseHidePhase::None;
}

void AHouseHider::SetVoiceTransmitting(bool bTalking)
{
    if (HasAuthority() && HideSpot)
    {
        HideSpot->SetOccupantTalking(bTalking);
    }
}

void AHouseHider::UpdateHidingTells(float DeltaSeconds)
{
    if (!HideSpot)
    {
        return;
    }
    ContinuousHideSeconds += DeltaSeconds;
    if (ContinuousHideSeconds >= NextRestlessTellAt)
    {
        NextRestlessTellAt += HouseHidingTiming::RestlessIntervalSeconds;
        HideSpot->NotifyRestlessTell();
    }
    UpdateDust(DeltaSeconds);
}

void AHouseHider::Sabotage()
{
    ServerSabotage(FindNearbyProp());
}

void AHouseHider::ServerSabotage_Implementation(AHouseProp* Prop)
{
    if (GetRoundPhase() == EHousePhase::Chaos && Detention == EHouseDetention::Free && AllowsMovementInput() && !bUsedSabotage &&
        IsValid(Prop) && Prop == FindNearbyProp() &&
        Prop->Sabotage((Prop->GetActorLocation() - GetActorLocation()).GetSafeNormal2D()))
    {
        bUsedSabotage = true;
        MulticastPlayActionAnim(0);
        if (AHousePlayerState* PS = GetPlayerState<AHousePlayerState>())
        {
            ++PS->PropsYeeted;
            PS->ForceNetUpdate();
        }
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            Mode->PostEvent(FString::Printf(TEXT("SOMEBODY JUST YEETED %s!"), *Prop->PropName.ToUpper()), 2.5f);
        }
        ForceNetUpdate();
    }
}

void AHouseHider::UpdateDust(float DeltaSeconds)
{
    if (!HideSpot->bDusty)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    if (SneezeKey)
    {
        if (Now >= SneezeDeadline)
        {
            HideSpot->NotifySneeze(false);
            MulticastSneeze(HideSpot->GetActorLocation());
            if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
            {
                const APlayerState* PS = GetPlayerState();
                const FString PlayerName = (PS && !PS->GetPlayerName().IsEmpty()) ? PS->GetPlayerName().ToUpper() : TEXT("A KID");
                Mode->PostEvent(FString::Printf(TEXT("SOMEONE SNEEZED NEARBY! (%s IN 4K!)"), *PlayerName), 3.0f);
            }
            ClearDust();
        }
        return;
    }

    DustSeconds += DeltaSeconds;
    DustPercent = FMath::Min(100, FMath::FloorToInt(100 * DustSeconds / DustThreshold));
    if (DustPercent == 100)
    {
        SneezeKey = FMath::RandRange(1, 3);
        SneezeDeadline = Now + 1.8;
        ForceNetUpdate();
    }
}

void AHouseHider::ClearDust()
{
    DustSeconds = 0;
    DustPercent = 0;
    SneezeKey = 0;
    SneezeDeadline = 0;
    ForceNetUpdate();
}

void AHouseHider::SneezeF() { if (SneezeKey) { ServerSneezeResponse(1); } }
void AHouseHider::SneezeG() { if (SneezeKey) { ServerSneezeResponse(2); } }
void AHouseHider::SneezeH() { if (SneezeKey) { ServerSneezeResponse(3); } }

void AHouseHider::ServerSneezeResponse_Implementation(uint8 Key)
{
    if (!IsInPlay() || !HideSpot || !SneezeKey)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    if (Key != SneezeKey || Now >= SneezeDeadline)
    {
        HideSpot->NotifySneeze(false);
        MulticastSneeze(HideSpot->GetActorLocation());
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            const APlayerState* PS = GetPlayerState();
            const FString PlayerName = (PS && !PS->GetPlayerName().IsEmpty()) ? PS->GetPlayerName().ToUpper() : TEXT("A KID");
            Mode->PostEvent(FString::Printf(TEXT("SOMEONE SNEEZED NEARBY! (%s IN 4K!)"), *PlayerName), 3.0f);
        }
    }
    else
    {
        HideSpot->NotifySneeze(true);
        MulticastPlayActionAnim(4);
        if (AHousePlayerState* PS = GetPlayerState<AHousePlayerState>())
        {
            ++PS->SneezesSuppressed;
            PS->ForceNetUpdate();
        }
    }
    ClearDust();
}

void AHouseHider::MulticastSneeze_Implementation(FVector_NetQuantize Origin)
{
    SneezeVisibleUntil = GetWorld()->GetTimeSeconds() + 2.0;
    if (!SneezeSound || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!SneezeAttenuation)
    {
        SneezeAttenuation = NewObject<USoundAttenuation>(this);
        SneezeAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        SneezeAttenuation->Attenuation.AttenuationShapeExtents = FVector(250, 0, 0);
        SneezeAttenuation->Attenuation.FalloffDistance = 2300;
    }
    UGameplayStatics::PlaySoundAtLocation(this, SneezeSound, Origin, 1.3f, FMath::FRandRange(0.85f, 1.25f), 0.f, SneezeAttenuation);
}

void AHouseHider::StopEmoteSlot()
{
    if (ActiveEmoteMontage)
    {
        if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
        {
            AnimInst->Montage_Stop(0.18f, ActiveEmoteMontage);
        }
        ActiveEmoteMontage = nullptr;
    }
}

void AHouseHider::Emote1()
{
    if (!IsLocallyControlled()) { return; }
    if (CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(1); }
        return;
    }
    ServerPlayEmote(1);
}
void AHouseHider::Emote2()
{
    if (!IsLocallyControlled()) { return; }
    if (CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(2); }
        return;
    }
    ServerPlayEmote(2);
}
void AHouseHider::Emote3()
{
    if (!IsLocallyControlled()) { return; }
    if (CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(3); }
        return;
    }
    ServerPlayEmote(3);
}
void AHouseHider::Emote4() { if (IsLocallyControlled()) { ServerPlayEmote(4); } }
void AHouseHider::Emote5() { if (IsLocallyControlled()) { ServerPlayEmote(5); } }
void AHouseHider::CancelRescue()
{
    if (IsLocallyControlled() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->CancelRescue(); }
    }
}
void AHouseHider::GamepadRescueNote1() { SubmitGamepadRescue(1); }
void AHouseHider::GamepadRescueNote2() { SubmitGamepadRescue(2); }
void AHouseHider::GamepadRescueNote3() { SubmitGamepadRescue(3); }
void AHouseHider::SubmitGamepadRescue(uint8 Note)
{
    if (IsLocallyControlled() && CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(Note); }
    }
}
void AHouseHider::DodgeRoll() { if (IsLocallyControlled()) { ServerDodgeRoll(); } }

void AHouseHider::ServerPlayEmote_Implementation(uint8 EmoteIndex)
{
    if (Detention != EHouseDetention::Free || !AllowsMovementInput())
    {
        return;
    }
    if (AHouseCage* Cage = AHouseCage::FindActiveFor(*this))
    {
        Cage->SubmitNote(*this, EmoteIndex);
        return;
    }
    const uint8 ResolvedIndex = EmoteIndex == 5 ? static_cast<uint8>(FMath::RandRange(5, 7)) : EmoteIndex;
    MulticastPlayEmote(ResolvedIndex);
}

void AHouseHider::MulticastPlayEmote_Implementation(uint8 EmoteIndex)
{
    if (GetNetMode() == NM_DedicatedServer || bRagdoll || HideSpot || bMantling || ActiveDodgeRollMontage)
    {
        return;
    }
    UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    if (!AnimInst)
    {
        return;
    }

    UAnimSequence* Seq = nullptr;
    int32 LoopCount = 1;
    switch (EmoteIndex)
    {
    case 1: Seq = EmoteAirKiss; break;
    case 2: Seq = EmoteSnack; break;
    case 3: Seq = EmoteKick; break;
    case 4: Seq = EmoteLevitate; break;
    case 5: Seq = PoseDeadLieA; LoopCount = 60; break;
    case 6: Seq = PoseDeadLieB; LoopCount = 60; break;
    case 7: Seq = PoseDeadSit; LoopCount = 60; break;
    default: break;
    }

    if (Seq)
    {
        ActiveEmoteMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.18f, 0.22f, 1.f, LoopCount);
    }
}

void AHouseHider::ServerDodgeRoll_Implementation()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Detention != EHouseDetention::Free || !AllowsMovementInput() || Now < DodgeRollUntil)
    {
        return;
    }
    if (GetCharacterMovement()->IsFalling())
    {
        BufferedDodgeTime = Now;
    }
    else if (GetCharacterMovement()->IsMovingOnGround())
    {
        StartDodgeRoll();
    }
}

bool AHouseHider::StartDodgeRoll()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (bIsCrouched || Now < DodgeRollUntil || !DodgeRollAnim || !DodgeRollAnim->HasRootMotion() || !GetMesh()->GetAnimInstance())
    {
        return false;
    }

    MulticastDodgeRoll();
    if (!ActiveDodgeRollMontage)
    {
        return false;
    }
    DodgeRollUntil = Now + 1.5;
    ForceNetUpdate();
    return true;
}

void AHouseHider::MulticastDodgeRoll_Implementation()
{
    UAnimInstance* AnimInst = GetMesh()->GetAnimInstance();
    if (!AnimInst || !DodgeRollAnim)
    {
        return;
    }
    StopEmoteSlot();
    ActiveDodgeRollMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(DodgeRollAnim, TEXT("DefaultSlot"), 0.08f, 0.18f);
    if (!ActiveDodgeRollMontage)
    {
        return;
    }
    if (GetWorld())
    {
        LocalDodgeRollUntil = GetWorld()->GetTimeSeconds() + 1.5;
    }

    FOnMontageEnded EndDelegate;
    EndDelegate.BindUObject(this, &ThisClass::OnDodgeRollEnded);
    AnimInst->Montage_SetEndDelegate(EndDelegate, ActiveDodgeRollMontage);
    if (DodgeRollSound && GetNetMode() != NM_DedicatedServer)
    {
        UGameplayStatics::PlaySoundAtLocation(this, DodgeRollSound, GetActorLocation(), 0.7f, FMath::FRandRange(0.95f, 1.15f));
    }
}

void AHouseHider::MulticastStopDodgeRoll_Implementation()
{
    if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance(); AnimInst && ActiveDodgeRollMontage)
    {
        AnimInst->Montage_Stop(0.06f, ActiveDodgeRollMontage);
    }
}

void AHouseHider::OnDodgeRollEnded(UAnimMontage* Montage, bool)
{
    if (ActiveDodgeRollMontage == Montage)
    {
        ActiveDodgeRollMontage = nullptr;
    }
}

void AHouseHider::PlayLockPress()
{
    MulticastPlayActionAnim(3);
}

void AHouseHider::MulticastPlayActionAnim_Implementation(uint8 ActionType)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    StopEmoteSlot();
    UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    if (ActionType == 0)
    {
        if (AnimInst && SabotageKickAnim)
        {
            AnimInst->PlaySlotAnimationAsDynamicMontage(SabotageKickAnim, TEXT("DefaultSlot"), 0.1f, 0.2f, 1.3f, 1);
        }
    }
    else if (ActionType == 1)
    {
        if (AnimInst && SpotOpenAnim)
        {
            AnimInst->PlaySlotAnimationAsDynamicMontage(SpotOpenAnim, TEXT("DefaultSlot"), 0.1f, 0.2f, 1.3f, 1);
        }
        if (HideExitSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, HideExitSound, GetActorLocation(), 0.8f);
        }
    }
    else if (ActionType == 2)
    {
        if (HideEnterSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, HideEnterSound, GetActorLocation(), 0.8f);
        }
    }
    else if (ActionType == 3 && AnimInst && LockPressAnim)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(LockPressAnim, TEXT("DefaultSlot"),
            .05f, .1f, LockPressAnim->GetPlayLength() / .38f, 1);
    }
    else if (ActionType == 4 && AnimInst && LockPressAnim)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(LockPressAnim, TEXT("DefaultSlot"),
            .10f, .14f, 1.8f, 1);
    }
}

void AHouseHider::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseHider, bRagdoll);
    DOREPLIFETIME(AHouseHider, Detention);
    DOREPLIFETIME(AHouseHider, KnockdownEndsAt);
    DOREPLIFETIME(AHouseHider, JailbreakGraceEndsAt);
    DOREPLIFETIME(AHouseHider, BabyMotion);
    DOREPLIFETIME(AHouseHider, HideMotion);
    DOREPLIFETIME(AHouseHider, RagdollAnchor);
    DOREPLIFETIME(AHouseHider, RagdollImpulse);
    DOREPLIFETIME(AHouseHider, HideSpot);
    DOREPLIFETIME_CONDITION(AHouseHider, DustPercent, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, SneezeKey, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, SneezeDeadline, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, bUsedSabotage, COND_OwnerOnly);
}
