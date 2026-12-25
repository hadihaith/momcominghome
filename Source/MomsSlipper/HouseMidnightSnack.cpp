#include "HouseMidnightSnack.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "HouseBed.h"
#include "HouseBots.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseTummy.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** The rooms that go dark when everybody has gone to bed. The living room stays lit, because Mom has dozed off in it. */
    const TCHAR* const NightRooms[] = {TEXT("KITCHEN"), TEXT("HALLWAY"), TEXT("KIDS' BEDROOM"), TEXT("BATHROOM"), TEXT("MOM'S BEDROOM"), TEXT("STAIRS"),
        TEXT("UPSTAIRS GALLERY"), TEXT("PLAYROOM"), TEXT("UPSTAIRS BATHROOM"), TEXT("MASTER SUITE")};
    /** How far a door stands open to show that there is something behind it. */
    constexpr float LarderAjar = 0.12f;
    constexpr float SnackWatchSeconds = 0.25f;
    /** She has to be standing in the living room first, on every machine. */
    constexpr float MomWakesAfter = 1.2f;
}

// ---------------------------------------------------------------------------------------------------------------
// The refrigerator
// ---------------------------------------------------------------------------------------------------------------

AHouseLarder::AHouseLarder()
{
    PrimaryActorTick.bCanEverTick = true;
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(GetRootComponent());
    Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
    Lamp->SetupAttachment(GetRootComponent());
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetIntensityUnits(ELightUnits::Lumens);
    Lamp->SetIntensity(0.f);
    Lamp->SetAttenuationRadius(620.f);
    Lamp->SetInnerConeAngle(24.f);
    Lamp->SetOuterConeAngle(58.f);
    Lamp->SetCastShadows(false);
    Lamp->MaxDrawDistance = HouseLamps::DrawDistance;
    Lamp->MaxDistanceFadeRange = HouseLamps::FadeRange;

    static ConstructorHelpers::FObjectFinder<USoundBase> CreakAsset(TEXT("/Game/House/Audio/Bedtime/SC_LarderOpen"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ShutAsset(TEXT("/Game/House/Audio/Bedtime/SC_LarderShut"));
    CreakSound = CreakAsset.Object;
    ShutSound = ShutAsset.Object;
}

void AHouseLarder::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseLarder, bStocked);
    DOREPLIFETIME(AHouseLarder, OpenUntil);
}

void AHouseLarder::BeginPlay()
{
    Super::BeginPlay();
    const FVector Middle = Inside.GetCenter();
    Lamp->SetRelativeLocationAndRotation(FVector(Middle.X, Inside.Max.Y, Inside.Max.Z - 12.0), FRotator(-24.f, -90.f, 0.f));
    Lamp->SetLightColor(LightColor);
    for (AStaticMeshActor* Piece : Leaf)
    {
        if (IsValid(Piece)) { Piece->AttachToComponent(Hinge, FAttachmentTransformRules::KeepWorldTransform); }
    }
}

AHouseLarder* AHouseLarder::FindAround(const UWorld& World, const FVector& Place)
{
    for (TActorIterator<AHouseLarder> It(&World); It; ++It)
    {
        if (It->Inside.ExpandBy(6.0).IsInside(It->GetActorTransform().InverseTransformPosition(Place))) { return *It; }
    }
    return nullptr;
}

void AHouseLarder::SetStocked(const bool bHasSnack)
{
    bStocked = bHasSnack;
    ForceNetUpdate();
}

void AHouseLarder::Open()
{
    OpenUntil = HouseMischief::ServerNow(GetWorld()) + HouseBedtimeTuning::LarderOpenSeconds;
    OnRep_OpenUntil();
    ForceNetUpdate();
    HouseBots::MakeNoise(*this, GetFront(), EHouseNoise::Larder);
}

void AHouseLarder::Shut()
{
    OpenUntil = 0.0;
    SetStocked(false);
}

bool AHouseLarder::IsOpen() const { return HouseMischief::ServerNow(GetWorld()) < OpenUntil; }

void AHouseLarder::OnRep_OpenUntil()
{
    if (GetNetMode() != NM_DedicatedServer && HouseMischief::IsFresh(GetWorld(), OpenUntil - HouseBedtimeTuning::LarderOpenSeconds))
    {
        bHeardShut = false;
        UGameplayStatics::PlaySoundAtLocation(this, CreakSound, GetFront(), 0.8f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 350.f, 2000.f));
    }
}

