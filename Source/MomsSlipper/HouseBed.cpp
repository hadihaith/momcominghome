#include "HouseBed.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HouseBots.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHighlight.h"
#include "HouseMatchRules.h"
#include "HouseMidnightSnack.h"
#include "HouseNannyCam.h"
#include "HouseSeeker.h"
#include "HouseTummy.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** Where the face of a sleeping kid is, from the middle of the bed. */
    const FVector BedFace(-62, 0, 26);
    /** The covers, from the chin of the sleeper to the foot end. */
    constexpr float CoverChin = -42.f;
    constexpr float CoverLength = 142.f;
}

AHouseBed::AHouseBed()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    HitBox->InitBoxExtent(FVector(90, 50, 20));
    HitBox->SetCollisionProfileName(TEXT("NoCollision"));
    ExitOffset = FVector(0, 130, 0);
    Archetype = EHidingSpotArchetype::SlidingCurtain;
    Voice = EHouseVoice::Muffled;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CoverAsset(TEXT("/Game/House/Furniture/Crafted/SM_BedCover"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LumpAsset(TEXT("/Game/House/Furniture/Crafted/SM_BedLump"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HemAsset(TEXT("/Game/House/Furniture/Crafted/SM_BedHem"));
    static ConstructorHelpers::FObjectFinder<USoundBase> WhooshAsset(TEXT("/Game/House/Audio/Bedtime/SC_BedWhoosh"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AsleepAsset(TEXT("/Game/House/Audio/Bedtime/SC_FastAsleep"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AhaAsset(TEXT("/Game/House/Audio/Bedtime/SC_Aha"));
    WhooshSound = WhooshAsset.Object;
    AsleepSound = AsleepAsset.Object;
    AhaSound = AhaAsset.Object;

    const auto AddCloth = [this](const TCHAR* Name, UStaticMesh* Mesh)
    {
        UStaticMeshComponent* Cloth = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Cloth->SetupAttachment(HitBox);
        Cloth->SetStaticMesh(Mesh);
        Cloth->SetCollisionProfileName(TEXT("NoCollision"));
        Cloth->SetGenerateOverlapEvents(false);
        Cloth->SetCanEverAffectNavigation(false);
        return Cloth;
    };
    Cover = AddCloth(TEXT("Cover"), CoverAsset.Object);
    Lump = AddCloth(TEXT("Lump"), LumpAsset.Object);
    Lump->SetVisibility(false);
    Hem = AddCloth(TEXT("Hem"), HemAsset.Object);
    Hem->SetUsingAbsoluteScale(true);
    Hem->SetCastShadow(false);
    Hem->SetVisibility(false);
    Sock = CreateDefaultSubobject<USceneComponent>(TEXT("Sock"));
    Sock->SetupAttachment(HitBox);
    Sock->SetRelativeLocation(FVector(86, 34, 10));
    Sock->SetVisibility(false);
}

void AHouseBed::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseBed, RestedAt);
}

void AHouseBed::BeginPlay()
{
    Super::BeginPlay();
    // One and the same cloth, whatever colour this bed has been given.
    Hem->SetMaterial(0, Cover->GetMaterial(0));
    for (int32 Slot = 0; Slot < Lump->GetNumMaterials(); ++Slot) { Lump->SetMaterial(Slot, Cover->GetMaterial(Slot)); }
}

void AHouseBed::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    SpreadCover(0.f);
}

void AHouseBed::SpreadCover(const float Pull)
{
    // The chin end stays where it is, however long the bed.
    Cover->SetRelativeLocation(FVector(CoverChin + CoverLength * CoverSize.X, 0, 0));
    Cover->SetRelativeScale3D(FVector(CoverSize.X * (1.f - Pull), CoverSize.Y, 1.f + 6.f * Pull));
}

bool AHouseBed::IsOpen() const { return HouseMatch::IsMode(GetWorld(), EHouseMatchMode::MidnightSnack); }

float AHouseBed::GetRestRemaining() const { return FMath::Max(0.f, static_cast<float>(RestedAt - HouseMischief::ServerNow(GetWorld()))); }

bool AHouseBed::CanManualCheck(const AHouseSeeker& Seeker) const { return GetRestRemaining() <= 0.f && Super::CanManualCheck(Seeker); }

// Over the edge on the side that one gets in, well above the mattress.
FVector AHouseBed::GetReachPoint() const { return GetActorLocation() + GetOutwardDirection() * 50.0 + FVector(0, 0, 40); }

// The covers come off anywhere between the pillow and the toes.
FVector AHouseBed::GetHoldPoint(const FVector& From) const
{
    const FVector Middle = GetActorLocation() + FVector(0, 0, 40);
    return FMath::ClosestPointOnSegment(From, Middle - GetActorForwardVector() * 60.0, Middle + GetActorForwardVector() * 95.0);
}

FVector AHouseBed::GetHiddenPoseLocation() const
{
    // The capsule stands on the mattress; the pose lies down inside it.
    return GetActorLocation() + FVector(0, 0, GetDefault<AHouseHider>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
}

FTransform AHouseBed::GetPeekCameraTransform() const
{
    const FVector Face = GetActorTransform().TransformPosition(BedFace);
    const FVector Doorway = GetActorTransform().TransformPosition(Door);
    const FVector Way = (Doorway - Face).GetSafeNormal2D();
    const FVector Eyes = Face + Way * 24.0 + FVector(0, 0, 26);
    return FTransform((Doorway - Eyes).Rotation(), Eyes);
}

FVector AHouseBed::GetPromptLocation() const { return GetActorLocation() + FVector(0, 0, 52); }

EHouseHighlight AHouseBed::GetBustHighlight() const { return EHouseHighlight::BedBust; }

AHouseBed* AHouseBed::FindUnder(const AHouseHider& Kid) { return Cast<AHouseBed>(Kid.HideSpot); }

EHouseBedCheck AHouseBed::CheckBed() const
{
    const AHouseHider* Kid = GetOccupant();
    if (!IsValid(Kid) || Kid->HideSpot != this)
    {
        return EHouseBedCheck::Empty;
    }
    return Kid->GetTummy()->GetTell() == EHouseBedTell::None ? EHouseBedCheck::Asleep : EHouseBedCheck::Busted;
}

void AHouseBed::ResolveManualCheck()
{
    AHouseSeeker* Mom = RepState.CheckingSeeker;
    const AHouseHider* Kid = GetOccupant();
    const EHouseBedTell Tell = Kid ? Kid->GetTummy()->GetTell() : EHouseBedTell::None;
    if (!HasAuthority() || !IsValid(Mom) || CheckBed() != EHouseBedCheck::Asleep)
    {
        const bool bBusted = HasAuthority() && IsValid(Mom) && CheckBed() == EHouseBedCheck::Busted;
        Super::ResolveManualCheck();
        if (bBusted && RepState.State == EHidingSpotState::FlushedOpen) { Mom->FinishBedCheck(Tell, GetPromptLocation()); }
        return;
    }
    RestedAt = HouseMischief::ServerNow(GetWorld()) + HouseBedtimeTuning::BedRestSeconds;
    RepState.CheckingSeeker = nullptr;
    RaiseEvent(EHidingSpotEvent::TuckedIn);
    ApplySpotState();
    FlushSpotNet();
    Mom->FinishBedCheck(EHouseBedTell::None, GetPromptLocation());
    Kid->GetTummy()->NotifyFooled();
}

void AHouseBed::ResetForNewRound()
{
    RestedAt = 0.0;
    Super::ResetForNewRound();
}

void AHouseBed::NotifyRumble()
{
    if (HasAuthority() && RepState.State == EHidingSpotState::Occupied)
    {
        RaiseEvent(EHidingSpotEvent::TummyRumble);
        HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Rumble);
        AHouseNannyCam::Hear(*this, GetActorLocation(), EHouseCamAlert::Tummy);
        ApplySpotState();
        FlushSpotNet();
    }
}

void AHouseBed::ApplySpotState()
{
    Super::ApplySpotState();
    if (GetNetMode() != NM_DedicatedServer) { SetActorTickEnabled(true); }
}

void AHouseBed::OnSpotEvent(const EHidingSpotEvent Event)
{
    if (GetNetMode() == NM_DedicatedServer) { return; }
    const auto Play = [this](USoundBase* Sound, const float Volume, const float Inner, const float Falloff)
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, GetPromptLocation(), Volume, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, Inner, Falloff));
    };
    switch (Event)
    {
    case EHidingSpotEvent::Enter:
    case EHidingSpotEvent::Exit: Play(WhooshSound, 0.7f, 200.f, 1100.f); break;
    case EHidingSpotEvent::TuckedIn: Play(AsleepSound, 1.f, 260.f, 1000.f); break;
    case EHidingSpotEvent::FlushedManual: Play(AhaSound, 1.f, 500.f, 3200.f); break;
    default: break;
    }
}

void AHouseBed::BuildSock()
{
    const FLinearColor Stripes[] = {FLinearColor(0.85f, 0.06f, 0.16f), FLinearColor(0.92f, 0.86f, 0.72f)};
    GetDefault<AHouseMidnightSnack>()->BuildSock(*this, *Sock, Stripes[0], Stripes[1]);
    bSockBuilt = true;
}

void AHouseBed::ShowHem(const bool bShow, const FTransform& Eyes)
{
    if (Hem->IsVisible() != bShow) { Hem->SetVisibility(bShow); }
    if (bShow)
    {
        // Low in the picture, and it stays put when the kid looks around.
        const float Breath = 0.6f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.8f);
        const FRotator Flat(0.0, Eyes.Rotator().Yaw, 0.0);
        Hem->SetWorldLocationAndRotation(Eyes.GetLocation() + Flat.RotateVector(FVector(20, 0, -11.0 + Breath)), Flat);
    }
}

