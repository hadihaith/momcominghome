#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AHouseHUD;
class SWidgetSwitcher;
enum class EHouseIcon : uint8;

/** The How to Play cards. */
class SHouseGuideCards final : public SCompoundWidget
{
public:
    static constexpr int32 CardCount = 4;

    SLATE_BEGIN_ARGS(SHouseGuideCards) {} SLATE_END_ARGS()
    void Construct(const FArguments&);

    void Show(int32 Card);
    int32 GetShown() const { return Shown; }
    static EHouseIcon GetIcon(int32 Card);
    static const FLinearColor& GetColor(int32 Card);

private:
    TSharedPtr<SWidgetSwitcher> Cards;
    int32 Shown = 0;
};

/** HOW TO PLAY: the cards in a drawer, with a tab for each and arrows to turn them. Left and Right turn them too. */
class SHouseGuideDrawer final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseGuideDrawer) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
        SLATE_EVENT(FSimpleDelegate, OnBack)
        /** Shows a button for the tutorial while this is true, and runs it when pressed. */
        SLATE_ATTRIBUTE(bool, CanStartTutorial)
        SLATE_EVENT(FSimpleDelegate, OnTutorial)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void Show(int32 Card);
    int32 GetShown() const;
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    TSharedPtr<SHouseGuideCards> Cards;
};
