#include "HouseSlipper.h"
#include "HouseChaosEvents.h"
#include "HouseSlapstick.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseGameMode.h"
#include "HouseHider.h"
#include "HouseLighting.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float EquipPopDuration = 0.20f;
}

AHouseSlipper::AHouseSlipper()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetReplicateMovement(true);
    SetNetDormancy(DORM_DormantAll);
    SetNetUpdateFrequency(60.f);
    SetMinNetUpdateFrequency(2.f);

    Contact = CreateDefaultSubobject<USphereComponent>(TEXT("Contact"));
    SetRootComponent(Contact);
    Contact->InitSphereRadius(16.f);
    Contact->SetCollisionObjectType(ECC_WorldDynamic);
    Contact->SetCollisionResponseToAllChannels(ECR_Block);
    Contact->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Contact->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    Contact->SetGenerateOverlapEvents(false);
    Contact->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Sole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sole"));
    Sole->SetupAttachment(Contact);
    Sole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sole->SetCastShadow(true);
    Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f));

    Strap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Strap"));
    Strap->SetupAttachment(Contact);
    Strap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Strap->SetCastShadow(true);
    Strap->SetRelativeLocation(FVector(9.f, 0.f, 5.f));
    Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Oval(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> RibbonCube(TEXT("/Engine/BasicShapes/Cube"));
    if (Oval.Succeeded())
    {
        Sole->SetStaticMesh(Oval.Object);
        Strap->SetStaticMesh(Oval.Object);
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TrailMatAsset(TEXT("/Game/House/Materials/M_Yellow"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SparkMatAsset(TEXT("/Game/House/Materials/M_SkinSolid"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FireMatAsset(TEXT("/Game/House/Materials/M_HouseGlow"));
    FireMaterial = FireMatAsset.Object;
    TrailMaterial = TrailMatAsset.Object;
    SparkMaterial = SparkMatAsset.Object;

    for (int32 i = 0; i < 10; ++i)
    {
        UStaticMeshComponent* Bead = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TrailBead%d"), i));
        Bead->SetupAttachment(Contact);
        Bead->SetUsingAbsoluteLocation(true);
        Bead->SetUsingAbsoluteRotation(true);
        Bead->SetUsingAbsoluteScale(true);
        Bead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bead->SetGenerateOverlapEvents(false);
        Bead->SetCastShadow(false);
        Bead->SetVisibility(false);
        if (RibbonCube.Succeeded())
        {
            Bead->SetStaticMesh(RibbonCube.Object);
        }
        else if (Oval.Succeeded())
        {
            Bead->SetStaticMesh(Oval.Object);
        }
        if (TrailMaterial)
        {
            Bead->SetMaterial(0, TrailMaterial);
        }
        TrailBeads.Add(Bead);
    }

    for (int32 i = 0; i < 6; ++i)
    {
        UStaticMeshComponent* Spark = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("BurstSpark%d"), i));
        Spark->SetupAttachment(Contact);
        Spark->SetUsingAbsoluteLocation(true);
        Spark->SetUsingAbsoluteRotation(true);
        Spark->SetUsingAbsoluteScale(true);
        Spark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Spark->SetGenerateOverlapEvents(false);
        Spark->SetCastShadow(false);
        Spark->SetVisibility(false);
        if (i % 2 == 0 && RibbonCube.Succeeded())
        {
            Spark->SetStaticMesh(RibbonCube.Object);
        }
        else if (Oval.Succeeded())
        {
            Spark->SetStaticMesh(Oval.Object);
        }
        BurstSparks.Add(Spark);
    }

    Projectile = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
    Projectile->SetUpdatedComponent(Contact);
    Projectile->ProjectileGravityScale = FlightGravityScale;
    Projectile->bRotationFollowsVelocity = false;
    Projectile->bShouldBounce = true;
    Projectile->Bounciness = 0.56f;
    Projectile->Friction = 0.24f;
    Projectile->BounceVelocityStopSimulatingThreshold = 260.f;
    Projectile->bForceSubStepping = true;
    Projectile->MaxSimulationTimeStep = 0.012f;
    Projectile->MaxSimulationIterations = 8;
    Projectile->bAutoActivate = false;
    Projectile->OnProjectileBounce.AddDynamic(this, &ThisClass::OnBounced);
    Projectile->OnProjectileStop.AddDynamic(this, &ThisClass::OnStopped);

    static ConstructorHelpers::FObjectFinder<USoundBase> ThrowSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FlightWhooshAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_1-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BonkSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Punch_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CrackSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_Chop_1-4_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> MissSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Hit_Generic_5-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> EmptySpotSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Shield_Wood_Impact_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PropSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_Move_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ReadySoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Interface_1-1_Cue"));
    ThrowSound = ThrowSoundAsset.Object;
    FlightWhooshSound = FlightWhooshAsset.Object;
    CatchBonkSound = BonkSoundAsset.Object;
    CatchCrackSound = CrackSoundAsset.Object;
    MissHitSound = MissSoundAsset.Object;
    EmptySpotSound = EmptySpotSoundAsset.Object;
    PropHitSound = PropSoundAsset.Object;
    ReadyClickSound = ReadySoundAsset.Object;
}

void AHouseSlipper::BeginPlay()
{
    Super::BeginPlay();
    HouseLighting::ReceiveAllFloors(*this);
    if (GetNetMode() != NM_DedicatedServer && SparkMaterial)
    {
        for (UStaticMeshComponent* Spark : BurstSparks)
        {
            if (Spark)
            {
                SparkMaterials.Add(Spark->CreateDynamicMaterialInstance(0, SparkMaterial));
            }
        }
    }
    if (HasAuthority())
    {
        ReturnToHand(false);
    }
    else
    {
        ApplyHandVisibility();
    }
}

void AHouseSlipper::SetFiery(const bool bFiery)
{
    if (GetNetMode() == NM_DedicatedServer || (!bFiery && !bIsFiery))
    {
        return;
    }
    if (bFiery && !FirePaint && FireMaterial)
    {
        FirePaint = UMaterialInstanceDynamic::Create(FireMaterial, this);
        FirePaint->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.42f, 0.05f));
        FirePaint->SetScalarParameterValue(TEXT("ClothOnly"), 0.f);
        FireLight = NewObject<UPointLightComponent>(this, TEXT("FireLight"));
        FireLight->SetupAttachment(Sole);
        FireLight->SetIntensityUnits(ELightUnits::Lumens);
        FireLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f));
        FireLight->SetAttenuationRadius(260.f);
        FireLight->SetCastShadows(false);
        FireLight->RegisterComponent();
    }
    if (bFiery != bIsFiery)
    {
        bIsFiery = bFiery;
        for (UStaticMeshComponent* Part : {Sole.Get(), Strap.Get()})
        {
            Part->SetOverlayMaterial(bFiery ? FirePaint.Get() : nullptr);
        }
        for (UStaticMeshComponent* Bead : TrailBeads)
        {
            Bead->SetOverlayMaterial(bFiery ? FirePaint.Get() : nullptr);
        }
    }
    if (FirePaint)
    {
        // Subtle in the hand, brighter in the air.
        const float Time = GetWorld()->GetTimeSeconds();
        const float Flame = 0.8f + 0.14f * FMath::Sin(Time * 11.f) + 0.06f * FMath::Sin(Time * 27.f);
        FirePaint->SetScalarParameterValue(TEXT("Strength"), Flame * (bInFlight ? 1.6f : 0.8f));
        FireLight->SetIntensity(Flame * (bInFlight ? 260.f : 70.f));
        FireLight->SetVisibility(bIsFiery && Sole->IsVisible());
    }
}

