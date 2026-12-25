#include "HouseCookieHeist.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** Where the lid sits, and where it lands once the jar is empty. */
    const FVector JarLidHome(0, 0, 70);
    const FVector JarLidOnFloor(46, 18, 9);
    constexpr int32 JarSteamCount = 5;
    constexpr int32 JarCrumbCount = 10;
}

AHouseCookieJar::AHouseCookieJar()
{
    Solid = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Solid"));
    Solid->SetupAttachment(GetRootComponent());
    Solid->InitCapsuleSize(34.f, 44.f);
    Solid->SetRelativeLocation(FVector(0, 0, 44));
    Solid->SetCollisionObjectType(ECC_WorldDynamic);
    Solid->SetCollisionResponseToAllChannels(ECR_Block);
    Solid->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    Solid->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Solid->SetGenerateOverlapEvents(false);
    Solid->SetCanEverAffectNavigation(false);
    Solid->CanCharacterStepUpOn = ECB_No;

    Jar = CreateDefaultSubobject<USceneComponent>(TEXT("Jar"));
    Jar->SetupAttachment(GetRootComponent());
    Lid = CreateDefaultSubobject<USceneComponent>(TEXT("Lid"));
    Lid->SetupAttachment(Jar);
    Lid->SetRelativeLocation(JarLidHome);
    Cookies = CreateDefaultSubobject<USceneComponent>(TEXT("Cookies"));
    Cookies->SetupAttachment(Jar);
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Jar);
    Glow->SetRelativeLocation(FVector(0, 0, 105));
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetIntensityUnits(ELightUnits::Lumens);
    Glow->SetIntensity(0.f);
    Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.22f));
    Glow->SetAttenuationRadius(260.f);
    Glow->SetCastShadows(false);
    Glow->MaxDrawDistance = HouseLamps::DrawDistance;
    Glow->MaxDistanceFadeRange = HouseLamps::FadeRange;

    static ConstructorHelpers::FObjectFinder<USoundBase> CrunchAsset(TEXT("/Game/House/Audio/Modes/S_Loop_Crunch"));
    static ConstructorHelpers::FObjectFinder<USoundBase> EmptyAsset(TEXT("/Game/House/Audio/Modes/SC_JarEmpty"));
    CrunchSound = CrunchAsset.Object;
    EmptySound = EmptyAsset.Object;
}

void AHouseCookieJar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseCookieJar, CoolAt);
    DOREPLIFETIME(AHouseCookieJar, bStolen);
    DOREPLIFETIME(AHouseCookieJar, StolenAt);
}

void AHouseCookieJar::SetCoolAt(const double ServerTime)
{
    CoolAt = ServerTime;
    ForceNetUpdate();
}

bool AHouseCookieJar::IsCool() const { return CoolAt > 0.0 && HouseMischief::ServerNow(GetWorld()) >= CoolAt; }

float AHouseCookieJar::GetHeatRemaining() const
{
    return CoolAt > 0.0 ? FMath::Max(0.f, static_cast<float>(CoolAt - HouseMischief::ServerNow(GetWorld()))) : -1.f;
}

void AHouseCookieJar::FinishHold(AHouseHider& Kid)
{
    bStolen = true;
    StolenAt = HouseMischief::ServerNow(GetWorld());
    ForceNetUpdate();
    OnRep_Stolen();
    AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
    if (UHouseCookieHeistRules* Rules = Mode ? Cast<UHouseCookieHeistRules>(&Mode->GetRules()) : nullptr)
    {
        // May end the round, and this jar with it.
        Rules->OnJarEmptied(Kid, GetActorLocation());
    }
}

void AHouseCookieJar::OnRep_Stolen()
{
    if (bStolen && GetNetMode() != NM_DedicatedServer && EmptySound && HouseMischief::IsFresh(GetWorld(), StolenAt))
    {
        UGameplayStatics::PlaySoundAtLocation(this, EmptySound, GetInteractPoint(), 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 500.f, 4200.f));
    }
}

