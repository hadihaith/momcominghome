#include "HouseSeeker.h"
#include "HouseCage.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseSkins.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName SeekerPelvis(TEXT("pelvis"));
}

AHouseSeeker::AHouseSeeker()
{
    SetBodySize(1.76f, 780.f);
    GetCharacterMovement()->SetCrouchedHalfHeight(112.f);
    CrouchedEyeHeight = 72.f;
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    SlipperClass = AHouseSlipper::StaticClass();

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> QuinnAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    if (QuinnAsset.Succeeded())
    {
        GetMesh()->SetSkeletalMeshAsset(QuinnAsset.Object);
    }

    static ConstructorHelpers::FObjectFinder<UAnimSequence> ThrowAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Grappel/AS_Grappel_Throw"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> StunAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Computer/AS_Angry_People_Computer_02"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GetUpAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/UnarmedProne/anim_Prone_To_Stand"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PassOutSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Hit_Generic_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> LiftAsset(TEXT("/Game/FreeSampleAnimationSet/Animations/LiftSet/Mannequin/InPlace/Lightweight/02/R/A_Lift_Light_PickUp_0cm_02_R"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CarryHoldAsset(TEXT("/Game/House/Animation/A_MomCarryUpperBody"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SpotCheckAsset(TEXT("/Game/FreeSampleAnimationSet/Animations/StorageUnitsSet/Mannequin/LockerSingleKnob/Idle/A_LockerSingleKnob_100cm_Open_R"));
    ThrowAnim = ThrowAnimAsset.Object;
    StunRageAnim = StunAnimAsset.Object;
    GetUpAnim = GetUpAnimAsset.Object;
    PassOutSound = PassOutSoundAsset.Object;
    LiftAnim = LiftAsset.Object;
    CarryHoldAnim = CarryHoldAsset.Object;
    SpotCheckAnim = SpotCheckAsset.Object;
}

void AHouseSeeker::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority() && SlipperClass)
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.Instigator = this;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Slipper = GetWorld()->SpawnActor<AHouseSlipper>(SlipperClass, GetActorTransform(), Params);
    }
}

void AHouseSeeker::EndPlay(EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearAllTimersForObject(this);
    if (HasAuthority() && Reason == EEndPlayReason::Destroyed && IsValid(CarriedKid))
    {
        CarriedKid->RecoverFromBonk();
    }
    if (HasAuthority())
    {
        for (TActorIterator<AHouseSpot> It(GetWorld()); It; ++It)
        {
            It->ClearCheckingSeeker(this);
        }
    }
    if (HasAuthority() && IsValid(Slipper))
    {
        Slipper->Destroy();
    }
    Super::EndPlay(Reason);
}

void AHouseSeeker::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bPassedOut)
    {
        USkeletalMeshComponent* BodyMesh = GetMesh();
        const FVector PelvisLocation = BodyMesh->GetSocketLocation(SeekerPelvis);
        if (HasAuthority())
        {
            PassOutAnchor = PelvisLocation;
        }
        else
        {
            const FVector Error = FVector(PassOutAnchor) - PelvisLocation;
            if (Error.SizeSquared() > FMath::Square(18.0))
            {
                const FVector Vel = BodyMesh->GetPhysicsLinearVelocity(SeekerPelvis);
                BodyMesh->AddForce((Error * 42.f - Vel * 4.5f).GetClampedToMaxSize(9000.f), SeekerPelvis, true);
            }
        }
        SetActorLocation(PassOutAnchor, false, nullptr, ETeleportType::TeleportPhysics);
    }
    UpdateCarryAnimation();
}

void AHouseSeeker::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ThisClass::RequestThrow);
    PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ThisClass::InteractWithKid);
}

bool AHouseSeeker::AllowsMovementInput() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    return State && State->Round.Phase == EHousePhase::Hunt && Now >= StunnedUntil && Now >= CheckBusyUntil;
}

bool AHouseSeeker::DetentionCheckAllowed() const
{
    return !bPassedOut && !CarriedKid && (!Slipper || !Slipper->bInFlight) && AllowsMovementInput();
}

