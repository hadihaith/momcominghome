#include "HouseSlapstick.h"
#include "HouseAchievements.h"
#include "GameFramework/PlayerState.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "HouseHider.h"
#include "HouseHighlightCapture.h"
#include "HousePlayerState.h"
#include "HouseRulesConfig.h"
#include "HouseSeeker.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    USoundBase* SlapstickSound(const TCHAR* Name)
    {
        // Only called from constructors.
        ConstructorHelpers::FObjectFinder<USoundBase> Asset(*(FString(TEXT("/Game/House/Audio/Slapstick/")) + Name));
        return Asset.Object;
    }

    const FLinearColor PartyColors[] = {
        FLinearColor(1.f, 0.08f, 0.35f), FLinearColor(1.f, 0.65f, 0.02f), FLinearColor(0.15f, 0.9f, 0.25f),
        FLinearColor(0.05f, 0.5f, 1.f), FLinearColor(0.7f, 0.15f, 1.f)};
}

// ---------------------------------------------------------------------------------------------------------------
// Round
// ---------------------------------------------------------------------------------------------------------------

void HouseSlapstick::ClearRound(UWorld& World)
{
    for (TActorIterator<AHouseSnack> It(&World); It; ++It) { It->Destroy(); }
    for (TActorIterator<AHouseDecoy> It(&World); It; ++It) { It->Destroy(); }
}

void HouseSlapstick::SpawnRound(UWorld& World)
{
    using namespace HouseSlapstickTuning;
    ClearRound(World);
    int32 Index = FMath::RandRange(0, 1);
    const FHouseRulesConfig& Rules = HouseRules::Get(&World);
    for (const ATargetPoint* Point : HouseMischief::PickPoints(World, SnackPointTag, Rules.ScaleCandy(MinSnacks), Rules.ScaleCandy(MaxSnacks)))
    {
        const FTransform At(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Point->GetActorLocation());
        if (AHouseSnack* Snack = World.SpawnActorDeferred<AHouseSnack>(AHouseSnack::StaticClass(), At, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        {
            Snack->Kind = (Index++ % 2) ? EHouseSnackKind::SodaCan : EHouseSnackKind::CandyBar;
            Snack->FinishSpawning(At);
        }
    }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (const ATargetPoint* Point : HouseMischief::PickPoints(World, DecoyPointTag, MinDecoys, MaxDecoys))
    {
        World.SpawnActor<AHouseDecoy>(Point->GetActorLocation(), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Snacks
// ---------------------------------------------------------------------------------------------------------------

AHouseSnack::AHouseSnack()
{
    Snack = CreateDefaultSubobject<USceneComponent>(TEXT("Snack"));
    Snack->SetupAttachment(GetRootComponent());
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Snack);
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetIntensityUnits(ELightUnits::Lumens);
    Glow->SetIntensity(90.f);
    Glow->SetAttenuationRadius(190.f);
    Glow->SetCastShadows(false);
    Glow->MaxDrawDistance = HouseLamps::DrawDistance;
    Glow->MaxDistanceFadeRange = HouseLamps::FadeRange;
}

void AHouseSnack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AHouseSnack, Kind, COND_InitialOnly);
}

void AHouseSnack::BuildLook()
{
    if (Kind == EHouseSnackKind::SodaCan)
    {
        const FLinearColor Can(0.02f, 0.45f, 1.f), Metal(0.75f, 0.78f, 0.82f);
        Glow->SetLightColor(Can);
        AddPart(*this, *Snack, CylinderMesh, FVector::ZeroVector, FVector(17, 17, 27), Can, 0.7f);
        AddPart(*this, *Snack, CylinderMesh, FVector(0, 0, 2), FVector(17.4f, 17.4f, 7), FLinearColor(1.f, 0.85f, 0.1f), 0.8f);
        for (const float End : {-1.f, 1.f})
        {
            AddPart(*this, *Snack, CylinderMesh, FVector(0, 0, End * 14.f), FVector(14.5f, 14.5f, 2.5f), Metal, 0.2f);
        }
        AddPart(*this, *Snack, CubeMesh, FVector(2, 0, 16), FVector(6, 3, 1), Metal, 0.2f);
        return;
    }
    const FLinearColor Wrapper(1.f, 0.12f, 0.45f), Chocolate(0.16f, 0.05f, 0.02f);
    Glow->SetLightColor(Wrapper);
    // A chocolate bar peeled halfway out of its wrapper.
    AddPart(*this, *Snack, CubeMesh, FVector(0, 0, -5), FVector(19, 7, 21), Wrapper, 0.7f);
    AddPart(*this, *Snack, CubeMesh, FVector(0, 0, -4), FVector(19.6f, 7.6f, 5), FLinearColor(1.f, 0.85f, 0.1f), 0.8f);
    for (int32 Row = 0; Row < 2; ++Row)
    {
        for (const float Side : {-1.f, 1.f})
        {
            AddPart(*this, *Snack, CubeMesh, FVector(Side * 4.4f, 0, 8.5f + Row * 7.f), FVector(8, 6, 6.4f), Chocolate, 0.12f);
        }
    }
    AddPart(*this, *Snack, CubeMesh, FVector(0, 5, 7), FVector(19, 1.5f, 8), Wrapper, 0.7f, FRotator(0, 0, 35));
}

void AHouseSnack::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() != NM_DedicatedServer)
    {
        const float Time = GetWorld()->GetTimeSeconds() + GetUniqueID() % 5;
        Snack->SetRelativeLocationAndRotation(FVector(0, 0, 22.f + 3.f * FMath::Sin(Time * 2.8f)), FRotator(0, Time * 75.f, 10));
        Glow->SetIntensity(90.f + 30.f * FMath::Sin(Time * 4.f));
    }
}

