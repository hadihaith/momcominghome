#include "HouseTummy.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseAchievements.h"
#include "HouseBots.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseMatchRules.h"
#include "HouseMidnightSnack.h"
#include "HouseNannyCam.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSkins.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr int32 TummyCrumbCount = 6;
    /** For everybody who is not hungry at all. */
    constexpr float NeverHungry = 1000.f;
}

UHouseTummyComponent::UHouseTummyComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    SetIsReplicatedByDefault(true);
    static ConstructorHelpers::FObjectFinder<USoundBase> CrunchAsset(TEXT("/Game/House/Audio/Modes/S_Loop_Crunch"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PantAsset(TEXT("/Game/House/Audio/Bedtime/S_Loop_BedPant"));
    static ConstructorHelpers::FObjectFinder<USoundBase> GurgleAsset(TEXT("/Game/House/Audio/Bedtime/SC_Gurgle"));
    static ConstructorHelpers::FObjectFinder<USoundBase> GrumbleAsset(TEXT("/Game/House/Audio/Bedtime/SC_Grumble"));
    static ConstructorHelpers::FObjectFinder<USoundBase> GulpAsset(TEXT("/Game/House/Audio/Bedtime/SC_Gulp"));
    static ConstructorHelpers::FObjectFinder<USoundBase> WipeAsset(TEXT("/Game/House/Audio/Bedtime/SC_Wipe"));
    CrunchSound = CrunchAsset.Object;
    PantSound = PantAsset.Object;
    GurgleSound = GurgleAsset.Object;
    GrumbleSound = GrumbleAsset.Object;
    GulpSound = GulpAsset.Object;
    WipeSound = WipeAsset.Object;
}

void UHouseTummyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHouseTummyComponent, State);
    DOREPLIFETIME_CONDITION(UHouseTummyComponent, HungryAt, COND_OwnerOnly);
}

AHouseHider& UHouseTummyComponent::GetKid() const { return *CastChecked<AHouseHider>(GetOwner()); }

double UHouseTummyComponent::ServerNow() const { return HouseMischief::ServerNow(GetWorld()); }

bool UHouseTummyComponent::IsOn() const { return HouseMatch::IsMode(GetWorld(), EHouseMatchMode::MidnightSnack) && GetKid().IsInPlay(); }

float UHouseTummyComponent::GetEatingProgress() const
{
    return IsEating() ? FMath::Clamp(static_cast<float>(ServerNow() - State.EatingSince) / HouseBedtimeTuning::EatSeconds, 0.f, 1.f) : 0.f;
}

float UHouseTummyComponent::GetWipingProgress() const
{
    return IsWiping() ? FMath::Clamp(static_cast<float>(ServerNow() - State.WipingSince) / HouseBedtimeTuning::WipeSeconds, 0.f, 1.f) : 0.f;
}

float UHouseTummyComponent::GetHungerRemaining() const
{
    return HungryAt > 0.0 && IsOn() ? FMath::Max(0.f, static_cast<float>(HungryAt - ServerNow())) : NeverHungry;
}

EHouseBedTell UHouseTummyComponent::GetTell() const
{
    return IsSmudged() ? EHouseBedTell::Smudges : State.Snack != EHouseSnack::None ? EHouseBedTell::Snack : IsPanting() ? EHouseBedTell::Panting :
        GetSecondsSinceRumble() < HouseBedtimeTuning::RumbleGuiltSeconds ? EHouseBedTell::Rumble : IsSockOut() ? EHouseBedTell::Sock : EHouseBedTell::None;
}

bool UHouseTummyComponent::CanEat() const
{
    const AHouseHider& Kid = GetKid();
    return State.Snack != EHouseSnack::None && IsOn() && Kid.IsFreeOnFoot() && Kid.GetCharacterMovement()->IsMovingOnGround() &&
        Kid.GetVelocity().Size2D() < HouseBedtimeTuning::EatWalkSpeed;
}

bool UHouseTummyComponent::CanWipe() const { return IsSmudged() && !IsWiping() && IsOn() && GetKid().IsFreeOnFoot(); }

bool UHouseTummyComponent::RequestEat(const bool bEat)
{
    if (State.Snack == EHouseSnack::None || !IsOn())
    {
        return false;
    }
    ServerSetEating(bEat);
    return true;
}

