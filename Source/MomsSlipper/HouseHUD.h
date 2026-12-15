#pragma once

#include "GameFramework/HUD.h"
#include "HouseTypes.h"
#include "HouseHUD.generated.h"

class AHouseCage;
class AHouseHider;
class AHouseSeeker;
class IOnlineExternalUI;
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
    void UpdateLobbyDiorama(bool bShow);
    void UpdateVictoryDiorama(bool bShow, bool bMomWon);
    void Text(const FString& Value, float X, float Y, float Size, const FLinearColor& Color);
    void Center(const FString& Value, float Y, float Size, const FLinearColor& Color);
    void DrawHider(AHouseHider* Hider);
    void DrawSeeker(AHouseSeeker* Seeker, double ServerNow);
    /** Mom's "Stink Stagger": a green, watery vignette wobbling round the screen edge, and the callout. */
    void DrawStinkStagger(const AHouseSeeker& Seeker, double ServerNow, float Now);
    UTexture2D* GetStinkVignette();

    UPROPERTY()
    TObjectPtr<USoundBase> HomeThemeSound;

    UPROPERTY()
    TObjectPtr<USoundBase> HomeAmbienceSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiClickSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiTabSound;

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
    TObjectPtr<UAnimSequence> DioramaKidDeadAnim;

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

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> DioramaActors;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> VictoryDioramaActors;

    TSharedPtr<SHouseLobbyWidget> LobbyWidget;
    TSharedPtr<SHouseRoundEndWidget> RoundEndWidget;
    TSharedPtr<SHouseLullabyLockWidget> LockWidget;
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
    double NextDioramaAttempt = 0.0;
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
