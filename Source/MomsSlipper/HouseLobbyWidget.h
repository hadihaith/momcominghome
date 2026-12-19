#pragma once

#include "CoreMinimal.h"
#include "HouseAudioSettings.h"
#include "GenericPlatform/GenericWindow.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"

class AHouseController;
class AHouseGameState;
class AHouseHUD;
class AHousePlayerState;
class SButton;
class SEditableTextBox;
class SScrollBox;
class SVerticalBox;
class SWidgetSwitcher;
class UHouseGameInstance;

enum class EHouseLobbyView : uint8 { Title, Browser, Connected, Options };

class SHouseLobbyWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseLobbyWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    void Show();
    void Hide();
    void RestoreFocus();
    EHouseLobbyView GetView() const { return View; }
    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseLobbySlateTest;
#endif
    enum class EOptionsTab : uint8 { General, Sound, Video, Controls };
    enum class EConfirmation : uint8 { None, Quit, Leave };

    void InitStyles();
    void LoadSettings();
    void PreviewAudio();
    void SaveAudio();
    void ReadResolutions();
    void ApplyVideo();
    bool IsVideoDirty() const;
    void SetView(EHouseLobbyView Next);
    void SetTab(EOptionsTab Next);
    void SetConfirmation(EConfirmation Next);
    void Back();
    void OpenBrowser();
    void RefreshLists();
    void SelectLobby(int32 Index, bool bFocus);
    void JoinSelected();
    void JoinCode();
    void ToggleStreamerMode();
    FText GetShownJoinCode() const;
    void CopyJoinCode();

    AHouseController* Controller() const;
    const AHouseGameState* State() const;
    const AHousePlayerState* LocalState() const;
    UHouseGameInstance* Instance() const;
    bool IsTitle() const;
    bool IsHost() const;
    bool IsSteamHost() const;
    bool CanLeave() const;
    bool IsBusy() const;
    bool IsEditingCode() const;
    bool NavigateFocus(int32 Step, uint32 UserIndex);

    FText GetNetworkLabel() const;
    FText GetLegend() const;
    FText GetStatus() const;
    TSharedRef<SWidget> BuildTitle();
    TSharedRef<SWidget> BuildBrowser();
    TSharedRef<SWidget> BuildOptions();
    TSharedRef<SWidget> BuildConnected();
    TSharedRef<SWidget> BuildModal();
    TSharedRef<SWidget> BuildGeneral();
    TSharedRef<SWidget> BuildSound();
    TSharedRef<SWidget> BuildVideo();
    TSharedRef<SWidget> BuildControls();
    TSharedRef<SButton> Button(TAttribute<FText> Label, TFunction<void()> Action,
        TAttribute<bool> Enabled = true, bool bTabSound = false, const FButtonStyle* Style = nullptr);
    TSharedRef<SWidget> RailAction(TAttribute<FText> Label, TFunction<void()> Action, int32 Order,
        TAttribute<bool> Enabled = true);
    TSharedRef<SWidget> Heading(const TCHAR* Text);
    TSharedRef<SWidget> Drawer(TSharedRef<SWidget> Content);
    TSharedRef<SWidget> Setting(const TCHAR* Label, TAttribute<FText> Value, TFunction<void(int32)> Change);
    void RebuildBrowser();
    void RebuildRoster();
    TSharedPtr<SWidget> FirstFocusable(const TSharedPtr<SWidget>& Root) const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    EHouseLobbyView View = EHouseLobbyView::Title;
    EOptionsTab Tab = EOptionsTab::General;
    EConfirmation Confirmation = EConfirmation::None;
    bool bNeedsFocus = true;
    bool bOnlineServiceReady = false;
    bool bGamepad = false;
    bool bAudioDirty = false;
    bool bPendingVSync = true;
    FHouseVolumeSettings Volumes;
    float PendingFrameRate = 0.f;
    float PendingResolutionScale = 100.f;
    static constexpr float TaglineSeconds = 6.f;
    float IntroElapsed = 0.f;
    float RailWidth = 510.f;
    double NextOnlineCheck = 0.0;
    double NextListRefresh = 0.0;
    double CopiedUntil = 0.0;
    int32 PendingQuality = 2;
    EWindowMode::Type PendingMode = EWindowMode::WindowedFullscreen;
    FIntPoint PendingResolution = FIntPoint(1920, 1080);
    TArray<FIntPoint> Resolutions;
    FString Version;
    FString LobbyListKey;
    FString RosterKey;
    TSharedPtr<SWidgetSwitcher> Views;
    TSharedPtr<SWidgetSwitcher> OptionPages;
    TSharedPtr<SWidget> ModalContent;
    TSharedPtr<SButton> ModalCancel;
    /** The title itself is a button: poke it and see. */
    TSharedPtr<SButton> TitleLockup;
    TSharedPtr<SEditableTextBox> JoinCodeInput;
    TSharedPtr<SVerticalBox> LobbyList;
    TSharedPtr<SVerticalBox> Roster;
    TSharedPtr<SScrollBox> LobbyScroll;
    TArray<TSharedPtr<SButton>> BrowserRows;
    TArray<TSharedPtr<SButton>> Tabs;
    TWeakPtr<SWidget> PreviousFocus;
    FSlateBrush DrawerBrush;
    FSlateBrush RuleBrush;
    FSlateBrush TagBrush;
    FSlateBrush DotBrush;
    FButtonStyle ActionStyle;
    FButtonStyle RailStyle;
    FButtonStyle StartStyle;
    FButtonStyle TitleStyle;
    FButtonStyle TabInactiveButtonStyle;
    FButtonStyle TabActiveButtonStyle;
    FButtonStyle RowSelectedStyle;
    FEditableTextBoxStyle CodeStyle;
    FSliderStyle VolumeStyle;
};