bool UHouseTummyComponent::RequestWipe()
{
    if (!CanWipe())
    {
        // While they are at it the key does nothing, rather than make them faint.
        return IsWiping();
    }
    ServerWipe();
    return true;
}

void UHouseTummyComponent::ServerSetEating_Implementation(const bool bEat) { SetEating(bEat); }

void UHouseTummyComponent::ServerWipe_Implementation() { StartWiping(); }

void UHouseTummyComponent::Begin(const float HungryIn)
{
    State = FHouseTummy();
    HungryAt = NextRumbleAt = ServerNow() + HungryIn;
    RanAt = -100.0;
    Publish();
}

void UHouseTummyComponent::Take(const EHouseSnack Snack)
{
    State.Snack = Snack;
    State.EatingSince = 0.0;
    Publish();
}

void UHouseTummyComponent::SetEating(const bool bEat)
{
    if (bEat != IsEating() && (!bEat || CanEat()))
    {
        State.EatingSince = bEat ? ServerNow() : 0.0;
        State.WipingSince = 0.0;
        Publish();
    }
}

void UHouseTummyComponent::StartWiping()
{
    if (CanWipe())
    {
        State.WipingSince = ServerNow();
        State.EatingSince = 0.0;
        Publish();
    }
}

void UHouseTummyComponent::NotifyInBed(const AHouseBed& Bed)
{
    using namespace HouseBedtimeTuning;
    const double Now = ServerNow();
    State.EatingSince = State.WipingSince = 0.0;
    if (Now - RanAt < BreathlessSeconds) { State.PantingUntil = Now + PantSeconds; }
    for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
    {
        if (FVector::DistSquared(Mom->GetActorLocation(), Bed.GetActorLocation()) < FMath::Square(PanicRange)) { State.SockUntil = Now + SockSeconds; }
    }
    Publish();
}

void UHouseTummyComponent::NotifyFooled()
{
    // Fooled is only she who has tiptoed off.
    const TWeakObjectPtr<AHouseSpot> Bed = GetKid().HideSpot.Get();
    GetWorld()->GetTimerManager().SetTimer(FooledTimer, FTimerDelegate::CreateWeakLambda(this, [this, Bed]
    {
        if (Bed.IsValid() && GetKid().HideSpot == Bed.Get() && IsOn()) { HouseAchievements::Award(GetKid().GetPlayerState(), EHouseAchievement::OscarSleeper); }
    }), HouseBedtimeTuning::TiptoeSeconds, false);
}

void UHouseTummyComponent::NotifyCaught()
{
    const double RumbledAt = State.RumbledAt;
    State = FHouseTummy();
    State.RumbledAt = RumbledAt;
    Publish();
}

void UHouseTummyComponent::Publish()
{
    OnRep_State();
    GetOwner()->ForceNetUpdate();
}

void UHouseTummyComponent::Swallow(const double Now)
{
    using namespace HouseBedtimeTuning;
    AHouseHider& Kid = GetKid();
    State.Snack = EHouseSnack::None;
    State.EatingSince = 0.0;
    State.SmudgedUntil = Now + SmudgeSeconds;
    HungryAt = NextRumbleAt = Now + HungerSeconds;
    Publish();
    Kid.GiveSpeedBoost(EHouseBoost::FullTummy);
    AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
    if (UHouseMidnightSnackRules* Rules = Mode ? Cast<UHouseMidnightSnackRules>(&Mode->GetRules()) : nullptr) { Rules->OnSnackEaten(Kid); }
}

void UHouseTummyComponent::Rumble(const double Now)
{
    AHouseHider& Kid = GetKid();
    State.RumbledAt = Now;
    NextRumbleAt = Now + HouseBedtimeTuning::RumbleSeconds;
    Publish();
    if (AHouseBed* Bed = AHouseBed::FindUnder(Kid))
    {
        Bed->NotifyRumble();
        return;
    }
    HouseBots::MakeNoise(Kid, Kid.GetActorLocation(), EHouseNoise::Rumble);
    AHouseNannyCam::Hear(Kid, Kid.GetActorLocation(), EHouseCamAlert::Tummy);
}

