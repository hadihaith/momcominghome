#pragma once

#include "CoreMinimal.h"
#include "HouseBindings.h"
#include "HouseMenuKit.h"
#include "Widgets/SCompoundWidget.h"

class SWidgetSwitcher;

/** The Controls page: every key and what it does, each a button that waits for another key. The gamepad has a page of its own beside it. */
class SHouseKeysPage final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseKeysPage) {}
        SLATE_ARGUMENT(HouseMenu::FKit, Kit)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;

    /** Shows the page for the device in the player's hands. */
    void Open();
    /** Stops waiting for a key and forgets the question about the defaults. */
    void Close();
    void ShowController(bool bShow);
    bool IsShowingController() const { return bController; }

    void Capture(EHouseAction Action, int32 Slot);
    bool IsCapturing() const { return Capturing != EHouseAction::None; }
    /** The menu around it passes every key and mouse button here first. True when this page used it up. */
    bool TakeKey(const FKey& Key, bool bRepeat);

    /** Words about the key being changed, and the way back to the defaults. The menu keeps it in sight under the page. */
    TSharedRef<SWidget> BuildFooter();
    bool IsAskingToReset() const { return bAskReset; }
    /** Seconds of the amber flash left on an action's row. */
    float GetFlash(const EHouseAction Action) const { return Flash[static_cast<int32>(Action)]; }

private:
    TSharedRef<SWidget> BuildKeys();
    TSharedRef<SWidget> BuildController();
    TSharedRef<SWidget> BuildRow(EHouseAction Action);
    TSharedRef<SWidget> BuildSlot(EHouseAction Action, int32 Slot);
    void Report(EHouseRebind Result, EHouseAction Action, const FKey& Key, const TArray<EHouseAction>& Touched);
    void Say(const FString& Words, bool bWarning);

    static constexpr float FlashSeconds = 1.6f;

    HouseMenu::FKit Kit;
    TSharedPtr<SWidgetSwitcher> Pages;
    TSharedPtr<SWidget> KeepButton;
    TSharedPtr<SWidget> ResetButton;
    EHouseAction Capturing = EHouseAction::None;
    int32 CapturingSlot = 0;
    float CaptureAge = 0.f;
    float Flash[FHouseBindings::RemappableCount] = {};
    FText Notice;
    bool bNoticeWarns = false;
    bool bController = false;
    bool bAskReset = false;
};
