#include "HouseNannyCam.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HouseBots.h"
#include "HouseDisguise.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseSpot.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr int32 CamPuffCount = 6;
    constexpr float GlintLength = 105.f;
    /** A cam on a wall looks at least this far away from it. */
    const double LeastTurnedOut = FMath::Sin(FMath::DegreesToRadians(20.0));

    double GetConeCosine() { return FMath::Cos(FMath::DegreesToRadians(0.5 * HouseNannyCamTuning::ConeDegrees)); }

    /** Room in front of the lens, up to 160 cm. */
    double GetClearance(const UWorld& World, const FVector& Lens, const FVector& Way, const FCollisionQueryParams& Query)
    {
        FHitResult Hit;
        return World.LineTraceSingleByChannel(Hit, Lens, Lens + Way * 160.0, ECC_Visibility, Query) ? Hit.Distance : 160.0;
    }
}

AHouseNannyCam::AHouseNannyCam()
{
    bAlwaysRelevant = true;
    Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
    Body->SetupAttachment(GetRootComponent());
    Stand = CreateDefaultSubobject<USceneComponent>(TEXT("Stand"));
    Stand->SetupAttachment(Body);
    Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
    Head->SetupAttachment(Body);
    Sticker = CreateDefaultSubobject<USceneComponent>(TEXT("Sticker"));
    Sticker->SetupAttachment(Head);
    Sticker->SetRelativeLocation(FVector(12.5, 0, 0));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeAsset(TEXT("/Engine/BasicShapes/Cone"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlintAsset(TEXT("/Game/House/Materials/M_CamGlint"));
    Glint = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glint"));
    Glint->SetupAttachment(Head);
    Glint->SetStaticMesh(ConeAsset.Object);
    Glint->SetMaterial(0, GlintAsset.Object);
    Glint->SetCollisionProfileName(TEXT("NoCollision"));
    Glint->SetGenerateOverlapEvents(false);
    Glint->SetCanEverAffectNavigation(false);
    Glint->SetCastShadow(false);
    Glint->SetCullDistance(1600.f);
    // The mesh stands on its base with the tip up. Here the tip is at the lens and it opens the way the cam looks.
    const float Wide = GlintLength * FMath::Tan(FMath::DegreesToRadians(0.5f * HouseNannyCamTuning::ConeDegrees)) / 50.f;
    Glint->SetRelativeLocationAndRotation(FVector(9.f + 0.5f * GlintLength, 0, 0), FRotator(90, 0, 0));
    Glint->SetRelativeScale3D(FVector(Wide, Wide, GlintLength / 100.f));

    static ConstructorHelpers::FObjectFinder<USoundBase> BootAsset(TEXT("/Game/House/Audio/Detective/SC_CamBoot"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StickerAsset(TEXT("/Game/House/Audio/Detective/SC_StickerSlap"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RecallAsset(TEXT("/Game/House/Audio/Detective/SC_CamOff"));
    BootSound = BootAsset.Object;
    StickerSound = StickerAsset.Object;
    RecallSound = RecallAsset.Object;
}

void AHouseNannyCam::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseNannyCam, State);
    DOREPLIFETIME_CONDITION(AHouseNannyCam, Number, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHouseNannyCam, PlacedAt, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHouseNannyCam, Normal, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHouseNannyCam, Hand, COND_InitialOnly);
}

// ---------------------------------------------------------------------------------------------------------------
// Putting it up and taking it down
// ---------------------------------------------------------------------------------------------------------------

bool AHouseNannyCam::FindMount(const AHouseSeeker& Mom, const FVector& Point, const FVector& Aim, const float Slack, FHouseCamMount& OutMount)
{
    using namespace HouseNannyCamTuning;
    const UWorld* World = Mom.GetWorld();
    const FVector Eye = Mom.GetPawnViewLocation(), Way = (Point - Eye).GetSafeNormal();
    if (!World || Way.IsZero() || FVector::DistSquared(Eye, Point) > FMath::Square(PlaceRange + Slack))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCamMount), false, &Mom);
    TArray<AActor*> Held;
    Mom.GetAttachedActors(Held, true, true);
    Query.AddIgnoredActors(Held);
    FHitResult Hit;
    if (!World->LineTraceSingleByChannel(Hit, Eye, Point + Way * 12.0, ECC_Visibility, Query) || Hit.bStartPenetrating ||
        FVector::DistSquared(Hit.ImpactPoint, Point) > FMath::Square(14.0))
    {
        return false;
    }
    // Nothing that moves, and no ceiling.
    const UPrimitiveComponent* Surface = Hit.GetComponent();
    const double Up = Hit.ImpactNormal.Z;
    const double Feet = Mom.GetActorLocation().Z - Mom.GetSimpleCollisionHalfHeight();
    const double High = Hit.ImpactPoint.Z - Feet;
    if (!Surface || Surface->Mobility == EComponentMobility::Movable || Up < -0.3 || High < MinHeight || High > MaxHeight)
    {
        return false;
    }
    const bool bOnTop = Up > 0.7;
    const FVector Flat = Aim.GetSafeNormal2D();
    OutMount.Place = Hit.ImpactPoint;
    OutMount.Normal = bOnTop ? FVector::UpVector : Hit.ImpactNormal.GetSafeNormal2D();
    if (Flat.IsZero() || OutMount.Normal.IsZero())
    {
        return false;
    }
    FVector Look = Flat;
    const FVector Lens = OutMount.Place + OutMount.Normal * 16.0;
    if (bOnTop)
    {
        // Along her aim, or the nearest way to it that is not up against a wall.
        double Best = 0.0;
        for (const double Turn : {0.0, 30.0, -30.0, 60.0, -60.0, 90.0, -90.0, 135.0, -135.0, 180.0})
        {
            const FVector Try = Flat.RotateAngleAxis(Turn, FVector::UpVector);
            const double Clear = GetClearance(*World, Lens, Try, Query);
            if (Clear > Best + 1.0)
            {
                Look = Try;
                Best = Clear;
            }
            if (Best >= 150.0) { break; }
        }
    }
    else
    {
        // Mom aims into the wall, so the lens looks where her aim would bounce to, and never along the wallpaper.
        Look = Flat - 2.0 * FMath::Min(0.0, FVector::DotProduct(Flat, OutMount.Normal)) * OutMount.Normal;
        const double Out = FVector::DotProduct(Look, OutMount.Normal);
        const FVector Along = (Look - Out * OutMount.Normal).GetSafeNormal();
        if (Out < LeastTurnedOut) { Look = Along * FMath::Sqrt(1.0 - LeastTurnedOut * LeastTurnedOut) + OutMount.Normal * LeastTurnedOut; }
        // No room for the housing between the wall and whatever stands in front of it.
        if (GetClearance(*World, OutMount.Place + OutMount.Normal, OutMount.Normal, Query) < 24.0)
        {
            return false;
        }
    }
    // Tilted so that a kid five metres away is in the middle of the picture.
    const double Tilt = FMath::RadiansToDegrees(FMath::Atan2(High - 70.0, 500.0));
    OutMount.Facing = FRotator(-FMath::Clamp(Tilt, -6.0, 30.0), Look.Rotation().Yaw, 0.0);
    return true;
}

TArray<AHouseNannyCam*, TInlineAllocator<4>> AHouseNannyCam::GetActive(const UWorld* World)
{
    TArray<AHouseNannyCam*, TInlineAllocator<4>> Cams;
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(World))
    {
        if (AHouseNannyCam* Cam = Cast<AHouseNannyCam>(Pickup); Cam && !Cam->State.bRecalled && !Cam->IsActorBeingDestroyed()) { Cams.Add(Cam); }
    }
    Cams.Sort([](const AHouseNannyCam& A, const AHouseNannyCam& B) { return A.Number < B.Number; });
    return Cams;
}

AHouseNannyCam* AHouseNannyCam::Place(const AHouseSeeker& Mom, const FHouseCamMount& Mount)
{
    UWorld* World = Mom.GetWorld();
    if (!World || !Mom.HasAuthority())
    {
        return nullptr;
    }
    const auto Cams = GetActive(World);
    uint8 Free = 1;
    if (Cams.Num() >= HouseNannyCamTuning::MaxActiveCams)
    {
        AHouseNannyCam* Oldest = Cams[0];
        for (AHouseNannyCam* Cam : Cams) { if (Cam->PlacedAt < Oldest->PlacedAt) { Oldest = Cam; } }
        Free = Oldest->Number;
        Oldest->Recall();
    }
    else
    {
        while (Cams.ContainsByPredicate([Free](const AHouseNannyCam* Cam) { return Cam->Number == Free; })) { ++Free; }
    }
    const FTransform At(Mount.Facing, Mount.Place);
    AHouseNannyCam* Cam = World->SpawnActorDeferred<AHouseNannyCam>(StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Cam)
    {
        Cam->Number = Free;
        Cam->Normal = Mount.Normal;
        Cam->PlacedAt = HouseMischief::ServerNow(World);
        Cam->Hand = Mom.GetActorLocation() + Mom.GetActorForwardVector() * 45.0 + Mom.GetActorRightVector() * 30.0 + FVector(0, 0, 40);
        Cam->FinishSpawning(At);
    }
    return Cam;
}

void AHouseNannyCam::Change()
{
    State.ChangedAt = HouseMischief::ServerNow(GetWorld());
    ApplyState();
    ForceNetUpdate();
}

void AHouseNannyCam::Recall()
{
    if (HasAuthority() && !State.bRecalled)
    {
        State.bRecalled = true;
        StopHolding();
        Change();
        SetLifeSpan(HouseNannyCamTuning::RecallSeconds + 0.35f);
    }
}

void AHouseNannyCam::SetStickered(const bool bStickered)
{
    if (HasAuthority() && State.bStickered != bStickered)
    {
        State.bStickered = bStickered;
        Change();
    }
}

const TCHAR* AHouseNannyCam::GetMomPrompt(const AHouseSeeker& Mom) const
{
    return !IsAvailable() && !GetHolder() ? nullptr : State.bStickered ? TEXT("Peel sticker") : TEXT("Take cam");
}

void AHouseNannyCam::UseByMom(AHouseSeeker& Mom)
{
    if (State.bStickered) { SetStickered(false); }
    else { Recall(); }
}

// ---------------------------------------------------------------------------------------------------------------
// Kids against it
// ---------------------------------------------------------------------------------------------------------------

bool AHouseNannyCam::IsUsableBy(const AHouseHider& Kid) const
{
    return IsAvailable() && !State.bStickered && !IsInCone(Kid.GetActorLocation());
}

void AHouseNannyCam::FinishHold(AHouseHider& Kid)
{
    SetStickered(true);
    Kid.ReachOut();
}

void AHouseNannyCam::Smell(const AActor& Source, const FVector& Where)
{
    if (!Source.HasAuthority())
    {
        return;
    }
    const double Now = HouseMischief::ServerNow(Source.GetWorld());
    for (AHouseNannyCam* Cam : GetActive(Source.GetWorld()))
    {
        const FVector Lens = Cam->GetLens();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCamSmell), false, &Source);
        Query.AddIgnoredActor(Cam);
        // It rises to the height of the lens before it drifts over.
        const FVector Cloud(Where.X, Where.Y, FMath::Clamp(Lens.Z, Where.Z, Where.Z + HouseFixtureTuning::Tiptoe));
        if (FVector::DistSquared2D(Where, Lens) > FMath::Square(HouseNannyCamTuning::FogRange) || FMath::Abs(Lens.Z - Where.Z) > HouseFixtureTuning::Height ||
            Source.GetWorld()->LineTraceTestByChannel(Cloud, Lens, ECC_Visibility, Query))
        {
            continue;
        }
        const bool bWasClear = !Cam->IsFogged();
        Cam->State.FoggedUntil = Now + HouseNannyCamTuning::FogSeconds;
        Cam->Change();
        if (bWasClear) { Cam->Raise(EHouseCamAlert::Panic, Lens); }
    }
}