void UHouseTummyComponent::Think(const double Now)
{
    using namespace HouseBedtimeTuning;
    const AHouseHider& Kid = GetKid();
    if (Kid.Detention != EHouseDetention::Free)
    {
        // A tummy knows when it is beaten.
        if (HungryAt < Now + FreshAirSeconds) { HungryAt = NextRumbleAt = Now + FreshAirSeconds; }
        return;
    }
    if (!Kid.HideSpot && (Kid.GetVelocity().Size2D() > RunSpeed || Kid.IsSugarRushing() || Kid.HasDodgeRollInvulnerability())) { RanAt = Now; }
    if (IsEating())
    {
        if (!CanEat()) { SetEating(false); }
        else if (Now - State.EatingSince >= EatSeconds)
        {
            Swallow(Now);
            return;
        }
        else if (FMath::Fmod(Now - State.EatingSince, 0.7) < GetWorld()->GetDeltaSeconds()) { HouseBots::MakeNoise(Kid, Kid.GetActorLocation(), EHouseNoise::Crunch); }
    }
    if (IsWiping())
    {
        const bool bDone = Now - State.WipingSince >= WipeSeconds;
        if (bDone || !Kid.IsFreeOnFoot())
        {
            State.WipingSince = 0.0;
            if (bDone) { State.SmudgedUntil = 0.0; }
            Publish();
        }
    }
    // It only settles for something to eat, or at least the prospect of it.
    if (State.Snack != EHouseSnack::None) { NextRumbleAt = FMath::Max(NextRumbleAt, Now + 1.0); }
    else if (HungryAt > 0.0 && Now >= NextRumbleAt) { Rumble(Now); }
}

void UHouseTummyComponent::OnRep_State()
{
    if (GetNetMode() == NM_DedicatedServer || !GetOwner()->HasActorBegunPlay())
    {
        return;
    }
    AHouseHider& Kid = GetKid();
    if (State.Snack != Shown.Snack)
    {
        if (Hands)
        {
            TArray<USceneComponent*> Pieces;
            Hands->GetChildrenComponents(true, Pieces);
            for (USceneComponent* Piece : Pieces) { Piece->DestroyComponent(); }
            Hands->DestroyComponent();
            Hands = nullptr;
        }
        if (State.Snack != EHouseSnack::None)
        {
            Hands = NewObject<USceneComponent>(&Kid);
            Hands->SetupAttachment(Kid.GetCapsuleComponent());
            Hands->RegisterComponent();
            GetDefault<AHouseMidnightSnack>()->BuildSnack(Kid, *Hands, State.Snack);
        }
        else if (State.SmudgedUntil > Shown.SmudgedUntil)
        {
            Play(GulpSound, 0.9f, 220.f, 1500.f);
        }
    }
    if (State.WipingSince > Shown.WipingSince && HouseMischief::IsFresh(GetWorld(), State.WipingSince)) { Play(WipeSound, 0.6f, 160.f, 700.f); }
    if (State.RumbledAt > Shown.RumbledAt && HouseMischief::IsFresh(GetWorld(), State.RumbledAt))
    {
        Play(GrumbleSound, 1.f, 420.f, HouseBedtimeTuning::RumbleRange - 420.f);
    }
    Shown = State;
}

void UHouseTummyComponent::Play(USoundBase* Sound, const float Volume, const float Inner, const float Falloff) const
{
    UGameplayStatics::SpawnSoundAttached(Sound, GetKid().GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
        Volume, 1.f, 0.f, HouseMischief::MakeAttenuation(*GetOwner(), Inner, Falloff));
}

void UHouseTummyComponent::SyncLoop(TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, const bool bOn, const float Volume, const float Inner, const float Falloff)
{
    if (bOn && !Loop)
    {
        Loop = UGameplayStatics::SpawnSoundAttached(Sound, GetKid().GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
            Volume, 1.f, 0.f, HouseMischief::MakeAttenuation(*GetOwner(), Inner, Falloff));
    }
    else if (!bOn && Loop)
    {
        Loop->FadeOut(0.2f, 0.f);
        Loop = nullptr;
    }
}

void UHouseTummyComponent::BuildFace()
{
    AHouseHider& Kid = GetKid();
    Smudges = NewObject<USceneComponent>(&Kid);
    Smudges->SetupAttachment(HouseSkins::MakeFace(*Kid.GetVisibleBody()));
    Smudges->SetRelativeLocation(FVector(0, 60, 8));
    Smudges->RegisterComponent();
    GetDefault<AHouseMidnightSnack>()->BuildSmudges(Kid, *Smudges);
    for (int32 Index = 0; Index < TummyCrumbCount; ++Index) { Crumbs.Add(GetDefault<AHouseMidnightSnack>()->BuildCrumb(Kid, Index)); }
}