void AHouseSlipper::ResetTrail()
{
    TrailHistory.Reset();
    TrailSampleTimer = 0.f;
    for (UStaticMeshComponent* Bead : TrailBeads)
    {
        if (Bead)
        {
            Bead->SetVisibility(false);
        }
    }
}

void AHouseSlipper::ApplyHandVisibility()
{
    const bool bShowInHand = !bInFlight && !bHandHidden;
    const bool bShow = bInFlight || bShowInHand;
    if (Sole)
    {
        Sole->SetVisibility(bShow);
    }
    if (Strap)
    {
        Strap->SetVisibility(bShow);
    }
}

void AHouseSlipper::UpdateTickState()
{
    const bool bKeepTicking = bInFlight || EquipPopRemaining > 0.f || BurstRemaining > 0.f;
    SetActorTickEnabled(bKeepTicking);
}

void AHouseSlipper::TriggerBurst(const FVector& Origin, const FVector& Normal, bool bGold)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    BurstOrigin = Origin;
    BurstNormal = Normal.IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
    BurstDuration = bGold ? 0.38f : 0.25f;
    BurstRemaining = BurstDuration;

    const FLinearColor GoldA(1.0f, 0.85f, 0.24f);
    const FLinearColor GoldB(1.0f, 0.44f, 0.16f);
    const FLinearColor DustA(0.92f, 0.88f, 0.78f);
    const FLinearColor DustB(0.76f, 0.72f, 0.65f);

    for (int32 i = 0; i < SparkMaterials.Num(); ++i)
    {
        if (UMaterialInstanceDynamic* Mat = SparkMaterials[i])
        {
            const FLinearColor Color = bGold ? (i % 2 == 0 ? GoldA : GoldB) : (i % 2 == 0 ? DustA : DustB);
            Mat->SetVectorParameterValue(TEXT("Color"), Color);
            Mat->SetScalarParameterValue(TEXT("Roughness"), bGold ? 0.25f : 0.85f);
        }
    }
    UpdateTickState();
}