bool AHouseNannyCam::IsFogged() const { return HouseMischief::ServerNow(GetWorld()) < State.FoggedUntil; }

// ---------------------------------------------------------------------------------------------------------------
// Watching
// ---------------------------------------------------------------------------------------------------------------

bool AHouseNannyCam::IsInCone(const FVector& Point) const
{
    const FVector Way = Point - GetLens();
    return Way.SizeSquared() <= FMath::Square(HouseNannyCamTuning::SightRange) &&
        FVector::DotProduct(Way.GetSafeNormal(), GetActorForwardVector()) >= GetConeCosine();
}

bool AHouseNannyCam::SeesWalking(const AHouseHider& Kid) const
{
    if (State.bStickered || IsFogged() || Kid.bIsCrouched || !Kid.IsFreeOnFoot() || Kid.GetDisguise()->IsDisguised() ||
        Kid.GetVelocity().SizeSquared2D() < FMath::Square(HouseNannyCamTuning::WalkSpeed))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCamSight), false, this);
    Query.AddIgnoredActor(&Kid);
    for (const FVector& Point : {Kid.GetActorLocation(), Kid.GetPawnViewLocation()})
    {
        if (IsInCone(Point) && !GetWorld()->LineTraceTestByChannel(GetLens(), Point, ECC_Visibility, Query)) { return true; }
    }
    return false;
}

