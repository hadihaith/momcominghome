#include "HouseChaosEvents.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Light.h"
#include "Engine/SkyLight.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HouseAudioSettings.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

using namespace HouseChaosTuning;

namespace
{
    USoundBase* ChaosSound(const TCHAR* Name)
    {
        // Only called from constructors.
        ConstructorHelpers::FObjectFinder<USoundBase> Asset(*(FString(TEXT("/Game/House/Audio/Chaos/")) + Name));
        return Asset.Object;
    }

    UPointLightComponent* MakeGlow(AActor& Owner, USceneComponent& Parent, const FLinearColor& Color, const float Lumens, const float Radius)
    {
        UPointLightComponent* Glow = Owner.CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
        Glow->SetupAttachment(&Parent);
        Glow->SetMobility(EComponentMobility::Movable);
        Glow->SetIntensityUnits(ELightUnits::Lumens);
        Glow->SetIntensity(Lumens);
        Glow->SetLightColor(Color);
        Glow->SetAttenuationRadius(Radius);
        Glow->SetCastShadows(false);
        return Glow;
    }

    ATargetPoint* PickMarker(UWorld& World, const FName Tag)
    {
        TArray<ATargetPoint*> Points;
        for (TActorIterator<ATargetPoint> It(&World); It; ++It)
        {
            if (It->ActorHasTag(Tag)) { Points.Add(*It); }
        }
        return Points.IsEmpty() ? nullptr : Points[FMath::RandRange(0, Points.Num() - 1)];
    }

#if !UE_BUILD_SHIPPING
    FAutoConsoleCommandWithWorldAndArgs ChaosCommand(TEXT("House.Chaos"),
        TEXT("Host, during the Hunt: start a chaos event. 1 power outage, 2 the floor is Lego, 3 candy delivery, 4 phone call."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(World);
            const int32 Index = Args.IsEmpty() ? 0 : FCString::Atoi(*Args[0]);
            if (Chaos && Chaos->GetOwner()->HasAuthority() && Index >= 1 && Index <= 4)
            {
                Chaos->FinishEvent();
                Chaos->StartEvent(static_cast<EHouseChaosEvent>(Index));
            }
        }));
#endif
}

// ---------------------------------------------------------------------------------------------------------------
// Rooms
// ---------------------------------------------------------------------------------------------------------------

HouseRooms::FRoom HouseRooms::Find(const FVector& Location)
{
    // Outer walls from Scripts/expand_house_map.py and build_second_floor.py.
    static const struct { const TCHAR* Name; FBox2D Plan; bool bUpstairs; } Plans[] = {
        {TEXT("LIVING ROOM"), FBox2D(FVector2D(-2000, -1400), FVector2D(0, 1480)), false},
        {TEXT("KITCHEN"), FBox2D(FVector2D(0, -1400), FVector2D(1950, 1480)), false},
        {TEXT("HALLWAY"), FBox2D(FVector2D(-2000, 1480), FVector2D(1950, 2050)), false},
        {TEXT("KIDS' BEDROOM"), FBox2D(FVector2D(-1950, 2050), FVector2D(-550, 4400)), false},
        {TEXT("BATHROOM"), FBox2D(FVector2D(-550, 2050), FVector2D(650, 4400)), false},
        {TEXT("MOM'S BEDROOM"), FBox2D(FVector2D(650, 2050), FVector2D(1950, 4400)), false},
        {TEXT("STAIRS"), FBox2D(FVector2D(-3300, 1480), FVector2D(-2000, 2400)), false},
        {TEXT("STAIRS"), FBox2D(FVector2D(-3300, 1480), FVector2D(-2000, 2400)), true},
        {TEXT("UPSTAIRS GALLERY"), FBox2D(FVector2D(-2000, 1400), FVector2D(1950, 2050)), true},
        {TEXT("PLAYROOM"), FBox2D(FVector2D(-1950, 2050), FVector2D(-550, 4400)), true},
        {TEXT("UPSTAIRS BATHROOM"), FBox2D(FVector2D(-550, 2050), FVector2D(650, 4400)), true},
        {TEXT("MASTER SUITE"), FBox2D(FVector2D(650, 2050), FVector2D(1950, 4400)), true},
    };
    const bool bUpstairs = Location.Z > 620.0;
    const FVector2D Point(Location);
    FRoom Best{TEXT("HOUSE"), Location};
    double Nearest = UE_DOUBLE_BIG_NUMBER;
    for (const auto& Room : Plans)
    {
        const double Distance = Room.Plan.ComputeSquaredDistanceToPoint(Point);
        if (Room.bUpstairs == bUpstairs && Distance < Nearest)
        {
            Nearest = Distance;
            Best = {Room.Name, FVector(Room.Plan.GetCenter(), bUpstairs ? 850.0 : 150.0)};
        }
    }
    return Best;
}