void AHouseSlipper::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bInFlight)
    {
        FlightTime += DeltaSeconds;
        const float SpinSpeedDeg = 1120.f + LaunchChargeAlpha * 300.f + BounceCount * 165.f;
        SpinAngle = FMath::Fmod(SpinAngle + SpinSpeedDeg * DeltaSeconds, 3600.f);
        const float LaunchAlpha = FMath::Clamp(FlightTime / 0.07f, 0.f, 1.f);
        const float TumbleRoll = BounceCount > 0 ? FMath::Sin(FlightTime * 19.f) * 38.f : 18.f;
        const float TumbleYaw = BounceCount > 0 ? SpinAngle * 0.35f : 0.f;
        const FQuat FlightQuat = FRotator(-SpinAngle, TumbleYaw, TumbleRoll).Quaternion();
        const float ScaleMult = FMath::Lerp(1.05f, 1.62f, LaunchAlpha);

        Sole->SetVisibility(true);
        Strap->SetVisibility(true);
        Sole->SetRelativeRotation(FlightQuat);
        Sole->SetRelativeScale3D(FVector(0.58f * ScaleMult, 0.26f * ScaleMult, 0.068f * ScaleMult));
        Strap->SetRelativeLocationAndRotation(
            FlightQuat.RotateVector(FVector(9.f * ScaleMult, 0.f, 5.f * ScaleMult)),
            FlightQuat);
        Strap->SetRelativeScale3D(FVector(0.22f * ScaleMult, 0.28f * ScaleMult, 0.18f * ScaleMult));

        if (FlightAudioComp && FlightAudioComp->IsPlaying() && Projectile)
        {
            const float SpeedRatio = FMath::Clamp(Projectile->Velocity.Size() / HouseSlipperTuning::ChargedThrowSpeed, 0.25f, 1.f);
            FlightAudioComp->SetPitchMultiplier(FMath::Lerp(0.84f, 1.32f, SpeedRatio));
        }

        TrailSampleTimer += DeltaSeconds;
        if (TrailHistory.IsEmpty() || TrailSampleTimer >= 0.011f)
        {
            TrailSampleTimer = 0.f;
            TrailHistory.Insert(GetActorLocation(), 0);
            if (TrailHistory.Num() > TrailBeads.Num() + 1)
            {
                TrailHistory.SetNum(TrailBeads.Num() + 1);
            }
        }
        for (int32 i = 0; i < TrailBeads.Num(); ++i)
        {
            UStaticMeshComponent* Bead = TrailBeads[i];
            if (!Bead)
            {
                continue;
            }
            if (TrailHistory.IsValidIndex(i + 1))
            {
                const FVector& A = TrailHistory[i];
                const FVector& B = TrailHistory[i + 1];
                const FVector Delta = A - B;
                const float Dist = Delta.Size();
                if (Dist > 1.f)
                {
                    const float Alpha = static_cast<float>(i) / FMath::Max(1, TrailBeads.Num() - 1);
                    const float Width = FMath::Lerp(14.f, 3.f, Alpha);
                    const float Thickness = FMath::Lerp(4.f, 1.5f, Alpha);
                    Bead->SetWorldLocation((A + B) * 0.5f);
                    Bead->SetWorldRotation(Delta.Rotation());
                    Bead->SetWorldScale3D(FVector(FMath::Max(Dist * 1.15f, 8.f) / 100.f, Width / 100.f, Thickness / 100.f));
                    Bead->SetVisibility(true);
                }
                else
                {
                    Bead->SetVisibility(false);
                }
            }
            else
            {
                Bead->SetVisibility(false);
            }
        }
    }
    else
    {
        if (FlightTime > 0.f || !TrailHistory.IsEmpty())
        {
            FlightTime = 0.f;
            SpinAngle = 0.f;
            ResetTrail();
        }
        if (EquipPopRemaining > 0.f && !bHandHidden)
        {
            EquipPopRemaining = FMath::Max(0.f, EquipPopRemaining - DeltaSeconds);
            const float T = 1.f - (EquipPopRemaining / EquipPopDuration);
            const float Overshoot = 1.f + FMath::Sin(T * PI) * 0.24f;
            const float PopScale = FMath::Lerp(0.45f, 1.0f, FMath::SmoothStep(0.f, 0.55f, T)) * Overshoot;
            const FRotator PopRot(0.f, 0.f, FMath::Sin(T * PI) * -22.f);
            Sole->SetRelativeRotation(PopRot);
            Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f) * PopScale);
            Strap->SetRelativeLocationAndRotation(PopRot.RotateVector(FVector(9.f, 0.f, 5.f) * PopScale), PopRot);
            Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f) * PopScale);
            if (EquipPopRemaining <= 0.f)
            {
                Sole->SetRelativeRotation(FQuat::Identity);
                Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f));
                Strap->SetRelativeLocationAndRotation(FVector(9.f, 0.f, 5.f), FQuat::Identity);
                Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f));
            }
        }
    }

    if (BurstRemaining > 0.f)
    {
        BurstRemaining = FMath::Max(0.f, BurstRemaining - DeltaSeconds);
        const float T = 1.f - BurstRemaining / FMath::Max(0.01f, BurstDuration);
        const bool bHideSparks = BurstRemaining <= 0.f;
        for (int32 i = 0; i < BurstSparks.Num(); ++i)
        {
            UStaticMeshComponent* Spark = BurstSparks[i];
            if (!Spark)
            {
                continue;
            }
            if (bHideSparks)
            {
                Spark->SetVisibility(false);
                continue;
            }
            const float AngleRad = (static_cast<float>(i) / FMath::Max(1, BurstSparks.Num())) * 2.f * PI + 0.4f;
            const FVector OutDir = (BurstNormal * 0.45f + FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.35f)).GetSafeNormal();
            const float Speed = 160.f + (i % 3) * 55.f;
            const FVector Pos = BurstOrigin + OutDir * (Speed * T) + FVector(0.f, 0.f, -260.f * T * T);
            const float SparkScale = FMath::Max(0.01f, 0.14f * (1.f - T * T));
            Spark->SetWorldLocation(Pos);
            Spark->SetWorldRotation(FRotator(T * 420.f + i * 40.f, T * 310.f, 0.f));
            Spark->SetWorldScale3D(FVector(SparkScale));
            Spark->SetVisibility(true);
        }
    }

    UpdateTickState();
}

