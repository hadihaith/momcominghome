#include "HouseSlipper.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseGameMode.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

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
    Contact->InitSphereRadius(14.f);
    Contact->SetCollisionObjectType(ECC_WorldDynamic);
    Contact->SetCollisionResponseToAllChannels(ECR_Block);
    Contact->SetGenerateOverlapEvents(false);
    Contact->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Sole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sole"));
    Sole->SetupAttachment(Contact);
    Sole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sole->SetCastShadow(true);
    Sole->SetRelativeScale3D(FVector(.55, .25, .065));

    Strap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Strap"));
    Strap->SetupAttachment(Contact);
    Strap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Strap->SetCastShadow(true);
    Strap->SetRelativeLocation(FVector(9, 0, 5));
    Strap->SetRelativeScale3D(FVector(.22, .27, .18));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Oval(TEXT("/Engine/BasicShapes/Sphere"));
    if (Oval.Succeeded())
    {
        Sole->SetStaticMesh(Oval.Object);
        Strap->SetStaticMesh(Oval.Object);
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TrailMatAsset(TEXT("/Game/House/Materials/M_Yellow"));
    TrailMaterial = TrailMatAsset.Object;

    for (int32 i = 0; i < 6; ++i)
    {
        UStaticMeshComponent* Bead = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TrailBead%d"), i));
        Bead->SetupAttachment(Contact);
        Bead->SetUsingAbsoluteLocation(true);
        Bead->SetUsingAbsoluteRotation(true);
        Bead->SetUsingAbsoluteScale(true);
        Bead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bead->SetCastShadow(false);
        Bead->SetVisibility(false);
        if (Oval.Succeeded())
        {
            Bead->SetStaticMesh(Oval.Object);
        }
        if (TrailMaterial)
        {
            Bead->SetMaterial(0, TrailMaterial);
        }
        TrailBeads.Add(Bead);
    }

    Projectile = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
    Projectile->SetUpdatedComponent(Contact);
    Projectile->ProjectileGravityScale = FlightGravityScale;
    Projectile->bRotationFollowsVelocity = true;
    Projectile->bAutoActivate = false;
    Projectile->OnProjectileStop.AddDynamic(this, &ThisClass::OnStopped);

    static ConstructorHelpers::FObjectFinder<USoundBase> ThrowSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FlightWhooshAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_1-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BonkSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Punch_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> MissSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Hit_Generic_5-1_Cue"));
    ThrowSound = ThrowSoundAsset.Object;
    FlightWhooshSound = FlightWhooshAsset.Object;
    CatchBonkSound = BonkSoundAsset.Object;
    MissHitSound = MissSoundAsset.Object;
}

void AHouseSlipper::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
    {
        ReturnToHand();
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

void AHouseSlipper::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bInFlight)
    {
        FlightTime += DeltaSeconds;
        const float LaunchAlpha = FMath::Clamp(FlightTime / 0.08f, 0.f, 1.f);
        const float RollDeg = FMath::Sin(FlightTime * 28.f) * 10.f;
        const float PitchDeg = FMath::Sin(FlightTime * 19.f) * 2.5f;
        const FQuat FlightQuat = FRotator(PitchDeg, 0.f, RollDeg).Quaternion();
        const float ScaleMult = FMath::Lerp(1.0f, 1.55f, LaunchAlpha);
        const float StretchX = FMath::Lerp(1.0f, 1.15f, LaunchAlpha);

        Sole->SetVisibility(true);
        Strap->SetVisibility(true);
        Sole->SetRelativeRotation(FlightQuat);
        Sole->SetRelativeScale3D(FVector(0.55f * ScaleMult * StretchX, 0.25f * ScaleMult, 0.065f * ScaleMult));
        Strap->SetRelativeLocationAndRotation(
            FlightQuat.RotateVector(FVector(9.f * ScaleMult * StretchX, 0.f, 5.f * ScaleMult)),
            FlightQuat);
        Strap->SetRelativeScale3D(FVector(0.22f * ScaleMult * StretchX, 0.27f * ScaleMult, 0.18f * ScaleMult));

        TrailSampleTimer += DeltaSeconds;
        if (TrailHistory.IsEmpty() || TrailSampleTimer >= 0.014f)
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
                const float Alpha = static_cast<float>(i) / FMath::Max(1, TrailBeads.Num() - 1);
                const float BeadScale = FMath::Lerp(0.24f, 0.07f, Alpha);
                Bead->SetWorldLocation(TrailHistory[i + 1]);
                Bead->SetWorldScale3D(FVector(BeadScale));
                Bead->SetVisibility(true);
            }
            else
            {
                Bead->SetVisibility(false);
            }
        }
    }
    else if (FlightTime > 0.f || !TrailHistory.IsEmpty())
    {
        FlightTime = 0.f;
        Sole->SetRelativeRotation(FQuat::Identity);
        Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f));
        Strap->SetRelativeLocationAndRotation(FVector(9.f, 0.f, 5.f), FQuat::Identity);
        Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f));
        ResetTrail();
        SetActorTickEnabled(false);
    }
}