bool AHouseSnack::UseByKid(AHouseHider& Kid)
{
    if (!HasAuthority() || !IsAvailable())
    {
        return false;
    }
    Kid.GiveSpeedBoost(EHouseBoost::SugarRush);
    Destroy();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Decoy
// ---------------------------------------------------------------------------------------------------------------

AHouseDecoy::AHouseDecoy()
{
    // Pop moves it out of the furniture, where every player should see the feathers.
    SetReplicateMovement(true);
    Dummy = CreateDefaultSubobject<USceneComponent>(TEXT("Dummy"));
    Dummy->SetupAttachment(GetRootComponent());
    HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
    HitBox->SetupAttachment(GetRootComponent());
    HitBox->InitBoxExtent(FVector(26, 30, 44));
    HitBox->SetRelativeLocation(FVector(0, 0, 44));
    HitBox->SetCollisionObjectType(ECC_WorldDynamic);
    HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    HitBox->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
    HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HitBox->SetGenerateOverlapEvents(false);
    HitBox->SetCanEverAffectNavigation(false);
    PopSound = SlapstickSound(TEXT("SC_Bamboozled"));
}

void AHouseDecoy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseDecoy, bPlaced);
    DOREPLIFETIME(AHouseDecoy, bPopped);
    DOREPLIFETIME(AHouseDecoy, PoppedAt);
    DOREPLIFETIME(AHouseDecoy, ColorIndex);
}

void AHouseDecoy::BeginPlay()
{
    using namespace HouseSlapstickTuning;
    Super::BeginPlay();
    if (bPopped)
    {
        OnRep_Popped();
    }
    if (HasAuthority() && bPlaced && !Spot.IsValid())
    {
        HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    }
    if (HasAuthority() && Spot.IsValid())
    {
        GetWorldTimerManager().SetTimer(RustleTimer, this, &ThisClass::RustleSpot, FMath::FRandRange(RustleMinSeconds, RustleMaxSeconds));
    }
}

