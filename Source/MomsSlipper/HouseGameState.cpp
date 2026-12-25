#include "HouseGameState.h"
#include "GameFramework/PlayerState.h"
#include "HouseChaosEvents.h"
#include "HouseHighlightCapture.h"
#include "HouseSlipper.h"
#include "HouseSocialSettings.h"
#include "HouseVoiceClips.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

AHouseGameState::AHouseGameState()
{
    Chaos = CreateDefaultSubobject<UHouseChaosEventComponent>(TEXT("Chaos"));
}

void AHouseGameState::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority())
    {
        bBabyVoicePitch = FHouseSocialSettings::Get().bBabyVoicePitch;
        Chaos->SetEventsEnabled(FHouseSocialSettings::Get().bChaosEvents);
        Intro = FHouseSocialSettings::Get().Intro;
        BotSkill = FHouseSocialSettings::Get().BotSkill;
    }
}

double AHouseGameState::GetServerWorldTimeSeconds() const
{
    // The engine's own estimate ignores the time its news takes to get here, and averages hiccups in.
    return !HasAuthority() && Clock.IsSet() ? GetWorld()->GetTimeSeconds() + Clock.GetOffset() : Super::GetServerWorldTimeSeconds();
}

void AHouseGameState::RemovePlayerState(APlayerState* PlayerState)
{
    Super::RemovePlayerState(PlayerState);
    // Runs on every machine as soon as a player is gone. Their recordings go with them.
    if (UHouseVoiceClips* Clips = PlayerState ? UHouseVoiceClips::Get(GetWorld()) : nullptr)
    {
        Clips->Forget(PlayerState->GetPlayerId());
    }
}

bool AHouseGameState::SetMatchMode(const EHouseMatchMode Mode)
{
    if (!HasAuthority() || Round.Phase != EHousePhase::Lobby)
    {
        return false;
    }
    MatchMode = Mode;
    ForceNetUpdate();
    return true;
}

bool AHouseGameState::SetBotSkill(const EHouseBotSkill Skill)
{
    if (!HasAuthority() || Round.Phase != EHousePhase::Lobby)
    {
        return false;
    }
    BotSkill = Skill;
    ForceNetUpdate();
    return true;
}

bool AHouseGameState::SetIntro(const EHouseIntro Setting)
{
    if (!HasAuthority() || Round.Phase != EHousePhase::Lobby)
    {
        return false;
    }
    Intro = Setting;
    ForceNetUpdate();
    return true;
}

bool AHouseGameState::SetHouseRules(const FHouseRulesConfig& Wanted)
{
    if (!HasAuthority() || Round.Phase != EHousePhase::Lobby)
    {
        return false;
    }
    Rules = Wanted;
    Rules.Clamp();
    ApplyHouseRules();
    ForceNetUpdate();
    return true;
}

void AHouseGameState::OnRep_HouseRules() { ApplyHouseRules(); }

void AHouseGameState::ApplyHouseRules()
{
    for (TActorIterator<AHouseSlipper> It(GetWorld()); It; ++It) { It->ApplyHouseRules(Rules); }
}

void AHouseGameState::SetRoomLit(const int32 Room, const bool bLit)
{
    if (HasAuthority() && Room != INDEX_NONE && IsRoomLit(Room) != bLit)
    {
        RoomLightMask ^= 1u << Room;
        ApplyRoomLights();
        ForceNetUpdate();
    }
}

void AHouseGameState::ResetRoomLights()
{
    if (HasAuthority() && RoomLightMask != MAX_uint32)
    {
        RoomLightMask = MAX_uint32;
        ApplyRoomLights();
        ForceNetUpdate();
    }
}

void AHouseGameState::OnRep_RoomLightMask() { ApplyRoomLights(); }

void AHouseGameState::ApplyRoomLights()
{
    if (GetNetMode() != NM_DedicatedServer) { Chaos->RefreshLamps(); }
}

void AHouseGameState::AddNews(FHouseNews Item)
{
    Item.Id = ++LastNewsId;
    Item.At = GetServerWorldTimeSeconds();
    if (News.Num() >= HouseNews::Kept)
    {
        News.RemoveAt(0, 1, EAllowShrinking::No);
    }
    News.Add(MoveTemp(Item));
    ForceNetUpdate();
}

void AHouseGameState::NetMulticast_CaptureHighlightMoment_Implementation(const FHouseHighlightMoment& Moment)
{
    if (UHouseHighlightCaptureSubsystem* Fridge = UHouseHighlightCaptureSubsystem::Get(GetWorld())) { Fridge->Receive(Moment); }
}

void AHouseGameState::ClearNews()
{
    News.Reset();
}

int32 AHouseGameState::GetSecondsLeft() const
{
    return FMath::Max(0, FMath::CeilToInt(Round.PhaseEndServerTime - GetServerWorldTimeSeconds()));
}

void AHouseGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseGameState, Round);
    DOREPLIFETIME(AHouseGameState, bBabyVoicePitch);
    DOREPLIFETIME(AHouseGameState, MatchMode);
    DOREPLIFETIME(AHouseGameState, Rules);
    DOREPLIFETIME(AHouseGameState, RoomLightMask);
    DOREPLIFETIME(AHouseGameState, Intro);
    DOREPLIFETIME(AHouseGameState, BotSkill);
    DOREPLIFETIME(AHouseGameState, Roles);
    DOREPLIFETIME(AHouseGameState, News);
    DOREPLIFETIME(AHouseGameState, KickVote);
}
