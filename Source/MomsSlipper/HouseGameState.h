#pragma once

#include "GameFramework/GameStateBase.h"
#include "HouseHighlight.h"
#include "HouseNews.h"
#include "HouseRulesConfig.h"
#include "HouseServerClock.h"
#include "HouseTypes.h"
#include "HouseGameState.generated.h"

class UHouseChaosEventComponent;

UENUM()
enum class EHouseVoteOutcome : uint8 { None, Open, Passed, Failed };

/** "Vote Kick Benny?", on every screen. Run by UHouseModerator. */
USTRUCT()
struct FHouseKickVote
{
    GENERATED_BODY()

    /** Goes up with every vote, so that a late answer never counts for the next one. */
    UPROPERTY()
    int32 Number = 0;

    UPROPERTY()
    int32 TargetId = 0;

    /** They said yes by asking. */
    UPROPERTY()
    int32 StarterId = 0;

    /** Still here when they are not. */
    UPROPERTY()
    FString TargetName;

    /** In server time: when it runs out, and once it is over, when that was. */
    UPROPERTY()
    double EndsAt = 0.0;

    UPROPERTY()
    uint8 Yes = 0;

    UPROPERTY()
    uint8 Needed = 0;

    UPROPERTY()
    EHouseVoteOutcome Outcome = EHouseVoteOutcome::None;

    static constexpr double ResultSeconds = 2.5;
    bool IsOpen() const { return Outcome == EHouseVoteOutcome::Open; }
    /** The result stays up for a moment. */
    bool IsShown(const double ServerNow) const { return IsOpen() || (Outcome != EHouseVoteOutcome::None && ServerNow - EndsAt < ResultSeconds); }
};

UCLASS()
class AHouseGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    AHouseGameState();

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    FHouseRound Round;

    /** Host's lobby toggle: raises every kid's proximity voice. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Voice")
    bool bBabyVoicePitch = false;

    /** Set by the host in the lobby and kept for every round until they change it. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseMatchMode MatchMode = EHouseMatchMode::Classic;

    /** The host's lobby setting for the cutscene that opens every round. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseIntro Intro = EHouseIntro::On;

    /** Likewise for the bots. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseBotSkill BotSkill = EHouseBotSkill::Rowdy;

    /** Set through AHouseGameMode, which hands out the roles. */
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseRolePreference Roles = EHouseRolePreference::HostAsMom;

    UPROPERTY(Replicated)
    FHouseKickVote KickVote;

    /** Server, and only in the lobby. */
    bool SetMatchMode(EHouseMatchMode Mode);
    /** Likewise. */
    bool SetIntro(EHouseIntro Setting);
    bool SetBotSkill(EHouseBotSkill Skill);
    /** Likewise. Whatever is off the lists goes to the nearest value on them. */
    bool SetHouseRules(const FHouseRulesConfig& Wanted);
    const FHouseRulesConfig& GetHouseRules() const { return Rules; }

    /** Which rooms have their lights switched on: a bit for each, in the order of HouseRooms::GetAll. An outage goes over it. */
    uint32 GetRoomLightMask() const { return RoomLightMask; }
    bool IsRoomLit(const int32 Room) const { return Room == INDEX_NONE || (RoomLightMask & (1u << Room)); }
    /** Server. */
    void SetRoomLit(int32 Room, bool bLit);
    /** Server: every light in the house on again. */
    void ResetRoomLights();

    /** The latest few things that happened, oldest first. Post through HouseNews::Post. */
    const TArray<FHouseNews>& GetNews() const { return News; }
    /** Server. */
    void AddNews(FHouseNews Item);
    void ClearNews();

    /** Every machine takes its own photo of it for the fridge. Not worth a second try if it gets lost. */
    UFUNCTION(NetMulticast, Unreliable)
    void NetMulticast_CaptureHighlightMoment(const FHouseHighlightMoment& Moment);

    UHouseChaosEventComponent* GetChaos() const { return Chaos; }

    /** The same moment on every machine, however far away. Everything that has to happen together goes by it. */
    virtual double GetServerWorldTimeSeconds() const override;
    /** Guests only: AHouseController keeps it right. */
    FHouseServerClock& GetClock() { return Clock; }
    const FHouseServerClock& GetClock() const { return Clock; }

    virtual void BeginPlay() override;
    virtual void RemovePlayerState(APlayerState* PlayerState) override;

    UFUNCTION(BlueprintPure, Category = "Round")
    int32 GetSecondsLeft() const;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION()
    void OnRep_HouseRules();
    /** Runs on every machine, the host's included, once the rules have changed. Most things simply ask for them when they need to know. */
    void ApplyHouseRules();

    UPROPERTY(ReplicatedUsing = OnRep_HouseRules)
    FHouseRulesConfig Rules;

    UFUNCTION()
    void OnRep_RoomLightMask();
    /** Runs on every machine, the host's included, once a switch has been flicked. */
    void ApplyRoomLights();

    UPROPERTY(ReplicatedUsing = OnRep_RoomLightMask)
    uint32 RoomLightMask = MAX_uint32;

    FHouseServerClock Clock;

    UPROPERTY(Replicated)
    TArray<FHouseNews> News;

    /** Server. */
    int32 LastNewsId = 0;

    /** The mid-round event and Bedtime Overdrive. */
    UPROPERTY(VisibleAnywhere, Category = "Round")
    TObjectPtr<UHouseChaosEventComponent> Chaos;
};