// ---------------------------------------------------------------------------------------------------------------
// Pickups
// ---------------------------------------------------------------------------------------------------------------

void AHouseEventPickup::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
}

void AHouseEventPickup::EndPlay(const EEndPlayReason::Type Reason)
{
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

AHouseSugarCandy::AHouseSugarCandy()
{
    Candy = CreateDefaultSubobject<USceneComponent>(TEXT("Candy"));
    Candy->SetupAttachment(GetRootComponent());
    Candy->SetRelativeLocation(FVector(0, 0, 42));
    Glow = MakeGlow(*this, *Candy, FLinearColor(1.f, 0.25f, 0.7f), 260.f, 320.f);
}

void AHouseSugarCandy::BuildLook()
{
    static const FLinearColor Wrappers[] = {
        FLinearColor(1.f, 0.05f, 0.35f), FLinearColor(0.05f, 0.75f, 1.f), FLinearColor(0.55f, 1.f, 0.05f)};
    const FLinearColor Wrapper = Wrappers[FMath::Abs(FMath::RoundToInt(GetActorLocation().X + GetActorLocation().Y)) % UE_ARRAY_COUNT(Wrappers)];
    Glow->SetLightColor(Wrapper);
    AddPart(*this, *Candy, SphereMesh, FVector::ZeroVector, FVector(30, 30, 30), Wrapper, 0.9f);
    AddPart(*this, *Candy, CylinderMesh, FVector::ZeroVector, FVector(31, 31, 6), FLinearColor::White, 0.7f, FRotator(0, 0, 35));
    for (const float Side : {-1.f, 1.f})
    {
        // Twisted wrapper ends: two crossed blades each.
        AddPart(*this, *Candy, CubeMesh, FVector(0, Side * 21.f, 0), FVector(4, 14, 22), Wrapper, 0.9f, FRotator(18, 0, 0));
        AddPart(*this, *Candy, CubeMesh, FVector(0, Side * 21.f, 0), FVector(22, 14, 4), Wrapper, 0.9f, FRotator(18, 0, 0));
    }
}

void AHouseSugarCandy::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() != NM_DedicatedServer)
    {
        const float Time = GetWorld()->GetTimeSeconds();
        // Pops out of the burst, then hovers and spins.
        const float Pop = FMath::Clamp(GetGameTimeSinceCreation() / 0.35f, 0.f, 1.f);
        Candy->SetRelativeLocationAndRotation(FVector(0, 0, 42.f + 9.f * FMath::Sin(Time * 3.2f) + 90.f * FMath::Sin(Pop * UE_PI)), FRotator(0, Time * 130.f, 12));
        Candy->SetRelativeScale3D(FVector(Pop * (1.f + 0.07f * FMath::Sin(Time * 8.f))));
    }
}

bool AHouseSugarCandy::UseByKid(AHouseHider& Kid)
{
    if (!HasAuthority() || !IsAvailable())
    {
        return false;
    }
    Kid.GiveSpeedBoost(EHouseBoost::SugarRush);
    Destroy();
    return true;
}

AHousePinata::AHousePinata()
{
    Pinata = CreateDefaultSubobject<USceneComponent>(TEXT("Pinata"));
    Pinata->SetupAttachment(GetRootComponent());
    Glow = MakeGlow(*this, *Pinata, FLinearColor(1.f, 0.6f, 0.2f), 700.f, 700.f);
    BurstSound = ChaosSound(TEXT("SC_Pinata"));
}