void AHouseDecoy::BuildDummy(AActor& Wearer, USceneComponent& Parent, const int32 InColorIndex) const
{
    // The baby's colours, so a glimpse of it reads as a kid.
    const FLinearColor Pajama = HouseKidColors::Get(InColorIndex);
    const FLinearColor Skin(0.86f, 0.46f, 0.33f), Hair(0.13f, 0.05f, 0.02f), Cream(0.85f, 0.78f, 0.66f), Ink(0.01f, 0.01f, 0.01f);
    AddPart(Wearer, Parent, SphereMesh, FVector(0, 0, 27), FVector(38, 44, 52), Pajama, 0.03f);
    AddPart(Wearer, Parent, SphereMesh, FVector(0, 0, 10), FVector(42, 46, 22), Cream, 0.03f);
    AddPart(Wearer, Parent, SphereMesh, FVector(1, 0, 66), FVector(34, 36, 33), Skin, 0.03f);
    // A mop of yarn.
    const FVector Curls[] = {{-6, 0, 80}, {-9, 11, 75}, {-9, -11, 75}, {4, 8, 81}, {4, -8, 81}, {-14, 0, 68}};
    for (const FVector& Curl : Curls)
    {
        AddPart(Wearer, Parent, SphereMesh, Curl, FVector(19, 19, 15), Hair);
    }
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(Wearer, Parent, CylinderMesh, FVector(17.5f, Side * 7.f, 68), FVector(6.5f, 6.5f, 2.5f), Ink, 0.f, FRotator(90, 0, 0));
        AddPart(Wearer, Parent, SphereMesh, FVector(6, Side * 24.f, 34), FVector(17, 15, 34), Pajama, 0.03f, FRotator(0, 0, Side * 24.f));
        AddPart(Wearer, Parent, SphereMesh, FVector(25, Side * 11.f, 8), FVector(40, 17, 16), Pajama, 0.03f, FRotator(0, Side * 8.f, 0));
        AddPart(Wearer, Parent, SphereMesh, FVector(43, Side * 14.f, 10), FVector(13, 13, 17), Skin, 0.03f);
    }
    // A stitched smile, the giveaway up close.
    AddPart(Wearer, Parent, CubeMesh, FVector(17.5f, 0, 59), FVector(2, 13, 1.5f), FLinearColor(0.5f, 0.01f, 0.01f));
}

void AHouseDecoy::BuildLook()
{
    BuildDummy(*this, *Dummy, ColorIndex);
    FRandomStream Random(11);
    for (int32 Index = 0; Index < 54; ++Index)
    {
        // Two feathers for every bit of confetti.
        const bool bFeather = Index % 3 != 0;
        UStaticMeshComponent* Piece = AddLoosePart(*this, *GetRootComponent(), bFeather ? SphereMesh : CubeMesh, FVector::ZeroVector,
            bFeather ? FVector(17, 6, 1.6f) : FVector(8, 5, 1), bFeather ? FLinearColor(0.95f, 0.93f, 0.88f) : PartyColors[Index % UE_ARRAY_COUNT(PartyColors)],
            bFeather ? 0.15f : 0.7f);
        Piece->SetCastShadow(false);
        Piece->SetVisibility(false);
        Feathers.Add(Piece);
        const float Angle = Random.FRandRange(0.f, UE_TWO_PI);
        Launches.Add(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Random.FRandRange(50.f, 330.f) + FVector(0, 0, Random.FRandRange(60.f, 420.f)));
    }
}

