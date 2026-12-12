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
class UAnimSequence;
class UAudioComponent;
class UMaterialInterface;
class USkeletalMesh;
class USoundBase;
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
    void OnAppActivation(bool bActive);
    void OnSteamOverlayChanged(bool bOverlayOpen);
    void ApplyLobbyInput();
    void StopLobbyAudio();
    void UpdateLobbyAudio(bool bPlay, bool bImmediateStop = false);
    void UpdateLobbyDiorama(bool bShow);
    void Text(const FString& Value, float X, float Y, float Size, const FLinearColor& Color);
    void Center(const FString& Value, float Y, float Size, const FLinearColor& Color);
    void DrawHider(AHouseHider* Hider);
    void DrawSeeker(AHouseSeeker* Seeker, double ServerNow);

    UPROPERTY()
    TObjectPtr<USoundBase> HomeThemeSound;

    UPROPERTY()
    TObjectPtr<USoundBase> HomeAmbienceSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiClickSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UiTabSound;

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

    UPROPERTY(EditDefaultsOnly, Category = "Skin")
    TObjectPtr<UMaterialInterface> SkinSolidMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeThemeAudio;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeAmbienceAudio;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> DioramaActors;

    TSharedPtr<SHouseLobbyWidget> LobbyWidget;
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
    double LastUiHover = -1.0;
    bool bLobbyShown = false;
    bool bRestoreLobbyInput = false;
    bool bLobbyInputActive = false;
    float Scale = 1.f;
};