void AHouseSlipper::OnRep_InFlight()
{
    if (bInFlight)
    {
        EquipPopRemaining = 0.f;
        FlightTime = 0.f;
        SpinAngle = 0.f;
        ResetTrail();
        ApplyHandVisibility();
        if (!HasAuthority() && Projectile && Contact)
        {
            DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Contact->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Projectile->SetUpdatedComponent(Contact);
            Projectile->ProjectileGravityScale = LaunchGravityScale;
            Projectile->Velocity = LaunchVelocity;
            Projectile->Activate(true);
        }
        UpdateTickState();
        return;
    }

    if (Projectile)
    {
        Projectile->StopMovementImmediately();
        Projectile->Deactivate();
    }
    if (FlightAudioComp)
    {
        // Kept attached to the slipper and replayed on the next throw instead of spawning a new component.
        FlightAudioComp->Stop();
    }
    FlightTime = 0.f;
    SpinAngle = 0.f;
    Sole->SetRelativeRotation(FQuat::Identity);
    Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f));
    Strap->SetRelativeLocationAndRotation(FVector(9.f, 0.f, 5.f), FQuat::Identity);
    Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f));
    ResetTrail();
    if (!bHandHidden)
    {
        EquipPopRemaining = EquipPopDuration;
    }
    ApplyHandVisibility();
    bWasHandHiddenLocal = bHandHidden;
    UpdateTickState();
}