void AHousePinata::BuildLook()
{
    static const FLinearColor Papers[] = {
        FLinearColor(1.f, 0.05f, 0.3f), FLinearColor(1.f, 0.6f, 0.02f), FLinearColor(0.1f, 0.75f, 0.2f), FLinearColor(0.05f, 0.4f, 1.f), FLinearColor(0.6f, 0.1f, 0.9f)};
    // A donkey, more or less: striped barrel, head, ears and four stubby legs.
    for (int32 Stripe = 0; Stripe < 6; ++Stripe)
    {
        AddPart(*this, *Pinata, CylinderMesh, FVector(-37.5f + Stripe * 15.f, 0, 0), FVector(46, 46, 15.5f), Papers[Stripe % 5], 0.6f, FRotator(90, 0, 0));
    }
    AddPart(*this, *Pinata, CubeMesh, FVector(56, 0, 30), FVector(20, 20, 44), Papers[1], 0.6f, FRotator(-25, 0, 0));
    AddPart(*this, *Pinata, CubeMesh, FVector(74, 0, 46), FVector(36, 22, 20), Papers[0], 0.6f);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, *Pinata, CubeMesh, FVector(62, Side * 8.f, 66), FVector(5, 6, 22), Papers[3], 0.6f);
        AddPart(*this, *Pinata, CubeMesh, FVector(30, Side * 14.f, -32), FVector(13, 13, 30), Papers[4], 0.6f);
        AddPart(*this, *Pinata, CubeMesh, FVector(-30, Side * 14.f, -32), FVector(13, 13, 30), Papers[2], 0.6f);
    }
    AddPart(*this, *Pinata, CylinderMesh, FVector(0, 0, 130), FVector(2, 2, 220), FLinearColor::White, 0.1f);

    FRandomStream Random(7);
    for (int32 Index = 0; Index < 46; ++Index)
    {
        UStaticMeshComponent* Piece = AddLoosePart(*this, *GetRootComponent(), CubeMesh, FVector::ZeroVector, FVector(9, 6, 1), Papers[Index % 5], 0.8f);
        Piece->SetCastShadow(false);
        Piece->SetVisibility(false);
        Confetti.Add(Piece);
        const float Angle = Random.FRandRange(0.f, UE_TWO_PI);
        Launches.Add(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Random.FRandRange(60.f, 300.f) + FVector(0, 0, Random.FRandRange(120.f, 460.f)));
    }
}

void AHousePinata::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
    if (GetNetMode() == NM_DedicatedServer || !Chaos)
    {
        return;
    }
    const float Age = Chaos->GetEventElapsed();
    const FVector Hang(0, 0, 205);
    if (Age < CandyBurstSeconds)
    {
        // Drops in on its string and swings harder and harder.
        const float Drop = 1.f - FMath::SmoothStep(0.f, 0.45f, Age);
        const float Swing = FMath::Sin(Age * 11.f) * (8.f + 20.f * Age);
        Pinata->SetRelativeLocationAndRotation(Hang + FVector(0, Swing * 1.6f, 260.f * Drop), FRotator(0, 25, Swing));
        Glow->SetIntensity(700.f * (0.8f + 0.2f * FMath::Sin(Age * 23.f)));
        return;
    }
    if (!bBurst)
    {
        bBurst = true;
        Pinata->SetVisibility(false, true);
        Glow->SetVisibility(true);
        if (Age < CandyBurstSeconds + 1.5f)
        {
            UGameplayStatics::PlaySoundAtLocation(this, BurstSound, GetActorLocation() + Hang, 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 600.f, 4200.f));
        }
    }
    const float Flight = Age - CandyBurstSeconds;
    Glow->SetIntensity(700.f + 5000.f * FMath::Exp(-Flight * 7.f));
    if (Flight > 4.f)
    {
        return;
    }
    for (int32 Index = 0; Index < Confetti.Num(); ++Index)
    {
        // Thrown out, then flutters down.
        const float Fall = FMath::Max(0.f, Flight - 0.35f);
        FVector Place = Hang + Launches[Index] * (1.f - FMath::Exp(-Flight * 3.f)) / 3.f * 2.f - FVector(0, 0, 130.f * Fall);
        const bool bLanded = Place.Z < 3.f;
        Place.Z = FMath::Max(Place.Z, 3.0);
        Confetti[Index]->SetVisibility(Flight < 4.f);
        Confetti[Index]->SetRelativeLocation(Place);
        if (!bLanded)
        {
            Confetti[Index]->SetRelativeRotation(FRotator(Flight * (200.f + Index * 9.f), Index * 47.f, Flight * 310.f));
        }
        Confetti[Index]->SetRelativeScale3D(FVector(0.09f, 0.06f, 0.01f) * FMath::Clamp((3.8f - Flight) / 0.6f, 0.01f, 1.f));
    }
}

AHouseEventPhone::AHouseEventPhone()
{
    Phone = CreateDefaultSubobject<USceneComponent>(TEXT("Phone"));
    Phone->SetupAttachment(GetRootComponent());
    Phone->SetRelativeLocation(FVector(0, 0, 78));
    Glow = MakeGlow(*this, *Phone, FLinearColor(1.f, 0.12f, 0.06f), 400.f, 420.f);
    Glow->SetRelativeLocation(FVector(0, 0, 45));
    Ring = CreateDefaultSubobject<UAudioComponent>(TEXT("Ring"));
    Ring->SetupAttachment(Phone);
    Ring->bAutoActivate = false;
    RingSound = ChaosSound(TEXT("S_Loop_Phone"));
}

void AHouseEventPhone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseEventPhone, bAnswered);
}

void AHouseEventPhone::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer && !bAnswered)
    {
        Ring->SetSound(RingSound);
        Ring->AttenuationSettings = HouseMischief::MakeAttenuation(*this, 700.f, 5200.f);
        Ring->Play();
    }
}