void AHouseDecoy::Tick(const float DeltaSeconds)
{
    using namespace HouseSlapstickTuning;
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!bBurst)
    {
        // Loose ones hop about a little to be noticed; placed ones sit very, very still.
        const float Time = GetWorld()->GetTimeSeconds();
        Dummy->SetRelativeLocationAndRotation(FVector(0, 0, bPlaced ? 0.f : 5.f * FMath::Abs(FMath::Sin(Time * 3.f))),
            bPlaced ? FRotator(0, 0, 7) : FRotator(0, 0, 6.f * FMath::Sin(Time * 3.f)));
        return;
    }
    BurstAge += DeltaSeconds;
    if (BurstAge > BurstSeconds)
    {
        return;
    }
    const FVector Middle(0, 0, 42);
    for (int32 Index = 0; Index < Feathers.Num(); ++Index)
    {
        const bool bFeather = Index % 3 != 0;
        const float Fall = FMath::Max(0.f, BurstAge - 0.3f);
        FVector Place = Middle + Launches[Index] * (1.f - FMath::Exp(-BurstAge * 3.4f)) / 3.4f * 2.2f - FVector(0, 0, (bFeather ? 48.f : 120.f) * Fall);
        const bool bLanded = Place.Z < 2.f;
        Place.Z = FMath::Max(Place.Z, 2.0);
        if (bFeather && !bLanded)
        {
            // Feathers rock from side to side on the way down.
            Place += FVector(FMath::Sin(BurstAge * 3.f + Index), FMath::Cos(BurstAge * 2.6f + Index * 2), 0.f) * 14.f * FMath::Min(1.f, Fall);
        }
        Feathers[Index]->SetVisibility(BurstAge < BurstSeconds - 0.05f);
        Feathers[Index]->SetRelativeLocation(Place);
        if (!bLanded)
        {
            Feathers[Index]->SetRelativeRotation(bFeather ? FRotator(26.f * FMath::Sin(BurstAge * 3.f + Index), Index * 53.f + BurstAge * 40.f, 20.f)
                : FRotator(BurstAge * (200.f + Index * 7.f), Index * 47.f, BurstAge * 320.f));
        }
        const FVector Size = bFeather ? FVector(0.17f, 0.06f, 0.016f) : FVector(0.08f, 0.05f, 0.01f);
        Feathers[Index]->SetRelativeScale3D(Size * FMath::Clamp((BurstSeconds - 0.1f - BurstAge) / 0.7f, 0.01f, 1.f));
    }
}

bool AHouseDecoy::UseByKid(AHouseHider& Kid)
{
    if (!HasAuthority() || !IsAvailable() || Kid.bHasDecoy)
    {
        return false;
    }
    Kid.SetHasDecoy(true);
    Destroy();
    return true;
}

AHouseDecoy* AHouseDecoy::Place(AHouseHider& Kid, AHouseSpot* Spot)
{
    UWorld* World = Kid.GetWorld();
    if (!World || !Kid.HasAuthority())
    {
        return nullptr;
    }
    FTransform At;
    if (Spot)
    {
        At = FTransform(Spot->GetHiddenPoseRotation(), Spot->GetHiddenPoseLocation() - FVector(0, 0, 50));
    }
    else
    {
        // An arm's length ahead, or at the kid's feet if something is in the way.
        const FVector Ahead = Kid.GetActorForwardVector().GetSafeNormal2D();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseDecoy), false, &Kid);
        const FVector From = Kid.GetActorLocation() - FVector(0, 0, 30);
        FHitResult Wall;
        const bool bBlocked = World->SweepSingleByChannel(Wall, From, From + Ahead * 75.f, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(22.f), Query);
        const FVector Over = From + Ahead * (bBlocked ? FMath::Max(0.f, Wall.Distance - 4.f) : 75.f);
        FHitResult Floor;
        if (!World->LineTraceSingleByChannel(Floor, Over, Over - FVector(0, 0, 320), ECC_WorldStatic, Query) || Floor.ImpactNormal.Z < 0.6f)
        {
            return nullptr;
        }
        // Looking away, so Mom sees the back of its head.
        At = FTransform(FRotator(0.f, Kid.GetActorRotation().Yaw, 0.f), Floor.ImpactPoint);
    }
    AHouseDecoy* Decoy = World->SpawnActorDeferred<AHouseDecoy>(StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Decoy)
    {
        Decoy->bPlaced = true;
        const AHousePlayerState* Player = Kid.GetPlayerState<AHousePlayerState>();
        Decoy->ColorIndex = Player ? Player->ColorIndex : HouseKidColors::None;
        Decoy->Prankster = Kid.GetPlayerState();
        Decoy->Spot = Spot;
        Decoy->FinishSpawning(At);
        if (Spot)
        {
            Spot->SetDecoy(Decoy);
        }
    }
    return Decoy;
}

