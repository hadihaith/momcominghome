#include "HousePlaypenToy.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "HouseBots.h"
#include "HouseCage.h"
#include "HouseHider.h"
#include "HouseHighlightCapture.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace HouseToyFlight
{
    constexpr double StepSeconds = 1.0 / 60.0;
    /** Down the stairwell and all the way to the basement takes less. */
    constexpr double LongestFlight = 5.0;
    /** What rolls out slower than this along a floor stays where it is. */
    constexpr double RestSpeed = 130.0;
    /** Kept along a wall or a floor with every bounce. */
    constexpr double Grip = 0.8;
    /** How long a machine waits for the server to say that Mom was hit. */
    constexpr double WordSeconds = 0.4;
    /** A remote kid's own toy goes back into the chest if the server never throws one. */
    constexpr float UnansweredSeconds = 1.2f;
    /** Older contacts make no sound. */
    constexpr double FreshSeconds = 0.4;
    constexpr float StarSeconds = 0.5f;
    constexpr int32 StarCount = 6;

    /** As it crosses the network, so that every machine starts from exactly the same numbers. */
    FVector Round(const FVector& Exact)
    {
        return FVector(FMath::RoundToDouble(Exact.X * 10.0), FMath::RoundToDouble(Exact.Y * 10.0), FMath::RoundToDouble(Exact.Z * 10.0)) / 10.0;
    }

    FVector GetHand(const AHouseHider& Kid, const double Yaw)
    {
        return Kid.GetActorLocation() + FRotator(0.0, Yaw, 0.0).RotateVector(FVector(30.0, 0.0, -12.0));
    }
}

AHousePlaypenToyProjectile::AHousePlaypenToyProjectile()
{
    using namespace HousePlaypenToyTuning;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bAlwaysRelevant = true;
    SetReplicateMovement(false);
    SetNetDormancy(DORM_DormantAll);
    SetNetUpdateFrequency(30.f);
    SetActorEnableCollision(false);
    Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
    Body->SetupAttachment(Root);
    static ConstructorHelpers::FObjectFinder<USoundBase> SqueakAsset(TEXT("/Game/House/Audio/Mischief/SC_Squeak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RattleAsset(TEXT("/Game/House/Audio/Mischief/SC_Rattle"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FoamAsset(TEXT("/Game/House/Audio/Mischief/SC_FoamBoop"));
    Sounds = {SqueakAsset.Object, RattleAsset.Object, FoamAsset.Object};
}

void AHousePlaypenToyProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHousePlaypenToyProjectile, Course);
}

void AHousePlaypenToyProjectile::BeginPlay()
{
    Super::BeginPlay();
    Attenuation = HouseMischief::MakeAttenuation(*this, 260.f, 1500.f);
    if (!HasAuthority()) { ApplyCourse(); }
}

void AHousePlaypenToyProjectile::BuildLook()
{
    const float Down = -HousePlaypenToyTuning::Radius;
    for (int32 Index = 0; Index < static_cast<int32>(EHousePlaypenToy::Count); ++Index)
    {
        USceneComponent* Look = NewObject<USceneComponent>(this);
        Look->SetupAttachment(Body);
        Look->RegisterComponent();
        Looks.Add(Look);
    }
    USceneComponent& Duck = *Looks[static_cast<int32>(EHousePlaypenToy::RubberDuck)];
    Duck.SetRelativeLocation(FVector(0, 0, Down));
    Duck.SetRelativeScale3D(FVector(0.72));
    GetDefault<AHouseSqueakyToy>()->BuildDucky(*this, Duck);

    // Lying on its side, as rattles do.
    USceneComponent& Rattle = *Looks[static_cast<int32>(EHousePlaypenToy::BabyRattle)];
    const FLinearColor Sky(0.10f, 0.42f, 0.95f), Rose(1.f, 0.16f, 0.36f), Milk(1.f, 0.88f, 0.70f);
    AddPart(*this, Rattle, SphereMesh, FVector(8, 0, 0), FVector(18, 18, 18), Sky, 0.12f);
    AddPart(*this, Rattle, CylinderMesh, FVector(8, 0, 0), FVector(19, 19, 4), Milk, 0.12f, FRotator(90, 0, 0));
    AddPart(*this, Rattle, CylinderMesh, FVector(-8, 0, -4), FVector(4.5f, 4.5f, 18), Milk, 0.12f, FRotator(80, 0, 0));
    AddPart(*this, Rattle, SphereMesh, FVector(-17, 0, -5.5f), FVector(8, 8, 8), Rose, 0.12f);

    USceneComponent& Foam = *Looks[static_cast<int32>(EHousePlaypenToy::FoamBlock)];
    const FLinearColor Leaf(0.10f, 0.58f, 0.20f), Sun(1.f, 0.66f, 0.03f);
    AddPart(*this, Foam, CubeMesh, FVector::ZeroVector, FVector(17), Leaf, 0.10f);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, Foam, CylinderMesh, FVector(Side * 8.4f, 0, 0), FVector(11, 11, 1), Sun, 0.14f, FRotator(90, 0, 0));
        AddPart(*this, Foam, CubeMesh, FVector(0, Side * 8.4f, 0), FVector(9, 1, 9), Rose, 0.14f);
        AddPart(*this, Foam, SphereMesh, FVector(0, 0, Side * 8.4f), FVector(11, 11, 1.4f), Milk, 0.14f);
    }
    for (int32 Index = 0; Index < HouseToyFlight::StarCount; ++Index)
    {
        Stars.Add(MakeSparkle(*this, Index % 2 == 0 ? FLinearColor(1.f, 0.62f, 0.04f) : FLinearColor(1.f, 0.90f, 0.55f)));
    }
    Body->SetVisibility(false, true);
}

