#include "HousePlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HouseCharacter.h"
#include "Net/UnrealNetwork.h"

void AHousePlayerState::ResetRoundStats()
{
    SlipperBonks = 0;
    FirstBonkSeconds = -1.f;
    KidsRescued = 0;
    PropsYeeted = 0;
    SneezesSuppressed = 0;
    TimeHiddenSeconds = 0.f;
    TimeSurvivedSeconds = 0.f;
    ForceNetUpdate();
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
    OnRep_ColorIndex();
    ForceNetUpdate();
}

void AHousePlayerState::OnRep_ColorIndex()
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
