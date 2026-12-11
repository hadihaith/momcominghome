#pragma once

#include "GameFramework/HUD.h"
#include "HouseHUD.generated.h"

class AHouseHider;
class AHouseSeeker;
class SHouseLobbyWidget;
class UAnimSequence;
class UAudioComponent;
class UMaterialInterface;
class USkeletalMesh;
class USoundBase;
class UStaticMeshComponent;

UCLASS()
class AHouseHUD : public AHUD
{
    GENERATED_BODY()

public:
    AHouseHUD();

    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void PlayUiClick();
    void PlayUiTab();

private:
    void SetLobbyVisible(bool bVisible);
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
    TObjectPtr<UAnimSequence> DioramaKidKissAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Skin")
    TObjectPtr<UMaterialInterface> SkinSolidMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeThemeAudio;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> HomeAmbienceAudio;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AActor>> DioramaActors;

    TSharedPtr<SHouseLobbyWidget> LobbyWidget;
    bool bLobbyInputActive = false;
    float Scale = 1.f;
};