void AHouseDecoy::RustleSpot()
{
    using namespace HouseSlapstickTuning;
    if (AHouseSpot* Home = Spot.Get(); Home && !bPopped)
    {
        // The same restless shuffle a real kid makes, so the spot is worth a look.
        Home->RustleDecoy();
        GetWorldTimerManager().SetTimer(RustleTimer, this, &ThisClass::RustleSpot, FMath::FRandRange(RustleMinSeconds, RustleMaxSeconds));
    }
}

bool AHouseDecoy::Pop(AHouseSeeker* Mom)
{
    using namespace HouseSlapstickTuning;
    if (!HasAuthority() || !bPlaced || bPopped)
    {
        return false;
    }
    if (AHouseSpot* Home = Spot.Get())
    {
        // Out of the door, where the feathers can be seen.
        Home->SetDecoy(nullptr);
        SetActorLocation(FMath::Lerp(Home->GetHiddenPoseLocation(), Home->GetExitLocation(), 0.8f) - FVector(0, 0, 40));
    }
    HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetWorldTimerManager().ClearTimer(RustleTimer);
    bPopped = true;
    PoppedAt = HouseMischief::ServerNow(GetWorld());
    OnRep_Popped();
    ForceNetUpdate();
    SetLifeSpan(BurstSeconds + 0.3f);
    if (Mom)
    {
        Mom->ClientBamboozled(GetActorLocation() + FVector(0, 0, 80));
        HouseAchievements::Award(Prankster.Get(), EHouseAchievement::Bamboozler);
        // Mom's face through the feathers.
        UHouseHighlightCaptureSubsystem::Report(GetWorld(), EHouseHighlight::Bamboozle, Mom, nullptr, GetActorLocation() + FVector(0.0, 0.0, 60.0),
            (GetActorLocation() - Mom->GetActorLocation()).RotateAngleAxis(40.0, FVector::UpVector));
    }
    return true;
}

void AHouseDecoy::OnRep_Popped()
{
    // Late joiners do not need to hear an old horn.
    if (bPopped && !bBurst && HasActorBegunPlay() && HouseMischief::IsFresh(GetWorld(), PoppedAt))
    {
        Burst();
    }
    else if (bPopped)
    {
        Dummy->SetVisibility(false, true);
    }
}