void AHouseBed::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const AHouseHider* Kid = GetOccupant();
    const UHouseTummyComponent* Tummy = Kid ? Kid->GetTummy() : nullptr;
    const EHidingSpotState State = GetSpotState();
    const bool bIn = Kid && (State == EHidingSpotState::Entering || State == EHidingSpotState::Occupied);
    const float Time = GetWorld()->GetTimeSeconds();

    // Mom lifts one corner to look, and throws the whole thing back when she has seen enough.
    const float Pull = State == EHidingSpotState::FlushedOpen ? 0.68f : IsValid(GetRepState().CheckingSeeker) ? 0.1f : 0.f;
    Pulled = FMath::FInterpTo(Pulled, Pull, DeltaSeconds, 14.f);
    Filled = FMath::FInterpTo(Filled, bIn ? 1.f : 0.f, DeltaSeconds, 13.f);
    SpreadCover(Pulled);

    float Rise = 0.f;
    FVector Shiver = FVector::ZeroVector;
    if (Tummy && bIn)
    {
        const float SinceRumble = Tummy->GetSecondsSinceRumble();
        const float Rumble = FMath::Clamp(1.f - SinceRumble / 1.3f, 0.f, 1.f);
        Rise = Tummy->IsPanting() ? 0.15f * FMath::Sin(Time * 17.f) : 0.035f * FMath::Sin(Time * 1.8f + GetUniqueID() % 5);
        Rise += Rumble * 0.16f * FMath::Sin(Time * 41.f);
        Shiver = Rumble * FVector(2.2f * FMath::Sin(Time * 33.f), 3.4f * FMath::Sin(Time * 27.f), 0.f);
    }
    const bool bShowLump = Filled > 0.03f;
    if (Lump->IsVisible() != bShowLump) { Lump->SetVisibility(bShowLump); }
    Lump->SetRelativeLocation(Shiver + FVector(Pulled * 60.f, 0, 0));
    Lump->SetRelativeScale3D(FVector(1.f, 1.f, FMath::Max(0.02f, Filled * (1.f + Rise))));

    const bool bSock = bIn && Tummy && Tummy->IsSockOut();
    if (bSock && !bSockBuilt) { BuildSock(); }
    if (Sock->IsVisible() != bSock) { Sock->SetVisibility(bSock, true); }
    if (bSock) { Sock->SetRelativeRotation(FRotator(0.f, 22.f + 5.f * FMath::Sin(Time * 9.f), 7.f * FMath::Sin(Time * 6.f))); }

    const bool bMine = bIn && State == EHidingSpotState::Occupied && Kid->IsLocallyControlled() && Kid->IsPlayerControlled();
    ShowHem(bMine, bMine ? GetPeekCameraTransform() : FTransform::Identity);
    if (State == EHidingSpotState::Empty && Filled < 0.01f && Pulled < 0.005f)
    {
        SetActorTickEnabled(false);
    }
}