EHousePlaypenToy AHousePlaypenToyProjectile::PickKind(const int32 ThrowerId, const uint8 TossId)
{
    static constexpr uint8 Orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    const uint32 Order = HashCombineFast(GetTypeHash(ThrowerId), GetTypeHash(TossId / 3)) % UE_ARRAY_COUNT(Orders);
    return static_cast<EHousePlaypenToy>(Orders[Order][TossId % 3]);
}

FVector AHousePlaypenToyProjectile::FindAim(const AHouseHider& Kid, const FVector& Target)
{
    using namespace HousePlaypenToyTuning;
    const double Yaw = (Target - Kid.GetActorLocation()).Rotation().Yaw;
    const FVector Way = Target - HouseToyFlight::GetHand(Kid, Yaw);
    const double Away = FMath::Max(1.0, Way.Size2D());
    const double Pull = -Kid.GetWorld()->GetGravityZ() * GravityScale;
    const double Power = FMath::Square(static_cast<double>(TossSpeed));
    const double Reach = Power * Power - Pull * (Pull * Away * Away + 2.0 * Way.Z * Power);
    const double Pitch = Reach > 0.0 ? FMath::RadiansToDegrees(FMath::Atan2(Power - FMath::Sqrt(Reach), Pull * Away)) : 45.0;
    return FRotator(Pitch - LiftDegrees, Yaw, 0.0).Vector();
}

FHouseToyCourse AHousePlaypenToyProjectile::MakeCourse(const AHouseHider& Kid, const FVector& Way, const uint8 TossId, const double ThrownAt)
{
    using namespace HousePlaypenToyTuning;
    FRotator Look = Way.Rotation();
    Look.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Look.Pitch) + LiftDegrees, -30.0, 65.0);
    FHouseToyCourse Toss;
    Toss.State = EHouseToyState::Flying;
    Toss.TossId = TossId;
    Toss.ThrowerId = Kid.GetPlayerState() ? Kid.GetPlayerState()->GetPlayerId() : INDEX_NONE;
    Toss.Location = HouseToyFlight::Round(HouseToyFlight::GetHand(Kid, Look.Yaw));
    Toss.Velocity = HouseToyFlight::Round(Look.Vector() * TossSpeed);
    Toss.At = ThrownAt;
    return Toss;
}

void AHousePlaypenToyProjectile::Toss(AHouseHider& Kid, const FVector& Way, const uint8 TossId, const double ThrownAt)
{
    if (!HasAuthority()) { return; }
    const double Now = HouseMischief::ServerNow(GetWorld());
    GetWorldTimerManager().ClearTimer(PutAwayTimer);
    Thrower = &Kid;
    Course = MakeCourse(Kid, Way, TossId, ThrownAt > 0.0 ? FMath::Clamp(ThrownAt, Now - HouseSlipperTuning::MaxGraceSeconds, Now) : Now);
    FlushNetDormancy();
    ForceNetUpdate();
    // Last, because the part of the flight that has already happened may end at Mom.
    ApplyCourse();
}