void AHouseSlipper::OnRep_BounceCount()
{
    if (bInFlight && BounceCount > 0 && Projectile && !HasAuthority())
    {
        Projectile->Velocity *= 0.65f;
    }
}

void AHouseSlipper::OnRep_HandHidden()
{
    const bool bJustRevealed = bWasHandHiddenLocal && !bHandHidden && !bInFlight;
    bWasHandHiddenLocal = bHandHidden;
    ApplyHandVisibility();
    if (bJustRevealed)
    {
        EquipPopRemaining = EquipPopDuration;
        PlayLocalReadyFeedback();
        UpdateTickState();
    }
}

void AHouseSlipper::PlayLocalReadyFeedback()
{
    if (GetNetMode() == NM_DedicatedServer || !ReadyClickSound)
    {
        return;
    }
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    if (OwnerPawn && OwnerPawn->IsLocallyControlled())
    {
        UGameplayStatics::PlaySound2D(this, ReadyClickSound, 0.48f, 1.24f);
    }
}

void AHouseSlipper::SetHandHidden(bool bNewHidden)
{
    if (!HasAuthority() || bHandHidden == bNewHidden)
    {
        return;
    }
    bHandHidden = bNewHidden;
    OnRep_HandHidden();
    FlushNetDormancy();
    ForceNetUpdate();
}

void AHouseSlipper::ReturnToHand(bool bStartCooldownHide)
{
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    if (!HasAuthority() || !Seeker)
    {
        return;
    }

    GetWorldTimerManager().ClearTimer(ReturnTimer);
    BounceCount = 0;
    bHandHidden = bStartCooldownHide;
    bInFlight = false;
    Projectile->StopMovementImmediately();
    Projectile->Deactivate();
    Contact->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Contact->ClearMoveIgnoreActors();

    USkeletalMeshComponent* Body = Seeker->GetVisibleBody();
    if (Body->DoesSocketExist(TEXT("WeaponR")))
    {
        AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("WeaponR"));
    }
    else
    {
        AttachToComponent(Seeker->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
        SetActorRelativeLocation(FVector(0, 8, 0));
    }

    OnRep_InFlight();
    FlushNetDormancy();
    ForceNetUpdate();
    Seeker->ForceNetUpdate();
}

