#pragma once

#include "GameFramework/PlayerController.h"
#include "HouseTypes.h"
#include "HouseVoiceClips.h"
#include "HouseController.generated.h"

class ACameraActor;
class AHouseSeeker;
class AHouseGameState;
class AHouseSpot;
class UHouseSpectatorCamComponent;
struct FHouseRulesConfig;
enum class EHouseRule : uint8;
enum class EHouseSentHome : uint8;

UCLASS()
class AHouseController : public APlayerController
{
    GENERATED_BODY()

public:
    AHouseController();

    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual bool InputKey(const FInputKeyEventArgs& Args) override;
    virtual void SetPawn(APawn* InPawn) override;
    int32 SelectedLobby = 0;
    UHouseSpectatorCamComponent& GetSpectatorCam() const { return *SpectatorCam; }

    void LobbyStartRound();
    void LobbyAssignMom(int32 TargetPlayerId);
    void LobbySetReady(bool bReady);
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
    /** Host: the round's intro ON, FAST or OFF, round and round. */
    void LobbyCycleIntro();
    void LobbyAddBot();
    void LobbyRemoveBot();
    void LobbyKickBot(int32 PlayerId);
    /** Host: CHILL, ROWDY or MENACE, round and round. */
    void LobbyCycleBotSkill();
    /** Host: who gets to be Mom, Step settings further on. */
    void LobbyChangeRoles(int32 Step);
    /** Host: the mode Step places further on, round and round. */
    void LobbyChangeMatchMode(int32 Step);
    /** One house rule, one step up or down. */
    void LobbyChangeHouseRule(EHouseRule Rule, int32 Step);
    void LobbyApplyHouseRules(const FHouseRulesConfig& Wanted);
    /** Host: sends a person home, for good with bBan. */
    void LobbyRemove(int32 PlayerId, bool bBan);
    /** Everybody else: asks the house to. */
    void LobbyCallVote(int32 PlayerId);
    /** This player's body, also while AI has it: a sleeping Mom goes on seeing what she sees. */
    APawn* GetBody() const;
    /** Whether Key answers the vote on screen, which takes it. The menus ask as well as the game. */
    bool AnswerVote(const FKey& Key);
    /** There is a vote this player may still answer. */
    bool CanAnswerVote() const;
    void RequestEmote(EHouseEmote Emote);
    /** Keys 4 to 7. Returns None for any other key. */
    static EHouseEmote EmoteForKey(const FKey& Key);
    void ResultsPlayAgain();
    /** The host's call, at the end of a round or in the middle of one. The Steam lobby stays open. */
    void ReturnPartyToLobby();
    void ResultsToggleAutoRotateMom();
    void ResultsToggleAutoReturn();

    /** E on a hiding spot, the lock, a jar, a snack or a toy: shown at once on this machine, and settled by the server. With null the server looks for itself. */
    void RequestInteract(AActor* Target);
    void ReleaseInteract();
    /** What this machine has shown and the server has not answered. */
    AActor* GetPendingInteract() const;
    /** The answer is here, or no longer matters. */
    void ForgetPendingInteract() { PendingInteract.Reset(); }
    void RequestStartRescue();
    void SubmitRescueInput(uint8 Note);
    void CancelRescue();

    // Custom voice clips, in pieces. UHouseVoiceClips does the work at both ends.
    UFUNCTION(Server, Reliable)
    void ServerSendVoiceClip(const FHouseClipChunk& Chunk);

    UFUNCTION(Server, Reliable)
    void ServerClearVoiceClip(EHouseVoiceEvent Slot);

    UFUNCTION(Client, Reliable)
    void ClientSendVoiceClip(const FHouseClipChunk& Chunk);

    UFUNCTION(Client, Reliable)
    void ClientClearVoiceClip(int32 PlayerId, EHouseVoiceEvent Slot);

    UFUNCTION(Client, Reliable)
    void ClientVoiceClipRefused(EHouseVoiceEvent Slot);

    /** The host is leaving or quitting: this guest goes home now rather than waiting for the connection to time out. */
    UFUNCTION(Client, Reliable)
    void ClientNotifyHostClosingSession();

    /** Server: tells this guest why, and takes nothing more from them. UHouseModerator does the rest. */
    void SendHome(EHouseSentHome Why);
    bool IsBeingSentHome() const { return bSentHome; }

    /** This guest was sent home, and hears it from the host before the connection closes. */
    UFUNCTION(Client, Reliable)
    void ClientSentHome(EHouseSentHome Why);

    /** They called one too recently. */
    UFUNCTION(Client, Reliable)
    void ClientVoteRefused(int32 SecondsLeft);

    /** An achievement this player earned, unlocked on their own machine, where their Steam account is. */
    UFUNCTION(Client, Reliable)
    void ClientUnlockAchievement(uint8 Achievement);

    /** Asks the server for its time. Each answer goes to AHouseGameState's clock. */
    UFUNCTION(Server, Unreliable)
    void ServerAskTime(double Sent);

    UFUNCTION(Client, Unreliable)
    void ClientTellTime(double Sent, double ServerTime);

    /** The intro of this round can start as far as this player's machine is concerned. */
    UFUNCTION(Server, Reliable)
    void ServerReportClientStageReady(int32 RoundNumber);