AHousePlaypenToyProjectile* AHousePlaypenToyProjectile::Predict(AHouseHider& Kid, const FVector& Way, const uint8 TossId)
{
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Spawn.ObjectFlags |= RF_Transient;
    AHousePlaypenToyProjectile* Toy = Kid.GetWorld()->SpawnActor<AHousePlaypenToyProjectile>(Kid.GetActorLocation(), FRotator::ZeroRotator, Spawn);
    if (Toy)
    {
        Toy->bPredicted = true;
        Toy->Course = MakeCourse(Kid, Way, TossId, HouseMischief::ServerNow(Kid.GetWorld()));
        Toy->ApplyCourse();
        Toy->GetWorldTimerManager().SetTimer(Toy->PutAwayTimer, Toy, &ThisClass::PutAway, HouseToyFlight::UnansweredSeconds);
    }
    return Toy;
}

void AHousePlaypenToyProjectile::PutAway()
{
    GetWorldTimerManager().ClearTimer(PutAwayTimer);
    if (!HasAuthority() || !IsOut()) { return; }
    bFlying = false;
    Publish(EHouseToyState::Away);
    SetActorTickEnabled(true);
}

void AHousePlaypenToyProjectile::Publish(const EHouseToyState State)
{
    Course.State = State;
    Course.Bounces = static_cast<uint8>(Bounces);
    Course.bOffMom = bPassSeekers;
    Course.Location = Here = HouseToyFlight::Round(Here);
    Course.Velocity = Speed = HouseToyFlight::Round(Speed);
    Course.At = SteppedTo;
    if (IsServers())
    {
        FlushNetDormancy();
        ForceNetUpdate();
    }
}

void AHousePlaypenToyProjectile::OnRep_Course()
{
    if (HasActorBegunPlay()) { ApplyCourse(); }
}

void AHousePlaypenToyProjectile::ApplyCourse()
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    const bool bNew = Course.State != EHouseToyState::Away && (Course.TossId != ShownToss || Course.ThrowerId != ShownThrower || Size <= 0.f);
    const bool bNewHit = Course.bOffMom && (bNew || !bPassSeekers || HeldUntil > 0.0);
    SetActorTickEnabled(true);
    if (Course.State == EHouseToyState::Away)
    {
        bFlying = false;
        return;
    }
    FVector Seen = GetActorLocation() + SeenOffset;
    if (bNew)
    {
        ShownToss = Course.TossId;
        ShownThrower = Course.ThrowerId;
        Seen = Course.Location;
        Size = Course.State == EHouseToyState::Flying ? 0.5f : 1.f;
        SquashAge = StarAge = 10.f;
        Tumble = FRotator(0.0, FVector(Course.Velocity).Rotation().Yaw, 0.0).Quaternion();
        for (TActorIterator<AHousePlaypenToyProjectile> It(GetWorld()); It; ++It)
        {
            // This is the one the thrower has been watching.
            if (*It != this && It->bPredicted && It->Course.TossId == Course.TossId && It->Course.ThrowerId == Course.ThrowerId)
            {
                Seen = It->GetActorLocation() + It->SeenOffset;
                Size = It->Size;
                Tumble = It->Tumble;
                It->Destroy();
                break;
            }
        }
        for (int32 Index = 0; Index < Looks.Num(); ++Index) { Looks[Index]->SetVisibility(Index == static_cast<int32>(GetKind()), true); }
    }
    Here = Before = Course.Location;
    Speed = Course.Velocity;
    SteppedTo = Course.At;
    Bounces = Course.Bounces;
    bPassSeekers = Course.bOffMom;
    HeldUntil = 0.0;
    bFlying = Course.State == EHouseToyState::Flying;
    if (bNewHit && Now - Course.At < 1.0) { PlayHit(Here); }
    SetActorLocation(Here);
    Fly(Now);
    SeenOffset = (Seen - GetActorLocation()).GetClampedToMaxSize(500.0);
}

void AHousePlaypenToyProjectile::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bFlying) { Fly(HouseMischief::ServerNow(GetWorld())); }
    if (GetNetMode() != NM_DedicatedServer) { Animate(DeltaSeconds); }
    const bool bSettled = SeenOffset.IsNearlyZero(0.1) && StarAge > 1.f && SquashAge > 1.f && Size == (IsOut() ? 1.f : 0.f);
    if (!bFlying && (bSettled || GetNetMode() == NM_DedicatedServer))
    {
        SetActorTickEnabled(false);
        if (bPredicted && !IsOut()) { Destroy(); }
    }
}