void AHouseSeeker::RefreshSkin()
{
    if (GetNetMode() != NM_DedicatedServer && !HasRetargetedBody())
    {
        HouseSkins::ApplyMomSkin(GetMesh(), SkinSolidMaterial, SkinCosmetics);
    }
}

void AHouseSeeker::RequestThrow()
{
    ServerThrow();
}

void AHouseSeeker::ServerThrow_Implementation()
{
    if (AllowsMovementInput() && !CarriedKid && Slipper && !Slipper->bInFlight)
    {
        MulticastPlayThrowAnim();
        Slipper->Throw(ResolveThrow());
    }
}

void AHouseSeeker::InteractWithKid()
{
    if (!CarriedKid && !FindDownedKid())
    {
        if (AHouseSpot* Spot = FindNearbySpot())
        {
            if (AHouseController* PC = Cast<AHouseController>(GetController()))
            {
                PC->RequestMomCheckSpot(Spot);
                return;
            }
        }
    }
    ServerInteractWithKid();
}

void AHouseSeeker::ServerInteractWithKid_Implementation()
{
    HandleCarryInteraction();
}

void AHouseSeeker::HandleCarryInteraction()
{
    if (!HasAuthority() || !AllowsMovementInput() || (Slipper && Slipper->bInFlight))
    {
        return;
    }
    if (CarriedKid)
    {
        if (AHouseCage* Cage = AHouseCage::FindReachable(*this))
        {
            Cage->Deposit(*this);
        }
        return;
    }
    if (AHouseHider* Kid = FindDownedKid())
    {
        const FVector Pickup = Kid->GetActorLocation();
        if (Kid->PickUp(*this))
        {
            CarriedKid = Kid;
            SetCarryGesture(false, Pickup);
        }
        return;
    }
    if (AHouseSpot* Spot = FindNearbySpot())
    {
        HandleCheckSpotRequest(Spot);
    }
}

void AHouseSeeker::HandleCheckSpotRequest(AHouseSpot* Spot)
{
    if (!HasAuthority() || !DetentionCheckAllowed() || !IsValid(Spot) || Spot != FindNearbySpot())
    {
        return;
    }
    Spot->BeginManualCheck(*this);
}

void AHouseSeeker::BeginSpotCheck(const AHouseSpot& Spot, float WindupSeconds)
{
    if (!HasAuthority())
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    CheckBusyUntil = Now + WindupSeconds;
    GetCharacterMovement()->StopMovementImmediately();
    const float FacingYaw = (Spot.GetActorLocation() - GetActorLocation()).Rotation().Yaw;
    MulticastPlayCheckAnim(FacingYaw);
    ForceNetUpdate();
}

void AHouseSeeker::BeginSpotCheckRecovery(float RecoverySeconds)
{
    if (!HasAuthority())
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    CheckBusyUntil = FMath::Max(CheckBusyUntil, Now + RecoverySeconds);
    ForceNetUpdate();
}

AHouseSpot* AHouseSeeker::FindNearbySpot() const
{
    if (!GetWorld())
    {
        return nullptr;
    }
    const FVector Origin = GetActorLocation();
    AHouseSpot* Best = nullptr;
    double BestDistance = FMath::Square(265.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMomSpotCheck), false, this);
    for (TActorIterator<AHouseSpot> It(GetWorld()); It; ++It)
    {
        AHouseSpot* Spot = *It;
        if (!IsValid(Spot) || !Spot->CanManualCheck(*this))
        {
            continue;
        }
        const double Distance = FVector::DistSquared(Origin, Spot->GetActorLocation());
        if (Distance >= BestDistance)
        {
            continue;
        }
        FHitResult Hit;
        const FVector EntranceTarget = Spot->GetExitLocation() + FVector(0, 0, 45.f);
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Origin, EntranceTarget, ECC_Visibility, Query) ||
            Hit.GetActor() == Spot)
        {
            Best = Spot;
            BestDistance = Distance;
        }
    }
    return Best;
}