void AHouseNannyCam::Watch()
{
    using namespace HouseNannyCamTuning;
    for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (!Kid->IsInPlay() || !Kid->IsFreeOnFoot())
        {
            continue;
        }
        const FVector Where = Kid->GetActorLocation();
        const FVector Lens = GetLens();
        if (!Kid->bIsCrouched && Kid->GetVelocity().SizeSquared2D() > FMath::Square(RunSpeed) &&
            FVector::DistSquared(Where, Lens) <= FMath::Square(NoiseRange) && FMath::Abs(Where.Z - Lens.Z) < StoreyHeight)
        {
            Raise(EHouseCamAlert::Running, Where);
        }
        else if (SeesWalking(*Kid))
        {
            Raise(EHouseCamAlert::Seen, Where);
        }
    }
}

void AHouseNannyCam::Hear(const AActor& Source, const FVector& Where, const EHouseCamAlert Kind)
{
    using namespace HouseNannyCamTuning;
    if (!Source.HasAuthority())
    {
        return;
    }
    for (AHouseNannyCam* Cam : GetActive(Source.GetWorld()))
    {
        const FVector Lens = Cam->GetLens();
        if (FVector::DistSquared(Where, Lens) <= FMath::Square(NoiseRange) && FMath::Abs(Where.Z - Lens.Z) < StoreyHeight) { Cam->Raise(Kind, Where); }
    }
}

