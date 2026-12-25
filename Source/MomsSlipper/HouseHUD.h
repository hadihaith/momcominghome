#pragma once

#include "GameFramework/HUD.h"
#include "HouseSenses.h"
#include "HouseTypes.h"
#include "HouseHUD.generated.h"

class AHouseCage;
class AHouseCharacter;
class AHouseHider;
class AHouseLobbyStage;
class AHouseSeeker;
class IOnlineExternalUI;
class AHouseGameState;
class SHouseAlerts;
class SHouseControlsHudWidget;
class SHouseGameplayHUD;
class SHouseLobbyWidget;
class SHousePauseMenuWidget;
class SHouseLullabyLockWidget;
class SHouseTutorialWidget;
class SHouseIntroWidget;
class SHouseRoundEndWidget;
class UAnimSequence;
class UAudioComponent;
class UMaterialInterface;
class USkeletalMesh;
class USoundBase;
class USoundClass;
class USoundMix;
class UTexture2D;
class UStaticMesh;
class UStaticMeshComponent;
enum class EHouseLobbyView : uint8;

UCLASS()
class AHouseHUD : public AHUD
{
    GENERATED_BODY()

public:
    AHouseHUD();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
#if WITH_DEV_AUTOMATION_TESTS
    /** Characters acting out a player's emote, on the lobby stage or the victory screen. */
    int32 CountEmotingPosers() const;
    /** Which of the title's silly noises played last. */
    int32 GetLastTitlePoke() const { return LastTitlePoke; }
#endif
    AHouseLobbyStage* GetLobbyStage() const { return LobbyStage; }
    const TSharedPtr<SHouseGameplayHUD>& GetGameplayWidget() const { return GameplayWidget; }
    const TSharedPtr<SHouseControlsHudWidget>& GetControlsWidget() const { return ControlsWidget; }
    const TSharedPtr<SHouseIntroWidget>& GetIntroWidget() const { return IntroWidget; }
    /** Null until the first lobby, and only hidden during a round. */
    const TSharedPtr<SHouseLobbyWidget>& GetLobbyWidget() const { return LobbyWidget; }
    const TSharedPtr<SHouseRoundEndWidget>& GetRoundEndWidget() const { return RoundEndWidget; }
    /** How far Mom's aim has opened up since the last throw, 1 to 0. */
    float GetSlipperBloom() const { return SlipperBloom; }
    /** 1 as a slipper lands, 0 once the mark has faded. */
    float GetHitmarker(bool& bOutGold) const;
    UTexture2D* GetStinkVignette() const { return StinkVignette; }
    UTexture2D* GetEdgeVignette() const { return EdgeVignette; }
    const FHouseTension& GetTension() const { return Tension; }
    FHouseSoundCues& GetSoundCues() { return SoundCues; }
    const FHouseSoundCues& GetSoundCues() const { return SoundCues; }
    /** How much of the bottom of the screen the key dock, its prompt and the Lullaby Lock are using. */
    float GetBottomUsed() const;
    /** The home screen, before anyone hosts or joins. */
    bool IsTitleScreen() const;

    /** A round, a spectator's view or a lesson: never the home screen, the lobby or the victory screen. */
    bool CanOpenPause() const;
    /** Stops the player where they stand and puts the menu up. A match keeps running; House Boot Camp pauses. */
    void OpenPause();
    void ClosePause();
    bool IsPauseOpen() const { return bPauseOpen; }
    /**
     * The player is leaving this house: every menu, panel and overlay goes, the keys let go, and the cursor comes back
     * for the home screen. Nothing comes back until the next map.
     */
    void ResetForTitle();
    bool IsResetForTitle() const { return bResetForTitle; }
    /** Esc or Start while the menu is up: closes a question, then a drawer, then the menu. */
    void HandlePauseKey();
    const TSharedPtr<SHousePauseMenuWidget>& GetPauseWidget() const { return PauseWidget; }
    const TSharedPtr<SHouseAlerts>& GetAlertsWidget() const { return AlertsWidget; }
    /** The title's easter egg: a silly noise, and the kids on stage jump out of their skins. */
    void PokeTitle();
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void PlayUiClick();
    /** An alarm that Mom's player can hear from the next room, then a tick for every second left. */
    void PlayWakeUp(bool bFirst);
    void PlayUiTab();
    void PlayUiHover();
    void PlayAwardRevealChime(int32 Index);
    void NotifySlipperThrown(float ChargeAlpha);
    void NotifySlipperHitmarker(EHouseSlipperImpact Impact);
    double GetResultsElapsedReal() const;
    /** The victory cutscene is over, and the results panel may have the screen and the keys. */
    bool AreResultsReady() const;
    EHouseLobbyView GetLobbyView() const;

    struct FPlaypenPrompt
    {
        TWeakObjectPtr<AHouseCage> Cage;
        int32 PrisonerCount = 0;
        bool bSolving = false;
    };

