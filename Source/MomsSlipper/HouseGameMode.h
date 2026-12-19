#pragma once

#include "GameFramework/GameModeBase.h"
#include "HouseTypes.h"
#include "HouseGameMode.generated.h"

class AHouseController;
class AHouseHider;
class AHouseSeeker;
class AHouseSpot;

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

    void RequestStart(AHouseController* Requester);
    void RequestSetMom(AHouseController* Requester, int32 TargetPlayerId);
    void RequestPlayAgain(AHouseController* Requester);
    void RequestReturnToLobby(AHouseController* Requester);
    void RequestToggleAutoRotateMom(AHouseController* Requester);
    void RequestToggleAutoReturn(AHouseController* Requester);
    bool Catch(AHouseHider* Hider, const FVector* KnockbackImpulse = nullptr);
    bool CatchFromSpot(AHouseHider* Hider, AHouseSpot& Spot, bool bFromSlipper);
    void UpdateCageScore();
    void PostEvent(const FString& Message, float Duration = 3.5f);

    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseRoundEndTest;
    friend struct FHouseNetworkTestAccess;
#endif
    void SetPhase(EHousePhase Phase, float Seconds = 0.f);
    void AdvancePhase();
    void FinishCageWin();
    void ReturnToLobby(const FString& Message, const AController* Leaving = nullptr);
    void Finish(const FString& Result, bool bMomWon);
    void ResetAllPlayerRoundStats();
    void CleanupGameplayActorsForRoundEnd(bool bDespawnPawns);
    void BuildRoundEndSummary(struct FHouseRound& OutRound, bool bMomWon) const;
    void RestoreTimeDilation();
    void RotateSeekerForNextRound();
    AHouseController* ResolveSeeker(const AController* Leaving = nullptr);
    void ApplyLobbyRoles(const AController* Leaving = nullptr);
    void SpawnRole(EHouseRole SpawnHouseRole, FName StartTag);
    void SpawnLateJoiner(AHouseController* Player);
    void RefreshHiderCount(const AController* Leaving = nullptr);
    void Despawn(APlayerController* Player);

    TWeakObjectPtr<AHouseController> Host;
    TWeakObjectPtr<AHouseController> SeekerPlayer;
    FTimerHandle PhaseTimer;
    FTimerHandle CageWinTimer;
    double RoundStartedAt = 0.0;
    double HuntStartedAt = 0.0;
    double ClimaxStartedRealTime = -1.0;
    float RemainingAutoReturnSeconds = HouseRoundEndTiming::DefaultResultsSeconds;
    bool bClimaxActive = false;
    bool bClimaxPawnsDespawned = false;
    bool bAutoRotateMom = false;
    bool bAutoReturnPaused = false;
};
