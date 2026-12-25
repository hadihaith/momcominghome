#pragma once

#include "GameFramework/PlayerState.h"
#include "HouseKidColors.h"
#include "HouseTypes.h"
#include "HousePlayerState.generated.h"

UCLASS()
class AHousePlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseRole HouseRole = EHouseRole::Waiting;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bCaught = false;

    /** Tattletale: a kid who was grounded and now hunts for Mom. Their role is Seeker, but they are not Mom. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bTattletale = false;

    /** Tattletale: the server time at which this grounded kid switches sides, or 0. */
    UPROPERTY(Replicated)
    double SwitchesSidesAt = 0.0;

    /** This is their house: nobody can send them home. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bHost = false;

    /** In the lobby: they pressed READY since the last round. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bReady = false;

    /** The host is the one who starts, and bots never keep anybody waiting. */
    bool IsReady() const { return bReady || bHost || IsABot(); }

    /** Mom has not touched a key for a while: the server time at which AI takes over, or 0. Only her own machine is told. */
    UPROPERTY(Replicated)
    double AutoPilotAt = 0.0;

    /** AI is playing Mom until this player is back at the keys. See UHouseMomGuard. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bAutoPilot = false;

    bool IsMom() const { return HouseRole == EHouseRole::Seeker && !bTattletale; }

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SlipperBonks = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float FirstBonkSeconds = -1.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 KidsRescued = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 PropsYeeted = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SneezesSuppressed = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float TimeHiddenSeconds = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float TimeSurvivedSeconds = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 CookiesStolen = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SnacksEaten = 0;

    /** Server only; it reaches players through the round summary. */
    float TimeDisguisedSeconds = 0.f;

    /** Server only: how far this player has walked this round, on their own feet. */
    float DistanceWalked = 0.f;

    /** Server only: AI has played for them at some point this round. */
    bool bWasRelieved = false;

    /** Server only: how often this kid was bonked or flushed out this round. */
    int32 TimesBusted = 0;

    /** Server only: how often this kid hit Mom with a toy from the playpen this round. */
    int32 ToyHits = 0;

    UPROPERTY(ReplicatedUsing = OnRep_Emote)
    FHouseEmoteEvent EmoteEvent;

    /** This player's outfit colour as a kid, from HouseKidColors. Handed out on join and kept, also while they play Mom. */
    UPROPERTY(ReplicatedUsing = OnRep_ColorIndex, BlueprintReadOnly, Category = "Round")
    uint8 ColorIndex = HouseKidColors::None;

    /** Never empty. */
    FString GetSafeName() const;
    /** This player's row in FHouseRound::RosterSummary. */
    FHousePlayerSummary Summarize() const;

    /** Server only: takes the first colour nobody else in the house wears. */
    void AssignColor();

    /** Server only. Returns false when the player is pressing faster than the spam limit. */
    bool TriggerEmote(EHouseEmote Emote);
    /** True while EmoteEvent is recent enough to show, so late joiners do not replay it. */
    bool HasFreshEmote() const;

    void ResetRoundStats();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION()
    void OnRep_Emote();

    UFUNCTION()
    void OnRep_ColorIndex();
    void ApplyColorIndex();
};