void AHouseLarder::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Wanted = IsOpen() ? 1.f : bStocked ? LarderAjar : 0.f;
    if (Wanted == Swing)
    {
        return;
    }
    Swing = FMath::FInterpTo(Swing, Wanted, DeltaSeconds, Wanted > Swing ? 7.f : 4.5f);
    if (FMath::IsNearlyEqual(Swing, Wanted, 0.004f)) { Swing = Wanted; }
    Hinge->SetRelativeRotation(FRotator(0.f, WideAngle * Swing, 0.f));
    Lamp->SetIntensity(Brightness * FMath::Pow(Swing, 0.6f));
    if (!bHeardShut && !IsOpen() && Swing < LarderAjar + 0.05f)
    {
        bHeardShut = true;
        UGameplayStatics::PlaySoundAtLocation(this, ShutSound, GetFront(), 0.55f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 260.f, 1300.f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Snacks
// ---------------------------------------------------------------------------------------------------------------

AHouseMidnightSnack::AHouseMidnightSnack()
{
    PrimaryActorTick.bCanEverTick = true;
    Plate = CreateDefaultSubobject<USceneComponent>(TEXT("Plate"));
    Plate->SetupAttachment(GetRootComponent());
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(GetRootComponent());
    Glow->SetRelativeLocation(FVector(0, 0, 52));
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetIntensityUnits(ELightUnits::Lumens);
    Glow->SetIntensity(75.f);
    Glow->SetLightColor(FLinearColor(1.f, 0.70f, 0.34f));
    Glow->SetAttenuationRadius(190.f);
    Glow->SetCastShadows(false);
    Glow->MaxDrawDistance = HouseLamps::DrawDistance;
    Glow->MaxDistanceFadeRange = HouseLamps::FadeRange;
}

void AHouseMidnightSnack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AHouseMidnightSnack, Kind, COND_InitialOnly);
}

FVector AHouseMidnightSnack::GetInteractPoint() const
{
    const AHouseLarder* Larder = AHouseLarder::FindAround(*GetWorld(), GetActorLocation());
    return Larder ? Larder->GetFront() : GetActorLocation() + FVector(0, 0, 24);
}

bool AHouseMidnightSnack::IsInReach(const AHouseCharacter& Body, const float Slack, double& OutDistanceSq) const
{
    const FVector Point = GetInteractPoint(), Middle = Body.GetActorLocation();
    OutDistanceSq = FVector::DistSquared(Middle, Point);
    if (OutDistanceSq > FMath::Square(HouseChaosTuning::PickupRange + Slack))
    {
        return false;
    }
    // Small hands feel along the counter from below its edge.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSnackReach), false, &Body);
    Query.AddIgnoredActor(this);
    return !GetWorld()->LineTraceTestByChannel(FVector(FVector2D(Middle), FMath::Max(Middle.Z, Point.Z)), Point, ECC_Visibility, Query);
}

bool AHouseMidnightSnack::IsUsableBy(const AHouseHider& Kid) const { return Super::IsUsableBy(Kid) && Kid.GetTummy()->GetSnack() == EHouseSnack::None; }

bool AHouseMidnightSnack::UseByKid(AHouseHider& Kid)
{
    if (!HasAuthority() || !IsUsableBy(Kid))
    {
        return false;
    }
    Kid.GetTummy()->Take(Kind);
    Kid.ReachOut();
    if (AHouseLarder* Larder = AHouseLarder::FindAround(*GetWorld(), GetActorLocation()))
    {
        Larder->SetStocked(false);
        Larder->Open();
    }
    AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
    if (UHouseMidnightSnackRules* Rules = Mode ? Cast<UHouseMidnightSnackRules>(&Mode->GetRules()) : nullptr) { Rules->OnSnackTaken(*this); }
    Destroy();
    return true;
}

void AHouseMidnightSnack::BuildLook() { BuildSnack(*this, *Plate, Kind); }

void AHouseMidnightSnack::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Plate->SetRelativeRotation(FRotator(0.f, FMath::Fmod(GetWorld()->GetTimeSeconds() * 24.f, 360.f), 0.f));
}