void AHouseCookieJar::BuildLook()
{
    const FLinearColor Glaze(0.02f, 0.30f, 0.62f), Cream(0.92f, 0.84f, 0.66f), Dough(0.55f, 0.24f, 0.06f), Chip(0.05f, 0.015f, 0.005f), Gold(1.f, 0.62f, 0.08f);
    AddPart(*this, *Jar, CylinderMesh, FVector(0, 0, 3), FVector(56, 56, 6), Glaze, 0.1f);
    AddPart(*this, *Jar, SphereMesh, FVector(0, 0, 34), FVector(74, 74, 72), Glaze, 0.1f);
    AddPart(*this, *Jar, CylinderMesh, FVector(0, 0, 62), FVector(52, 52, 10), Cream, 0.1f);
    // A cookie painted on two sides, so it reads as a cookie jar from anywhere.
    for (const float Side : {0.f, 180.f})
    {
        const FRotator Face(90, Side, 0);
        const FVector Out = FRotator(0, Side, 0).Vector();
        AddPart(*this, *Jar, CylinderMesh, FVector(0, 0, 34) + Out * 36.f, FVector(38, 38, 4), Dough, 0.25f, Face);
        for (const FVector2D& Spot : {FVector2D(-9, 6), FVector2D(8, 9), FVector2D(1, -3), FVector2D(-6, -10), FVector2D(11, -6)})
        {
            AddPart(*this, *Jar, SphereMesh, FVector(0, 0, 34 + Spot.Y) + Out * 38.f + FVector(-Out.Y, Out.X, 0) * Spot.X, FVector(6), Chip);
        }
    }
    // Cookies heaped up to the brim.
    const struct { FVector Place; FRotator Turn; } Heap[] = {
        {{-9, -6, 68}, {24, 20, 0}}, {{10, -4, 69}, {-28, 80, 8}}, {{0, 11, 69}, {32, -50, 0}}, {{2, 0, 76}, {12, 140, 10}}, {{-12, 9, 66}, {-40, 10, 0}}};
    for (const auto& Cookie : Heap)
    {
        AddPart(*this, *Cookies, CylinderMesh, Cookie.Place, FVector(27, 27, 6), Dough, 0.3f, Cookie.Turn);
        const FTransform At(Cookie.Turn, Cookie.Place);
        for (const FVector2D& Spot : {FVector2D(-6, 3), FVector2D(5, 6), FVector2D(4, -6), FVector2D(-4, -6)})
        {
            AddPart(*this, *Cookies, SphereMesh, At.TransformPosition(FVector(Spot.X, Spot.Y, 3)), FVector(5), Chip);
        }
    }
    AddPart(*this, *Lid, CylinderMesh, FVector(0, 0, 2), FVector(60, 60, 7), Glaze, 0.1f);
    AddPart(*this, *Lid, SphereMesh, FVector(0, 0, 6), FVector(52, 52, 22), Glaze, 0.1f);
    AddPart(*this, *Lid, SphereMesh, FVector(0, 0, 20), FVector(15), Gold, 0.5f);
    for (int32 Index = 0; Index < JarSteamCount; ++Index)
    {
        Steam.Add(AddLoosePart(*this, *Jar, SphereMesh, FVector::ZeroVector, FVector(14), FLinearColor(0.85f, 0.88f, 0.92f), 0.35f));
    }
    for (int32 Index = 0; Index < JarCrumbCount; ++Index)
    {
        Crumbs.Add(AddLoosePart(*this, *Jar, CubeMesh, FVector::ZeroVector, FVector(5, 4, 3), (Index % 3) ? Dough : Chip, 0.2f));
    }
    for (const TArray<TObjectPtr<UStaticMeshComponent>>* Parts : {&Steam, &Crumbs})
    {
        for (UStaticMeshComponent* Part : *Parts)
        {
            Part->SetCastShadow(false);
            Part->SetVisibility(false);
        }
    }
}

void AHouseCookieJar::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsActorBeingDestroyed() || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const float Time = GetWorld()->GetTimeSeconds() + GetUniqueID() % 7;
    const bool bHot = !bStolen && !IsCool();
    const bool bRobbed = !bStolen && GetHolder() != nullptr;
    if (bRobbed && !Crunch && CrunchSound)
    {
        Crunch = UGameplayStatics::SpawnSoundAttached(CrunchSound, Jar, NAME_None, FVector(0, 0, 60), EAttachLocation::KeepRelativeOffset,
            true, 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 600.f, 3800.f));
    }
    else if (!bRobbed && Crunch)
    {
        Crunch->FadeOut(0.12f, 0.f);
        Crunch = nullptr;
    }

    const float Shake = bRobbed ? 1.f : 0.f;
    Jar->SetRelativeLocationAndRotation(FVector(0, 0, Shake * 3.f * FMath::Abs(FMath::Sin(Time * 23.f))), FRotator(Shake * 4.f * FMath::Sin(Time * 19.f), 0, Shake * 5.f * FMath::Sin(Time * 27.f)));
    Cookies->SetVisibility(!bStolen, true);
    // Shut while hot, propped open while ready, dancing while robbed, on the floor once it is all over.
    const float Pop = bStolen ? FMath::Clamp(static_cast<float>(HouseMischief::ServerNow(GetWorld()) - StolenAt) / 0.45f, 0.f, 1.f) : 0.f;
    const FVector Ajar = JarLidHome + (bHot ? FVector(0, 0, -3) : FVector(-13, 0, 12 + Shake * 9.f * FMath::Abs(FMath::Sin(Time * 17.f))));
    Lid->SetRelativeLocationAndRotation(FMath::Lerp(Ajar, JarLidOnFloor, Pop) + FVector(0, 0, 70.f * FMath::Sin(Pop * UE_PI)),
        FRotator(bHot ? 0.f : -24.f, 0, 0) + FRotator(0, 0, 62.f * Pop));
    Glow->SetIntensity(bStolen || bHot ? 0.f : 170.f + 50.f * FMath::Sin(Time * 3.f));

    for (int32 Index = 0; Index < Steam.Num(); ++Index)
    {
        const float Age = FMath::Frac(Time * 0.45f + static_cast<float>(Index) / Steam.Num());
        Steam[Index]->SetVisibility(bHot);
        Steam[Index]->SetRelativeLocation(FVector(16.f * FMath::Sin(Index * 2.4f + Age * 3.f), 16.f * FMath::Cos(Index * 2.4f + Age * 2.f), 84.f + 62.f * Age));
        Steam[Index]->SetRelativeScale3D(FVector(0.04f + 0.17f * FMath::Sin(Age * UE_PI)));
    }
    for (int32 Index = 0; Index < Crumbs.Num(); ++Index)
    {
        const float Age = FMath::Frac(Time * 1.9f + Index * 0.37f);
        const float Angle = Index * 2.1f + FMath::FloorToFloat(Time * 1.9f + Index * 0.37f);
        Crumbs[Index]->SetVisibility(bRobbed);
        Crumbs[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * (14.f + 62.f * Age), FMath::Sin(Angle) * (14.f + 62.f * Age), 78.f + 150.f * Age * (0.75f - Age)));
        Crumbs[Index]->SetRelativeRotation(FRotator(Time * 420.f, Index * 60.f, Time * 300.f));
    }
}

