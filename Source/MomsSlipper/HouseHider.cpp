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
    SetBodySize(0.5f, 520.f);
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(32.f);
    GetCharacterMovement()->MaxWalkSpeedCrouched = 190.f;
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
    const bool bMoving = GetVelocity().SizeSquared2D() > FMath::Square(15.f);
    if (CrouchPose && (!bShowCrouch || bMoving != bCrouchWalking))
    {
        Anim->Montage_Stop(.14f, CrouchPose);
        CrouchPose = nullptr;
    }
    if (bShowCrouch && !Anim->GetCurrentActiveMontage())
    {
        UAnimSequence* Sequence = bMoving ? CrouchWalk.Get() : CrouchIdle.Get();
        if (Sequence && !Sequence->HasRootMotion())
        {
            bCrouchWalking = bMoving;
            CrouchPose = Anim->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), .15f, .14f);
            if (CrouchPose)
            {
                Anim->Montage_SetNextSection(TEXT("Default"), TEXT("Default"), CrouchPose);
            }
        }
    }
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
            State->GetServerWorldTimeSeconds() >= BabyMotion.StartedAt + HousePlaypenTiming::Place;
    }
    return Detention == EHouseDetention::Free;
}

bool AHouseHider::CanSolveCage() const
{
    return GetRoundPhase() == EHousePhase::Hunt && Detention == EHouseDetention::Free && AllowsMovementInput();
}

bool AHouseHider::CanStandAt(const FVector& Location) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseKidPlacement), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    return !GetWorld()->OverlapBlockingTestByProfile(Location, FQuat::Identity, TEXT("Pawn"), Shape, Query);
}

