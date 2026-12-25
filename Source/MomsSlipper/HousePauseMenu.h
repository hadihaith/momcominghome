#pragma once

#include "CoreMinimal.h"
#include "HouseHudView.h"
#include "HouseMenuKit.h"
#include "HouseRosterActions.h"
#include "Widgets/SCompoundWidget.h"

class AHouseController;
class AHouseHUD;
class SBox;
class SButton;
class SHouseGuideDrawer;
class SHouseSettingsPanel;
class SWidgetSwitcher;
class UHouseTutorialDirector;

/**
 * Esc during a round: five entries on the left, and one pane beside them. A match keeps running underneath, so it only blurs the
 * house and says so; House Boot Camp really pauses. Settings and How to Play are the very same panes as on the home screen.
 */
class SHousePauseMenuWidget final : public SCompoundWidget
{
public:
    /** Root is the rail alone. */
    enum class EView : uint8 { Root, Settings, Guide, Roster, Leave };

    SLATE_BEGIN_ARGS(SHousePauseMenuWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    /** Comes in with every pane closed. */
    void Open();
    /** Video changes nobody applied are forgotten, and a dragged slider is saved. */
    void Close();
    /** Esc: the question first, then the pane. False once there is nothing left to close, and the menu should go. */
    bool Back();
    void SetView(EView Next);
    EView GetView() const { return View; }
    /** Whether a question about somebody in the house waits for an answer. */
    bool IsAsking() const { return Question.Action != HouseRoster::EAction::None; }
    const TSharedPtr<SHouseSettingsPanel>& GetSettings() const { return Settings; }
    const TSharedPtr<SHouseRosterList>& GetRoster() const { return Roster; }
    /** On the next frame, puts keyboard focus on the first thing in the pane or on the rail, or on Cancel while a question is up. */
    void RequestFocus() { bNeedsFocus = true; }

    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
    AHouseController* Controller() const;
    UHouseTutorialDirector* Tutorial() const;
    bool IsHost() const;
    bool CanLeave() const;
    FString GetJoinCode() const;
    void Ask(const HouseRoster::FQuestion& Next);
    /** Whether the Controls page was waiting for it. */
    bool TakeKey(const FKey& Key, bool bRepeat);
    /** The menu closes, and then Action runs. */
    void Finish(TFunctionRef<void(AHouseController&)> Action);
    void RestoreFocus();
    TSharedRef<SWidget> BuildRail();
    TSharedRef<SWidget> BuildRoster();
    TSharedRef<SWidget> BuildLeave();

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    HouseMenu::FKit Kit;
    FHouseHudView HudView;
    EView View = EView::Root;
    HouseRoster::FQuestion Question;
    /** For the slide of the rail, and of every pane that opens. */
    float RailElapsed = 0.f;
    float PaneElapsed = 0.f;
    double NextViewUpdate = 0.0;
    double CopiedUntil = 0.0;
    bool bNeedsFocus = true;
    /** Asking Steam costs a little, so it is asked four times a second. */
    bool bCanInvite = false;
    TSharedPtr<SWidget> Rail;
    TSharedPtr<SWidgetSwitcher> Panes;
    TSharedPtr<SHouseSettingsPanel> Settings;
    TSharedPtr<SHouseGuideDrawer> Guide;
    TSharedPtr<SHouseRosterList> Roster;
    TSharedPtr<SWidget> Stay;
    TSharedPtr<SBox> ModalContent;
    TSharedPtr<SButton> ModalCancel;
    TWeakPtr<SWidget> PreviousFocus;
};