float AHouseSlipper::GetLaunchSpeed(float ChargeAlpha) const
{
    constexpr float ChargedRatio = HouseSlipperTuning::ChargedThrowSpeed / HouseSlipperTuning::BaseThrowSpeed;
    return FMath::Lerp(ThrowSpeed, ThrowSpeed * ChargedRatio, FMath::Clamp(ChargeAlpha, 0.f, 1.f));
}

float AHouseSlipper::GetLaunchGravityScale(float ChargeAlpha) const
{
    constexpr float ChargedRatio = HouseSlipperTuning::ChargedGravityScale / HouseSlipperTuning::BaseGravityScale;
    return FMath::Lerp(FlightGravityScale, FlightGravityScale * ChargedRatio, FMath::Clamp(ChargeAlpha, 0.f, 1.f));
}

void AHouseSlipper::Throw(const FVector& Direction, float ChargeAlpha, const FVector* SpawnOverride)
{
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    const FVector LaunchDir = Direction.GetSafeNormal();
    if (!HasAuthority() || !Seeker || bInFlight || LaunchDir.IsNearlyZero())
    {
        return;
    }

    const float ClampedCharge = FMath::Clamp(ChargeAlpha, 0.f, 1.f);
    const float EffectiveSpeed = GetLaunchSpeed(ClampedCharge);
    const float EffectiveGravity = GetLaunchGravityScale(ClampedCharge);

    FlightTime = 0.f;
    SpinAngle = 0.f;
    BounceCount = 0;
    bCaughtTargetThisThrow = false;
    bHandHidden = false;
    EquipPopRemaining = 0.f;
    ResetTrail();

    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (SpawnOverride)
    {
        SetActorLocation(*SpawnOverride, false, nullptr, ETeleportType::TeleportPhysics);
    }
    SetActorRotation(LaunchDir.Rotation());
    Contact->ClearMoveIgnoreActors();
    Contact->IgnoreActorWhenMoving(Seeker, true);

    LaunchGravityScale = EffectiveGravity;
    LaunchChargeAlpha = ClampedCharge;
    LaunchVelocity = LaunchDir * EffectiveSpeed;
    bInFlight = true;
    Contact->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Projectile->SetUpdatedComponent(Contact);
    Projectile->ProjectileGravityScale = LaunchGravityScale;
    Projectile->Velocity = LaunchVelocity;
    Projectile->Activate(true);

    OnRep_InFlight();
    MulticastSlipperEvent(0, GetActorLocation(), FVector::UpVector);
    FlushNetDormancy();
    ForceNetUpdate();
    // A miss costs the wait for it to come back, so Bedtime Overdrive shortens that too.
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
    GetWorldTimerManager().SetTimer(ReturnTimer, this, &ThisClass::OnFlightExpired,
        FlightLimit * (Chaos && Chaos->IsOverdrive() ? HouseChaosTuning::OverdriveSlipperCooldown : 1.f));
}

void AHouseSlipper::OnBounced(const FHitResult& ImpactResult, const FVector& ImpactVelocity)
{
    HandleImpact(ImpactResult, ImpactVelocity, false);
}

void AHouseSlipper::OnStopped(const FHitResult& Hit)
{
    const FVector Vel = Projectile ? Projectile->Velocity : FVector::ZeroVector;
    HandleImpact(Hit, Vel, true);
}