void AHouseDecoy::Burst()
{
    bBurst = true;
    BurstAge = 0.f;
    Dummy->SetVisibility(false, true);
    if (GetNetMode() != NM_DedicatedServer)
    {
        UGameplayStatics::PlaySoundAtLocation(this, PopSound, GetActorLocation() + FVector(0, 0, 40), 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 600.f, 4200.f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Sugar Rush and Sugar Crash
// ---------------------------------------------------------------------------------------------------------------

UHouseSugarFx::UHouseSugarFx()
{
    PrimaryComponentTick.bCanEverTick = false;
    GiggleSound = SlapstickSound(TEXT("S_Loop_Giggle"));
    PantSound = SlapstickSound(TEXT("S_Loop_Pant"));
}

void UHouseSugarFx::SyncLoop(AHouseHider& Kid, TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, const bool bPlay)
{
    if (bPlay && !Loop)
    {
        Loop = NewObject<UAudioComponent>(&Kid);
        Loop->SetupAttachment(Kid.GetRootComponent());
        Loop->bAutoDestroy = true;
        Loop->SetSound(Sound);
        Loop->AttenuationSettings = HouseMischief::MakeAttenuation(Kid, 350.f, 2600.f);
        Loop->RegisterComponent();
        Loop->FadeIn(0.15f);
    }
    else if (!bPlay && Loop)
    {
        Loop->FadeOut(0.2f, 0.f);
        Loop = nullptr;
    }
}

int32 UHouseSugarFx::CountSparkles() const
{
    using namespace HouseSlapstickTuning;
    int32 Live = 0;
    for (const FSparkle& State : SparkleStates) { Live += State.Age < SparkleSeconds ? 1 : 0; }
    return Live;
}

void UHouseSugarFx::Update(AHouseHider& Kid, const float DeltaSeconds)
{
    using namespace HouseSlapstickTuning;
    if (Kid.GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const bool bRushing = Kid.IsSugarRushing();
    const bool bCrashing = Kid.GetSugarCrashRemaining() > 0.f;
    SyncLoop(Kid, Giggle, GiggleSound, bRushing);
    SyncLoop(Kid, Pant, PantSound, bCrashing);

    if (bRushing && Sparkles.IsEmpty())
    {
        for (int32 Index = 0; Index < SparkleCount; ++Index)
        {
            Sparkles.Add(GetDefault<AHouseSnack>()->MakeSparkle(Kid, PartyColors[Index % UE_ARRAY_COUNT(PartyColors)]));
            SparkleStates.AddDefaulted();
        }
    }
    const FVector Velocity = Kid.GetVelocity();
    NextSparkle -= DeltaSeconds;
    if (bRushing && NextSparkle <= 0.f && Kid.GetVisibleBody()->IsVisible())
    {
        // Thick behind a running kid, a slow fizz around a standing one.
        NextSparkle = Velocity.SizeSquared2D() > FMath::Square(80.f) ? SparkleSeconds / SparkleCount : 0.16f;
        FSparkle& State = SparkleStates[NextIndex];
        NextIndex = (NextIndex + 1) % SparkleStates.Num();
        State.Age = 0.f;
        State.Origin = Kid.GetActorLocation() - Velocity.GetSafeNormal2D() * 26.f + FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-72.f, 14.f));
        State.Drift = -Velocity * 0.12f + FMath::VRand() * 28.f + FVector(0, 0, 34);
    }
    for (int32 Index = 0; Index < SparkleStates.Num(); ++Index)
    {
        FSparkle& State = SparkleStates[Index];
        UStaticMeshComponent* Sparkle = Sparkles[Index];
        State.Age += DeltaSeconds;
        const bool bShow = State.Age < SparkleSeconds;
        if (Sparkle->IsVisible() != bShow) { Sparkle->SetVisibility(bShow); }
        if (bShow)
        {
            const float Left = 1.f - State.Age / SparkleSeconds;
            Sparkle->SetWorldLocationAndRotation(State.Origin + State.Drift * State.Age, FRotator(State.Age * 400.f, Index * 40.f, 45.f));
            Sparkle->SetWorldScale3D(FVector(0.1f * Left * (0.8f + 0.2f * FMath::Sin(State.Age * 30.f))));
        }
    }

    if (bCrashing && Kid.IsFreeOnFoot())
    {
        // A drunk-on-sugar waddle: rolls with every step, sags forward.
        const float Time = Kid.GetWorld()->GetTimeSeconds();
        const float Pace = 0.45f + 0.55f * FMath::Clamp(Velocity.Size2D() / 250.f, 0.f, 1.f);
        FRotator Rotation = Kid.GetMesh()->GetRelativeRotation();
        Rotation.Pitch += 15.f * Pace * FMath::Sin(Time * 9.f);
        Rotation.Roll += 8.f + 4.f * FMath::Sin(Time * 18.f);
        Kid.GetMesh()->SetRelativeRotation(Rotation);
    }
}

void UHouseSugarFx::EndPlay(const EEndPlayReason::Type Reason)
{
    for (UAudioComponent* Loop : {Giggle.Get(), Pant.Get()})
    {
        if (Loop) { Loop->Stop(); }
    }
    Super::EndPlay(Reason);
}