void AHousePlaypenToyProjectile::Fly(const double Now)
{
    using namespace HouseToyFlight;
    if (HeldUntil > 0.0)
    {
        if (Now < HeldUntil) { return; }
        // No word from the server: it flew past her, and has some catching up to do.
        const FVector Seen = GetActorLocation() + SeenOffset;
        HeldUntil = 0.0;
        bPassSeekers = true;
        Fly(Now);
        SeenOffset = Seen - GetActorLocation();
        return;
    }
    while (bFlying && HeldUntil <= 0.0 && SteppedTo + StepSeconds <= Now)
    {
        if (SteppedTo > Course.At + LongestFlight)
        {
            bFlying = false;
            if (IsServers()) { PutAway(); }
            return;
        }
        Before = Here;
        SteppedTo += StepSeconds;
        StepOn();
    }
    SetActorLocation(bFlying ? FMath::Lerp(Before, Here, FMath::Clamp((Now - SteppedTo) / StepSeconds, 0.0, 1.0)) : Here);
}

void AHousePlaypenToyProjectile::StepOn()
{
    using namespace HouseToyFlight;
    using namespace HousePlaypenToyTuning;
    const FVector Start = Here;
    const FVector Fall(0.0, 0.0, GetWorld()->GetGravityZ() * GravityScale * StepSeconds);
    const FVector End = Start + (Speed + 0.5 * Fall) * StepSeconds;
    Speed += Fall;

    // Walls, floors and furniture alone, and not the playpen it is thrown out of.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HousePlaypenToy), false, this);
    for (const AHouseCage* Cage : UHouseWorldRegistry::Get<AHouseCage>(GetWorld())) { Query.AddIgnoredActor(Cage); }
    FCollisionResponseContainer Solid(ECR_Ignore);
    Solid.SetResponse(ECC_WorldStatic, ECR_Block);
    FHitResult Hit;
    const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_WorldDynamic, FCollisionShape::MakeSphere(Radius), Query,
        FCollisionResponseParams(Solid));
    Here = !bHit ? End : Hit.bStartPenetrating ? Start + Hit.Normal * (Hit.PenetrationDepth + 0.5) : Hit.Location + Hit.Normal * 0.1;

    FVector Contact, Away;
    if (AHouseSeeker* Seeker = bPassSeekers ? nullptr : FindSeeker(Start, Contact, Away))
    {
        MeetSeeker(*Seeker, Contact, Away);
        return;
    }
    const double Into = bHit ? -(Speed | Hit.Normal) : 0.0;
    if (Into <= 0.0)
    {
        return;
    }
    const FVector Along = Speed + Hit.Normal * Into;
    const bool bFloor = Hit.Normal.Z > 0.6;
    if (bFloor && (Bounces >= MaxBounces || Into < RestSpeed))
    {
        Speed = FVector::ZeroVector;
        Land();
    }
    else if (Bounces >= MaxBounces)
    {
        // Out of bounces: down the wall.
        Speed = Along * 0.5;
    }
    else
    {
        Speed = Along * Grip + Hit.Normal * (Into * Bounciness);
        ++Bounces;
        Bounce(Into);
    }
}