    const FPlaypenPrompt& GetPlaypenPrompt(AHouseHider& Kid);

private:
    void SetLobbyVisible(bool bVisible);
    void SetResultsVisible(bool bVisible, bool bRestoreGameInput = true);
    void OnAppActivation(bool bActive);
    void OnSteamOverlayChanged(bool bOverlayOpen);
    void ApplyLobbyInput();
    void ApplyResultsInput();
    void ApplyPauseInput();
    /** The menu goes away by itself once the player has something better to do. */
    void UpdatePause();
    APawn* GetOwnBody() const;
    void StopLobbyAudio();
    void UpdateLobbyAudio(bool bPlay, bool bImmediateStop = false);
    /** The game is still opening. */
    bool IsBehindLogos() const;
    void OpenLobbyStage();
    void CloseLobbyStage();
    /** The living room's ceiling, which only the staged cameras are low enough to see. */
    void ShowScenery(bool bShow);
    /** Puts the gameplay HUD, the key dock and the Lullaby Lock on screen, once there is a viewport to put them on. */
    void CreateGameplayWidgets();
    /** A clear centre and a soft opaque rim from Clear outwards, with an inner edge as wavy as Ripple says. */
    static UTexture2D* MakeVignette(float Clear, float Ripple);

    UPROPERTY()
    TObjectPtr<USoundBase> HomeThemeSound;

    UPROPERTY()
    TObjectPtr<USoundBase> HomeAmbienceSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiClickSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiTabSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiHoverSound;

    UPROPERTY()
    TObjectPtr<USoundBase> WakeUpSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CountdownSound;

    /** Squeak, slap or toot. */
    UPROPERTY()
    TArray<TObjectPtr<USoundBase>> TitlePokeSounds;

    UPROPERTY()
    TObjectPtr<USoundBase> ClimaxImpactSound;

    /** Hard references so the cook keeps the Options -> Sound classes and mix. */
    UPROPERTY()
    TObjectPtr<USoundClass> MusicSoundClass;

    UPROPERTY()
    TObjectPtr<USoundClass> SfxSoundClass;

    UPROPERTY()
    TObjectPtr<USoundMix> VolumeSoundMix;

    UPROPERTY()
    TObjectPtr<USoundBase> AwardRevealSound;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeThemeAudio;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeAmbienceAudio;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> StinkVignette;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> EdgeVignette;

    UPROPERTY()
    TObjectPtr<USoundBase> HeartbeatSound;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Heart;

    FHouseTension Tension;
    FHouseSoundCues SoundCues;

    /** The living room behind the menus; only open while the lobby shows. */
    UPROPERTY(Transient)
    TObjectPtr<AHouseLobbyStage> LobbyStage;

    TSharedPtr<SHouseLobbyWidget> LobbyWidget;
    TSharedPtr<SHouseRoundEndWidget> RoundEndWidget;
    TSharedPtr<SHouseLullabyLockWidget> LockWidget;
    /** Only in House Boot Camp. */
    TSharedPtr<SHouseTutorialWidget> TutorialWidget;
    TSharedPtr<SHouseGameplayHUD> GameplayWidget;
    TSharedPtr<SHouseIntroWidget> IntroWidget;
    TSharedPtr<SHouseControlsHudWidget> ControlsWidget;
    TSharedPtr<SHouseAlerts> AlertsWidget;
    TSharedPtr<SHousePauseMenuWidget> PauseWidget;
    /** What the player was when the menu opened. A bonk, a pick-up or a new body closes it. */
    TWeakObjectPtr<APawn> PausedPawn;
    EHouseDetention PausedDetention = EHouseDetention::Free;
    FDelegateHandle ActivationHandle;
    FDelegateHandle SteamOverlayHandle;
    TSharedPtr<IOnlineExternalUI, ESPMode::ThreadSafe> SteamExternalUI;
    FTimerHandle LobbyFadeTimer;
    FPlaypenPrompt PlaypenPrompt;
    TWeakObjectPtr<AHouseHider> PlaypenPromptKid;
    EHouseDetention PlaypenPromptDetention = EHouseDetention::Free;
    double NextPlaypenPromptUpdate = 0.0;
    bool bPlaypenPromptCanSolve = false;
    double NextStageAttempt = 0.0;
    int32 LastTitlePoke = INDEX_NONE;
    double ResultsShownRealTime = -1.0;
    double LastUiHover = -1.0;
    double HitmarkerUntil = -1.0;
    float SlipperBloom = 0.f;
    bool bHitmarkerGold = false;
    bool bLobbyShown = false;
    bool bLobbyAudioWaits = false;
    bool bSceneryShown = false;
    bool bResultsShown = false;
    bool bRestoreLobbyInput = false;
    bool bRestoreResultsInput = false;
    bool bLobbyInputActive = false;
    bool bResultsInputActive = false;
    bool bPauseOpen = false;
    bool bPausedGame = false;
    bool bRestorePauseInput = false;
    /** After Alt+Tab or the Steam overlay, the house takes the mouse back. */
    bool bRecaptureGameInput = false;
    bool bResetForTitle = false;
};