void AHouseSlipper::HandleImpact(const FHitResult& Hit, const FVector& ImpactVelocity, bool bFromStop)
{
    if (!HasAuthority() || !bInFlight)
    {
        return;
    }

    const FVector ImpactLoc = Hit.ImpactPoint.IsNearlyZero() ? GetActorLocation() : FVector(Hit.ImpactPoint);
    const FVector ImpactNorm = Hit.ImpactNormal.IsNearlyZero() ? FVector::UpVector : FVector(Hit.ImpactNormal);
    const bool bLethal = (BounceCount <= HouseSlipperTuning::MaxLethalBounces) &&
        (ImpactVelocity.SizeSquared() >= HouseSlipperTuning::MinLethalSpeedSq);

    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());

    if (AHouseHider* Hider = Cast<AHouseHider>(Hit.GetActor()))
    {
        if (!bLethal || Hider->HasDodgeRollInvulnerability() || Hider->HasJailbreakGrace())
        {
            Contact->IgnoreActorWhenMoving(Hider, true);
            if (!bFromStop && Projectile && !ImpactVelocity.IsNearlyZero())
            {
                Projectile->Velocity = ImpactVelocity * 0.94f;
            }
            return;
        }

        FVector KnockDir = ImpactVelocity.GetSafeNormal2D();
        if (KnockDir.IsNearlyZero())
        {
            KnockDir = (Hider->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
        }
        const FVector Knockback = KnockDir * 390.f + FVector(0.f, 0.f, 210.f);
        AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
        const bool bKnocked = Mode ? Mode->Catch(Hider, &Knockback) : Hider->KnockDown(&Knockback);
        if (bKnocked)
        {
            bCaughtTargetThisThrow = true;
            MulticastSlipperEvent(1, ImpactLoc, ImpactNorm);
            if (IsValid(Seeker))
            {
                Seeker->NotifySlipperOutcome(EHouseSlipperImpact::KidBonk);
            }
            ReturnToHand(true);
            return;
        }
    }

    if (AHouseSpot* Spot = Cast<AHouseSpot>(Hit.GetActor()))
    {
        if (bLethal && Spot->HandleSlipperImpact(ImpactLoc, Seeker))
        {
            bCaughtTargetThisThrow = true;
            MulticastSlipperEvent(2, ImpactLoc, ImpactNorm);
            if (IsValid(Seeker))
            {
                Seeker->NotifySlipperOutcome(EHouseSlipperImpact::SpotFlush);
            }
            ReturnToHand(true);
            return;
        }
        MulticastSlipperEvent(3, ImpactLoc, ImpactNorm);
        if (IsValid(Seeker) && BounceCount == 0)
        {
            Seeker->NotifySlipperOutcome(EHouseSlipperImpact::SpotEmpty);
        }
    }
    else if (AHouseDecoy* Decoy = Cast<AHouseDecoy>(Hit.GetActor()))
    {
        // Only a pillow, so it counts as a miss like any furniture.
        Decoy->Pop(Seeker);
        MulticastSlipperEvent(3, ImpactLoc, ImpactNorm);
    }
    else if (AHouseProp* Prop = Cast<AHouseProp>(Hit.GetActor()))
    {
        const FVector ImpulseDir = ImpactVelocity.IsNearlyZero() ? GetActorForwardVector() : ImpactVelocity.GetSafeNormal();
        Prop->ApplySlipperImpact(ImpulseDir * 520.f + FVector(0.f, 0.f, 180.f), ImpactLoc);
        MulticastSlipperEvent(5, ImpactLoc, ImpactNorm);
        if (IsValid(Seeker) && BounceCount == 0)
        {
            Seeker->NotifySlipperOutcome(EHouseSlipperImpact::PropHit);
        }
    }
    else
    {
        MulticastSlipperEvent(4, ImpactLoc, ImpactNorm);
        if (IsValid(Seeker) && BounceCount == 0)
        {
            Seeker->NotifySlipperOutcome(EHouseSlipperImpact::Bounce);
        }
    }

    ++BounceCount;
    FlushNetDormancy();
    ForceNetUpdate();

    const float SpeedSq = Projectile ? Projectile->Velocity.SizeSquared() : 0.f;
    if (bFromStop || BounceCount > HouseSlipperTuning::MaxTotalBounces || SpeedSq < FMath::Square(300.f))
    {
        FinishMiss();
    }
}

void AHouseSlipper::FinishMiss()
{
    if (!HasAuthority() || !bInFlight)
    {
        return;
    }
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    if (!bCaughtTargetThisThrow && IsValid(Seeker))
    {
        Seeker->Stun();
    }
    ReturnToHand(false);
}

void AHouseSlipper::OnFlightExpired()
{
    FinishMiss();
}

