#include "HouseSlipper.h"
#include "HouseAchievements.h"
#include "HouseChaosEvents.h"
#include "HouseSlapstick.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseDisguise.h"
#include "HouseGameMode.h"
#include "HouseHider.h"
#include "HouseHighlightCapture.h"
#include "HouseLighting.h"
#include "HouseProp.h"
#include "HouseMatchRules.h"
#include "HouseRulesConfig.h"
#include "HouseMischief.h"
#include "GameFramework/PlayerState.h"
#include "HouseSeeker.h"
#include "HouseSpot.h"
#include "HouseWorldRegistry.h"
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
    /** Older news than this makes no sound. */
    constexpr double FreshSeconds = 0.6;
    /** How soon what is seen has caught up with where the slipper is. */
    constexpr float VisualCatchUpRate = 14.f;
    constexpr double MaxVisualOffset = 320.0;
    /** The map scripts put this on every window pane. */
    const FName WindowGlassTag(TEXT("WindowGlass"));

    EHouseSlipperHit GetSurface(const AActor* Struck)
    {
        if (!Struck) { return EHouseSlipperHit::Wall; }
        return Struck->IsA<AHouseSpot>() || Struck->IsA<AHouseDecoy>() ? EHouseSlipperHit::EmptySpot : Struck->IsA<AHouseProp>() ? EHouseSlipperHit::Prop :
            Struck->ActorHasTag(WindowGlassTag) ? EHouseSlipperHit::Glass : EHouseSlipperHit::Wall;
    }
}

AHouseSlipper::AHouseSlipper()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bReplicates = true;
    bAlwaysRelevant = true;
    // Every machine flies it from the throw and the bounces, which a stream of late positions would only fight.
    SetReplicateMovement(false);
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
    // Nobody rides on it.
    Contact->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.f));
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

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TrailMatAsset(TEXT("/Game/House/Materials/Finishes/MI_Mustard"));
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
    static ConstructorHelpers::FObjectFinder<USoundBase> ThwackAsset(TEXT("/Game/House/Audio/Feel/SC_Thwack"));
    static ConstructorHelpers::FObjectFinder<USoundBase> GlassTinkAsset(TEXT("/Game/House/Audio/Feel/SC_GlassTink"));
    static ConstructorHelpers::FObjectFinder<USoundBase> EmptySpotSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Shield_Wood_Impact_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PropSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_Move_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ReadySoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Interface_1-1_Cue"));
    ThrowSound = ThrowSoundAsset.Object;
    FlightWhooshSound = FlightWhooshAsset.Object;
    CatchBonkSound = BonkSoundAsset.Object;
    CatchCrackSound = CrackSoundAsset.Object;
    ThwackSound = ThwackAsset.Object;
    GlassTinkSound = GlassTinkAsset.Object;
    EmptySpotSound = EmptySpotSoundAsset.Object;
    PropHitSound = PropSoundAsset.Object;
    ReadyClickSound = ReadySoundAsset.Object;
}