void AHouseMidnightSnack::BuildSnack(AActor& Wearer, USceneComponent& Parent, const EHouseSnack Snack) const
{
    const FLinearColor Cream(0.95f, 0.88f, 0.74f), Pink(0.90f, 0.22f, 0.36f), Chocolate(0.13f, 0.045f, 0.014f), Dough(0.58f, 0.29f, 0.08f), White(0.86f, 0.87f, 0.90f),
        Red(0.78f, 0.03f, 0.04f), Blue(0.05f, 0.26f, 0.66f), Mint(0.30f, 0.78f, 0.56f), Jam(0.34f, 0.02f, 0.14f), Bread(0.74f, 0.46f, 0.18f);
    const auto Add = [&](UStaticMesh* Mesh, const FVector& At, const FVector& Size, const FLinearColor& Color, const float Shine = 0.22f, const FRotator& Turn = FRotator::ZeroRotator)
    {
        AddPart(Wearer, Parent, Mesh, At, Size, Color, Shine, Turn);
    };
    switch (Snack)
    {
    case EHouseSnack::Cake:
        Add(CylinderMesh, {0, 0, 1}, {42, 42, 2}, White);
        Add(CylinderMesh, {0, 0, 7}, {33, 33, 10}, Chocolate);
        Add(CylinderMesh, {0, 0, 13}, {34, 34, 3}, Cream);
        Add(CylinderMesh, {0, 0, 19}, {33, 33, 9}, Chocolate);
        Add(CylinderMesh, {0, 0, 25}, {35, 35, 4}, Pink, 0.4f);
        for (int32 Index = 0; Index < 7; ++Index)
        {
            const float Angle = Index * UE_TWO_PI / 7.f;
            Add(SphereMesh, {14.f * FMath::Cos(Angle), 14.f * FMath::Sin(Angle), 28}, FVector(6), Index % 2 ? Red : Cream, 0.45f);
            Add(SphereMesh, {17.f * FMath::Cos(Angle + 0.4f), 17.f * FMath::Sin(Angle + 0.4f), 22}, {4, 4, 8}, Pink, 0.4f);
        }
        Add(CylinderMesh, {0, 0, 32}, {2.4, 2.4, 11}, Blue, 0.4f);
        Add(SphereMesh, {0, 0, 40}, {3.4, 3.4, 6}, FLinearColor(1.f, 0.62f, 0.12f), 3.f);
        break;
    case EHouseSnack::CookieJar:
        Add(CylinderMesh, {0, 0, 2}, {25, 25, 4}, Blue);
        Add(SphereMesh, {0, 0, 15}, {33, 33, 31}, Blue);
        Add(CylinderMesh, {0, 0, 28}, {24, 24, 6}, Cream);
        Add(CylinderMesh, {-3, 2, 33}, {16, 16, 3.6}, Dough, 0.3f, {22, 10, 0});
        Add(CylinderMesh, {4, -3, 34}, {16, 16, 3.6}, Dough, 0.3f, {-28, 70, 0});
        for (const FVector& Chip : {FVector(-6, 2, 37), FVector(1, 5, 35), FVector(5, -6, 38), FVector(8, 0, 34)}) { Add(SphereMesh, Chip, FVector(3.2), Chocolate); }
        break;
    case EHouseSnack::IceCream:
        Add(CylinderMesh, {0, 0, 9}, {28, 28, 18}, Mint);
        Add(CylinderMesh, {0, 0, 10}, {28.6, 28.6, 6}, White);
        Add(CylinderMesh, {0, 0, 18}, {30, 30, 2.4}, White);
        Add(SphereMesh, {-6, -3, 21}, FVector(17), Pink, 0.35f);
        Add(SphereMesh, {6, -3, 21}, FVector(17), Cream, 0.35f);
        Add(SphereMesh, {0, 6, 22}, FVector(17), Chocolate, 0.3f);
        Add(SphereMesh, {0, 0, 32}, FVector(6), Red, 0.45f);
        Add(CylinderMesh, {11, 6, 30}, {2, 2, 22}, White, 0.3f, {0, 0, 28});
        break;
    case EHouseSnack::ChocolateMilk:
        Add(CylinderMesh, {0, 0, 14}, {17, 17, 28}, Dough, 0.3f);
        Add(CylinderMesh, {0, 0, 1.5}, {18, 18, 3}, White);
        Add(CylinderMesh, {0, 0, 29}, {18, 18, 3}, White);
        Add(SphereMesh, {0, 0, 31}, {16, 16, 8}, Cream, 0.35f);
        Add(CylinderMesh, {4, 0, 36}, {2.2, 2.2, 24}, Red, 0.4f, {-14, 0, 0});
        Add(CubeMesh, {0, -8.6, 15}, {10, 1, 10}, Cream);
        break;
    case EHouseSnack::Sandwich:
        Add(CylinderMesh, {0, 0, 1}, {40, 40, 2}, Blue);
        for (int32 Slice = 0; Slice < 2; ++Slice)
        {
            const FRotator Turn(0, 18.f + Slice * 46.f, 0);
            const float Up = 4.5f + Slice * 10.5f;
            Add(CubeMesh, {0, 0, Up}, {22, 22, 3.6}, Bread, 0.25f, Turn);
            Add(CubeMesh, {0, 0, Up + 2.6}, {23, 23, 1.8}, Dough, 0.3f, Turn);
            Add(CubeMesh, {0, 0, Up + 4.2}, {23.4, 23.4, 1.6}, Jam, 0.4f, Turn);
            Add(CubeMesh, {0, 0, Up + 6.8}, {22, 22, 3.6}, Bread, 0.25f, Turn);
        }
        break;
    default: break;
    }
}