void AHouseSeeker::AnimateSetDown(const FVector& Seat)
{
    SetCarryGesture(true, Seat);
}

void AHouseSeeker::SetCarryGesture(bool bSetDown, const FVector& Target)
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    CarryGesture.StartedAt = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    CarryGesture.bSetDown = bSetDown;
    CarryGesture.FacingYaw = (Target - GetActorLocation()).Rotation().Yaw;
    ForceNetUpdate();
}

void AHouseSeeker::UpdateCarryAnimation()
{
    UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    if (GetNetMode() == NM_DedicatedServer || !Anim)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const float Duration = CarryGesture.bSetDown ? HousePlaypenTiming::Place : HousePlaypenTiming::Lift;
    const double Elapsed = FMath::Max(0.0, Now - CarryGesture.StartedAt);
    const bool bGesturing = !bPassedOut && CarryGesture.StartedAt >= 0.0 && Elapsed < Duration;
    if ((bGesturing || !CarriedKid || bPassedOut) && CarryHoldMontage)
    {
        Anim->Montage_Stop(.13f, CarryHoldMontage);
        CarryHoldMontage = nullptr;
    }
    if (bGesturing)
    {
        const float MotionFraction = static_cast<float>(Elapsed / Duration);
        if (PlayedCarryGestureAt != CarryGesture.StartedAt && LiftAnim && !LiftAnim->HasRootMotion())
        {
            PlayedCarryGestureAt = CarryGesture.StartedAt;
            const float Length = LiftAnim->GetPlayLength();
            const float Position = Length * (CarryGesture.bSetDown ? 1.f - MotionFraction : MotionFraction);
            const float Rate = Length / Duration * (CarryGesture.bSetDown ? -1.f : 1.f);
            Anim->PlaySlotAnimationAsDynamicMontage(LiftAnim, TEXT("DefaultSlot"), .10f, .14f, Rate, 1,
                -1.f, FMath::Clamp(Position, 0.f, Length - UE_KINDA_SMALL_NUMBER));
        }
        FRotator MeshRotation = GetMesh()->GetRelativeRotation();
        const float FaceWeight = FMath::Sin(PI * MotionFraction);
        MeshRotation.Yaw += FaceWeight * FMath::Clamp(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,
            static_cast<double>(CarryGesture.FacingYaw)), -65.0, 65.0);
        GetMesh()->SetRelativeRotation(MeshRotation);
    }
    else if (CarriedKid && !bPassedOut && CarryHoldAnim &&
        (!CarryHoldMontage || !Anim->Montage_IsActive(CarryHoldMontage)))
    {
        CarryHoldMontage = Anim->PlaySlotAnimationAsDynamicMontage(CarryHoldAnim, TEXT("DefaultSlot"), .18f, .16f,
            1.f, 1, -1.f, CarryHoldAnim->GetPlayLength() * .5f);
        if (CarryHoldMontage)
        {
            Anim->Montage_Pause(CarryHoldMontage);
        }
    }
}

AHouseHider* AHouseSeeker::FindDownedKid() const
{
    const FVector Origin = GetActorLocation();
    AHouseHider* Closest = nullptr;
    double DistanceLimit = FMath::Square(180.0);
    for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It)
    {
        if (It->Detention != EHouseDetention::Downed)
        {
            continue;
        }
        const FVector Target = It->GetActorLocation() + FVector(0, 0, 15);
        const double Distance = FVector::DistSquared(Origin, Target);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCarryReach), false, this);
        Query.AddIgnoredActor(*It);
        if (Distance < DistanceLimit && !GetWorld()->LineTraceTestByChannel(Origin, Target, ECC_Visibility, Query))
        {
            Closest = *It;
            DistanceLimit = Distance;
        }
    }
    return Closest;
}

void AHouseSeeker::ClearCarriedKid(const AHouseHider& Kid)
{
    if (CarriedKid == &Kid)
    {
        CarriedKid = nullptr;
        ForceNetUpdate();
    }
}