void AHouseNannyCam::Raise(const EHouseCamAlert Kind, const FVector& Where)
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Game || Game->Round.Phase != EHousePhase::Hunt || (Now < QuietUntil && Kind != EHouseCamAlert::Panic))
    {
        return;
    }
    QuietUntil = Now + HouseNannyCamTuning::AlertCooldownSeconds;
    ++AlertCount;
    const HouseRooms::FRoom Room = HouseRooms::Find(Where);
    for (AHouseSeeker* Seeker : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
    {
        Seeker->ClientCamAlert(Number, Kind, Room.Name, Room.Center);
    }
    HouseBots::MakeNoise(*this, Where, EHouseNoise::CamPing);
}

// ---------------------------------------------------------------------------------------------------------------
// Looks
// ---------------------------------------------------------------------------------------------------------------

void AHouseNannyCam::BeginPlay()
{
    Super::BeginPlay();
    ApplyState();
    if (GetNetMode() != NM_DedicatedServer && HouseMischief::IsFresh(GetWorld(), PlacedAt))
    {
        UGameplayStatics::PlaySoundAtLocation(this, BootSound, GetLens(), 0.8f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 220.f, 1000.f));
    }
}

void AHouseNannyCam::BuildLook()
{
    const FLinearColor Shell(0.86f, 0.86f, 0.80f), Mint(0.24f, 0.62f, 0.52f), Ink(0.012f, 0.013f, 0.018f), Glass(0.05f, 0.09f, 0.16f);
    const float Out = GetStandoff();
    Stand->SetWorldLocationAndRotation(GetActorLocation(), FRotationMatrix::MakeFromZ(Normal).Rotator());
    AddPart(*this, *Stand, CylinderMesh, FVector(0, 0, 1), FVector(13, 13, 2), Shell);
    AddPart(*this, *Stand, CylinderMesh, FVector(0, 0, 0.5f * Out), FVector(3.6f, 3.6f, Out), Mint);

    Head->SetWorldLocationAndRotation(GetActorLocation() + Normal * Out, GetActorRotation());
    const FRotator Forward(90, 0, 0);
    AddPart(*this, *Head, SphereMesh, FVector::ZeroVector, FVector(18), Shell);
    AddPart(*this, *Head, CylinderMesh, FVector(5.4f, 0, 0), FVector(16, 16, 4), Mint, 0.f, Forward);
    AddPart(*this, *Head, CylinderMesh, FVector(6.6f, 0, 0), FVector(12.5f, 12.5f, 4), Ink, 0.f, Forward);
    AddPart(*this, *Head, SphereMesh, FVector(7.4f, 0, 0), FVector(6, 7.5f, 7.5f), Glass, 0.15f);
    AddPart(*this, *Head, SphereMesh, FVector(10.1f, -1.3f, 1.5f), FVector(1.2f), FLinearColor::White, 0.5f);
    AddPart(*this, *Head, CylinderMesh, FVector(-5, 4, 12), FVector(1.5f, 1.5f, 11), Ink, 0.f, FRotator(8, 0, -14));
    AddPart(*this, *Head, SphereMesh, FVector(-5.8f, 5.4f, 17.6f), FVector(2.8f), Mint);
    UStaticMeshComponent* Led = AddLoosePart(*this, *Head, SphereMesh, FVector(8.4f, 3.9f, 3.9f), FVector(2.2f), FLinearColor(1.f, 0.015f, 0.01f), 1.f);
    Led->SetCastShadow(false);
    Light = Cast<UMaterialInstanceDynamic>(Led->GetMaterial(0));

    const FLinearColor Dino(0.10f, 0.55f, 0.14f), Spikes(0.95f, 0.42f, 0.05f);
    AddPart(*this, *Sticker, CylinderMesh, FVector::ZeroVector, FVector(17, 17, 0.6f), FLinearColor(0.92f, 0.90f, 0.82f), 0.f, Forward);
    AddPart(*this, *Sticker, SphereMesh, FVector(0.3f, 0.6f, -1.6f), FVector(1, 9, 6), Dino);
    AddPart(*this, *Sticker, SphereMesh, FVector(0.3f, -3.4f, 1.6f), FVector(1, 2.6f, 6.4f), Dino, 0.f, FRotator(0, 0, 18));
    AddPart(*this, *Sticker, SphereMesh, FVector(0.4f, -4.6f, 4.4f), FVector(1, 4.6f, 2.8f), Dino);
    AddPart(*this, *Sticker, SphereMesh, FVector(0.3f, 5.6f, -2.2f), FVector(1, 5, 2), Dino, 0.f, FRotator(0, 0, -24));
    for (const float Leg : {-1.6f, 2.8f}) { AddPart(*this, *Sticker, CubeMesh, FVector(0.4f, Leg, -5), FVector(0.8f, 1.8f, 3), Dino); }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        AddPart(*this, *Sticker, CubeMesh, FVector(0.4f, -1.6f + 2.1f * Index, 1.7f - 0.35f * Index * Index), FVector(0.8f, 1.7f, 1.7f), Spikes, 0.f, FRotator(0, 0, 45));
    }
    AddPart(*this, *Sticker, SphereMesh, FVector(0.9f, -5.2f, 4.9f), FVector(0.6f, 0.9f, 0.9f), Ink);
    Sticker->SetRelativeRotation(FRotator(0, 0, 11));

    for (int32 Index = 0; Index < CamPuffCount; ++Index)
    {
        UStaticMeshComponent* Puff = AddLoosePart(*this, *Head, SphereMesh, FVector::ZeroVector, FVector(12), FLinearColor(0.28f, 0.62f, 0.10f), 0.35f);
        Puff->SetCastShadow(false);
        Puffs.Add(Puff);
    }
}