void AHouseSlipper::MulticastSlipperEvent_Implementation(uint8 EventType, FVector_NetQuantize Location, FVector_NetQuantizeNormal Normal)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!SlipperAttenuation)
    {
        SlipperAttenuation = NewObject<USoundAttenuation>(this);
        SlipperAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        SlipperAttenuation->Attenuation.AttenuationShapeExtents = FVector(500.f, 0.f, 0.f);
        SlipperAttenuation->Attenuation.FalloffDistance = 3200.f;
    }

    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    const bool bLocalThrower = OwnerPawn && OwnerPawn->IsLocallyControlled();

    if (EventType == 0)
    {
        const float ChargePitch = 1.f + LaunchChargeAlpha * 0.16f;
        if (bLocalThrower)
        {
            if (ThrowSound)
            {
                UGameplayStatics::PlaySound2D(this, ThrowSound, 1.4f, FMath::FRandRange(0.95f, 1.08f) * ChargePitch);
            }
            PlayFlightWhoosh(0.85f, ChargePitch, nullptr);
        }
        else
        {
            if (ThrowSound)
            {
                UGameplayStatics::PlaySoundAtLocation(this, ThrowSound, Location, 1.5f, FMath::FRandRange(0.94f, 1.1f) * ChargePitch, 0.f, SlipperAttenuation);
            }
            PlayFlightWhoosh(1.25f, ChargePitch, SlipperAttenuation);
        }
        return;
    }

    const bool bGold = (EventType == 1 || EventType == 2);
    TriggerBurst(Location, Normal, bGold);

    if (bGold)
    {
        const float Vol = bLocalThrower ? 1.48f : 1.38f;
        if (CatchBonkSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, CatchBonkSound, Location, Vol, FMath::FRandRange(0.94f, 1.08f), 0.f, SlipperAttenuation);
        }
        if (CatchCrackSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, CatchCrackSound, Location, Vol * 0.72f, FMath::FRandRange(1.06f, 1.20f), 0.f, SlipperAttenuation);
        }
        return;
    }

    USoundBase* ImpactCue = MissHitSound.Get();
    float Pitch = FMath::FRandRange(0.92f, 1.14f);
    if (EventType == 3 && EmptySpotSound)
    {
        ImpactCue = EmptySpotSound.Get();
        Pitch = FMath::FRandRange(0.88f, 1.04f);
    }
    else if (EventType == 5 && PropHitSound)
    {
        ImpactCue = PropHitSound.Get();
        Pitch = FMath::FRandRange(0.95f, 1.15f);
    }
    if (ImpactCue)
    {
        UGameplayStatics::PlaySoundAtLocation(this, ImpactCue, Location, bLocalThrower ? 1.15f : 1.05f, Pitch, 0.f, SlipperAttenuation);
    }
}

void AHouseSlipper::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseSlipper, bInFlight);
    DOREPLIFETIME(AHouseSlipper, LaunchVelocity);
    DOREPLIFETIME(AHouseSlipper, LaunchGravityScale);
    DOREPLIFETIME(AHouseSlipper, LaunchChargeAlpha);
    DOREPLIFETIME(AHouseSlipper, BounceCount);
    DOREPLIFETIME(AHouseSlipper, bHandHidden);
}

void AHouseSlipper::PlayFlightWhoosh(const float Volume, const float Pitch, USoundAttenuation* Attenuation)
{
    if (!FlightWhooshSound)
    {
        return;
    }
    if (!FlightAudioComp)
    {
        FlightAudioComp = UGameplayStatics::SpawnSoundAttached(FlightWhooshSound, Contact, NAME_None, FVector::ZeroVector,
            EAttachLocation::KeepRelativeOffset, true, Volume, Pitch, 0.f, Attenuation, nullptr, false);
        return;
    }
    FlightAudioComp->AttenuationSettings = Attenuation;
    FlightAudioComp->SetVolumeMultiplier(Volume);
    FlightAudioComp->SetPitchMultiplier(Pitch);
    FlightAudioComp->Play();
}