void UHouseTummyComponent::Present(const float DeltaSeconds)
{
    const AHouseHider& Kid = GetKid();
    const bool bSeen = Kid.GetVisibleBody()->IsVisible() && !Kid.bRagdoll;
    const bool bMessy = bSeen && (IsSmudged() || IsEating());
    if (bMessy && !Smudges) { BuildFace(); }
    if (Smudges)
    {
        const bool bChocolate = bMessy && IsSmudged();
        if (Smudges->IsVisible() != bChocolate) { Smudges->SetVisibility(bChocolate, true); }
        // It comes off under a sleeve.
        if (bChocolate) { Smudges->SetRelativeScale3D(FVector(1.f - 0.6f * GetWipingProgress())); }
        const float Time = GetWorld()->GetTimeSeconds();
        const FVector Mouth = Kid.GetBabyHead() + Kid.GetActorForwardVector() * 17.f + FVector(0, 0, 8);
        for (int32 Index = 0; Index < Crumbs.Num(); ++Index)
        {
            // A shower of them while eating, and one now and then as long as the face is not clean.
            const float Rate = IsEating() ? 1.7f : 0.45f;
            const float Turn = Time * Rate + Index * 0.37f;
            const float Age = FMath::Frac(Turn);
            const float Angle = Index * 2.1f + FMath::FloorToFloat(Turn) * 1.3f;
            const bool bShow = bMessy && (IsEating() || Index < 3);
            if (Crumbs[Index]->IsVisible() != bShow) { Crumbs[Index]->SetVisibility(bShow); }
            if (bShow)
            {
                Crumbs[Index]->SetWorldLocationAndRotation(Mouth + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * (4.f + 15.f * Age) +
                    FVector(0, 0, 16.f * Age - 62.f * Age * Age), FRotator(Time * 300.f, Index * 60.f, Time * 220.f));
                Crumbs[Index]->SetWorldScale3D(FVector(0.030f, 0.026f, 0.020f) * (1.f - 0.5f * Age));
            }
        }
    }
    if (Hands)
    {
        if (Hands->IsVisible() != bSeen) { Hands->SetVisibility(bSeen, true); }
        const FVector Ahead = Kid.GetActorForwardVector();
        const FVector Chest = Kid.GetVisibleBody()->GetBoneLocation(TEXT("Spine01"));
        const float Bite = IsEating() ? 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 15.f) : 0.f;
        const FVector Held = Kid.HideSpot ? Kid.GetBabyHead() + Ahead * 36.f + FVector(0, 0, 14) : Chest + Ahead * 27.f + FVector(0, 0, 2);
        const FVector Up = IsEating() ? (Kid.GetBabyHead() - Chest) * 0.55 : FVector::ZeroVector;
        Hands->SetWorldLocationAndRotation(Held + Up + FVector(0, 0, 3.f * Bite), Kid.GetActorRotation() + FRotator(IsEating() ? 16.f + 10.f * Bite : 0.f, 0, 0));
        Hands->SetWorldScale3D(FVector(1.f - 0.55f * GetEatingProgress()));
    }
    SyncLoop(CrunchLoop, CrunchSound, IsEating(), 0.8f, 420.f, 2600.f);
    SyncLoop(PantLoop, PantSound, Kid.HideSpot && IsPanting(), 0.7f, 170.f, 700.f);

    if (Kid.IsLocallyControlled() && Kid.IsPlayerControlled() && GurgledFor != HungryAt && GetHungerRemaining() < HouseBedtimeTuning::HungerWarningSeconds)
    {
        GurgledFor = HungryAt;
        UGameplayStatics::PlaySound2D(this, GurgleSound, 0.55f);
    }
}

void UHouseTummyComponent::TickComponent(const float DeltaSeconds, const ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaSeconds, TickType, TickFunction);
    if (GetOwner()->HasAuthority() && IsOn()) { Think(ServerNow()); }
    if (GetNetMode() != NM_DedicatedServer && (IsOn() || Smudges || Hands)) { Present(DeltaSeconds); }
}
