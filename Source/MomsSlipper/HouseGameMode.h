#pragma once

#include "GameFramework/GameModeBase.h"
#include "HouseTypes.h"
#include "HouseGameMode.generated.h"

class AHouseAIController;
class AHouseController;
class AHouseHider;
class AHousePlayerState;
class AHouseSeeker;
class AHouseSpot;
class APlayerStart;
class UHouseMatchRules;
class UHouseModerator;
class UHouseMomGuard;
struct FHouseRulesConfig;
enum class EHouseEnding : uint8;
struct FHouseVerdict;

UCLASS(Blueprintable)
class AHouseGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AHouseGameMode();
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float GlanceSeconds = 5.f;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float ChaosSeconds = 60.f;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float HuntSeconds = 180.f;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float ResultsSeconds = HouseRoundEndTiming::DefaultResultsSeconds;

    UPROPERTY(EditDefaultsOnly, Category = "Round")
    TSubclassOf<AHouseHider> HiderClass;

    UPROPERTY(EditDefaultsOnly, Category = "Round")
    TSubclassOf<AHouseSeeker> SeekerClass;

    /** A grounded kid's body in Tattletale. It takes its looks from HiderClass and its slipper from SeekerClass. */
    UPROPERTY(EditDefaultsOnly, Category = "Round")
    TSubclassOf<AHouseSeeker> TattletaleClass;

    void RequestStart(AHouseController* Requester);
    void RequestSetMatchMode(AHouseController* Requester, EHouseMatchMode Match);
    void RequestSetHouseRules(AHouseController* Requester, const FHouseRulesConfig& Wanted);
    void RequestSetMom(AHouseController* Requester, int32 TargetPlayerId);
    /** The host's lobby buttons for bots. They are players like any other: their own name, colour, role and place in the count. */
    void RequestAddBot(AHouseController* Requester);
    /** The one who came last. */
    void RequestRemoveBot(AHouseController* Requester);
    void RequestKickBot(AHouseController* Requester, int32 PlayerId);
    void RequestSetRoles(AHouseController* Requester, EHouseRolePreference Roles);
    void RequestPlayAgain(AHouseController* Requester);
    void RequestReturnToLobby(AHouseController* Requester);
    /** This player's machine has the set, the cast and the clock for the intro of this round. */
    void NotifyStageReady(const AHouseController& Player, int32 RoundNumber);
    /** The host's word is enough; anybody else's is a vote. */
    void RequestSkipCutscene(AHouseController* Requester);
    void RequestToggleAutoRotateMom(AHouseController* Requester);
    void RequestToggleAutoReturn(AHouseController* Requester);
    /** The bonk counts for Catcher, or for Mom when nobody is named. */
    bool Catch(AHouseHider* Hider, const FVector* KnockbackImpulse = nullptr, const AHouseSeeker* Catcher = nullptr);
    bool CatchFromSpot(AHouseHider* Hider, AHouseSpot& Spot, bool bFromSlipper, const AHouseSeeker* Catcher = nullptr);
    virtual void UpdateCageScore();
    /** Mom has just put this kid in the playpen. */
    virtual void NotifyKidCaged(AHouseHider& Kid);
    /** Takes a caged kid out of the round and sends them back in through the front door as Mom's helper. */
    void TurnIntoTattletale(AController& Player);
    /** Ends the Hunt the way the current rules judge it. */
    void EndRound(EHouseEnding Ending);
    UHouseMatchRules& GetRules();
    UHouseModerator& GetModerator() const { return *Moderator; }
    UHouseMomGuard& GetMomGuard() const { return *MomGuard; }

    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
    virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

protected:
    /** Bodies come in even where somebody is standing. They push each other apart from there. */
    bool bSqueezeIn = false;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseRoundEndTest;
    friend struct FHouseNetworkTestAccess;
#endif
    void StartRound();
    void SetPhase(EHousePhase Phase, float Seconds = 0.f);
    void AdvancePhase();
    void FinishCageWin();
    void ReturnToLobby(const FString& Message, const AController* Leaving = nullptr);
    void Finish(const FHouseVerdict& Verdict);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    /** Lets a test end a round as it likes, with Classic's banner. */
    void Finish(const FString& Result, bool bMomWon);