void AHouseHider::SetDetention(EHouseDetention NewState)
{
    Detention = NewState;
    if (NewState == EHouseDetention::Downed || NewState == EHouseDetention::Carried)
    {
        UnCrouch();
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
    const AHouseHider* Defaults = GetClass()->GetDefaultObject<AHouseHider>();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->MaxWalkSpeed = Detention == EHouseDetention::Caged ? 235.f : Defaults->GetCharacterMovement()->MaxWalkSpeed;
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

bool AHouseHider::KnockDown()
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || Detention != EHouseDetention::Free)
    {
        return false;
    }
    if (HideSpot)
    {
        const FVector Exit = HideSpot->GetExitLocation();
        HideSpot->SetOccupant(nullptr);
        HideSpot = nullptr;
        SetVoiceSpace(EHouseVoice::Open);
        ClearDust();
        SetActorLocation(Exit, false, nullptr, ETeleportType::TeleportPhysics);
        GetMesh()->SetRelativeTransform(GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform());
    }
    MulticastStopDodgeRoll();
    BufferedDodgeTime = -1.0;
    StopEmoteSlot();
    if (!bRagdoll)
    {
        LastStandingLocation = GetActorLocation();
        SetRagdoll(true);
    }
    KnockdownEndsAt = GetWorld()->GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds() +
        HousePlaypenTiming::Knockdown;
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
    SetActorRelativeLocation({86, 18, 22}, false, nullptr, ETeleportType::TeleportPhysics);
    SetActorRelativeRotation({0, 55, 0});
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
    // Lift outside the front rail. Begin the horizontal pass at full clearance.
    RailClearance.X = FMath::Max(RailClearance.X, 195.0);
    RailClearance.Z = FMath::Max(RailClearance.Z, 235.0);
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

bool AHouseHider::LeaveCage(const FVector& WorldFloor)
{
    const FVector Center = WorldFloor + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2);
    if (!HasAuthority() || Detention != EHouseDetention::Caged || !CanStandAt(Center))
    {
        return false;
    }
    const FVector From = GetBabyVisualCenter();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
    QueueBabyMotion(EHouseBabyMotion::Rescue, From);
    SetDetention(EHouseDetention::Free);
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
    BabyMotion.StartedAt = State->GetServerWorldTimeSeconds();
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
        const AHouseSeeker* Mom = Cast<AHouseSeeker>(GetAttachParentActor());
        const USkeletalMeshComponent* Body = Mom ? Mom->GetVisibleBody() : nullptr;
        if (Body)
        {
            const FName Left = Mom->HasRetargetedBody() ? FName(TEXT("LeftHand")) : FName(TEXT("hand_l"));
            const FName Right = Mom->HasRetargetedBody() ? FName(TEXT("RightHand")) : FName(TEXT("hand_r"));
            if (Body->DoesSocketExist(Left) && Body->DoesSocketExist(Right))
            {
                const FVector Hands = (Body->GetSocketLocation(Left) + Body->GetSocketLocation(Right)) * .5;
                const FVector Cradle = Hands + Mom->GetActorForwardVector() * 15 + FVector(0, 0, 11);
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
        SetBodyVisible(!HideSpot || HideAnimTimer > 0.f);
        return;
    }
    if (AppliedSkinIndex != SkinIdx || SkinCosmetics.IsEmpty())
    {
        AppliedSkinIndex = SkinIdx;
        HouseSkins::ApplyKidSkin(GetMesh(), SkinIdx, SkinSolidMaterial, SkinCosmetics);
        SetBodyVisible(!HideSpot || HideAnimTimer > 0.f);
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
        Part->SetVisibility(bVisible);
    }
}

void AHouseHider::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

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
    if (HideAnimTimer > 0.f && GetMesh() && GetNetMode() != NM_DedicatedServer)
    {
        HideAnimTimer = FMath::Max(0.f, HideAnimTimer - DeltaSeconds);
        const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh();
        const FVector DefaultLoc = DefaultMesh->GetRelativeLocation();
        const FVector DefaultScale = DefaultMesh->GetRelativeScale3D();
        const float Progress = 1.f - HideAnimTimer / FMath::Max(0.01f, HideAnimDuration);

        if (bHideAnimEntering)
        {
            const FVector TargetLoc = FMath::Lerp(HideAnimStartOffset, DefaultLoc + FVector(0.f, 0.f, 20.f), FMath::SmoothStep(0.f, 1.f, Progress));
            const float Squeeze = FMath::Lerp(1.0f, 0.28f, Progress * Progress);
            GetMesh()->SetRelativeLocation(TargetLoc);
            GetMesh()->SetRelativeScale3D(DefaultScale * Squeeze);
            if (HideAnimTimer <= 0.f)
            {
                GetMesh()->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
                SetBodyVisible(false);
            }
        }
        else
        {
            const float PopScale = Progress < 0.65f
                ? FMath::Lerp(0.40f, 1.14f, Progress / 0.65f)
                : FMath::Lerp(1.14f, 1.0f, (Progress - 0.65f) / 0.35f);
            GetMesh()->SetRelativeScale3D(DefaultScale * PopScale);
            if (HideAnimTimer <= 0.f)
            {
                GetMesh()->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
            }
        }
    }
    if (HasAuthority() && HideSpot && IsInPlay())
    {
        UpdateDust(DeltaSeconds);
    }
    UpdatePlaypenAnimation();
    UpdateCrouchAnimation();
}