void AHouseEventPhone::BuildLook()
{
    const FLinearColor Red(0.85f, 0.01f, 0.01f), Cream(0.9f, 0.82f, 0.65f), Dark(0.02f, 0.02f, 0.02f), Wood(0.22f, 0.09f, 0.03f);
    // A little telephone table.
    AddPart(*this, *GetRootComponent(), CylinderMesh, FVector(0, 0, 75), FVector(58, 58, 6), Wood);
    AddPart(*this, *GetRootComponent(), CylinderMesh, FVector(0, 0, 38), FVector(10, 10, 72), Wood);
    AddPart(*this, *GetRootComponent(), CylinderMesh, FVector(0, 0, 2), FVector(40, 40, 4), Wood);
    // The phone.
    AddPart(*this, *Phone, CubeMesh, FVector(0, 0, 6), FVector(30, 34, 11), Red, 0.35f);
    AddPart(*this, *Phone, CubeMesh, FVector(-4, 0, 15), FVector(17, 24, 9), Red, 0.35f);
    AddPart(*this, *Phone, CylinderMesh, FVector(10, 0, 13), FVector(17, 17, 3), Cream, 0.3f, FRotator(-35, 0, 0));
    AddPart(*this, *Phone, CylinderMesh, FVector(11, 0, 14.5f), FVector(7, 7, 3), Dark, 0.f, FRotator(-35, 0, 0));
    AddPart(*this, *Phone, CubeMesh, FVector(-4, 0, 26), FVector(8, 40, 7), Red, 0.35f);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, *Phone, SphereMesh, FVector(-4, Side * 19.f, 23), FVector(13, 13, 13), Red, 0.35f);
    }
}

void AHouseEventPhone::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    // Two rings then a rest, like the sound.
    const float Beat = FMath::Frac(GetGameTimeSinceCreation() / 2.f) * 2.f;
    const bool bRinging = !bAnswered && (Beat < 0.4f || (Beat > 0.6f && Beat < 1.0f));
    const float Time = GetWorld()->GetTimeSeconds();
    const float Shake = bRinging ? 1.f : 0.f;
    Phone->SetRelativeLocationAndRotation(FVector(0, 0, 78.f + Shake * 5.f * FMath::Abs(FMath::Sin(Time * 34.f))), FRotator(0, 0, Shake * 8.f * FMath::Sin(Time * 47.f)));
    Glow->SetIntensity(bAnswered ? 0.f : 180.f + 520.f * Shake);
}

void AHouseEventPhone::StopRinging()
{
    bAnswered = true;
    OnRep_Answered();
    ForceNetUpdate();
    // Stays a moment so the hang-up can be seen everywhere.
    SetLifeSpan(2.f);
    if (UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld()))
    {
        Chaos->FinishEvent();
    }
}

void AHouseEventPhone::OnRep_Answered()
{
    if (bAnswered)
    {
        Ring->Stop();
    }
}

bool AHouseEventPhone::UseByKid(AHouseHider& Kid)
{
    if (!HasAuthority() || !IsAvailable())
    {
        return false;
    }
    Kid.GiveSpeedBoost(EHouseBoost::PhonePrank);
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->PostEvent(TEXT("PRANK CALL! A KID HUNG UP ON MOM'S FRIEND."));
    }
    StopRinging();
    return true;
}

bool AHouseEventPhone::AnswerAsMom(AHouseSeeker& Mom)
{
    if (!HasAuthority() || !IsAvailable())
    {
        return false;
    }
    const AHouseHider* Nearest = nullptr;
    double Distance = UE_DOUBLE_BIG_NUMBER;
    // A kid in a hiding spot is worth tattling on before one who is already running about.
    for (const bool bInSpot : {true, false})
    {
        for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
        {
            const double Away = FVector::DistSquared(Kid->GetActorLocation(), Mom.GetActorLocation());
            if (Kid->Detention == EHouseDetention::Free && (Kid->HideSpot != nullptr) == bInSpot && Away < Distance)
            {
                Nearest = Kid;
                Distance = Away;
            }
        }
        if (Nearest) { break; }
    }
    if (Nearest)
    {
        const HouseRooms::FRoom Room = HouseRooms::Find(Nearest->HideSpot ? Nearest->HideSpot->GetActorLocation() : Nearest->GetActorLocation());
        Mom.ClientSonarPing(Room.Name, Room.Center);
    }
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->PostEvent(TEXT("MOM ANSWERED THE PHONE. THE NEIGHBORS ARE TELLING ON YOU!"));
    }
    StopRinging();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Director
// ---------------------------------------------------------------------------------------------------------------