#endif
    void BarkBonk(AHouseHider& Hider, const AHouseSeeker* Catcher) const;
    /** Goes on the thrower's record. */
    void CreditBonk(const AHouseSeeker* Catcher);
    void ResetAllPlayerRoundStats();
    void CleanupGameplayActorsForRoundEnd(bool bDespawnPawns, bool bKeepVoice = false);
    /** Mom's car is in the driveway. The kids get their bodies now, hidden and held still until everybody is let go at once. */
    void BeginIntro(EHouseIntro Intro);
    /** Raises the curtain a moment from now, so that every machine hears of it in time to start on the same frame. */
    void OpenStage();
    /** Everybody who was waiting for a round is a kid now. */
    void AdmitWaiting();
    /** And every kid without a body gets one. Sends the house to the lobby when there are none. */
    void SpawnKids();
    void ResetSkipVotes();
    /** The slow motion is over: the bodies go, their doubles take the stage on every machine, and voices stay on. */
    void BeginCutscene();
    /** Restarts the countdown to the lobby. While the host holds it, only what is left of it changes. */
    void SetResultsClock(float Seconds);
    /** Skips the cutscene once enough of those still here have asked. */
    void CountSkipVotes(const AController* Leaving = nullptr);
    void BuildRoundEndSummary(struct FHouseRound& OutRound, bool bMomWon);
    /** The wins, Cookie Heist, Toy Prop Hunt and "Grounded Forever", for whoever earned them. */
    void AwardRoundAchievements(const class AHouseGameState& State, bool bMomWon) const;
    void RestoreTimeDilation();
    void RotateSeekerForNextRound();
    AController* ResolveSeeker(const AController* Leaving = nullptr);
    AHouseAIController* AddBot();
    void RemoveBot(AHouseAIController& Bot);
    TArray<AHouseAIController*> GetBots(const AController* Leaving = nullptr) const;
    /** Sends bots home until there are no more than Limit players, starting with those who are not Mom. */
    void MakeRoom(int32 Limit);
    /** Makes whoever the host's setting asks for Mom. */
    void ApplyRolePreference(const AController* Leaving = nullptr);
    void ApplyLobbyRoles(const AController* Leaving = nullptr);
    /** The starts with that tag, in a fixed order. */
    TArray<APlayerStart*> FindStarts(FName Tag) const;
    /** At the first of them with room to stand. With somebody on every one, at the first all the same. */
    void EnterAt(AController& Player, const TArray<APlayerStart*>& Starts);
    /** Only those who have no body yet. */
    void SpawnRole(EHouseRole SpawnHouseRole, FName StartTag);
    void SpawnLateJoiner(AController* Player);
    void RefreshHiderCount(const AController* Leaving = nullptr);
    void Despawn(AController* Player, bool bKeepVoice = false);

    UPROPERTY(VisibleAnywhere, Category = "Round")
    TObjectPtr<UHouseModerator> Moderator;

    UPROPERTY(VisibleAnywhere, Category = "Round")
    TObjectPtr<UHouseMomGuard> MomGuard;

    /** This round's rules, made as it opens. */
    UPROPERTY(Transient)
    TObjectPtr<UHouseMatchRules> Rules;

    /** What the house rules say, or HuntSeconds when they say nothing. */
    float GetHuntSeconds() const;

    TWeakObjectPtr<AHouseController> Host;
    /** A person or a bot. */
    TWeakObjectPtr<AController> SeekerPlayer;
    FTimerHandle PhaseTimer;
    FTimerHandle CageWinTimer;
    FTimerHandle StageTimer;
    /** Whose machines the intro still waits for. */
    TSet<TWeakObjectPtr<const AController>> StageAwaits;
    double StageHeldAt = 0.0;
    double RoundStartedAt = 0.0;
    double HuntStartedAt = 0.0;
    double ClimaxStartedRealTime = -1.0;
    float RemainingAutoReturnSeconds = HouseRoundEndTiming::DefaultResultsSeconds;
    bool bClimaxActive = false;
    TSet<TWeakObjectPtr<const AController>> SkipVoters;
    bool bAutoRotateMom = false;
    bool bAutoReturnPaused = false;
    /** The last person has left, and the bots are on their way out after them. */
    bool bClosingHouse = false;
};
