#pragma once

#include "GameFramework/PlayerController.h"
#include "HouseTypes.h"
#include "HouseController.generated.h"

class ACameraActor;
class AHouseSpot;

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
    /** Host only: switches the kids' baby voice for everyone and remembers it for the next lobby. */
    void LobbyToggleBabyVoice();
    void LobbyToggleChaosEvents();
    void RequestEmote(EHouseEmote Emote);
    /** Keys 4 to 7. Returns None for any other key. */
    static EHouseEmote EmoteForKey(const FKey& Key);
    void ResultsPlayAgain();
    void ResultsReturnToLobby();
    void ResultsToggleAutoRotateMom();
    void ResultsToggleAutoReturn();

    void RequestStartRescue();
    void SubmitRescueInput(uint8 Note);
    void CancelRescue();
    void RequestHideInteract(AHouseSpot* Spot);
    void RequestMomCheckSpot(AHouseSpot* Spot);

protected:
    virtual void SetupInputComponent() override;

private:
    void UpdateLobbyCamera(float DeltaSeconds);
    void UpdateVictoryCamera(float DeltaSeconds, bool bMomWon);
    void UpdatePeekCamera(float DeltaSeconds, AHouseSpot& Spot);
    void StartVoice();
    void StopVoice();
    void EmoteKey(EHouseEmote Emote);
    void EmoteKey4();
    void EmoteKey5();
    void EmoteKey6();
    void EmoteKey7();

    UFUNCTION(Server, Reliable)
    void ServerPlayEmote(EHouseEmote Emote);

    UFUNCTION(Server, Reliable)
    void ServerStartRound();

    UFUNCTION(Server, Reliable)
    void ServerAssignMom(int32 TargetPlayerId);

    UFUNCTION(Server, Reliable)
    void ServerPlayAgain();

    UFUNCTION(Server, Reliable)
    void ServerReturnToLobby();

    UFUNCTION(Server, Reliable)
    void ServerToggleAutoRotateMom();

    UFUNCTION(Server, Reliable)
    void ServerToggleAutoReturn();

    UFUNCTION(Server, Reliable)
    void ServerRequestStartRescue();

    UFUNCTION(Server, Reliable)
    void ServerSubmitRescueInput(uint8 Note);

    UFUNCTION(Server, Reliable)
    void ServerCancelRescue();

    UFUNCTION(Server, Reliable)
    void ServerRequestHideInteract(AHouseSpot* Spot);

    UFUNCTION(Server, Reliable)
    void ServerRequestMomCheckSpot(AHouseSpot* Spot);

    UFUNCTION(Server, Reliable)
    void ServerSetVoiceTalking(bool bTalking);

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

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> VictoryCamera;

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> PeekCamera;

    TWeakObjectPtr<ACameraActor> AppliedLobbyCameraAnchor;
    TWeakObjectPtr<ACameraActor> AppliedVictoryCameraAnchor;
    TWeakObjectPtr<AActor> RequestedViewTarget;
    TWeakObjectPtr<AHouseSpot> ActivePeekSpot;
    FRotator PeekBaseRot = FRotator::ZeroRotator;
    FVector LobbyCameraOffset = FVector::ZeroVector;
    float LobbyCameraYaw = 0.f;
    /** Where the pointer is, -1 to 1 across and down the screen, smoothed for the lobby camera. */
    FVector2D LobbyPointer = FVector2D::ZeroVector;
    double NextCameraSearch = 0.0;
    double ResultsPhaseEnteredRealTime = -1.0;
    bool bWasPeeking = false;
};