void AHouseMidnightSnack::BuildSmudges(AActor& Wearer, USceneComponent& Face) const
{
    const FLinearColor Chocolate(0.085f, 0.026f, 0.008f);
    const struct { FVector At, Size; float Roll; } Blobs[] = {
        {{-17, -2, 5}, {17, 9, 12}, 20}, {{16, -2, 1}, {19, 9, 11}, -24}, {{0, -2, -11}, {24, 9, 10}, 0}, {{-10, -4, -7}, {12, 8, 10}, 35}, {{11, -4, -8}, {10, 8, 9}, -30}, {{4, 3, 13}, {10, 7, 6}, 8}};
    for (const auto& Blob : Blobs) { AddPart(Wearer, Face, SphereMesh, Blob.At, Blob.Size, Chocolate, 0.05f, FRotator(Blob.Roll, 0, 0)); }
}

UStaticMeshComponent* AHouseMidnightSnack::BuildCrumb(AActor& Wearer, const int32 Index) const
{
    UStaticMeshComponent* Crumb = AddLoosePart(Wearer, *Wearer.GetRootComponent(), CubeMesh, FVector::ZeroVector, FVector(3),
        Index % 2 ? FLinearColor(0.62f, 0.34f, 0.12f) : FLinearColor(0.13f, 0.045f, 0.014f), 0.25f);
    Crumb->SetUsingAbsoluteScale(true);
    Crumb->SetCastShadow(false);
    Crumb->SetVisibility(false);
    return Crumb;
}

void AHouseMidnightSnack::BuildSock(AActor& Wearer, USceneComponent& Foot, const FLinearColor& Yarn, const FLinearColor& Stripe) const
{
    for (int32 Ring = 0; Ring < 5; ++Ring)
    {
        AddPart(Wearer, Foot, SphereMesh, FVector(-8.f + Ring * 6.f, 0, 0), FVector(11, 17.f - 0.5f * Ring, 17.f - 0.5f * Ring), Ring % 2 ? Stripe : Yarn, 0.25f);
    }
    AddPart(Wearer, Foot, SphereMesh, FVector(22, 0, 7), FVector(16, 17, 27), Yarn, 0.25f);
    AddPart(Wearer, Foot, SphereMesh, FVector(23, 0, 18), FVector(14, 15, 12), Stripe, 0.25f);
}

// ---------------------------------------------------------------------------------------------------------------
// Rules
// ---------------------------------------------------------------------------------------------------------------

int32 UHouseMidnightSnackRules::CountKids() const
{
    int32 Kids = 0;
    for (const AController* Player : HouseBots::GetPlayers(*GetMode().GetWorld()))
    {
        const AHousePlayerState* State = Player->GetPlayerState<AHousePlayerState>();
        Kids += State && State->HouseRole == EHouseRole::Hider ? 1 : 0;
    }
    return Kids;
}

void UHouseMidnightSnackRules::BeginRound()
{
    EndRound();
    Arrivals = 0;
    AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    State->Round.TargetSnacks = FMath::Max(1, CountKids()) * HouseBedtimeTuning::SnacksPerKid;
    const TArray<HouseRooms::FRoom> Rooms = HouseRooms::GetAll();
    for (const TCHAR* Name : NightRooms)
    {
        const int32 Room = Rooms.IndexOfByPredicate([Name](const HouseRooms::FRoom& Each) { return FCString::Stricmp(Each.Name, Name) == 0; });
        if (Room != INDEX_NONE) { State->SetRoomLit(Room, false); }
    }
    NextKind = FMath::RandHelper(5);
    for (int32 Count = 0; Count < HouseBedtimeTuning::SnacksOut; ++Count) { PutOut(); }
    GetMode().GetWorldTimerManager().SetTimer(WatchTimer, this, &ThisClass::Watch, SnackWatchSeconds, true);
}

