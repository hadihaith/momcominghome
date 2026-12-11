#pragma once

#include "GameFramework/GameModeBase.h"
#include "HouseTypes.h"
#include "HouseGameMode.generated.h"

class AHouseController;
class AHouseHider;
class AHouseSeeker;

UCLASS(Blueprintable)
class AHouseGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AHouseGameMode();
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float GlanceSeconds = 5.f;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float ChaosSeconds = 60.f;

    UPROPERTY(EditDefaultsOnly, Category = "Round", meta = (ClampMin = "1"))
    float HuntSeconds = 180.f;

    UPROPERTY(EditDefaultsOnly, Category = "Round")
    TSubclassOf<AHouseHider> HiderClass;

    UPROPERTY(EditDefaultsOnly, Category = "Round")
    TSubclassOf<AHouseSeeker> SeekerClass;

    void RequestStart(AHouseController* Requester);
    void RequestSetMom(AHouseController* Requester, int32 TargetPlayerId);
    bool Catch(AHouseHider* Hider);
    void UpdateCageScore();
    void PostEvent(const FString& Message, float Duration = 3.5f);

    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
    void SetPhase(EHousePhase Phase, float Seconds = 0.f);
    void AdvancePhase();
    void FinishCageWin();
    void ReturnToLobby(const FString& Message, const AController* Leaving = nullptr);
    void Finish(const FString& Result, bool bMomWon);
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
};