UHouseChaosEventComponent::UHouseChaosEventComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    SetIsReplicatedByDefault(true);
    StingSound = ChaosSound(TEXT("SC_ChaosSting"));
    OverdriveSound = ChaosSound(TEXT("SC_Overdrive"));
    PowerDownSound = ChaosSound(TEXT("SC_PowerDown"));
    PowerUpSound = ChaosSound(TEXT("SC_PowerUp"));
    ToyBoxMusic = ChaosSound(TEXT("S_Loop_ToyBox"));
    ChaseMusic = ChaosSound(TEXT("S_Loop_Chase"));
}

UHouseChaosEventComponent* UHouseChaosEventComponent::Get(const UWorld* World)
{
    const AHouseGameState* Game = World ? World->GetGameState<AHouseGameState>() : nullptr;
    return Game ? Game->GetChaos() : nullptr;
}

void UHouseChaosEventComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHouseChaosEventComponent, State);
    DOREPLIFETIME(UHouseChaosEventComponent, bEventsEnabled);
}

AHouseGameState* UHouseChaosEventComponent::GameState() const { return Cast<AHouseGameState>(GetOwner()); }

double UHouseChaosEventComponent::ServerNow() const { return GameState()->GetServerWorldTimeSeconds(); }

bool UHouseChaosEventComponent::IsHunting() const { return GameState()->Round.Phase == EHousePhase::Hunt; }

void UHouseChaosEventComponent::Sync()
{
    GetOwner()->ForceNetUpdate();
}

void UHouseChaosEventComponent::SetEventsEnabled(const bool bEnabled)
{
    if (GetOwner()->HasAuthority())
    {
        bEventsEnabled = bEnabled;
        Sync();
    }
}

void UHouseChaosEventComponent::BeginHunt()
{
    EndHunt();
    const float HuntLength = static_cast<float>(GameState()->Round.EndsAt - ServerNow());
    // A custom round too short to reach the window has no event, only the finale.
    EventAtSecondsLeft = bEventsEnabled && HuntLength > EventLatestSecondsLeft + 10.f
        ? FMath::FRandRange(EventLatestSecondsLeft, FMath::Min(EventEarliestSecondsLeft, HuntLength - 5.f)) : 0.f;
    bHuntRunning = true;
}

void UHouseChaosEventComponent::EndHunt()
{
    for (const TWeakObjectPtr<AActor>& Actor : EventActors)
    {
        if (Actor.IsValid()) { Actor->Destroy(); }
    }
    EventActors.Reset();
    EventAtSecondsLeft = 0.f;
    bHuntRunning = false;
    State = FHouseChaosState();
    Sync();
}

EHouseChaosEvent UHouseChaosEventComponent::DrawEvent()
{
    if (Bag.IsEmpty())
    {
        Bag = {EHouseChaosEvent::PowerOutage, EHouseChaosEvent::FloorIsLego, EHouseChaosEvent::CandyDelivery, EHouseChaosEvent::PhoneCall};
        for (int32 Index = Bag.Num() - 1; Index > 0; --Index)
        {
            Bag.Swap(Index, FMath::RandRange(0, Index));
        }
    }
    return Bag.Pop();
}

bool UHouseChaosEventComponent::StartEvent(const EHouseChaosEvent Event)
{
    UWorld* World = GetWorld();
    if (!GetOwner()->HasAuthority() || !IsHunting() || Event == EHouseChaosEvent::None || GetActiveEvent() != EHouseChaosEvent::None)
    {
        return false;
    }
    State.Event = Event;
    State.StartedAt = ServerNow();
    State.EndsAt = State.StartedAt + GetEventSeconds(Event);
    EventActors.RemoveAll([](const TWeakObjectPtr<AActor>& Actor) { return !Actor.IsValid(); });
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (Event == EHouseChaosEvent::FloorIsLego)
    {
        // The stair landing is always one of them; the rest are drawn from the hallways of both floors.
        TArray<ATargetPoint*> Points = HouseMischief::PickPoints(*World, LandingPointTag, 1, 1);
        Points.Append(HouseMischief::PickPoints(*World, LegoPointTag, MinLegoPatches - Points.Num(), MaxLegoPatches - Points.Num()));
        for (const ATargetPoint* Point : Points)
        {
            if (AHouseLegoPatch* Patch = AHouseLegoPatch::SpillAt(*World, Point->GetActorLocation() + FVector(0, 0, 60), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), FloorIsLegoSeconds, true))
            {
                EventActors.Add(Patch);
            }
        }
    }
    else if (Event == EHouseChaosEvent::CandyDelivery)
    {
        bCandyOut = false;
        if (const ATargetPoint* Point = PickMarker(*World, CandyPointTag))
        {
            CandyPlace = Point->GetActorLocation();
            EventActors.Add(World->SpawnActor<AHousePinata>(CandyPlace, FRotator::ZeroRotator, Params));
        }
    }
    else if (Event == EHouseChaosEvent::PhoneCall)
    {
        if (const ATargetPoint* Point = PickMarker(*World, PhonePointTag))
        {
            EventActors.Add(World->SpawnActor<AHouseEventPhone>(Point->GetActorLocation(), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params));
        }
    }
    Sync();
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home chaos event %s, %.0f s left"), GetTitle(Event), GameState()->Round.EndsAt - State.StartedAt);
#endif
    return true;
}

