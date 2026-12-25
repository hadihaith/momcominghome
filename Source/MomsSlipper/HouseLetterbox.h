#pragma once

#include "Widgets/SCompoundWidget.h"

class AHouseGameState;
class UHouseCutsceneDirector;

/** A cutscene's cinema bars, and the [SPACE] SKIP that sits in the lower one. */
class SHouseLetterbox final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseLetterbox) {} SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    /** Once a frame. Without a director the bars stay away. */
    void Update(const UHouseCutsceneDirector* Director, const AHouseGameState* State, float DeltaSeconds);
    /** Bars away at once, ready for the next round. */
    void Reset();

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    FText SkipText;
    TSharedPtr<SWidget> Prompt;
    /** 0 with the bars off the screen, 1 with them all the way in. */
    float Cover = 0.f;
};