void AHouseSlipper::BeginPlay()
{
    Super::BeginPlay();
    HouseLighting::ReceiveAllFloors(*this);
    ApplyHouseRules(HouseRules::Get(GetWorld()));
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

void AHouseSlipper::ApplyHouseRules(const FHouseRulesConfig& Rules)
{
    const UProjectileMovementComponent& Usual = *GetClass()->GetDefaultObject<AHouseSlipper>()->Projectile;
    Projectile->Bounciness = Rules.GetSlipperBounciness(Usual.Bounciness);
    Projectile->Friction = Rules.GetSlipperFriction(Usual.Friction);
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
        FireLight->MaxDrawDistance = HouseLamps::DrawDistance;
        FireLight->MaxDistanceFadeRange = HouseLamps::FadeRange;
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
    if (HitStop.IsOn())
    {
        HoldStruckPose();
    }
}

void AHouseSlipper::UpdateTickState()
{
    const bool bKeepTicking = bInFlight || EquipPopRemaining > 0.f || BurstRemaining > 0.f || HitStop.IsOn();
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
        PassThroughDisguisedKids();
        UpdateHeldHit();
    }
    if (HitStop.Update(*this))
    {
        RestParts();
        ApplyHandVisibility();
    }
    if (HitStop.IsOn())
    {
        HoldStruckPose();
    }
    else if (bInFlight)
    {
        VisualOffset = FMath::VInterpTo(VisualOffset, FVector::ZeroVector, DeltaSeconds, VisualCatchUpRate);
        FlightTime += DeltaSeconds;
        const float SpinSpeedDeg = 1120.f + Shown.ChargeAlpha * 300.f + BounceCount * 165.f;
        SpinAngle = FMath::Fmod(SpinAngle + SpinSpeedDeg * DeltaSeconds, 3600.f);
        const float LaunchAlpha = FMath::Clamp(FlightTime / 0.07f, 0.f, 1.f);
        const float TumbleRoll = BounceCount > 0 ? FMath::Sin(FlightTime * 19.f) * 38.f : 18.f;
        const float TumbleYaw = BounceCount > 0 ? SpinAngle * 0.35f : 0.f;
        const FQuat FlightQuat = FRotator(-SpinAngle, TumbleYaw, TumbleRoll).Quaternion();
        const float ScaleMult = FMath::Lerp(1.05f, 1.62f, LaunchAlpha);

        Sole->SetVisibility(true);
        Strap->SetVisibility(true);
        PlacePart(*Sole, FVector::ZeroVector, FlightQuat);
        Sole->SetRelativeScale3D(FVector(0.58f * ScaleMult, 0.26f * ScaleMult, 0.068f * ScaleMult));
        PlacePart(*Strap, FlightQuat.RotateVector(FVector(9.f * ScaleMult, 0.f, 5.f * ScaleMult)), FlightQuat);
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
            TrailHistory.Insert(GetActorLocation() + VisualOffset, 0);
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
                RestParts();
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

void AHouseSlipper::RestParts()
{
    Sole->SetRelativeLocationAndRotation(FVector::ZeroVector, FQuat::Identity);
    Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f));
    Strap->SetRelativeLocationAndRotation(FVector(9.f, 0.f, 5.f), FQuat::Identity);
    Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f));
}

void AHouseSlipper::HoldStruckPose()
{
    constexpr float Scale = 1.62f;
    Sole->SetWorldTransform(FTransform(StruckPose, StruckAt, FVector(0.58f, 0.26f, 0.068f) * Scale));
    Strap->SetWorldTransform(FTransform(StruckPose, StruckAt + StruckPose.RotateVector(FVector(9.f, 0.f, 5.f) * Scale), FVector(0.22f, 0.28f, 0.18f) * Scale));
    Sole->SetVisibility(true);
    Strap->SetVisibility(true);
}

void AHouseSlipper::PlacePart(UStaticMeshComponent& Part, const FVector& Offset, const FQuat& Rotation) const
{
    Part.SetRelativeLocationAndRotation(GetActorQuat().UnrotateVector(VisualOffset) + Offset, Rotation);
}

void AHouseSlipper::Fly(const FVector& Velocity)
{
    Contact->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Projectile->SetUpdatedComponent(Contact);
    Projectile->ProjectileGravityScale = Shown.GravityScale;
    Projectile->Velocity = Velocity;
    Projectile->Activate(true);
}

void AHouseSlipper::Advance(double Seconds)
{
    constexpr double Step = 0.048;
    for (; bInFlight && Projectile->IsActive() && Seconds > UE_KINDA_SMALL_NUMBER; Seconds -= Step)
    {
        BehindSeconds = Seconds;
        Projectile->TickComponent(static_cast<float>(FMath::Min(Seconds, Step)), LEVELTICK_All, nullptr);
    }
    BehindSeconds = 0.0;
}

double AHouseSlipper::GetFlightClock() const
{
    return HouseMischief::ServerNow(GetWorld()) - BehindSeconds;
}

void AHouseSlipper::FollowCourse(const FVector& Location, const FVector& Velocity, const double Since)
{
    const FVector Seen = GetActorLocation() + VisualOffset;
    HeldHit.Reset();
    SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
    Fly(Velocity);
    Advance(FMath::Clamp(HouseMischief::ServerNow(GetWorld()) - Since, 0.0, FreshSeconds));
    VisualOffset = (Seen - GetActorLocation()).GetClampedToMaxSize(MaxVisualOffset);
}