void AHouseHider::EndPlay(EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(KnockdownTimer);
    if (HasAuthority())
    {
        if (AHouseSeeker* Mom = Carrier.Get())
        {
            Mom->ClearCarriedKid(*this);
        }
    }
    if (HasAuthority() && HideSpot && HideSpot->GetOccupant() == this)
    {
        HideSpot->SetOccupant(nullptr);
    }
    Super::EndPlay(Reason);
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

void AHouseHider::SetRagdoll(bool bEnabled)
{
    UCapsuleComponent* Capsule = GetCapsuleComponent();
    if (bEnabled)
    {
        if (!GetMesh()->GetPhysicsAsset())
        {
            return;
        }
        LastStandingLocation = GetActorLocation();
        RagdollAnchor = LastStandingLocation;
        RagdollImpulse = GetVelocity() + GetActorForwardVector() * 145 + FVector(0, 0, 150);
        RagdollUntil = GetWorld()->GetTimeSeconds() + 0.45;
    }
    else
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseStand), false, this);
        const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
        const FVector PelvisLocation = GetMesh()->GetSocketLocation(Pelvis);
        FHitResult Ground;
        const FVector Up(0, 0, 1);
        FVector StandLocation = LastStandingLocation;
        if (GetWorld()->LineTraceSingleByChannel(Ground, PelvisLocation + 35 * Up, PelvisLocation - 135 * Up, ECC_Visibility, Query) &&
            Ground.ImpactNormal.Z >= 0.65)
        {
            StandLocation = Ground.ImpactPoint + Up * (Capsule->GetScaledCapsuleHalfHeight() + 4);
        }

        if (GetWorld()->OverlapBlockingTestByProfile(StandLocation, FQuat::Identity, TEXT("Pawn"), Shape, Query))
        {
            StandLocation = LastStandingLocation;
            if (GetWorld()->OverlapBlockingTestByProfile(StandLocation, FQuat::Identity, TEXT("Pawn"), Shape, Query))
            {
                return;
            }
        }

        RagdollAnchor = StandLocation;
        SetActorLocation(StandLocation, false, nullptr, ETeleportType::TeleportPhysics);
        RagdollUntil = GetWorld()->GetTimeSeconds() + 0.25;
    }

    bRagdoll = bEnabled;
    OnRep_Ragdoll();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Ragdoll()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (bRagdoll)
    {
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BodyMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
        BodyMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
        BodyMesh->SetLinearDamping(0.45f);
        BodyMesh->SetAngularDamping(0.85f);
        BodyMesh->SetSimulatePhysics(true);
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
    SetActorLocation(RagdollAnchor, false, nullptr, ETeleportType::TeleportPhysics);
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
    if (Detention != EHouseDetention::Free || !MantleMontage || !GetCharacterMovement()->IsMovingOnGround())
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
    if (UPrimitiveComponent* Obstacle = MantleObstacle.Get())
    {
        GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, false);
    }
    MantleObstacle.Reset();
    MotionWarping->RemoveWarpTarget(MantleTarget);
    bMantling = false;
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);

    if (HasAuthority() && !bRagdoll)
    {
        const FVector Standing = MantleFloor + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        if (FVector::DistSquared(GetActorLocation(), Standing) > FMath::Square(65.0))
        {
            SetRagdoll(true);
        }
    }
}

AHouseSpot* AHouseHider::FindNearbySpot() const { return FindReachable<AHouseSpot>(*this); }
AHouseProp* AHouseHider::FindNearbyProp() const { return FindReachable<AHouseProp>(*this); }

void AHouseHider::Interact()
{
    ServerInteract(HideSpot ? HideSpot.Get() : FindNearbySpot());
}

