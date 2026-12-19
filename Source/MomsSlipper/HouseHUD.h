#pragma once

#include "GameFramework/HUD.h"
#include "HouseTypes.h"
#include "HouseHUD.generated.h"

class AHouseCage;
class AHouseCharacter;
class AHouseHider;
class AHouseLobbyStage;
class AHouseSeeker;
class IOnlineExternalUI;
class AHouseGameState;
class SHouseChaosBannerWidget;
class SHouseControlsHudWidget;
class SHouseLobbyWidget;
class SHouseLullabyLockWidget;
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

    virtual void DrawHUD() override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
#if WITH_DEV_AUTOMATION_TESTS
    /** Characters acting out a player's emote, on the lobby stage or the victory screen. */
    int32 CountEmotingPosers() const;
    /** Which of the title's silly noises played last. */
    int32 GetLastTitlePoke() const { return LastTitlePoke; }
#endif
    AHouseLobbyStage* GetLobbyStage() const { return LobbyStage; }
    /** The home screen, before anyone hosts or joins. */
    bool IsTitleScreen() const;
    /** The title's easter egg: a silly noise, and the kids on stage jump out of their skins. */
    void PokeTitle();
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void PlayUiClick();
    void PlayUiTab();
    void PlayUiHover();
    void PlayAwardRevealChime(int32 Index);
    void NotifySlipperThrown(float ChargeAlpha);
    void NotifySlipperHitmarker(EHouseSlipperImpact Impact);
    double GetResultsElapsedReal() const;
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
    void StopLobbyAudio();
    void StopResultsAudio();
    void UpdateLobbyAudio(bool bPlay, bool bImmediateStop = false);
    void OpenLobbyStage();
    void CloseLobbyStage();
    void UpdateVictoryDiorama(bool bShow, bool bMomWon);
    void AddEmotePoser(AActor* Actor, const AHouseCharacter* Character, UAnimSequence* BaseAnim, bool bMom);
    /** Nobody has a pawn on the victory screen, so the posed characters act out the players' emotes. */
    void UpdateEmotePosers();
    void Text(const FString& Value, float X, float Y, float Size, const FLinearColor& Color);
    void Center(const FString& Value, float Y, float Size, const FLinearColor& Color);
    void DrawHider(AHouseHider* Hider);
    void DrawSeeker(AHouseSeeker* Seeker, double ServerNow);
    /** Mom's "Stink Stagger": a green, watery vignette wobbling round the screen edge, and the callout. */
    void DrawStinkStagger(const AHouseSeeker& Seeker, double ServerNow, float Now);
    /** Mom's Lego hop: a shower of bricks over the screen edges, and the callout. */
    void DrawLegoHop(const AHouseSeeker& Seeker, double ServerNow, float Now);
    /** The big wobbling shout both staggers share, with SLIPPER FUMBLED! under it while it applies. */
    void DrawStaggerCallout(const FString& Callout, const FLinearColor& Color, float Elapsed, float Strength, float Now, bool bFumbling);
    UTexture2D* GetStinkVignette();

    /** The running event's timer, where to find its candy or phone, Mom's sonar and a kid's speed boost. */
    void DrawChaos(const AHouseGameState& State, float Now);
    /** A kid's speed boost or sugar crash. */
    void DrawBoost(const AHouseHider& Kid, float Now);
    /** The pop-up over the pillow Mom just busted. */
    void DrawBamboozled(const AHouseSeeker& Mom, float Now);
    /** A pulsing marker over a place, pinned to the edge of the screen when it is out of view. */
    void DrawWaypoint(const FVector& Place, const FString& Label, const FLinearColor& Color, float Now);
    void DrawRing(const FVector2D& Middle, float Radius, float Thickness, const FLinearColor& Color);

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

    /** Squeak, slap or toot. */
    UPROPERTY()
    TArray<TObjectPtr<USoundBase>> TitlePokeSounds;

    UPROPERTY()
    TObjectPtr<USoundBase> ClimaxImpactSound;

    UPROPERTY()
    TObjectPtr<USoundBase> MomVictorySound;

    UPROPERTY()
    TObjectPtr<USoundBase> MomVictoryBellSound;

    /** Hard references so the cook keeps the Options -> Sound classes and mix. */
    UPROPERTY()
    TObjectPtr<USoundClass> MusicSoundClass;

    UPROPERTY()
    TObjectPtr<USoundClass> SfxSoundClass;

    UPROPERTY()
    TObjectPtr<USoundMix> VolumeSoundMix;

    UPROPERTY()
    TObjectPtr<USoundBase> KidsVictorySound;

    UPROPERTY()
    TObjectPtr<USoundBase> AwardRevealSound;

    UPROPERTY()
    TObjectPtr<USkeletalMesh> DioramaMomMesh;

    UPROPERTY()
    TObjectPtr<USkeletalMesh> DioramaKidMesh;

    UPROPERTY()
    TObjectPtr<UAnimSequence> DioramaMomAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> DioramaKidSnackAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> DioramaKidPeekAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> VictoryMomWinAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> VictoryMomLoseAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> VictoryKidCheerAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> VictoryKidDanceAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> VictoryKidPoutAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> VictoryKidFlailAnim;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SlipperSphereMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> SlipperMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Skin")
    TObjectPtr<UMaterialInterface> SkinSolidMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeThemeAudio;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeAmbienceAudio;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> ResultsStingAudio;

    /** Generated once: clear centre, soft opaque rim with a rippled inner edge. */
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> StinkVignette;

    /** The living room behind the menus; only open while the lobby shows. */
    UPROPERTY(Transient)
    TObjectPtr<AHouseLobbyStage> LobbyStage;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> VictoryDioramaActors;

    struct FEmotePoser
    {
        TWeakObjectPtr<USkeletalMeshComponent> Mesh;
        TWeakObjectPtr<const AHouseCharacter> Character;
        TWeakObjectPtr<UAnimSequence> BaseAnim;
        bool bMom = false;
        bool bEmoting = false;
    };
    TArray<FEmotePoser> EmotePosers;
    /** The last emote each player's poser acted out. */
    TMap<TWeakObjectPtr<const APlayerState>, uint8> PosedEmotes;

    TSharedPtr<SHouseLobbyWidget> LobbyWidget;
    TSharedPtr<SHouseRoundEndWidget> RoundEndWidget;
    TSharedPtr<SHouseLullabyLockWidget> LockWidget;
    TSharedPtr<SHouseChaosBannerWidget> ChaosBanner;
    TSharedPtr<SHouseControlsHudWidget> ControlsWidget;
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
    double NextVictoryDioramaAttempt = 0.0;
    double ResultsShownRealTime = -1.0;
    double LastUiHover = -1.0;
    double HitmarkerUntil = -1.0;
    float SlipperBloom = 0.f;
    bool bHitmarkerGold = false;
    bool bLobbyShown = false;
    bool bResultsShown = false;
    bool bResultsAudioPlayed = false;
    bool bRestoreLobbyInput = false;
    bool bRestoreResultsInput = false;
    bool bLobbyInputActive = false;
    bool bResultsInputActive = false;
    float Scale = 1.f;
};