FVector AHouseSeeker::ResolveThrow() const
{
    const FVector Hand = Slipper->GetActorLocation();
    const FVector Aim = GetControlRotation().Vector();
    const APlayerController* Player = Cast<APlayerController>(GetController());
    FVector ViewOrigin = Hand;
    FRotator ViewRotation;
    if (Player)
    {
        Player->GetPlayerViewPoint(ViewOrigin, ViewRotation);
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSlipperAim), false, this);
    Query.AddIgnoredActor(Slipper);
    FHitResult Center;
    const FVector Far = ViewOrigin + Aim * 8500.f;
    GetWorld()->LineTraceSingleByChannel(Center, ViewOrigin, Far, ECC_Visibility, Query);
    FVector Direction = ((Center.bBlockingHit ? Center.ImpactPoint : Far) - Hand).GetSafeNormal();
    if (FVector::DotProduct(Aim, Direction) < 0.25)
    {
        Direction = Aim;
    }

    const FVector Intended = Direction;
    double BestDot = FMath::Cos(FMath::DegreesToRadians(5.0));
    for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It)
    {
        if (It->Detention != EHouseDetention::Free || It->HideSpot || It->HasJailbreakGrace() || It->IsActorBeingDestroyed())
        {
            continue;
        }
        const FVector ToHider = It->GetActorLocation() - Hand;
        const double Dot = FVector::DotProduct(ToHider.GetSafeNormal(), Intended);
        if (Dot <= BestDot || ToHider.SizeSquared() > FMath::Square(1700.f))
        {
            continue;
        }
        FHitResult Cover;
        if (!GetWorld()->LineTraceSingleByChannel(Cover, Hand, It->GetActorLocation(), ECC_Visibility, Query) || Cover.GetActor() == *It)
        {
            BestDot = Dot;
            Direction = ToHider.GetSafeNormal();
        }
    }
    return Direction;
}

void AHouseSeeker::Stun()
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || bPassedOut || !GetMesh()->GetPhysicsAsset())
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    StunnedUntil = Now + 3.0;
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        const TCHAR* WhiffLines[] = {
            TEXT("MOM MISSED AND PASSED OUT!"),
            TEXT("MOM FAINTED FROM EMOTIONAL DAMAGE!"),
            TEXT("MOM COLLAPSED! SOMEBODY GET THE SMELLING SALTS!"),
            TEXT("THE SLIPPER MISSED! MOM FLATLINED!"),
            TEXT("WHO MOVED THAT TABLE?! MOM BLACKED OUT!")
        };
        Mode->PostEvent(WhiffLines[FMath::RandRange(0, UE_ARRAY_COUNT(WhiffLines) - 1)], 3.0f);
    }

    PassOutOrigin = GetActorLocation();
    PassOutAnchor = PassOutOrigin;
    PassOutImpulse = -GetActorForwardVector() * 115.f + FVector(0.f, 0.f, 45.f);
    bPassedOut = true;
    OnRep_PassedOut();
    ForceNetUpdate();

    GetWorldTimerManager().SetTimer(GetUpTimer, this, &ThisClass::BeginGetUpFromPassOut, 1.95f);
    GetWorldTimerManager().SetTimer(StunTimer, this, &ThisClass::EndStun, 3.0f);
}

void AHouseSeeker::OnRep_PassedOut()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (bPassedOut)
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
        BodyMesh->SetAllPhysicsLinearVelocity(PassOutImpulse);
        BodyMesh->AddAngularImpulseInDegrees(FVector(0.f, -240.f, FMath::FRandRange(-80.f, 80.f)), SeekerPelvis, true);
        if (GetNetMode() != NM_DedicatedServer && PassOutSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, PassOutSound, GetActorLocation(), 1.0f, FMath::FRandRange(0.92f, 1.05f));
        }
        bApplyPassOut = true;
        return;
    }

    if (bApplyPassOut)
    {
        BodyMesh->SetSimulatePhysics(false);
        BodyMesh->SetCollisionProfileName(TEXT("CharacterMesh"));
        const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseSeeker>()->GetMesh();
        SetActorLocation(PassOutAnchor, false, nullptr, ETeleportType::TeleportPhysics);
        BodyMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        BodyMesh->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        if (Movement->MovementMode == MOVE_None)
        {
            Movement->SetMovementMode(MOVE_Falling);
        }
        bApplyPassOut = false;
    }
}