void UHouseMidnightSnackRules::BeginHunt() { GetMode().GetWorldTimerManager().SetTimer(WakeTimer, this, &ThisClass::WakeMom, MomWakesAfter, false); }

void UHouseMidnightSnackRules::WakeMom()
{
    // The biggest door in the kitchen.
    AHouseLarder* Fridge = nullptr;
    for (TActorIterator<AHouseLarder> It(GetMode().GetWorld()); It; ++It)
    {
        if (!Fridge || It->Inside.GetVolume() > Fridge->Inside.GetVolume()) { Fridge = *It; }
    }
    if (Fridge) { Fridge->Open(); }
    for (AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetMode().GetWorld())) { Mom->ClientWhoIsAwake(); }
}

void UHouseMidnightSnackRules::EndRound()
{
    UWorld* World = GetMode().GetWorld();
    World->GetTimerManager().ClearTimer(WatchTimer);
    World->GetTimerManager().ClearTimer(WakeTimer);
    RestockAt.Reset();
    Taken.Reset();
    for (TActorIterator<AHouseMidnightSnack> It(World); It; ++It) { It->Destroy(); }
    for (TActorIterator<AHouseLarder> It(World); It; ++It) { It->Shut(); }
}

void UHouseMidnightSnackRules::OnKidArrived(AHouseHider& Kid)
{
    using namespace HouseBedtimeTuning;
    AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    if (State->Round.Phase == EHousePhase::Chaos) { State->Round.TargetSnacks = FMath::Max(1, CountKids()) * SnacksPerKid; }
    Kid.GetTummy()->Begin(HungerSeconds + HungerStaggerSeconds * (Arrivals++ % 7));
    const TActorIterator<AHouseSeeker> Mom(GetMode().GetWorld());
    AHouseBed* Best = nullptr;
    double Furthest = -1.0;
    for (TActorIterator<AHouseBed> It(GetMode().GetWorld()); It; ++It)
    {
        // Far from Mom for somebody who drops in late, or else any at all.
        const double Away = Mom ? FVector::Dist(It->GetActorLocation(), Mom->GetActorLocation()) : FMath::FRand();
        if (It->CanEnter(Kid) && Away > Furthest)
        {
            Best = *It;
            Furthest = Away;
        }
    }
    if (Best) { Kid.TuckInto(*Best); }
}

void UHouseMidnightSnackRules::PutOut()
{
    UWorld* World = GetMode().GetWorld();
    TArray<ATargetPoint*> Free;
    for (TActorIterator<ATargetPoint> It(World); It; ++It)
    {
        if (!It->ActorHasTag(AHouseMidnightSnack::PointTag)) { continue; }
        const FVector Place = It->GetActorLocation();
        const bool bBusy = Taken.ContainsByPredicate([&Place](const FVector& Each) { return Each.Equals(Place, 5.0); }) ||
            UHouseWorldRegistry::Get<AHouseEventPickup>(World).ContainsByPredicate([&Place](const AHouseEventPickup* Each)
            {
                return Each->IsA<AHouseMidnightSnack>() && !Each->IsActorBeingDestroyed() && Each->GetActorLocation().Equals(Place, 5.0);
            });
        if (!bBusy) { Free.Add(*It); }
    }
    if (Free.IsEmpty())
    {
        return;
    }
    const FTransform Place(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), Free[FMath::RandHelper(Free.Num())]->GetActorLocation());
    AHouseMidnightSnack* Snack = World->SpawnActorDeferred<AHouseMidnightSnack>(AHouseMidnightSnack::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    Snack->SetKind(static_cast<EHouseSnack>(1 + NextKind++ % 5));
    Snack->FinishSpawning(Place);
    if (AHouseLarder* Larder = AHouseLarder::FindAround(*World, Place.GetLocation())) { Larder->SetStocked(true); }
}

void UHouseMidnightSnackRules::OnSnackTaken(const AHouseMidnightSnack& Snack)
{
    RestockAt.Add(HouseMischief::ServerNow(GetMode().GetWorld()) + HouseBedtimeTuning::RestockSeconds);
    Taken.Add(Snack.GetActorLocation());
    if (Taken.Num() > 3) { Taken.RemoveAt(0); }
}