AHouseSeeker* AHousePlaypenToyProjectile::FindSeeker(const FVector& Start, FVector& OutContact, FVector& OutAway) const
{
    for (AHouseSeeker* Seeker : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
    {
        const UCapsuleComponent& Capsule = *Seeker->GetCapsuleComponent();
        const FVector Middle = Capsule.GetComponentLocation();
        const FVector Half(0.0, 0.0, Capsule.GetScaledCapsuleHalfHeight_WithoutHemisphere());
        FVector OnPath, OnBody;
        FMath::SegmentDistToSegmentSafe(Start, Here, Middle - Half, Middle + Half, OnPath, OnBody);
        const FVector Out = Start - OnBody;
        if (FVector::DistSquared(OnPath, OnBody) < FMath::Square(Capsule.GetScaledCapsuleRadius() + HousePlaypenToyTuning::Radius) && (Speed | Out) < 0.0)
        {
            OutAway = Out.GetSafeNormal2D();
            OutContact = OnPath;
            return Seeker;
        }
    }
    return nullptr;
}

void AHousePlaypenToyProjectile::MeetSeeker(AHouseSeeker& Seeker, const FVector& Contact, const FVector& Away)
{
    Here = Before = Contact;
    if (!IsServers())
    {
        HeldUntil = SteppedTo + HouseToyFlight::WordSeconds;
        return;
    }
    // Boing. Nothing happens to her but the noise.
    Speed = Away * 210.0 + FVector(0, 0, 170);
    bPassSeekers = true;
    Publish(EHouseToyState::Flying);
    PlayHit(Here);
    HouseBots::MakeNoise(*this, Here, EHouseNoise::ToySqueak);
    AHousePlayerState* Pelter = Thrower.IsValid() ? Thrower->GetPlayerState<AHousePlayerState>() : nullptr;
    if (Pelter && ++Pelter->ToyHits == HousePlaypenToyTuning::PolaroidHits)
    {
        UHouseHighlightCaptureSubsystem::Report(GetWorld(), EHouseHighlight::ToyPelting, &Seeker, Thrower.Get(), Here, Away.RotateAngleAxis(35.0, FVector::UpVector));
    }
}

void AHousePlaypenToyProjectile::Bounce(const double IntoSpeed)
{
    SquashAge = 0.f;
    Squeak(FMath::GetMappedRangeValueClamped(FVector2D(100.0, 700.0), FVector2D(0.25, 0.7), IntoSpeed));
    if (IsServers()) { HouseBots::MakeNoise(*this, Here, EHouseNoise::ToySqueak); }
}

void AHousePlaypenToyProjectile::Land()
{
    bFlying = false;
    Before = Here;
    if (IsServers())
    {
        Publish(EHouseToyState::Landed);
        GetWorldTimerManager().SetTimer(PutAwayTimer, this, &ThisClass::PutAway, HousePlaypenToyTuning::LandedSeconds);
    }
}

void AHousePlaypenToyProjectile::PlayHit(const FVector& Where)
{
    StarsAt = Where;
    StarAge = 0.f;
    SquashAge = 0.f;
    Squeak(1.f);
}

void AHousePlaypenToyProjectile::Squeak(const float Volume)
{
    USoundBase* Sound = Sounds[static_cast<int32>(GetKind())];
    if (Sound && GetNetMode() != NM_DedicatedServer && HouseMischief::ServerNow(GetWorld()) - SteppedTo < HouseToyFlight::FreshSeconds)
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, Here, Volume, FMath::FRandRange(0.92f, 1.16f), 0.f, Attenuation);
    }
}

void AHousePlaypenToyProjectile::Animate(const float DeltaSeconds)
{
    SeenOffset *= FMath::Exp(-14.0 * DeltaSeconds);
    Size = FMath::FInterpConstantTo(Size, IsOut() ? 1.f : 0.f, DeltaSeconds, IsOut() ? 6.f : 4.f);
    if (bFlying && HeldUntil <= 0.0)
    {
        const FVector Axis = (FVector::UpVector ^ Speed).GetSafeNormal();
        Tumble = FQuat(Axis.IsNearlyZero() ? FVector::RightVector : Axis, DeltaSeconds * FMath::Min(11.0, Speed.Size() * 0.012)) * Tumble;
    }
    else
    {
        Tumble = FMath::QInterpTo(Tumble, FRotator(0.0, Tumble.Rotator().Yaw, 0.0).Quaternion(), DeltaSeconds, 14.f);
    }
    // Flattened by the knock, then a jelly wobble.
    SquashAge += DeltaSeconds;
    const float Squash = SquashAge < 1.f ? FMath::Exp(-SquashAge * 7.f) * FMath::Cos(SquashAge * 26.f) : 0.f;
    Body->SetRelativeLocationAndRotation(SeenOffset, Tumble);
    Body->SetRelativeScale3D(Size * FVector(1.f + 0.24f * Squash, 1.f + 0.24f * Squash, 1.f - 0.45f * Squash));
    if (USceneComponent* Look = Looks.IsEmpty() ? nullptr : Looks[static_cast<int32>(GetKind())].Get(); Look && Look->IsVisible() != Size > 0.f)
    {
        Look->SetVisibility(Size > 0.f, true);
    }

    StarAge += DeltaSeconds;
    const float Done = StarAge / HouseToyFlight::StarSeconds;
    for (int32 Index = 0; Index < Stars.Num(); ++Index)
    {
        UStaticMeshComponent& Star = *Stars[Index];
        if (Star.IsVisible() != Done < 1.f) { Star.SetVisibility(Done < 1.f); }
        if (Done < 1.f)
        {
            const double Angle = UE_DOUBLE_TWO_PI * Index / Stars.Num() + 0.4;
            const double Reach = 46.0 * (1.0 - FMath::Square(1.0 - Done));
            Star.SetWorldLocationAndRotation(StarsAt + FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, 14.0 + Reach * (0.5 + 0.35 * (Index % 3))),
                FRotator(Done * 300.0, Index * 47.0, 45.0));
            Star.SetWorldScale3D(FVector(0.065 * (1.f - Done * Done)));
        }
    }
}