void UHouseChaosEventComponent::SpawnCandies()
{
    bCandyOut = true;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const float Turn = FMath::FRandRange(0.f, 120.f);
    for (int32 Index = 0; Index < CandyCount; ++Index)
    {
        const FVector Out = FRotator(0.f, Turn + Index * 360.f / CandyCount, 0.f).RotateVector(FVector(CandySpread, 0, 0));
        EventActors.Add(GetWorld()->SpawnActor<AHouseSugarCandy>(CandyPlace + Out, FRotator::ZeroRotator, Params));
    }
}

void UHouseChaosEventComponent::FinishEvent()
{
    if (!GetOwner()->HasAuthority() || State.Event == EHouseChaosEvent::None)
    {
        return;
    }
    State.EndsAt = FMath::Min(State.EndsAt, ServerNow());
    for (const TWeakObjectPtr<AActor>& Actor : EventActors)
    {
        // An answered phone is already on its way out.
        if (Actor.IsValid() && Actor->GetLifeSpan() <= 0.f) { Actor->Destroy(); }
    }
    EventActors.RemoveAll([](const TWeakObjectPtr<AActor>& Actor) { return !Actor.IsValid(); });
    Sync();
}

void UHouseChaosEventComponent::UpdateDirector()
{
    if (!bHuntRunning || !IsHunting())
    {
        return;
    }
    const double Now = ServerNow();
    const double Left = GameState()->Round.EndsAt - Now;
    if (EventAtSecondsLeft > 0.f && Left <= EventAtSecondsLeft)
    {
        EventAtSecondsLeft = 0.f;
        StartEvent(DrawEvent());
    }
    if (GetActiveEvent() == EHouseChaosEvent::CandyDelivery && !bCandyOut && GetEventElapsed() >= CandyBurstSeconds)
    {
        SpawnCandies();
    }
    if (State.Event != EHouseChaosEvent::None && Now >= State.EndsAt && !EventActors.IsEmpty())
    {
        FinishEvent();
    }
    if (bEventsEnabled && State.OverdriveAt <= 0.0 && Left > 0.0 && Left <= OverdriveSeconds && GameState()->Round.HidersRemaining > 0)
    {
        State.OverdriveAt = Now;
        Sync();
#if !UE_BUILD_SHIPPING
        UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home Bedtime Overdrive, %.0f s left"), Left);
#endif
    }
}

EHouseChaosEvent UHouseChaosEventComponent::GetActiveEvent() const
{
    return State.Event != EHouseChaosEvent::None && IsHunting() && ServerNow() < State.EndsAt ? State.Event : EHouseChaosEvent::None;
}

bool UHouseChaosEventComponent::IsEventActive(const EHouseChaosEvent Event) const { return Event != EHouseChaosEvent::None && GetActiveEvent() == Event; }

float UHouseChaosEventComponent::GetEventElapsed() const { return FMath::Max(0.f, static_cast<float>(ServerNow() - State.StartedAt)); }

float UHouseChaosEventComponent::GetEventSecondsLeft() const { return FMath::Max(0.f, static_cast<float>(State.EndsAt - ServerNow())); }

bool UHouseChaosEventComponent::IsOverdrive() const { return State.OverdriveAt > 0.0 && IsHunting(); }

float UHouseChaosEventComponent::GetDarkness() const
{
    if (State.Event != EHouseChaosEvent::PowerOutage || !IsHunting())
    {
        return 0.f;
    }
    const float Elapsed = GetEventElapsed();
    const float SinceEnd = static_cast<float>(ServerNow() - State.EndsAt);
    if (SinceEnd >= PowerRestoreSeconds)
    {
        return 0.f;
    }
    // Mains flicker: deterministic, so every machine stutters together.
    const auto Flicker = [](const float Time) { return FMath::Frac(FMath::Sin(FMath::FloorToFloat(Time * 13.f) * 12.9898f) * 43758.547f); };
    if (SinceEnd >= 0.f)
    {
        const float Alpha = SinceEnd / PowerRestoreSeconds;
        const float Stutter = Alpha < 0.35f && Flicker(SinceEnd + 5.f) > 0.5f ? 0.45f : 0.f;
        return FMath::Clamp(1.f - FMath::SmoothStep(0.f, 1.f, Alpha) - Stutter, 0.f, 1.f);
    }
    if (Elapsed < PowerFlickerSeconds)
    {
        const float Alpha = Elapsed / PowerFlickerSeconds;
        return Flicker(Elapsed) < 0.25f + 0.65f * Alpha ? 0.85f : 0.15f * Alpha;
    }
    return 1.f;
}

