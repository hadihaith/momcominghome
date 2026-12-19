#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "HouseChaosEvents.h"
#include "Widgets/SCompoundWidget.h"

class AHouseHUD;

/** The announcement that drops in when a chaos event or Bedtime Overdrive begins. Purely a view of the director. */
class SHouseChaosBannerWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseChaosBannerWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
    bool IsShowing() const { return bShowing; }
    FText GetTitle() const { return FText::FromString(Banner.Title); }

private:
    /** 0 hidden, 1 settled, a little over 1 as it lands. */
    float GetEntrance() const;
    float GetOpacity() const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    FSlateRoundedBoxBrush PanelBrush = FSlateRoundedBoxBrush(FLinearColor::White, 10.f);
    FSlateRoundedBoxBrush BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);
    FHouseChaosBanner Banner;
    bool bShowing = false;
};