    /** V, for proximity voice. Not while a clip is being recorded. */
    void StartVoice();
    void StopVoice();

protected:
    virtual void SetupInputComponent() override;
    /** Esc and Start: the menu, unless a Lullaby Lock is being solved. */
    void MenuKey();
    void BindKeys();
    /** Space, during a cutscene. */
    void SkipCutscene();

private:
    /** The intro or the victory, where doubles stand in for the players. */
    bool IsInCutscene() const;
    void UpdateServerClock(AHouseGameState& State);
    /** The clock is set, the first frame is up, and everybody in it has arrived. */
    bool IsStageReady(const AHouseGameState& State) const;
    void UpdateLobbyCamera(float DeltaSeconds);
    void UpdatePeekCamera(float DeltaSeconds, AHouseSpot& Spot);
    void EmoteKey(EHouseEmote Emote);
    void EmoteLaugh();
    void EmoteFlop();
    void EmoteDance();
    void EmoteSpin();
    void PadUp();
    void PadUpReleased();
    void PadRight();
    void PadDown();
    void PadLeft();
    /** Cue is what a sneeze or the Lullaby Lock would take it for. */
    void PadKey(uint8 Cue, EHouseEmote Emote);

    /** A key, a button, or a stick or mouse that means it. Tells the server while it waits for Mom's player to come back. */
    void NoteInput(const FInputKeyEventArgs& Args);
    void WakeUp();

    UFUNCTION(Server, Reliable)
    void ServerWakeUp();

    UFUNCTION(Server, Reliable)
    void ServerCallVote(int32 PlayerId);

    UFUNCTION(Server, Reliable)
    void ServerCastVote(int32 VoteNumber, bool bYes);

    UFUNCTION(Server, Reliable)
    void ServerPlayEmote(EHouseEmote Emote);

    UFUNCTION(Server, Reliable)
    void ServerStartRound();

    UFUNCTION(Server, Reliable)
    void ServerAssignMom(int32 TargetPlayerId);

    UFUNCTION(Server, Reliable)
    void ServerSetReady(bool bReady);

    UFUNCTION(Server, Reliable)
    void ServerPlayAgain();

    UFUNCTION(Server, Reliable)
    void ServerReturnToLobby();

    UFUNCTION(Server, Reliable)
    void ServerToggleAutoRotateMom();

    UFUNCTION(Server, Reliable)
    void ServerToggleAutoReturn();

    /** PressedAt is the server's time on the player's screen. */
    UFUNCTION(Server, Reliable)
    void ServerRequestInteract(AActor* Target, double PressedAt);

    /** Behind the press on the same channel, so it can never overtake it. */
    UFUNCTION(Server, Reliable)
    void ServerReleaseInteract();

    /** Somebody else was first, or it is out of reach: the server's word against what this machine has shown. */
    UFUNCTION(Client, Reliable)
    void ClientRejectInteract(AActor* Target);

    TWeakObjectPtr<AActor> PendingInteract;
    double PendingInteractAt = -10.0;

    UFUNCTION(Server, Reliable)
    void ServerSubmitRescueInput(uint8 Note);

    UFUNCTION(Server, Reliable)
    void ServerCancelRescue();

    UFUNCTION(Server, Reliable)
    void ServerSetVoiceTalking(bool bTalking);

    UFUNCTION(Server, Reliable)
    void ServerSkipCutscene();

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
    TObjectPtr<ACameraActor> PeekCamera;

    /** For kids in the playpen and for those who wait for the next round. */
    UPROPERTY()
    TObjectPtr<UHouseSpectatorCamComponent> SpectatorCam;

    /** The roof, the ceilings and the front wall are in the way of the view from above. Only this screen loses them. */
    void LiftLid(bool bLift);
    bool bLidLifted = false;

    TWeakObjectPtr<ACameraActor> AppliedLobbyCameraAnchor;
    TWeakObjectPtr<AActor> RequestedViewTarget;
    TWeakObjectPtr<AHouseSpot> ActivePeekSpot;
    FRotator PeekBaseRot = FRotator::ZeroRotator;
    FVector LobbyCameraOffset = FVector::ZeroVector;
    float LobbyCameraYaw = 0.f;
    /** Where the pointer is, -1 to 1 across and down the screen, smoothed for the lobby camera. */
    FVector2D LobbyPointer = FVector2D::ZeroVector;
    double NextCameraSearch = 0.0;
    double NextTimeQuestionAt = 0.0;
    double LastClockTickAt = 0.0;
    bool bClockBent = false;
    int32 StageReportedFor = 0;
    /** V went down in a cutscene, where no body is there to release it. */
    bool bTalkedOverCutscene = false;
    /** Mom is on the porch and hears the house from as far away as she did in the dark. */
    bool bOutOfEarshot = false;
    bool bWasPeeking = false;
    /** Mom, while AI has her. */
    TWeakObjectPtr<APawn> LentBody;
    TWeakObjectPtr<AHouseSeeker> LastMom;
    /** The last vote this player answered. */
    int32 AnsweredVote = 0;
    bool bSentHome = false;
    double NextWakeUpAt = 0.0;
    double MouseSince = 0.0;
    float MouseMoved = 0.f;
};
