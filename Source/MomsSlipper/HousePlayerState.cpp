#include "HousePlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HouseCharacter.h"
#include "Net/UnrealNetwork.h"

void AHousePlayerState::ResetRoundStats()
{
    bReady = false;
    SlipperBonks = 0;
    FirstBonkSeconds = -1.f;
    KidsRescued = 0;
    PropsYeeted = 0;
    SneezesSuppressed = 0;
    TimeHiddenSeconds = 0.f;
    TimeSurvivedSeconds = 0.f;
    CookiesStolen = 0;
    SnacksEaten = 0;
    TimeDisguisedSeconds = 0.f;
    TimesBusted = 0;
    ToyHits = 0;
    DistanceWalked = 0.f;
    bWasRelieved = false;
    ForceNetUpdate();
}

FString AHousePlayerState::GetSafeName() const
{
    return !GetPlayerName().IsEmpty() ? GetPlayerName() : IsMom() ? TEXT("Mom") : TEXT("Kid");
}

FHousePlayerSummary AHousePlayerState::Summarize() const
{
    FHousePlayerSummary Row;
    Row.PlayerId = GetPlayerId();
    Row.PlayerName = GetSafeName();
    Row.ColorIndex = ColorIndex;
    Row.Role = HouseRole;
    Row.bTattletale = bTattletale;
    Row.bDetained = bCaught;
    Row.CookiesStolen = CookiesStolen;
    Row.SnacksEaten = SnacksEaten;
    Row.SlipperBonks = SlipperBonks;
    Row.KidsRescued = KidsRescued;
    Row.PropsYeeted = PropsYeeted;
    Row.SneezesSuppressed = SneezesSuppressed;
    Row.SecondsSurvived = FMath::RoundToInt(TimeSurvivedSeconds);
    Row.SecondsHidden = FMath::RoundToInt(TimeHiddenSeconds);
    return Row;
}

void AHousePlayerState::AssignColor()
{
    const AGameStateBase* Game = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    if (!HasAuthority() || !Game)
    {
        return;
    }
    int32 Worn[HouseKidColors::Count] = {};
    for (const APlayerState* Player : Game->PlayerArray)
    {
        const AHousePlayerState* Other = Cast<AHousePlayerState>(Player);
        if (Other && Other != this && Other->ColorIndex < HouseKidColors::Count)
        {
            ++Worn[Other->ColorIndex];
        }
    }
    int32 Best = 0;
    for (int32 Index = 1; Index < HouseKidColors::Count; ++Index)
    {
        Best = Worn[Index] < Worn[Best] ? Index : Best;
    }
    ColorIndex = static_cast<uint8>(Best);
    ApplyColorIndex();
    ForceNetUpdate();
}

void AHousePlayerState::OnRep_ColorIndex() { ApplyColorIndex(); }

void AHousePlayerState::ApplyColorIndex()
{
    if (AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn()))
    {
        Body->RefreshSkin();
    }
}

bool AHousePlayerState::HasFreshEmote() const
{
    const AGameStateBase* Game = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    return Game && EmoteEvent.Emote != EHouseEmote::None &&
        Game->GetServerWorldTimeSeconds() - EmoteEvent.ServerTime < HouseEmoteTuning::StaleSeconds;
}

bool AHousePlayerState::TriggerEmote(const EHouseEmote Emote)
{
    const AGameStateBase* Game = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    const float Interval = Emote == EHouseEmote::Toot ? HouseEmoteTuning::TootIntervalSeconds : HouseEmoteTuning::MinIntervalSeconds;
    if (!HasAuthority() || !Game || Emote == EHouseEmote::None ||
        Game->GetServerWorldTimeSeconds() - EmoteEvent.ServerTime < Interval)
    {
        return false;
    }
    EmoteEvent.Emote = Emote;
    ++EmoteEvent.Sequence;
    EmoteEvent.ServerTime = Game->GetServerWorldTimeSeconds();
    OnRep_Emote();
    ForceNetUpdate();
    return true;
}

void AHousePlayerState::OnRep_Emote()
{
    // Without a pawn (lobby, results) the stage or the HUD's posers act it out instead.
    if (AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn()); Body && HasFreshEmote())
    {
        Body->PlayEmote(EmoteEvent.Emote);
    }
}

void AHousePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHousePlayerState, HouseRole);
    DOREPLIFETIME(AHousePlayerState, bCaught);
    DOREPLIFETIME(AHousePlayerState, bTattletale);
    DOREPLIFETIME(AHousePlayerState, SwitchesSidesAt);
    DOREPLIFETIME(AHousePlayerState, bReady);
    DOREPLIFETIME(AHousePlayerState, bHost);
    DOREPLIFETIME_CONDITION(AHousePlayerState, AutoPilotAt, COND_OwnerOnly);
    DOREPLIFETIME(AHousePlayerState, bAutoPilot);
    DOREPLIFETIME(AHousePlayerState, CookiesStolen);
    DOREPLIFETIME(AHousePlayerState, SnacksEaten);
    DOREPLIFETIME(AHousePlayerState, SlipperBonks);
    DOREPLIFETIME(AHousePlayerState, FirstBonkSeconds);
    DOREPLIFETIME(AHousePlayerState, KidsRescued);
    DOREPLIFETIME(AHousePlayerState, PropsYeeted);
    DOREPLIFETIME(AHousePlayerState, SneezesSuppressed);
    DOREPLIFETIME(AHousePlayerState, TimeHiddenSeconds);
    DOREPLIFETIME(AHousePlayerState, TimeSurvivedSeconds);
    DOREPLIFETIME(AHousePlayerState, EmoteEvent);
    DOREPLIFETIME(AHousePlayerState, ColorIndex);
}
