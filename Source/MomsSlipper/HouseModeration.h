#pragma once

#include "Components/ActorComponent.h"
#include "HouseModeration.generated.h"

class AController;
class AHouseController;
class AHouseGameState;
class AHousePlayerState;
class APlayerState;
enum class EHouseVoteOutcome : uint8;

/** Why somebody is being sent home. */
UENUM()
enum class EHouseSentHome : uint8
{
    /** By the host. They may come back. */
    Kicked,
    /** By the host, for as long as this lobby is open. */
    Banned,
    /** By the others, likewise. */
    VotedOut
};

namespace HouseModeration
{
    inline constexpr int32 FewestHumansToVote = 3;
    inline constexpr double VoteSeconds = 20.0;
    inline constexpr double CallAgainSeconds = 90.0;
    /** The reason needs a moment to reach their screen before the connection closes under it. */
    inline constexpr float GoodbyeSeconds = 0.3f;

    /** More than half of everybody who may vote. */
    constexpr int32 GetVotesNeeded(const int32 Eligible) { return Eligible / 2 + 1; }
    /** On any machine: whether Caller may ask the house to send Target home. The host has no need to ask, and cannot be sent home. */
    bool CanCallVote(const AHouseGameState& Game, const AHousePlayerState* Caller, const AHousePlayerState* Target);
    /** The small print under "You were removed from that house." */
    FString DescribeSentHome(EHouseSentHome Why);
}

/** Server: sends people home, for the host or by a vote. Bans themselves are kept by UHouseGameInstance, as long as the lobby is open. */
UCLASS()
class UHouseModerator : public UActorComponent
{
    GENERATED_BODY()

public:
    /** The host's word is enough. */
    void RequestRemove(const AHouseController* Requester, int32 PlayerId, bool bBan);
    void RequestVote(AHouseController& Caller, int32 PlayerId);
    void CastVote(const AHouseController& Voter, int32 VoteNumber, bool bYes);
    /** Counts again without them. */
    void NotifyLeaving(const AController& Player);

private:
    /** Everybody who may vote about Target, or everybody without one. */
    TArray<const AHouseController*, TInlineAllocator<8>> FindPeople(int32 TargetId = 0, const AController* Leaving = nullptr) const;
    AHouseController* FindPerson(int32 PlayerId) const;
    void CountVotes(const AController* Leaving = nullptr);
    void CloseVote(EHouseVoteOutcome Outcome);
    void SendHome(AHouseController& Player, EHouseSentHome Why);

    TMap<TWeakObjectPtr<const AController>, bool> Votes;
    /** By account, so that leaving and coming back does not help. */
    TMap<FString, double> MayCallAt;
    FTimerHandle VoteTimer;
};
