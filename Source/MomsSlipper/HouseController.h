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
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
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

    void RequestStartRescue();
    void SubmitRescueInput(uint8 Note);
    void CancelRescue();

protected:
    virtual void SetupInputComponent() override;

private:
    void UpdateLobbyCamera(float DeltaSeconds);
    void StartVoice();
    void StopVoice();

    UFUNCTION(Server, Reliable)
    void ServerStartRound();

    UFUNCTION(Server, Reliable)
    void ServerAssignMom(int32 TargetPlayerId);

    UFUNCTION(Server, Reliable)
    void ServerRequestStartRescue();

    UFUNCTION(Server, Reliable)
    void ServerSubmitRescueInput(uint8 Note);

    UFUNCTION(Server, Reliable)
    void ServerCancelRescue();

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

    TWeakObjectPtr<ACameraActor> AppliedLobbyCameraAnchor;
    TWeakObjectPtr<AActor> RequestedViewTarget;
    FVector LobbyCameraOffset = FVector::ZeroVector;
    float LobbyCameraYaw = 0.f;
    double NextCameraSearch = 0.0;
};