// ---------------------------------------------------------------------------------------------------------------
// What each machine shows
// ---------------------------------------------------------------------------------------------------------------

const TCHAR* UHouseChaosEventComponent::GetTitle(const EHouseChaosEvent Event)
{
    switch (Event)
    {
    case EHouseChaosEvent::PowerOutage: return TEXT("POWER OUTAGE!");
    case EHouseChaosEvent::FloorIsLego: return TEXT("THE FLOOR IS LEGO!");
    case EHouseChaosEvent::CandyDelivery: return TEXT("CANDY DELIVERY!");
    case EHouseChaosEvent::PhoneCall: return TEXT("MOM'S ON THE PHONE!");
    default: return TEXT("");
    }
}

FLinearColor UHouseChaosEventComponent::GetAccent(const EHouseChaosEvent Event)
{
    switch (Event)
    {
    case EHouseChaosEvent::PowerOutage: return FLinearColor(0.42f, 0.62f, 1.f);
    case EHouseChaosEvent::FloorIsLego: return FLinearColor(1.f, 0.78f, 0.16f);
    case EHouseChaosEvent::CandyDelivery: return FLinearColor(1.f, 0.36f, 0.68f);
    case EHouseChaosEvent::PhoneCall: return FLinearColor(1.f, 0.30f, 0.24f);
    default: return FLinearColor(1.f, 0.55f, 0.16f);
    }
}

bool UHouseChaosEventComponent::GetBanner(FHouseChaosBanner& OutBanner, const bool bMom) const
{
    if (!IsHunting())
    {
        return false;
    }
    const double Now = ServerNow();
    if (State.OverdriveAt > 0.0 && Now - State.OverdriveAt < OverdriveBannerSeconds)
    {
        OutBanner.Title = TEXT("FINAL 45 SECONDS — BEDTIME OVERDRIVE!");
        OutBanner.Subtitle = bMom ? TEXT("Your slipper is on fire. Round them up.") : TEXT("You run faster now. Free the playpen!");
        OutBanner.Accent = GetAccent(EHouseChaosEvent::None);
        OutBanner.Age = static_cast<float>(Now - State.OverdriveAt);
        OutBanner.Length = OverdriveBannerSeconds;
        return true;
    }
    // Gone as soon as someone picks the phone up.
    if (State.Event == EHouseChaosEvent::None || Now - State.StartedAt >= EventBannerSeconds || Now >= State.EndsAt)
    {
        return false;
    }
    OutBanner.Title = GetTitle(State.Event);
    OutBanner.Accent = GetAccent(State.Event);
    OutBanner.Age = GetEventElapsed();
    OutBanner.Length = EventBannerSeconds;
    switch (State.Event)
    {
    case EHouseChaosEvent::PowerOutage:
        OutBanner.Subtitle = bMom ? TEXT("Flashlight on. Their pajamas glow in the dark.") : TEXT("Your pajamas glow in the dark. Run!");
        break;
    case EHouseChaosEvent::FloorIsLego:
        OutBanner.Subtitle = bMom ? TEXT("Watch your feet in the hallways and on the stairs.") : TEXT("Lead Mom through the hallways and stairs.");
        break;
    case EHouseChaosEvent::CandyDelivery:
        OutBanner.Subtitle = bMom ? TEXT("Three candies by the playpen. Guard them.") : TEXT("Three Sugar Rush candies by the playpen!");
        break;
    default:
        OutBanner.Subtitle = bMom ? TEXT("Answer it to hear which room a kid is in.") : TEXT("Hang up before Mom answers!");
        break;
    }
    return true;
}

void UHouseChaosEventComponent::PlayOnce(USoundBase* Sound, const float Volume) const
{
    UGameplayStatics::PlaySound2D(this, Sound, Volume);
}

void UHouseChaosEventComponent::SyncLoop(TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, const bool bPlay, const float Volume, const float Pitch)
{
    if (bPlay)
    {
        if (!Loop)
        {
            Loop = UGameplayStatics::CreateSound2D(this, Sound, Volume, Pitch, 0.f, nullptr, false, false);
            if (!Loop)
            {
                return;
            }
            Loop->SoundClassOverride = HouseAudio::GetMusicClass();
            Loop->FadeIn(0.5f);
        }
        Loop->SetVolumeMultiplier(Volume);
        Loop->SetPitchMultiplier(Pitch);
    }
    else if (Loop)
    {
        Loop->bAutoDestroy = true;
        Loop->FadeOut(0.8f, 0.f);
        Loop = nullptr;
    }
}