void UHouseMidnightSnackRules::OnSnackEaten(AHouseHider& Kid)
{
    AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    if (!State || !Kid.IsInPlay())
    {
        return;
    }
    const bool bWasMet = IsQuotaMet(GetMode().GetWorld());
    ++State->Round.StolenSnacks;
    State->ForceNetUpdate();
    if (AHousePlayerState* Player = Kid.GetPlayerState<AHousePlayerState>())
    {
        ++Player->SnacksEaten;
        Player->ForceNetUpdate();
    }
    if (!bWasMet && IsQuotaMet(GetMode().GetWorld())) { HouseNews::Post(GetMode().GetWorld(), EHouseNews::BackToBed, nullptr, 0); }
}

bool UHouseMidnightSnackRules::IsQuotaMet(const UWorld* World)
{
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    return State && State->Round.TargetSnacks > 0 && State->Round.StolenSnacks >= State->Round.TargetSnacks;
}

bool UHouseMidnightSnackRules::IsEverybodyTucked() const
{
    int32 Asleep = 0;
    for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetMode().GetWorld()))
    {
        if (Kid->Detention == EHouseDetention::Caged) { continue; }
        const AHouseBed* Bed = AHouseBed::FindUnder(*Kid);
        if (Kid->Detention != EHouseDetention::Free || !Bed || Bed->GetSpotState() != EHidingSpotState::Occupied) { return false; }
        ++Asleep;
    }
    return Asleep > 0;
}

void UHouseMidnightSnackRules::Watch()
{
    const double Now = HouseMischief::ServerNow(GetMode().GetWorld());
    const bool bMet = IsQuotaMet(GetMode().GetWorld());
    for (int32 Index = RestockAt.Num() - 1; Index >= 0; --Index)
    {
        if (Now >= RestockAt[Index])
        {
            RestockAt.RemoveAt(Index);
            if (!bMet) { PutOut(); }
        }
    }
    const AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    if (bMet && State->Round.Phase == EHousePhase::Hunt && IsEverybodyTucked()) { GetMode().EndRound(EHouseEnding::TuckedIn); }
}

FHouseVerdict UHouseMidnightSnackRules::Judge(const EHouseEnding Ending) const
{
    const AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    const int32 Eaten = State ? State->Round.StolenSnacks : 0, Target = State ? State->Round.TargetSnacks : 0;
    const FString Tally = FString::Printf(TEXT("%d of %d midnight snacks"), FMath::Min(Eaten, Target), Target);
    if (Ending == EHouseEnding::AllCaught)
    {
        return {true, TEXT("MOM WINS! Nobody eats after bedtime in this house."), TEXT("GROUNDED TILL COLLEGE!"), FString::Printf(TEXT("%s, and every kid in the playpen."), *Tally)};
    }
    if (Ending == EHouseEnding::TuckedIn)
    {
        return {false, TEXT("KIDS WIN! Full tummies, clean faces, not a sound."), TEXT("FULL TUMMIES & TUCKED IN!"), FString::Printf(TEXT("%s, and everybody fast asleep. Honest."), *Tally)};
    }
    if (Target > 0 && Eaten >= Target * HouseBedtimeTuning::SunriseShare)
    {
        return {false, TEXT("KIDS WIN! The sun is up, and so is breakfast."), TEXT("FULL TUMMIES & TUCKED IN!"), FString::Printf(TEXT("6:00 AM. %s made it."), *Tally)};
    }
    return {true, TEXT("MOM WINS! Sunrise, and the kitchen is still full."), TEXT("GROUNDED TILL COLLEGE!"), FString::Printf(TEXT("6:00 AM. Only %s made it."), *Tally)};
}

void UHouseMidnightSnackRules::AddAwards(TConstArrayView<const AHousePlayerState*> Players, const bool bMomWon, TArray<FHouseAward>& Awards) const
{
    const AHousePlayerState* Best = nullptr;
    for (const AHousePlayerState* Player : Players)
    {
        if (Player->SnacksEaten > (Best ? Best->SnacksEaten : 0)) { Best = Player; }
    }
    if (Best)
    {
        FHouseAward& Award = Awards.AddDefaulted_GetRef();
        Award.Id = EHouseAwardId::BottomlessTummy;
        Award.Title = TEXT("BOTTOMLESS TUMMY");
        Award.WinnerName = NameOf(*Best);
        Award.StatLine = FString::Printf(TEXT("%d %s Eaten"), Best->SnacksEaten, Best->SnacksEaten == 1 ? TEXT("Snack") : TEXT("Snacks"));
    }
}
