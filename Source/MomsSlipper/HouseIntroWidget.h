#pragma once

#include "HouseTypes.h"
#include "Widgets/SCompoundWidget.h"

class AHouseGameState;
class AHouseHUD;
class SHouseLetterbox;

/** What the round's intro puts on the screen: the cinema bars, and the banner that says who is Mom. */
class SHouseIntroWidget final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseIntroWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
    void Refresh(float DeltaSeconds);
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

    const FString& GetHeadline() const { return Headline; }
    const FString& GetObjective() const { return Objective; }
    const FString& GetRulesTag() const { return RulesTag; }

    /** "ANNA IS MOM!", or "ANNA & BEN ARE HOME!". Names other people by their outfits when Streamer Mode hides names. */
    static FString DescribeSeekers(const TArray<FHousePlayerSummary>& Roster, int32 LocalPlayerId);

private:
    void Write(const AHouseGameState& State, int32 LocalPlayerId);

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    TSharedPtr<SHouseLetterbox> Letterbox;
    FString Headline;
    FString Mode;
    FString Objective;
    /** What is different about the house rules this time. Empty when nothing is. */
    FString RulesTag;
    int32 WrittenRound = INDEX_NONE;
    /** Seconds since the banner landed, or negative while it is away. */
    float Since = -1.f;
    float Leave = 0.f;
};