void AHouseSlipper::LeaveHand(const FHouseSlipperFlight& From)
{
    bInFlight = true;
    Shown = From;
    CourseAt = From.LaunchedAt;
    BounceCount = 0;
    FlightTime = 0.f;
    SpinAngle = 0.f;
    EquipPopRemaining = 0.f;
    VisualOffset = FVector::ZeroVector;
    ResetTrail();
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    SetActorRotation(FVector(From.Velocity).Rotation());
    Contact->ClearMoveIgnoreActors();
    if (APawn* Thrower = Cast<APawn>(GetOwner()))
    {
        // Both ways, or Mom can step onto it as it leaves her hand and be carried off with it.
        Contact->IgnoreActorWhenMoving(Thrower, true);
        Thrower->MoveIgnoreActorAdd(this);
    }
    PassThroughDisguisedKids();
    ApplyHandVisibility();
    PlayThrow();
    UpdateTickState();
}

void AHouseSlipper::AttachToHand()
{
    const AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    USkeletalMeshComponent* Body = Seeker ? Seeker->GetVisibleBody() : nullptr;
    if (!Body)
    {
        return;
    }
    if (Body->DoesSocketExist(TEXT("WeaponR")))
    {
        AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("WeaponR"));
    }
    else
    {
        AttachToComponent(Seeker->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
        SetActorRelativeLocation(FVector(0, 8, 0));
    }
}

void AHouseSlipper::OnRep_Flight()
{
    // An earlier throw's news, still on its way when this machine let go of the next.
    if (bPredictedThrow && Flight.ThrowId != Shown.ThrowId)
    {
        return;
    }
    bPredictedThrow = false;
    ApplyFlight();
}

void AHouseSlipper::ApplyFlight()
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    const bool bTurned = Bounce.ThrowId == Flight.ThrowId && Bounce.ServerTime > 0.0;
    if (bTurned && Bounce.Hit != EHouseSlipperHit::None && Bounce.Count > (Shown.ThrowId == Flight.ThrowId ? BounceCount : 0) && Now - Bounce.ServerTime < FreshSeconds)
    {
        PlayImpact(Bounce.Hit, Bounce.ImpactLocation, Bounce.ImpactNormal, Bounce.Count);
    }
    if (Flight.bInFlight)
    {
        const bool bNew = !bInFlight || Shown.ThrowId != Flight.ThrowId;
        if (bNew)
        {
            LeaveHand(Flight);
        }
        if (bTurned && (bNew || Bounce.ServerTime > CourseAt))
        {
            CourseAt = Bounce.ServerTime;
            BounceCount = Bounce.Count;
            FollowCourse(Bounce.Location, Bounce.Velocity, Bounce.ServerTime);
        }
        else if (bNew || (BounceCount == 0 && !(FMath::IsNearlyEqual(Shown.LaunchedAt, Flight.LaunchedAt, 0.001) &&
            FVector::DistSquared(Shown.Origin, Flight.Origin) < 1.0 && FVector::DistSquared(Shown.Velocity, Flight.Velocity) < 25.0)))
        {
            Shown = Flight;
            CourseAt = Flight.LaunchedAt;
            FollowCourse(Flight.Origin, Flight.Velocity, Flight.LaunchedAt);
        }
        return;
    }

    if (Flight.ThrowId != HeardThrow && Flight.LaunchedAt > 0.0 && Now - Flight.LaunchedAt < FreshSeconds)
    {
        Shown = Flight;
        PlayThrow();
    }
    Shown = Flight;
    HeardThrow = Flight.ThrowId;
    bInFlight = false;
    BounceCount = 0;
    HeldHit.Reset();
    VisualOffset = FVector::ZeroVector;
    Projectile->StopMovementImmediately();
    Projectile->Deactivate();
    Contact->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Contact->ClearMoveIgnoreActors();
    AttachToHand();
    if (FlightAudioComp)
    {
        // Kept attached to the slipper and replayed on the next throw instead of spawning a new component.
        FlightAudioComp->Stop();
    }
    FlightTime = 0.f;
    SpinAngle = 0.f;
    RestParts();
    ResetTrail();
    if (!bHandHidden)
    {
        EquipPopRemaining = EquipPopDuration;
    }
    ApplyHandVisibility();
    bWasHandHiddenLocal = bHandHidden;
    UpdateTickState();
}

