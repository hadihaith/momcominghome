#pragma once

#include "CoreMinimal.h"
#include "HouseMenuKit.h"
#include "HouseRosterActions.h"
#include "Widgets/SCompoundWidget.h"

class AHouseController;
class AHouseGameState;
class AHouseHUD;
class AHousePlayerState;
class SButton;
class SEditableTextBox;
class SBox;
class SHouseGuideDrawer;
class SHouseSettingsPanel;
class SHouseRosterList;
class SScrollBox;
class SVerticalBox;
class SWidgetSwitcher;
class UHouseGameInstance;
class UHouseVoiceClips;
struct FHouseRulesConfig;
enum class EHouseVoiceEvent : uint8;

/** Title and Connected are the rail on its own. The others are the pane beside it, one at a time. */
enum class EHouseLobbyView : uint8 { Title, Browser, Connected, Options, Clips, Guide, Match, Invite, Rules };

/** The home screen, and the lobby of a house: a rail on the left, and whatever its entries open beside it. */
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
    /** HOW TO PLAY, at Card. Back from the cards leads to wherever they were opened. */
    void OpenGuide(int32 Card = 0);
    void Back();
    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseLobbySlateTest;
    friend class FHouseResponsiveTest;
#endif
    enum class EConfirmation : uint8 { None, Quit, Leave, Roster };

    void SetView(EHouseLobbyView Next);
    void SetConfirmation(EConfirmation Next);
    void OpenBrowser();
    void RefreshLists();
    void SelectLobby(int32 Index, bool bFocus);
    void JoinSelected();
    void JoinCode();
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

    /** The view with no pane open. */
    EHouseLobbyView GetBase() const;
    /** What the focus starts in: the open pane, or the rail. */
    TSharedPtr<SWidget> GetColumn() const;
    /** News from the session and the round shows for a few seconds, or for as long as it keeps the menu busy. */
    void ReadNotice(double Time);
    /** Whether the Controls page was waiting for it. */
    bool TakeKey(const FKey& Key, bool bRepeat);
    TSharedRef<SWidget> BuildTitle();
    TSharedRef<SWidget> BuildNotice();
    TSharedRef<SWidget> BuildBrowser();
    TSharedRef<SWidget> BuildConnected();
    /** Mode, roles and bots. */
    TSharedRef<SWidget> BuildMatch();
    /** The house rules: one click for a preset, a row for each rule, and a way back to the usual ones. */
    TSharedRef<SWidget> BuildRules();
    const FHouseRulesConfig& GetRules() const;
    TSharedRef<SWidget> BuildInvite();
    /** Record, hear and clear a sound for each big moment. */
    TSharedRef<SWidget> BuildClips();
    TSharedRef<SWidget> BuildClipRow(EHouseVoiceEvent Slot, const TCHAR* Name);
    TSharedRef<SWidget> BuildBack();
    UHouseVoiceClips* Clips() const;
    TSharedRef<SWidget> BuildModal();
    void RebuildBrowser();
    TSharedPtr<SWidget> FirstFocusable(const TSharedPtr<SWidget>& Root) const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    EHouseLobbyView View = EHouseLobbyView::Title;
    EHouseLobbyView GuideFrom = EHouseLobbyView::Title;
    EConfirmation Confirmation = EConfirmation::None;
    HouseRoster::FQuestion RosterQuestion;
    bool bNeedsFocus = true;
    bool bOnlineServiceReady = false;
    static constexpr float EmoteHintSeconds = 8.f;
    static constexpr double NoticeSeconds = 8.0;
    float IntroElapsed = 0.f;
    float PaneElapsed = 0.f;
    double NextOnlineCheck = 0.0;
    double NextListRefresh = 0.0;
    double CopiedUntil = 0.0;
    double NoticeUntil = 0.0;
    FText Notice;
    FString SeenStatus;
    FString SeenResult;
    FString LobbyListKey;
    TSharedPtr<SWidgetSwitcher> Rails;
    TSharedPtr<SWidgetSwitcher> Panes;
    TSharedPtr<SBox> ModalContent;
    TSharedPtr<SButton> ModalCancel;
    TSharedPtr<SWidget> StartSlot;
    /** The title itself is a button: poke it and see. */
    TSharedPtr<SButton> TitleLockup;
    TSharedPtr<SEditableTextBox> JoinCodeInput;
    TSharedPtr<SVerticalBox> LobbyList;
    TSharedPtr<SHouseRosterList> Roster;
    TSharedPtr<SScrollBox> LobbyScroll;
    TArray<TSharedPtr<SButton>> BrowserRows;
    /** Where the focus goes once a question is answered. */
    TWeakPtr<SWidget> PreviousFocus;
    /** The entry that opened the pane. */
    TWeakPtr<SWidget> RailEntry;
    HouseMenu::FKit Kit;
    const HouseMenu::FStyles& Styles = HouseMenu::FStyles::Get();
    TSharedPtr<SHouseSettingsPanel> Settings;
    TSharedPtr<SHouseGuideDrawer> Guide;
};