void AHouseSeeker::BeginGetUpFromPassOut()
{
    if (!HasAuthority() || !bPassedOut)
    {
        return;
    }

    UCapsuleComponent* Capsule = GetCapsuleComponent();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMomStand), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    const FVector RawPelvis = GetMesh()->GetSocketLocation(SeekerPelvis);
    const FVector Offset2D = (RawPelvis - PassOutOrigin).GetClampedToMaxSize2D(120.f);
    const FVector ClampedPelvis(PassOutOrigin.X + Offset2D.X, PassOutOrigin.Y + Offset2D.Y, RawPelvis.Z);
    const FVector Up(0.f, 0.f, 1.f);

    FHitResult Ground;
    FVector StandLocation = PassOutOrigin;
    if (GetWorld()->LineTraceSingleByChannel(Ground, ClampedPelvis + 45.f * Up, ClampedPelvis - 145.f * Up, ECC_Visibility, Query) &&
        Ground.ImpactNormal.Z >= 0.65f)
    {
        StandLocation = Ground.ImpactPoint + Up * (Capsule->GetScaledCapsuleHalfHeight() + 4.f);
    }

    if (GetWorld()->OverlapBlockingTestByProfile(StandLocation, FQuat::Identity, TEXT("Pawn"), Shape, Query))
    {
        StandLocation = PassOutOrigin;
    }

    PassOutAnchor = StandLocation;
    SetActorLocation(StandLocation, false, nullptr, ETeleportType::TeleportPhysics);
    bPassedOut = false;
    OnRep_PassedOut();
    MulticastPlayGetUpAnim();
    ForceNetUpdate();
}

void AHouseSeeker::EndStun()
{
    if (bPassedOut)
    {
        BeginGetUpFromPassOut();
    }
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    MulticastEndStun();
}

void AHouseSeeker::MulticastPlayGetUpAnim_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer || !GetUpAnim)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(GetUpAnim, TEXT("DefaultSlot"), 0.08f, 0.25f, 2.35f, 1);
    }
}

void AHouseSeeker::MulticastPlayThrowAnim_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer || !ThrowAnim)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(ThrowAnim, TEXT("DefaultSlot"), 0.08f, 0.2f, 1.45f, 1);
    }
}

void AHouseSeeker::MulticastPlayStunAnim_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer || !StunRageAnim)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        ActiveStunMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(StunRageAnim, TEXT("DefaultSlot"), 0.12f, 0.22f, 1.2f, 4);
    }
}

void AHouseSeeker::MulticastEndStun_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer || !ActiveStunMontage)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        AnimInst->Montage_Stop(0.2f, ActiveStunMontage);
    }
    ActiveStunMontage = nullptr;
}

void AHouseSeeker::MulticastPlayCheckAnim_Implementation(float FacingYaw)
{
    if (GetNetMode() == NM_DedicatedServer || !SpotCheckAnim)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(SpotCheckAnim, TEXT("DefaultSlot"), 0.08f, 0.16f, 1.4f, 1);
    }
}

void AHouseSeeker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseSeeker, CarriedKid);
    DOREPLIFETIME(AHouseSeeker, CarryGesture);
    DOREPLIFETIME(AHouseSeeker, Slipper);
    DOREPLIFETIME(AHouseSeeker, StunnedUntil);
    DOREPLIFETIME(AHouseSeeker, CheckBusyUntil);
    DOREPLIFETIME(AHouseSeeker, bPassedOut);
    DOREPLIFETIME(AHouseSeeker, PassOutAnchor);
    DOREPLIFETIME(AHouseSeeker, PassOutImpulse);
}
