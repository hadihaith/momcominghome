#pragma once

#include "CoreMinimal.h"
#include "HouseGameState.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SCompoundWidget.h"

class AHouseHUD;
class SBorder;
class STextBlock;

/**
 * What cannot wait for a menu to close, so it is drawn over all of them: the vote to send somebody home, top right, and the
 * banner that asks Mom's own player whether they are still there.
 */
class SHouseAlerts final : public SCompoundWidget
{
public:
    enum class EBanner : uint8 { None, WakeUp, AutoPilot };

    SLATE_BEGIN_ARGS(SHouseAlerts) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;

    EBanner GetBanner() const { return Banner; }
    FString GetBannerText() const;
    bool IsVoteShown() const { return bVote; }
    FString GetVoteText() const;

private:
    TSharedRef<SWidget> BuildVote();
    TSharedRef<SWidget> BuildBanner();
    void UpdateVote(const AHouseGameState& Game, double ServerNow);
    void UpdateBanner(EBanner Next, int32 SecondsLeft);

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    FSlateBrush PillBrush;
    FSlateBrush BannerBrush;
    TSharedPtr<SBorder> BannerBox;
    TSharedPtr<STextBlock> VoteText;
    TSharedPtr<STextBlock> VoteCount;
    TSharedPtr<STextBlock> BannerText;
    double Clock = 0.0;
    EBanner Banner = EBanner::None;
    int32 BannerSeconds = 0;
    bool bVote = false;
    bool bCanAnswer = false;
};