void UHouseChaosEventComponent::ApplyDarkness(const float Darkness)
{
    if (FMath::IsNearlyEqual(Darkness, AppliedDarkness, 0.002f) && (Darkness > 0.f) == (AppliedDarkness > 0.f))
    {
        return;
    }
    if (DimmedLights.IsEmpty())
    {
        // Only the house's own lights. Flashlights, appliances and event props keep theirs.
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            if (!It->IsA<ALight>() && !It->IsA<ASkyLight>()) { continue; }
            TInlineComponentArray<ULightComponentBase*> Lights(*It);
            for (ULightComponentBase* Light : Lights)
            {
                FDimmedLight& Entry = DimmedLights.AddDefaulted_GetRef();
                Entry.Light = Light;
                Entry.Intensity = Light->Intensity;
                Entry.Floor = Light->IsA<USkyLightComponent>() ? OutageSkyLight : Light->IsA<UDirectionalLightComponent>() ? OutageMoonlight : 0.f;
            }
        }
    }
    AppliedDarkness = Darkness;
    for (const FDimmedLight& Entry : DimmedLights)
    {
        ULightComponentBase* Light = Entry.Light.Get();
        const float Intensity = Darkness > 0.f ? Entry.Intensity * FMath::Lerp(1.f, Entry.Floor, Darkness) : Entry.Intensity;
        if (USkyLightComponent* Sky = Cast<USkyLightComponent>(Light)) { Sky->SetIntensity(Intensity); }
        else if (ULightComponent* Lamp = Cast<ULightComponent>(Light)) { Lamp->SetIntensity(Intensity); }
    }
    if (Darkness <= 0.f)
    {
        DimmedLights.Reset();
    }
}

void UHouseChaosEventComponent::UpdatePresentation()
{
    const double Now = ServerNow();
    const bool bHunting = IsHunting();
    const bool bOverdrive = IsOverdrive();
    const float Darkness = GetDarkness();
    ApplyDarkness(Darkness);

    const bool bFlashlight = IsEventActive(EHouseChaosEvent::PowerOutage) && GetEventElapsed() >= PowerFlickerSeconds;
    for (AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
    {
        Mom->SetFlashlight(bFlashlight);
        if (Mom->Slipper) { Mom->Slipper->SetFiery(bOverdrive); }
    }
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        Kid->SetClothGlow(Darkness);
    }

    if (bHunting && State.Event != EHouseChaosEvent::None && State.StartedAt != HeardEventAt)
    {
        HeardEventAt = State.StartedAt;
        if (Now - State.StartedAt < 2.0)
        {
            PlayOnce(StingSound, 0.8f);
            if (State.Event == EHouseChaosEvent::PowerOutage) { PlayOnce(PowerDownSound, 0.9f); }
        }
    }
    if (bHunting && State.Event == EHouseChaosEvent::PowerOutage && Now >= State.EndsAt && HeardPowerUpFor != State.StartedAt)
    {
        HeardPowerUpFor = State.StartedAt;
        if (Now - State.EndsAt < 1.0) { PlayOnce(PowerUpSound, 0.8f); }
    }
    if (bOverdrive && State.OverdriveAt != HeardOverdriveAt)
    {
        HeardOverdriveAt = State.OverdriveAt;
        if (Now - State.OverdriveAt < 2.0) { PlayOnce(OverdriveSound, 0.9f); }
    }
    SyncLoop(ToyBoxAudio, ToyBoxMusic, IsEventActive(EHouseChaosEvent::FloorIsLego), 0.5f, 1.f);
    // The chase layer creeps in, then gets louder and up to 15% faster as the clock runs down.
    const float Rush = bOverdrive ? FMath::Clamp(static_cast<float>(Now - State.OverdriveAt) / OverdriveSeconds, 0.f, 1.f) : 0.f;
    SyncLoop(ChaseAudio, ChaseMusic, bOverdrive, FMath::Lerp(0.30f, 0.55f, Rush), FMath::Lerp(1.f, ChaseTopPitch, Rush));
}

void UHouseChaosEventComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!GameState())
    {
        return;
    }
    if (GetOwner()->HasAuthority())
    {
        UpdateDirector();
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        UpdatePresentation();
    }
}

void UHouseChaosEventComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    ApplyDarkness(0.f);
    for (UAudioComponent* Loop : {ToyBoxAudio.Get(), ChaseAudio.Get()})
    {
        if (Loop) { Loop->Stop(); }
    }
    Super::EndPlay(Reason);
}
