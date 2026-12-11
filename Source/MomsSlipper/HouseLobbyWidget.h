#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"

class AHouseController;
class AHouseGameState;
class AHouseHUD;
class AHousePlayerState;
class SEditableTextBox;
class SVerticalBox;
class UHouseGameInstance;

class SHouseLobbyWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseLobbyWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    enum class EHomeSubView : uint8
    {
        MainMenu,
        Browser,
        Options
    };

    enum class EOptionsTab : uint8
    {
        Sound,
        Video,
        Controls
    };

    void InitStyles();
    void LoadSavedSettings();
    void ApplyAudioSettings();
    void ApplyVideoSettings();
    void SetSubView(EHomeSubView NewView);
    void SetOptionsTab(EOptionsTab NewTab);
    void FocusActiveView();
    float GetStaggerAlpha(float Elapsed, float Delay, float Duration = 0.38f) const;

    TSharedRef<SWidget> BuildTopBar();
    TSharedRef<SWidget> BuildStatusBadge();
    TSharedRef<SWidget> BuildSlipperEmblem();
    TSharedRef<SWidget> BuildHeroHeader();
    TSharedRef<SWidget> BuildStandaloneMainView();
    TSharedRef<SWidget> BuildBrowserView();
    TSharedRef<SWidget> BuildJoinCodeRow();
    TSharedRef<SWidget> BuildOptionsView();
    TSharedRef<SWidget> BuildOptionsTabButton(const FString& Label, EOptionsTab Tab);
    TSharedRef<SWidget> BuildSoundOptionsTab();
    TSharedRef<SWidget> BuildVideoOptionsTab();
    TSharedRef<SWidget> BuildControlsOptionsTab();
    TSharedRef<SWidget> BuildSettingCycleRow(const FString& Label, TAttribute<FText> ValueText, FOnClicked OnCycle);
    TSharedRef<SWidget> BuildControlBindingRow(const FString& KeyText, const FString& ActionText) const;
    TSharedRef<SWidget> BuildConnectedPanel();
    TSharedRef<SWidget> BuildLobbyPrivacyRow();
    TSharedRef<SWidget> BuildCenteredMenuButton(
        const FButtonStyle& Style,
        TAttribute<FText> Label,
        const FString& KeyBadge,
        const FLinearColor& TextColor,
        const FLinearColor& BadgeBg,
        const FLinearColor& BadgeFg,
        const FLinearColor& GlowColor,
        TAttribute<bool> bEnabled,
        bool bPrimaryPulse,
        float StaggerDelay,
        FOnClicked OnClicked);

    void RefreshDynamicLists();
    void RebuildLobbyList(UHouseGameInstance* Instance, AHouseController* Player);
    void RebuildRosterList(const AHouseGameState* State, const AHousePlayerState* LocalState);

    AHouseController* GetLocalController() const;
    const AHouseGameState* GetHouseGameState() const;
    const AHousePlayerState* GetLocalPlayerState() const;
    UHouseGameInstance* GetHouseGameInstance() const;
    bool IsStandaloneTitle() const;
    bool IsHostPlayer() const;
    bool IsMomPlayer() const;
    bool CanAssignMom() const;
    bool IsSteamHost() const;
    bool CanLeaveLobby() const;

    FReply HandleHostClicked();
    FReply HandleFindClicked();
    FReply HandleRefreshBrowserClicked();
    FReply HandleOptionsClicked();
    FReply HandleBackToMainClicked();
    FReply HandleJoinSelectedClicked();
    FReply HandleJoinCodeClicked();
    FReply HandleSelectAndJoinLobby(int32 Index);
    FReply HandleStartRoundClicked();
    FReply HandleAssignMomClicked(int32 TargetPlayerId);
    FReply HandleInviteClicked();
    FReply HandleToggleLobbyVisibilityClicked();
    FReply HandleCopyLobbyCodeClicked();
    FReply HandleLeaveClicked();
    FReply HandleQuitClicked();

    FReply HandleToggleMuteClicked();
    FReply HandleCycleWindowMode();
    FReply HandleCycleQuality();
    FReply HandleToggleVSync();
    FReply HandleCycleFrameRate();
    FReply HandleApplyVideoClicked();

    TWeakObjectPtr<AHouseHUD> OwnerHUD;

    EHomeSubView ActiveSubView = EHomeSubView::MainMenu;
    EOptionsTab ActiveOptionsTab = EOptionsTab::Sound;
    double AnimTime = 0.0;
    float IntroElapsed = 0.f;
    float SubViewElapsed = 0.f;
    bool bWasVisible = false;
    bool bWasStandalone = true;
    bool bWasLobbyBusy = false;
    bool bFocusActiveView = true;
    int32 LastLobbyCount = 0;

    // Sound & Video settings state
    float MasterVolume = 1.0f;
    bool bAudioMuted = false;
    EWindowMode::Type PendingWindowMode = EWindowMode::WindowedFullscreen;
    int32 PendingQualityLevel = 2;
    bool bPendingVSync = true;
    float PendingFrameRateLimit = 120.f;
    FString OptionsFeedback;

    TSharedPtr<SVerticalBox> LobbyListBox;
    TSharedPtr<SVerticalBox> RosterListBox;
    TSharedPtr<SEditableTextBox> JoinCodeInput;
    TWeakPtr<SWidget> RestoredListFocus;
    FString LastCopiedCode;
    FString CachedLobbyKey;
    FString CachedRosterKey;

    TSharedPtr<FSlateBrush> MainCardBrush;
    TSharedPtr<FSlateBrush> SubPanelBrush;
    TSharedPtr<FSlateBrush> GoldPillBrush;
    TSharedPtr<FSlateBrush> MintPillBrush;
    TSharedPtr<FSlateBrush> RosePillBrush;
    TSharedPtr<FSlateBrush> DarkPillBrush;
    TSharedPtr<FSlateBrush> KeyCapBrush;
    TSharedPtr<FSlateBrush> StatusDotBrush;
    TSharedPtr<FSlateBrush> CalloutBrush;
    TSharedPtr<FSlateBrush> ScoreBoxBrush;

    TSharedPtr<FSlateBrush> EmblemHaloBrush;
    TSharedPtr<FSlateBrush> SlipperSoleBrush;
    TSharedPtr<FSlateBrush> SlipperStrapBrush;
    TSharedPtr<FSlateBrush> SlipperHighlightBrush;
    TSharedPtr<FSlateBrush> SpeedStreakBrush;

    FButtonStyle GoldButtonStyle;
    FButtonStyle MintButtonStyle;
    FButtonStyle SecondaryButtonStyle;
    FButtonStyle SubtleButtonStyle;
    FButtonStyle TabActiveButtonStyle;
    FButtonStyle TabInactiveButtonStyle;
    FButtonStyle LobbyRowStyle;
    FButtonStyle LobbyRowSelectedStyle;
    FButtonStyle RoleAssignButtonStyle;
};
