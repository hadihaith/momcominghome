#pragma once

#include "GameFramework/PlayerController.h"
#include "HouseController.generated.h"

class ACameraActor;

UCLASS()
class AHouseController : public APlayerController
{
    GENERATED_BODY()

public:
    AHouseController();

    virtual void PlayerTick(float DeltaSeconds) override;
    int32 SelectedLobby = 0;

    void LobbyStartRound();
    void LobbyAssignMom(int32 TargetPlayerId);
    void LobbyHost();
    void LobbyFind();
    void LobbyJoin(int32 Index);
    void LobbyInvite();
    void LobbyLeave();
    void LobbySelect(int32 Index);
    void LobbyQuit();

protected:
    virtual void SetupInputComponent() override;

private:
    void UpdateLobbyCamera();
    void StartRound();
    void HostLobby();
    void FindLobbies();
    void InviteFriends();
    void JoinLobby();
    void LeaveLobby();
    void PreviousLobby();
    void NextLobby();
    void StartVoice();
    void StopVoice();

    UFUNCTION(Server, Reliable)
    void ServerStartRound();

    UFUNCTION(Server, Reliable)
    void ServerAssignMom(int32 TargetPlayerId);

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> GlanceCamera;

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> SpectatorCamera;

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> BlackoutCamera;

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> LobbyCamera;

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> LobbyCameraAnchor;
};
