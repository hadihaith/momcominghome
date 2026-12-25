#include "HouseModeration.h"
#include "Engine/World.h"
#include "HouseBots.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HousePlayerState.h"
#include "HouseVoiceClips.h"
#include "TimerManager.h"

namespace
{
    FString GetAccount(const AHouseController& Player)
    {
        const FUniqueNetIdRepl& Id = Player.PlayerState->GetUniqueId();
        return Id.IsValid() ? Id->ToString() : Player.GetName();
    }
}

bool HouseModeration::CanCallVote(const AHouseGameState& Game, const AHousePlayerState* Caller, const AHousePlayerState* Target)
{
    return Caller && Target && Caller != Target && !Caller->bHost && !Target->bHost && !Caller->IsABot() && !Target->IsABot() &&
        HouseBots::CountHumans(Game.GetWorld()) >= FewestHumansToVote;
}

FString HouseModeration::DescribeSentHome(const EHouseSentHome Why)
{
    switch (Why)
    {
    case EHouseSentHome::Banned: return TEXT("The host sent you home. You can't come back while this lobby is open.");
    case EHouseSentHome::VotedOut: return TEXT("The others voted to send you home. You can't come back while this lobby is open.");
    default: return TEXT("The host sent you home. No hard feelings!");
    }
}

TArray<const AHouseController*, TInlineAllocator<8>> UHouseModerator::FindPeople(const int32 TargetId, const AController* Leaving) const
{
    TArray<const AHouseController*, TInlineAllocator<8>> People;
    for (const AController* Each : HouseBots::GetPlayers(*GetWorld(), Leaving))
    {
        const AHouseController* Person = Cast<AHouseController>(Each);
        if (Person && !Person->IsBeingSentHome() && Person->PlayerState->GetPlayerId() != TargetId) { People.Add(Person); }
    }
    return People;
}

AHouseController* UHouseModerator::FindPerson(const int32 PlayerId) const
{
    for (const AHouseController* Each : FindPeople())
    {
        if (Each->PlayerState->GetPlayerId() == PlayerId) { return const_cast<AHouseController*>(Each); }
    }
    return nullptr;
}

void UHouseModerator::RequestRemove(const AHouseController* Requester, const int32 PlayerId, const bool bBan)
{
    AHouseController* Target = FindPerson(PlayerId);
    if (Requester && Requester->IsLocalController() && Target)
    {
        SendHome(*Target, bBan ? EHouseSentHome::Banned : EHouseSentHome::Kicked);
    }
}

void UHouseModerator::SendHome(AHouseController& Player, const EHouseSentHome Why)
{
    if (Player.IsLocalController())
    {
        return;
    }
    if (UHouseGameInstance* Instance = GetWorld()->GetGameInstance<UHouseGameInstance>(); Instance && Why != EHouseSentHome::Kicked)
    {
        Instance->BanFromSession(Player.PlayerState->GetUniqueId(), Player.GetPlayerNetworkAddress());
    }
    Player.SendHome(Why);
    NotifyLeaving(Player);
    // Every byte they recorded is off every machine before they are.
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->Forget(Player.PlayerState->GetPlayerId()); }
    // Their own game goes home by itself. This is for one that does not. AHouseGameMode::Logout settles the round.
    FTimerHandle Goodbye;
    GetWorld()->GetTimerManager().SetTimer(Goodbye, FTimerDelegate::CreateWeakLambda(&Player, [&Player] { Player.Destroy(); }), HouseModeration::GoodbyeSeconds, false);
}

void UHouseModerator::RequestVote(AHouseController& Caller, const int32 PlayerId)
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    const AHouseController* Target = FindPerson(PlayerId);
    if (!Game || !Target || Caller.IsBeingSentHome() || Game->KickVote.IsOpen() ||
        !HouseModeration::CanCallVote(*Game, Caller.GetPlayerState<AHousePlayerState>(), Target->GetPlayerState<AHousePlayerState>()))
    {
        return;
    }
    const double Now = Game->GetServerWorldTimeSeconds();
    double& MayCall = MayCallAt.FindOrAdd(GetAccount(Caller), 0.0);
    if (Now < MayCall)
    {
        Caller.ClientVoteRefused(FMath::CeilToInt32(MayCall - Now));
        return;
    }
    MayCall = Now + HouseModeration::CallAgainSeconds;

    FHouseKickVote& Vote = Game->KickVote;
    ++Vote.Number;
    Vote.TargetId = PlayerId;
    Vote.TargetName = Target->GetPlayerState<AHousePlayerState>()->GetSafeName();
    Vote.StarterId = Caller.PlayerState->GetPlayerId();
    Vote.EndsAt = Now + HouseModeration::VoteSeconds;
    Vote.Outcome = EHouseVoteOutcome::Open;
    Votes.Reset();
    Votes.Add(&Caller, true);
    GetWorld()->GetTimerManager().SetTimer(VoteTimer, FTimerDelegate::CreateWeakLambda(this, [this] { CloseVote(EHouseVoteOutcome::Failed); }),
        static_cast<float>(HouseModeration::VoteSeconds), false);
    CountVotes();
}

void UHouseModerator::CastVote(const AHouseController& Voter, const int32 VoteNumber, const bool bYes)
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Game && Game->KickVote.IsOpen() && Game->KickVote.Number == VoteNumber && !Votes.Contains(&Voter) && FindPeople(Game->KickVote.TargetId).Contains(&Voter))
    {
        Votes.Add(&Voter, bYes);
        CountVotes();
    }
}

void UHouseModerator::NotifyLeaving(const AController& Player)
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Game && Game->KickVote.IsOpen())
    {
        if (Player.PlayerState && Player.PlayerState->GetPlayerId() == Game->KickVote.TargetId) { CloseVote(EHouseVoteOutcome::None); }
        else { CountVotes(&Player); }
    }
}

void UHouseModerator::CountVotes(const AController* Leaving)
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    FHouseKickVote& Vote = Game->KickVote;
    int32 Yes = 0, No = 0;
    const auto Eligible = FindPeople(Vote.TargetId, Leaving);
    for (const AHouseController* Each : Eligible)
    {
        if (const bool* bYes = Votes.Find(Each)) { ++(*bYes ? Yes : No); }
    }
    const int32 Needed = HouseModeration::GetVotesNeeded(Eligible.Num());
    Vote.Yes = static_cast<uint8>(Yes);
    Vote.Needed = static_cast<uint8>(Needed);
    Game->ForceNetUpdate();
    // Two people left alone together are not a majority of anything.
    if (Eligible.Num() + 1 < HouseModeration::FewestHumansToVote || Eligible.Num() - No < Needed)
    {
        CloseVote(EHouseVoteOutcome::Failed);
    }
    else if (Yes >= Needed)
    {
        AHouseController* Target = FindPerson(Vote.TargetId);
        CloseVote(EHouseVoteOutcome::Passed);
        if (Target) { SendHome(*Target, EHouseSentHome::VotedOut); }
    }
}

void UHouseModerator::CloseVote(const EHouseVoteOutcome Outcome)
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    GetWorld()->GetTimerManager().ClearTimer(VoteTimer);
    Votes.Reset();
    Game->KickVote.Outcome = Outcome;
    Game->KickVote.EndsAt = Game->GetServerWorldTimeSeconds();
    Game->ForceNetUpdate();
}