void AHouseSlipper::OnRep_InFlight()
{
    if (bInFlight)
    {
        SetActorTickEnabled(true);
    }
    else
    {
        FlightTime = 0.f;
        Sole->SetRelativeRotation(FQuat::Identity);
        Sole->SetRelativeScale3D(FVector(0.55f, 0.25f, 0.065f));
        Strap->SetRelativeLocationAndRotation(FVector(9.f, 0.f, 5.f), FQuat::Identity);
        Strap->SetRelativeScale3D(FVector(0.22f, 0.27f, 0.18f));
        ResetTrail();
        SetActorTickEnabled(false);
    }
}

void AHouseSlipper::ReturnToHand()
{
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    if (!HasAuthority() || !Seeker)
    {
        return;
    }

    GetWorldTimerManager().ClearTimer(ReturnTimer);
    bInFlight = false;
    OnRep_InFlight();
    Projectile->StopMovementImmediately();
    Projectile->Deactivate();
    Contact->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
    FlushNetDormancy();
    ForceNetUpdate();
    Seeker->ForceNetUpdate();
}

void AHouseSlipper::Throw(const FVector& Direction)
{
    AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner());
    const FVector LaunchDir = Direction.GetSafeNormal();
    if (!HasAuthority() || !Seeker || bInFlight || LaunchDir.IsNearlyZero())
    {
        return;
    }

    FlightTime = 0.f;
    ResetTrail();
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    SetActorRotation(LaunchDir.Rotation());
    Contact->IgnoreActorWhenMoving(Seeker, true);
    bInFlight = true;
    OnRep_InFlight();
    Contact->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Projectile->SetUpdatedComponent(Contact);
    Projectile->ProjectileGravityScale = FlightGravityScale;
    Projectile->Velocity = LaunchDir * ThrowSpeed;
    Projectile->Activate(true);
    MulticastPlaySlipperSound(0, GetActorLocation());
    FlushNetDormancy();
    ForceNetUpdate();
    GetWorldTimerManager().SetTimer(ReturnTimer, this, &ThisClass::ReturnToHand, FlightLimit);
}

void AHouseSlipper::OnStopped(const FHitResult& Hit)
{
    if (!HasAuthority() || !bInFlight)
    {
        return;
    }

    bool bCaught = false;
    if (AHouseSpot* Spot = Cast<AHouseSpot>(Hit.GetActor()))
    {
        bCaught = Spot->HandleSlipperImpact(Hit.ImpactPoint);
    }
    else
    {
        AHouseHider* Hider = Cast<AHouseHider>(Hit.GetActor());
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            bCaught = Mode->Catch(Hider);
        }
    }

    if (!IsActorBeingDestroyed())
    {
        MulticastPlaySlipperSound(bCaught ? 1 : 2, Hit.ImpactPoint);
        if (AHouseSeeker* Seeker = Cast<AHouseSeeker>(GetOwner()); !bCaught && IsValid(Seeker))
        {
            Seeker->Stun();
        }
        ReturnToHand();
    }
}

void AHouseSlipper::MulticastPlaySlipperSound_Implementation(uint8 SoundType, FVector_NetQuantize Location)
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

    if (SoundType == 0)
    {
        if (bLocalThrower)
        {
            if (ThrowSound)
            {
                UGameplayStatics::PlaySound2D(this, ThrowSound, 1.4f, FMath::FRandRange(0.95f, 1.08f));
            }
            if (FlightWhooshSound)
            {
                UGameplayStatics::PlaySound2D(this, FlightWhooshSound, 0.95f, FMath::FRandRange(0.98f, 1.08f));
            }
        }
        else
        {
            if (ThrowSound)
            {
                UGameplayStatics::PlaySoundAtLocation(this, ThrowSound, Location, 1.5f, FMath::FRandRange(0.94f, 1.1f), 0.f, SlipperAttenuation);
            }
            if (FlightWhooshSound)
            {
                UGameplayStatics::SpawnSoundAttached(FlightWhooshSound, Contact, NAME_None, FVector::ZeroVector,
                    EAttachLocation::KeepRelativeOffset, true, 1.25f, FMath::FRandRange(0.95f, 1.1f), 0.f, SlipperAttenuation);
            }
        }
        return;
    }

    if (USoundBase* ImpactSound = SoundType == 1 ? CatchBonkSound : MissHitSound)
    {
        const float Vol = bLocalThrower ? 1.45f : 1.35f;
        UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Location, Vol, FMath::FRandRange(0.92f, 1.12f), 0.f, SlipperAttenuation);
    }
}

void AHouseSlipper::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseSlipper, bInFlight);
}
