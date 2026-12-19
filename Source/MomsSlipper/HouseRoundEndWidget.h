#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"

class AHouseController;
class AHouseGameState;
class AHouseHUD;
class AHousePlayerState;
class SBox;
class SButton;
class SOverlay;
class SVerticalBox;

class SHouseRoundEndWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseRoundEndWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    void Show();
    void Hide();
    void RestoreFocus();

    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseRoundEndTest;
#endif

    void InitStyles();
    void RebuildAwards();
    void RebuildRoster();
    bool NavigateFocus(int32 Step, uint32 UserIndex);
    TSharedRef<SWidget> BuildAwardsPanel();
    TSharedRef<SWidget> BuildRosterPanel();
    TSharedRef<SWidget> BuildFlowBar();
    TSharedRef<SButton> ActionButton(TAttribute<FText> Label, const TCHAR* KeyLabel, bool bPrimary,
        TFunction<void()> Action, TAttribute<bool> Enabled = true);
    TSharedRef<SButton> TogglePill(TAttribute<FText> Label, TFunction<void()> Action,
        TAttribute<bool> Active = false, TAttribute<bool> Enabled = true);

    AHouseController* Controller() const;
    const AHouseGameState* State() const;
    const AHousePlayerState* LocalState() const;
    bool IsHost() const;
    bool IsInPie() const;
    bool IsBeatTwoReady() const;
    double GetElapsedReal() const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    TSharedPtr<SBox> ClimaxBannerBox;
    TSharedPtr<SOverlay> BeatTwoRoot;
    TSharedPtr<SVerticalBox> AwardsBox;
    TSharedPtr<SVerticalBox> RosterBox;
    TSharedPtr<SButton> PrimaryActionButton;
    TSharedPtr<SButton> SecondaryActionButton;
    TArray<TSharedPtr<SButton>> FocusButtons;
    FString CachedAwardsKey;
    FString CachedRosterKey;
    double FallbackShownAt = 0.0;
    double BeatTwoStartedAt = -1.0;
    int32 ChimesPlayedCount = 0;
    bool bNeedsFocus = false;
    bool bVisible = false;
    FSlateBrush DrawerBrush;
    FSlateBrush ColorDotBrush;
    FSlateBrush CardBrush;
    FSlateBrush RuleBrush;
    FButtonStyle PrimaryStyle;
    FButtonStyle SecondaryStyle;
    FButtonStyle PillStyle;
};