uint8 AHouseSlipper::PredictThrow(const FVector& Direction, const float ChargeAlpha, const FVector& Spawn)
{
    const FVector Hand = GetActorLocation();
    FHouseSlipperFlight Mine;
    Mine.ThrowId = Flight.ThrowId + 1;
    Mine.Origin = Spawn;
    Mine.ChargeAlpha = ChargeAlpha;
    Mine.GravityScale = GetLaunchGravityScale(ChargeAlpha);
    Mine.Velocity = Direction.GetSafeNormal() * GetLaunchSpeed(ChargeAlpha);
    Mine.LaunchedAt = HouseMischief::ServerNow(GetWorld());
    LeaveHand(Mine);
    bPredictedThrow = true;
    SetActorLocation(Spawn, false, nullptr, ETeleportType::TeleportPhysics);
    Fly(Mine.Velocity);
    VisualOffset = (Hand - Spawn).GetClampedToMaxSize(MaxVisualOffset);
    return Mine.ThrowId;
}

void AHouseSlipper::RefuseThrow(const uint8 ThrowId)
{
    if (bPredictedThrow && Shown.ThrowId == ThrowId)
    {
        bPredictedThrow = false;
        HeardThrow = Flight.ThrowId;
        ApplyFlight();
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
    const AHouseCharacter* OwnerPawn = GetOwner<AHouseCharacter>();
    if (OwnerPawn && OwnerPawn->IsPlayedHere())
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
    bHandHidden = bStartCooldownHide;
    Flight.bInFlight = false;
    ApplyFlight();
    FlushNetDormancy();
    ForceNetUpdate();
    Seeker->ForceNetUpdate();
}

float AHouseSlipper::GetLaunchSpeed(float ChargeAlpha) const
{
    constexpr float ChargedRatio = HouseSlipperTuning::ChargedThrowSpeed / HouseSlipperTuning::BaseThrowSpeed;
    const AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    const float Speed = ThrowSpeed * (Seeker ? Seeker->GetThrowSpeedScale() : 1.f) * HouseRules::Get(GetWorld()).SlipperFlightSpeedScale;
    return FMath::Lerp(Speed, Speed * ChargedRatio, FMath::Clamp(ChargeAlpha, 0.f, 1.f));
}

float AHouseSlipper::GetLaunchGravityScale(float ChargeAlpha) const
{
    constexpr float ChargedRatio = HouseSlipperTuning::ChargedGravityScale / HouseSlipperTuning::BaseGravityScale;
    return FMath::Lerp(FlightGravityScale, FlightGravityScale * ChargedRatio, FMath::Clamp(ChargeAlpha, 0.f, 1.f));
}

void AHouseSlipper::Throw(const FVector& Direction, float ChargeAlpha, const FVector* SpawnOverride, const double ThrownAt, const uint8 ThrowId)
{
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    const FVector LaunchDir = Direction.GetSafeNormal();
    if (!HasAuthority() || !Seeker || bInFlight || LaunchDir.IsNearlyZero())
    {
        return;
    }

    const double Now = HouseMischief::ServerNow(GetWorld());
    const float ClampedCharge = FMath::Clamp(ChargeAlpha, 0.f, 1.f);
    ThrowOrigin = SpawnOverride ? *SpawnOverride : GetActorLocation();
    bCaughtTargetThisThrow = false;
    bBankedThisThrow = false;
    bHandHidden = false;

    Flight.ThrowId = ThrowId != 0 && ThrowId != Flight.ThrowId ? ThrowId : static_cast<uint8>(Flight.ThrowId + 1);
    Flight.bInFlight = true;
    Flight.Origin = ThrowOrigin;
    Flight.ChargeAlpha = ClampedCharge;
    Flight.GravityScale = GetLaunchGravityScale(ClampedCharge);
    Flight.Velocity = LaunchDir * GetLaunchSpeed(ClampedCharge);
    Flight.LaunchedAt = ThrownAt > 0.0 ? FMath::Clamp(ThrownAt, Now - HouseSlipperTuning::MaxGraceSeconds, Now) : Now;
    FlushNetDormancy();
    ForceNetUpdate();
    // A miss costs the wait for it to come back, so Bedtime Overdrive shortens that too.
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
    GetWorldTimerManager().SetTimer(ReturnTimer, this, &ThisClass::OnFlightExpired,
        HouseRules::Get(GetWorld()).GetFlightLimit(FlightLimit) / Seeker->GetThrowSpeedScale() * (Chaos && Chaos->IsOverdrive() ? HouseChaosTuning::OverdriveSlipperCooldown : 1.f));
    // Last, because the part of the flight that has already happened may end in somebody.
    ApplyFlight();
}

void AHouseSlipper::PassThroughDisguisedKids()
{
    Contact->ClearMoveIgnoreComponents();
    if (!HouseMatch::IsMode(GetWorld(), EHouseMatchMode::ToyPropHunt))
    {
        return;
    }
    for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (Kid->GetDisguise()->IsDisguised())
        {
            Kid->ForEachComponent<UPrimitiveComponent>(false, [this, Kid](UPrimitiveComponent* Part)
            {
                if (!Kid->GetDisguise()->IsShell(Part)) { Contact->IgnoreComponentWhenMoving(Part, true); }
            });
        }
    }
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

void AHouseSlipper::PublishCourse(const EHouseSlipperHit Hit, const FVector& ImpactLocation, const FVector& ImpactNormal)
{
    Bounce.ThrowId = Flight.ThrowId;
    Bounce.Count = BounceCount;
    Bounce.Hit = Hit;
    Bounce.ImpactLocation = ImpactLocation;
    Bounce.ImpactNormal = ImpactNormal;
    Bounce.Location = GetActorLocation();
    Bounce.Velocity = Projectile->Velocity;
    Bounce.ServerTime = GetFlightClock();
    CourseAt = Bounce.ServerTime;
    FlushNetDormancy();
    ForceNetUpdate();
}

void AHouseSlipper::PredictImpact(const FHitResult& Hit, const FVector& ImpactVelocity, const bool bFromStop)
{
    if (AHouseHider* Kid = Cast<AHouseHider>(Hit.GetActor()))
    {
        const bool bHarmless = BounceCount > HouseRules::Get(GetWorld()).GetLethalRicochets() || ImpactVelocity.SizeSquared() < HouseSlipperTuning::MinLethalSpeedSq;
        if (bHarmless || Kid->HasDodgeRollInvulnerability() || Kid->HasJailbreakGrace())
        {
            Contact->IgnoreActorWhenMoving(Kid, true);
            if (!bFromStop) { Projectile->Velocity = ImpactVelocity * 0.94f; }
            return;
        }
        const APlayerState* Thrower = GetOwner<APawn>() ? GetOwner<APawn>()->GetPlayerState() : nullptr;
        const double Now = HouseMischief::ServerNow(GetWorld());
        const double Ping = Thrower ? Thrower->GetPingInMilliseconds() * 0.001 : 0.0;
        HeldHit = FHeldHit{Kid, ImpactVelocity, Hit.ImpactPoint, Hit.ImpactNormal, GetFlightClock(), Now + FMath::Min(0.4, 2.0 * HouseSlipperTuning::MaxGraceSeconds + Ping)};
        Projectile->Deactivate();
        return;
    }
    ++BounceCount;
    PlayImpact(GetSurface(Hit.GetActor()), Hit.ImpactPoint, Hit.ImpactNormal, BounceCount);
    if (BounceCount > HouseRules::Get(GetWorld()).SlipperRicochets)
    {
        Projectile->Deactivate();
    }
}

void AHouseSlipper::UpdateHeldHit()
{
    if (!HeldHit.IsSet())
    {
        return;
    }
    const FHeldHit Held = HeldHit.GetValue();
    AHouseHider* Kid = Held.Kid.Get();
    const double Now = HouseMischief::ServerNow(GetWorld());
    const bool bGone = !Kid || Kid->Detention != EHouseDetention::Free;
    const bool bMissed = bGone || (HasAuthority() ? Kid->WasOutOfReachAt(Held.At) : Now >= Held.Until);
    if (bMissed)
    {
        HeldHit.Reset();
        Fly(Held.Velocity * 0.94f);
        if (Kid) { Contact->IgnoreActorWhenMoving(Kid, true); }
        if (HasAuthority() && !bGone && !Kid->HideSpot) { HouseAchievements::Award(Kid->GetPlayerState(), EHouseAchievement::DodgeMaster); }
        const FVector Seen = GetActorLocation() + VisualOffset;
        if (HasAuthority()) { PublishCourse(EHouseSlipperHit::None, Held.ImpactLocation, Held.ImpactNormal); }
        Advance(Now - Held.At);
        if (bInFlight) { VisualOffset = (Seen - GetActorLocation()).GetClampedToMaxSize(MaxVisualOffset); }
    }
    else if (HasAuthority() && Now >= Held.Until)
    {
        HeldHit.Reset();
        Kid->ForfeitDodge();
        HitKid(*Kid, Held.Velocity, Held.ImpactLocation, Held.ImpactNormal);
        if (bInFlight && !Projectile->IsActive())
        {
            Contact->IgnoreActorWhenMoving(Kid, true);
            Fly(Held.Velocity * 0.94f);
            PublishCourse(EHouseSlipperHit::None, Held.ImpactLocation, Held.ImpactNormal);
        }
    }
}

void AHouseSlipper::HitKid(AHouseHider& Kid, const FVector& ImpactVelocity, const FVector& ImpactLocation, const FVector& ImpactNormal)
{
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    FVector KnockDir = ImpactVelocity.GetSafeNormal2D();
    if (KnockDir.IsNearlyZero())
    {
        KnockDir = (Kid.GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
    }
    const FVector Knockback = KnockDir * 390.f + FVector(0.f, 0.f, 210.f);
    const bool bSprinting = Kid.GetVelocity().Size2D() >= HouseAchievements::SprintSpeed;
    const double Range = FVector::Dist(ThrowOrigin, Kid.GetActorLocation());
    AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
    if (!(Mode ? Mode->Catch(&Kid, &Knockback, Seeker) : Kid.KnockDown(&Knockback)))
    {
        return;
    }
    bCaughtTargetThisThrow = true;
    const APlayerState* Thrower = IsValid(Seeker) ? Seeker->GetPlayerState() : nullptr;
    if (bBankedThisThrow)
    {
        HouseAchievements::Award(Thrower, EHouseAchievement::BankShot);
    }
    if (bSprinting && Range > HouseAchievements::SnipeDistance)
    {
        HouseAchievements::Award(Thrower, EHouseAchievement::LongSnipe);
    }
    MulticastCatch(&Kid, ImpactLocation, ImpactNormal);
    if (bBankedThisThrow || Range >= HouseHighlightTuning::LongShot)
    {
        // Past the flying kid, back to where the slipper came from.
        UHouseHighlightCaptureSubsystem::Report(GetWorld(), bBankedThisThrow ? EHouseHighlight::BankShot : EHouseHighlight::LongShot, &Kid, Seeker, ImpactLocation,
            KnockDir.RotateAngleAxis(38.0, FVector::UpVector));
    }
    if (IsValid(Seeker))
    {
        Seeker->NotifySlipperOutcome(EHouseSlipperImpact::KidBonk, bBankedThisThrow);
    }
    ReturnToHand(true);
}

void AHouseSlipper::HandleImpact(const FHitResult& Hit, const FVector& ImpactVelocity, bool bFromStop)
{
    if (!bInFlight || HeldHit.IsSet())
    {
        return;
    }
    if (!HasAuthority())
    {
        PredictImpact(Hit, ImpactVelocity, bFromStop);
        return;
    }

    const FVector ImpactLoc = Hit.ImpactPoint.IsNearlyZero() ? GetActorLocation() : FVector(Hit.ImpactPoint);
    const FVector ImpactNorm = Hit.ImpactNormal.IsNearlyZero() ? FVector::UpVector : FVector(Hit.ImpactNormal);
    const FHouseRulesConfig& Rules = HouseRules::Get(GetWorld());
    const bool bLethal = BounceCount <= Rules.GetLethalRicochets() &&
        (ImpactVelocity.SizeSquared() >= HouseSlipperTuning::MinLethalSpeedSq);

    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());

    if (AHouseHider* Hider = Cast<AHouseHider>(Hit.GetActor()))
    {
        if (!bLethal || Hider->HasDodgeRollInvulnerability() || Hider->HasJailbreakGrace())
        {
            Contact->IgnoreActorWhenMoving(Hider, true);
            if (bLethal && Hider->HasDodgeRollInvulnerability())
            {
                HouseAchievements::Award(Hider->GetPlayerState(), EHouseAchievement::DodgeMaster);
            }
            if (!bFromStop && !ImpactVelocity.IsNearlyZero())
            {
                Projectile->Velocity = ImpactVelocity * 0.94f;
            }
            PublishCourse(EHouseSlipperHit::None, ImpactLoc, ImpactNorm);
            return;
        }
        const double Now = HouseMischief::ServerNow(GetWorld());
        if (const double Grace = Hider->GetGraceSeconds(); Grace > 0.0)
        {
            // They may have rolled clear on their own screen, and the server is yet to hear of it.
            HeldHit = FHeldHit{Hider, ImpactVelocity, ImpactLoc, ImpactNorm, GetFlightClock(), Now + Grace};
            Projectile->Deactivate();
            return;
        }
        HitKid(*Hider, ImpactVelocity, ImpactLoc, ImpactNorm);
        if (!bInFlight)
        {
            return;
        }
    }

    const EHouseSlipperHit Struck = GetSurface(Hit.GetActor());
    if (AHouseSpot* Spot = Cast<AHouseSpot>(Hit.GetActor()))
    {
        AHouseHider* Occupant = Spot->GetOccupant();
        if (bLethal && Spot->HandleSlipperImpact(ImpactLoc, Seeker))
        {
            bCaughtTargetThisThrow = true;
            MulticastCatch(Occupant, ImpactLoc, ImpactNorm);
            if (IsValid(Seeker))
            {
                Seeker->NotifySlipperOutcome(EHouseSlipperImpact::SpotFlush, bBankedThisThrow);
            }
            ReturnToHand(true);
            return;
        }
        if (IsValid(Seeker) && BounceCount == 0)
        {
            Seeker->NotifySlipperOutcome(EHouseSlipperImpact::SpotEmpty);
        }
    }
    else if (AHouseDecoy* Decoy = Cast<AHouseDecoy>(Hit.GetActor()))
    {
        // Only a pillow, so it counts as a miss like any furniture.
        Decoy->Pop(Seeker);
    }
    else if (AHouseProp* Prop = Cast<AHouseProp>(Hit.GetActor()))
    {
        const FVector ImpulseDir = ImpactVelocity.IsNearlyZero() ? GetActorForwardVector() : ImpactVelocity.GetSafeNormal();
        Prop->ApplySlipperImpact(ImpulseDir * 520.f + FVector(0.f, 0.f, 180.f), ImpactLoc);
        if (IsValid(Seeker) && BounceCount == 0)
        {
            Seeker->NotifySlipperOutcome(EHouseSlipperImpact::PropHit);
        }
        if (IsValid(Seeker) && HouseMatch::IsMode(GetWorld(), EHouseMatchMode::ToyPropHunt))
        {
            Seeker->Recoil(Prop->PropName, ImpactLoc);
            ++BounceCount;
            PlayImpact(Struck, ImpactLoc, ImpactNorm, BounceCount);
            PublishCourse(Struck, ImpactLoc, ImpactNorm);
            ReturnToHand(true);
            return;
        }
    }
    else if (IsValid(Seeker) && BounceCount == 0)
    {
        Seeker->NotifySlipperOutcome(EHouseSlipperImpact::Bounce);
    }

    // Off a wall or the side of a piece of furniture, not the floor.
    bBankedThisThrow |= FMath::Abs(ImpactNorm.Z) < 0.7f;
    ++BounceCount;
    PlayImpact(Struck, ImpactLoc, ImpactNorm, BounceCount);
    PublishCourse(Struck, ImpactLoc, ImpactNorm);

    const float SpeedSq = Projectile ? Projectile->Velocity.SizeSquared() : 0.f;
    if (bFromStop || BounceCount > Rules.SlipperRicochets || SpeedSq < FMath::Square(300.f))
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

USoundAttenuation* AHouseSlipper::GetAttenuation()
{
    if (!SlipperAttenuation)
    {
        SlipperAttenuation = NewObject<USoundAttenuation>(this);
        SlipperAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        SlipperAttenuation->Attenuation.AttenuationShapeExtents = FVector(500.f, 0.f, 0.f);
        SlipperAttenuation->Attenuation.FalloffDistance = 3200.f;
    }
    return SlipperAttenuation;
}

void AHouseSlipper::PlayThrow()
{
    HeardThrow = Shown.ThrowId;
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const AHouseCharacter* Thrower = GetOwner<AHouseCharacter>();
    const float ChargePitch = 1.f + Shown.ChargeAlpha * 0.16f;
    if (Thrower && Thrower->IsPlayedHere())
    {
        if (ThrowSound)
        {
            UGameplayStatics::PlaySound2D(this, ThrowSound, 1.4f, FMath::FRandRange(0.95f, 1.08f) * ChargePitch);
        }
        PlayFlightWhoosh(0.85f, ChargePitch, nullptr);
        return;
    }
    if (ThrowSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, ThrowSound, GetActorLocation(), 1.5f, FMath::FRandRange(0.94f, 1.1f) * ChargePitch, 0.f, GetAttenuation());
    }
    PlayFlightWhoosh(1.25f, ChargePitch, GetAttenuation());
}

void AHouseSlipper::PlayImpact(const EHouseSlipperHit Hit, const FVector& Location, const FVector& Normal, const int32 Bounces)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    TriggerBurst(Location, Normal, false);
    USoundBase* ImpactCue = ThwackSound.Get();
    float Pitch = HouseFeel::GetRicochetPitch(Bounces);
    if (Hit == EHouseSlipperHit::EmptySpot && EmptySpotSound)
    {
        ImpactCue = EmptySpotSound.Get();
        Pitch *= FMath::FRandRange(0.88f, 1.04f);
    }
    else if (Hit == EHouseSlipperHit::Prop && PropHitSound)
    {
        ImpactCue = PropHitSound.Get();
        Pitch *= FMath::FRandRange(0.95f, 1.1f);
    }
    else if (Hit == EHouseSlipperHit::Glass && GlassTinkSound)
    {
        ImpactCue = GlassTinkSound.Get();
    }
    if (ImpactCue)
    {
        const AHouseCharacter* Thrower = GetOwner<AHouseCharacter>();
        UGameplayStatics::PlaySoundAtLocation(this, ImpactCue, Location, Thrower && Thrower->IsPlayedHere() ? 1.15f : 1.05f, Pitch, 0.f, GetAttenuation());
    }
}

void AHouseSlipper::MulticastCatch_Implementation(AHouseHider* Kid, FVector_NetQuantize Location, FVector_NetQuantizeNormal Normal)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    TriggerBurst(Location, Normal, true);
    StruckAt = Location + Normal * 5.0;
    StruckPose = FRotationMatrix::MakeFromZX(Normal, FVector::UpVector).ToQuat();
    HitStop.Begin(*this);
    HoldStruckPose();
    UpdateTickState();
    if (IsValid(Kid)) { Kid->PlayBonk(-Normal); }
    const AHouseCharacter* Thrower = GetOwner<AHouseCharacter>();
    const float Volume = Thrower && Thrower->IsPlayedHere() ? 1.48f : 1.38f;
    if (CatchBonkSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, CatchBonkSound, Location, Volume, FMath::FRandRange(0.94f, 1.08f), 0.f, GetAttenuation());
    }
    if (CatchCrackSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, CatchCrackSound, Location, Volume * 0.72f, FMath::FRandRange(1.06f, 1.20f), 0.f, GetAttenuation());
    }
}

void AHouseSlipper::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseSlipper, Flight);
    DOREPLIFETIME(AHouseSlipper, Bounce);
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