void AHouseHider::ServerInteract_Implementation(AHouseSpot* Spot)
{
    if (!IsInPlay() || Detention != EHouseDetention::Free || bRagdoll || bMantling || ActiveDodgeRollMontage)
    {
        return;
    }

    if (HideSpot)
    {
        const FVector Exit = HideSpot->GetExitLocation();
        const UCapsuleComponent* Capsule = GetCapsuleComponent();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseExit), false, this);
        if (GetWorld()->OverlapBlockingTestByProfile(Exit, FQuat::Identity, TEXT("Pawn"),
            FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()), Query))
        {
            return;
        }
        SetActorLocation(Exit, false, nullptr, ETeleportType::TeleportPhysics);
        AHouseSpot* OldSpot = HideSpot;
        OldSpot->SetOccupant(nullptr);
        HideSpot = nullptr;
        SetVoiceSpace(EHouseVoice::Open);
        ClearDust();
        OldSpot->TriggerShake(0.95f, 0.5f);
        MulticastPlayActionAnim(1);
        OnRep_Hiding();
        LaunchCharacter((Exit - OldSpot->GetActorLocation()).GetSafeNormal2D() * 220.f + FVector(0.f, 0.f, 130.f), true, false);
        ForceNetUpdate();
        return;
    }
    else
    {
        if (AHouseCage* Cage = AHouseCage::FindReachable(*this); Cage && Cage->StartPuzzle(*this))
        {
            return;
        }
        if (!IsValid(Spot) || Spot != FindNearbySpot() || Spot->GetOccupant())
        {
            return;
        }
        HideSpot = Spot;
        Spot->SetOccupant(this);
        SetActorLocation(Spot->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
        SetVoiceSpace(Spot->Voice);
        Spot->TriggerShake(1.0f, 0.55f);
        MulticastPlayActionAnim(2);
    }
    OnRep_Hiding();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Hiding()
{
    if (Detention != EHouseDetention::Free || bRagdoll)
    {
        return;
    }
    const bool bInsideSpot = HideSpot != nullptr;
    const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh();
    GetCapsuleComponent()->SetCollisionEnabled(bInsideSpot ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (bInsideSpot)
    {
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
        if (GetNetMode() == NM_DedicatedServer)
        {
            SetBodyVisible(false);
        }
        else
        {
            StopEmoteSlot();
            bHideAnimEntering = true;
            HideAnimDuration = 0.26f;
            HideAnimTimer = 0.26f;
            const FVector OutDirWorld = HideSpot
                ? (HideSpot->GetExitLocation() - HideSpot->GetActorLocation()).GetSafeNormal2D()
                : -GetActorForwardVector().GetSafeNormal2D();
            const FVector LocalPullDir = GetActorTransform().InverseTransformVectorNoScale(OutDirWorld);
            HideAnimStartOffset = DefaultMesh->GetRelativeLocation() + LocalPullDir * 95.f;
            SetBodyVisible(true);
            GetMesh()->SetRelativeLocation(HideAnimStartOffset);
            if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance(); AnimInst && DiveHideAnim)
            {
                AnimInst->PlaySlotAnimationAsDynamicMontage(DiveHideAnim, TEXT("DefaultSlot"), 0.06f, 0.15f, 2.2f, 1);
            }
        }
    }
    else
    {
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        SetBodyVisible(true);
        if (GetNetMode() != NM_DedicatedServer)
        {
            bHideAnimEntering = false;
            HideAnimDuration = 0.22f;
            HideAnimTimer = 0.22f;
        }
    }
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
    const double Now = GetWorld()->GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds();
    if (SneezeKey)
    {
        if (Now >= SneezeDeadline)
        {
            HideSpot->TriggerShake(1.35f, 0.7f);
            MulticastSneeze(HideSpot->GetActorLocation());
            if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
            {
                const APlayerState* PS = GetPlayerState();
                const FString PlayerName = (PS && !PS->GetPlayerName().IsEmpty()) ? PS->GetPlayerName().ToUpper() : TEXT("A KID");
                Mode->PostEvent(FString::Printf(TEXT("%s JUST SNEEZED IN 4K!"), *PlayerName), 3.0f);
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
    if (Key != SneezeKey || GetWorld()->GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds() >= SneezeDeadline)
    {
        HideSpot->TriggerShake(1.35f, 0.7f);
        MulticastSneeze(HideSpot->GetActorLocation());
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            const APlayerState* PS = GetPlayerState();
            const FString PlayerName = (PS && !PS->GetPlayerName().IsEmpty()) ? PS->GetPlayerName().ToUpper() : TEXT("A KID");
            Mode->PostEvent(FString::Printf(TEXT("%s JUST SNEEZED IN 4K!"), *PlayerName), 3.0f);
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

void AHouseHider::Emote1() { if (IsLocallyControlled()) { ServerPlayEmote(1); } }
void AHouseHider::Emote2() { if (IsLocallyControlled()) { ServerPlayEmote(2); } }
void AHouseHider::Emote3() { if (IsLocallyControlled()) { ServerPlayEmote(3); } }
void AHouseHider::Emote4() { if (IsLocallyControlled()) { ServerPlayEmote(4); } }
void AHouseHider::Emote5() { if (IsLocallyControlled()) { ServerPlayEmote(5); } }
void AHouseHider::DodgeRoll() { if (IsLocallyControlled()) { ServerDodgeRoll(); } }

void AHouseHider::ServerPlayEmote_Implementation(uint8 EmoteIndex)
{
    if (Detention != EHouseDetention::Free || !AllowsMovementInput())
    {
        return;
    }
    if (AHouseCage* Cage = AHouseCage::FindReachable(*this); Cage && Cage->SubmitNote(*this, EmoteIndex))
    {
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
    ActiveDodgeRollMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(DodgeRollAnim, TEXT("DefaultSlot"), 0.08f, 0.14f);
    if (!ActiveDodgeRollMontage)
    {
        return;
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
}

void AHouseHider::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseHider, bRagdoll);
    DOREPLIFETIME(AHouseHider, Detention);
    DOREPLIFETIME(AHouseHider, KnockdownEndsAt);
    DOREPLIFETIME(AHouseHider, BabyMotion);
    DOREPLIFETIME(AHouseHider, RagdollAnchor);
    DOREPLIFETIME(AHouseHider, RagdollImpulse);
    DOREPLIFETIME(AHouseHider, HideSpot);
    DOREPLIFETIME_CONDITION(AHouseHider, DustPercent, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, SneezeKey, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, SneezeDeadline, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, bUsedSabotage, COND_OwnerOnly);
}