void UHouseCookieHeistRules::BeginRound()
{
    EndRound();
    UWorld* World = GetMode().GetWorld();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (const ATargetPoint* Point : HouseMischief::PickPoints(*World, AHouseCookieJar::PointTag, HouseHeistTuning::JarCount, HouseHeistTuning::JarCount))
    {
        World->SpawnActor<AHouseCookieJar>(Point->GetActorLocation(), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params);
    }
}

void UHouseCookieHeistRules::BeginHunt()
{
    UWorld* World = GetMode().GetWorld();
    // The order they came out in was already drawn at random.
    double CoolAt = HouseMischief::ServerNow(World) + HouseHeistTuning::FirstJarSeconds;
    for (TActorIterator<AHouseCookieJar> It(World); It; ++It)
    {
        It->SetCoolAt(CoolAt);
        CoolAt += HouseHeistTuning::JarIntervalSeconds;
    }
}

void UHouseCookieHeistRules::EndRound()
{
    for (TActorIterator<AHouseCookieJar> It(GetMode().GetWorld()); It; ++It)
    {
        It->Destroy();
    }
}

void UHouseCookieHeistRules::OnJarEmptied(AHouseHider& Kid, const FVector& Where)
{
    AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    AHousePlayerState* Player = Kid.GetPlayerState<AHousePlayerState>();
    if (!State || State->Round.Phase != EHousePhase::Hunt)
    {
        return;
    }
    ++State->Round.CookiesStolen;
    State->ForceNetUpdate();
    if (Player)
    {
        ++Player->CookiesStolen;
        Player->ForceNetUpdate();
    }
    const int32 Left = HouseHeistTuning::JarCount - State->Round.CookiesStolen;
    if (Left <= 0)
    {
        GetMode().EndRound(EHouseEnding::JarsEmptied);
        return;
    }
    HouseNews::Post(GetMode().GetWorld(), EHouseNews::JarEmptied, nullptr, Left);
}

FHouseVerdict UHouseCookieHeistRules::Judge(const EHouseEnding Ending) const
{
    const AHouseGameState* State = GetMode().GetGameState<AHouseGameState>();
    const int32 Saved = HouseHeistTuning::JarCount - (State ? State->Round.CookiesStolen : 0);
    switch (Ending)
    {
    case EHouseEnding::JarsEmptied:
        return {false, TEXT("KIDS WIN! Five jars, no cookies, crumbs everywhere."), TEXT("COOKIES GONE!"), TEXT("Five jars. Zero cookies. No regrets.")};
    case EHouseEnding::TimeUp:
        return {true, FString::Printf(TEXT("MOM WINS! Bedtime, and %d cookie %s still full."), Saved, Saved == 1 ? TEXT("jar is") : TEXT("jars are")),
            TEXT("BEDTIME!"), FString::Printf(TEXT("%d of %d cookie jars survived the night."), Saved, HouseHeistTuning::JarCount)};
    default:
        return {true, TEXT("MOM WINS! Every cookie thief is in the playpen."), TEXT("ALL CAUGHT!"), TEXT("Every cookie thief is behind bars.")};
    }
}

void UHouseCookieHeistRules::AddAwards(TConstArrayView<const AHousePlayerState*> Players, const bool bMomWon, TArray<FHouseAward>& Awards) const
{
    const AHousePlayerState* Best = nullptr;
    for (const AHousePlayerState* Player : Players)
    {
        if (Player->CookiesStolen > (Best ? Best->CookiesStolen : 0)) { Best = Player; }
    }
    if (Best)
    {
        FHouseAward& Award = Awards.AddDefaulted_GetRef();
        Award.Id = EHouseAwardId::CookieMonster;
        Award.Title = TEXT("COOKIE MONSTER");
        Award.WinnerName = NameOf(*Best);
        Award.StatLine = FString::Printf(TEXT("%d %s Emptied"), Best->CookiesStolen, Best->CookiesStolen == 1 ? TEXT("Jar") : TEXT("Jars"));
    }
}