void AHouseNannyCam::OnRep_State() { ApplyState(); }

void AHouseNannyCam::ApplyState()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const bool bStuckNow = State.bStickered && !Sticker->IsVisible();
    Sticker->SetVisibility(State.bStickered, true);
    Glint->SetVisibility(!State.bStickered);
    if (HasActorBegunPlay() && HouseMischief::IsFresh(GetWorld(), State.ChangedAt))
    {
        USoundBase* Sound = State.bRecalled ? RecallSound.Get() : bStuckNow ? StickerSound.Get() : nullptr;
        if (Sound) { UGameplayStatics::PlaySoundAtLocation(this, Sound, GetLens(), 0.7f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 200.f, 900.f)); }
    }
}

void AHouseNannyCam::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Now = GetWorld()->GetTimeSeconds();
    if (HasAuthority() && !State.bRecalled && Now >= NextWatchAt)
    {
        NextWatchAt = Now + HouseNannyCamTuning::WatchSeconds;
        if (Now >= QuietUntil) { Watch(); }
    }
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    // Out of Mom's hand onto its place, or folded away.
    const double ServerNow = HouseMischief::ServerNow(GetWorld());
    const float In = FMath::SmoothStep(0.f, 1.f, static_cast<float>((ServerNow - PlacedAt) / HouseNannyCamTuning::MountSeconds));
    const float Gone = State.bRecalled ? FMath::Clamp(static_cast<float>((ServerNow - State.ChangedAt) / HouseNannyCamTuning::RecallSeconds), 0.f, 1.f) : 0.f;
    const FVector Lift(0, 0, 22.0 * FMath::Sin(In * UE_PI));
    Body->SetWorldLocation(FMath::Lerp(FVector(Hand), GetActorLocation(), In) + Lift);
    Body->SetRelativeScale3D(FVector(FMath::Max(0.01f, FMath::Lerp(0.55f, 1.f, In) * (1.f - Gone))));
    const bool bFogged = IsFogged();
    if (Light)
    {
        // Steady while it panics, a slow heartbeat otherwise.
        const float Beat = FMath::Pow(0.5f + 0.5f * FMath::Sin(static_cast<float>(ServerNow) * (bFogged ? 26.f : 4.6f)), 3.f);
        Light->SetScalarParameterValue(TEXT("Glow"), 0.6f + 11.f * Beat);
    }
    for (int32 Index = 0; Index < Puffs.Num(); ++Index)
    {
        const float Age = FMath::Frac(static_cast<float>(Now) * 0.42f + static_cast<float>(Index) / Puffs.Num());
        const float Angle = Index * 2.4f + Age * 2.2f;
        Puffs[Index]->SetVisibility(bFogged);
        Puffs[Index]->SetRelativeLocation(FVector(7.f + 9.f * FMath::Sin(Angle), 15.f * FMath::Cos(Angle), -9.f + 30.f * Age));
        Puffs[Index]->SetRelativeScale3D(FVector(0.15f * FMath::Sin(Age * UE_PI)));
    }
}
