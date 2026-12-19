#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "HouseTypes.h"
#include "Widgets/SCompoundWidget.h"

class AHouseAppliance;
class AHouseEventPhone;
class AHouseHUD;
class AHouseProp;
class AHouseSpot;
class APawn;
class SWidget;

class SHouseControlsHudWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseControlsHudWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    enum class EPromptType : uint8
    {
        None,
        HideSpot,
        ExitSpot,
        SneezeSuppress,
        GetUp,
        YeetProp,
        HideOrYeet,
        CarryBaby,
        DepositBaby,
        MoveToPlaypen,
        CheckSpot,
        TakeLegos,
        TurnOn,
        TurnOff,
        UsePickup,
        AnswerPhone
    };

    struct FHudSnapshot
    {
        bool bVisible = false;
        bool bMom = false;
        bool bHasDock = false;
        EHousePhase Phase = EHousePhase::Lobby;

        EPromptType Prompt = EPromptType::None;
        FString SpotName;
        FString PropName;
        FString ApplianceName;
        bool bHasLegos = false;
        bool bCanDropLegos = false;
        bool bDustySpot = false;
        uint8 DustPercent = 0;
        uint8 SneezeKey = 0;
        float SneezeTimeRatio = 0.f;
        int32 CarrySecondsLeft = 0;

        bool bCanJump = false;
        bool bCanMantle = false;
        bool bIsCrouched = false;
        bool bIsHiding = false;
        bool bIsRagdoll = false;
        bool bCarried = false;
        bool bCanFart = false;
        bool bCanCry = false;
        float CryCooldownRemaining = 0.f;
        float CryCooldownRatio = 0.f;
        float FartCooldownRemaining = 0.f;
        float FartCooldownRatio = 0.f;
        bool bHasRoll = false;
        float RollCooldownRemaining = 0.f;
        float RollCooldownRatio = 0.f;
        float RagdollCooldownRemaining = 0.f;
        float RagdollCooldownRatio = 0.f;
        bool bCanYeetNow = false;
        bool bYeetAvailablePhase = false;
        bool bMomSlipperReady = false;
        bool bMomSlipperInFlight = false;
        bool bMomCharging = false;
        float MomSlipperCooldownRemaining = 0.f;
        float MomSlipperCooldownRatio = 0.f;
        bool bMomCanInteract = false;
        bool bMomCanCheckSpot = false;
        bool bMomCarrying = false;
        bool bMomStunned = false;
        bool bMomCheckingSpot = false;

        bool bKeySpaceDown = false;
        bool bKeyCtrlDown = false;
        bool bKeyCDown = false;
        bool bKeyRDown = false;
        bool bKeyQDown = false;
        bool bKeyEDown = false;
        bool bKeyVDown = false;
        bool bKeyFDown = false;
        bool bKeyGDown = false;
        bool bKeyHDown = false;
        bool bKeyXDown = false;
        bool bMouseLeftDown = false;
    };

    TSharedRef<SWidget> BuildPromptZone();
    TSharedRef<SWidget> BuildDockZone();

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    TWeakObjectPtr<APawn> NearbyActionsPawn;
    TWeakObjectPtr<AHouseProp> NearbyProp;
    TWeakObjectPtr<AHouseSpot> NearbySpot;
    TWeakObjectPtr<AHouseSpot> NearbyMomSpot;
    TWeakObjectPtr<AActor> NearbyMischief;
    TWeakObjectPtr<AHouseAppliance> NearbyNoise;
    TWeakObjectPtr<AHouseEventPhone> NearbyPhone;
    EHousePhase NearbyActionsPhase = EHousePhase::Lobby;
    double NextNearbyActionUpdate = 0.0;
    bool bNearbyMantle = false;
    bool bNearbyPlaypen = false;
    bool bNearbyDownedKid = false;
    bool bWasCarrying = false;
    FHudSnapshot Snap;
    FSlateRoundedBoxBrush PillBrush = FSlateRoundedBoxBrush(FLinearColor::White, 8.f);
    FSlateRoundedBoxBrush DockBrush = FSlateRoundedBoxBrush(FLinearColor::White, 8.f);
    float PromptAlpha = 0.f;
    float UrgencyPulse = 0.f;
};
