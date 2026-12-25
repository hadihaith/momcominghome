#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "HouseHighlight.h"
#include "HouseMenuKit.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SCompoundWidget.h"

class UHouseHighlightCaptureSubsystem;
struct FHousePlayerSummary;

/** One Polaroid: the photo in its cream frame, a line in Mom's felt tip and the name of whoever it stars. */
class SHousePolaroidPrint final : public SCompoundWidget
{
public:
    /** At its own size, which a widget around it scales to taste. */
    static constexpr float Width = 248.f, Height = 262.f, Border = 12.f;

    SLATE_BEGIN_ARGS(SHousePolaroidPrint) {}
        SLATE_ARGUMENT(UObject*, Photo)
        SLATE_ARGUMENT(FText, Caption)
        SLATE_ARGUMENT(FText, Name)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);

private:
    FSlateBrush Photo;
};

/**
 * Up to three Polaroids side by side, each a little crooked. The one under the pointer or the focus straightens up and comes
 * closer, and a press keeps it for good.
 */
class SHousePolaroidWall final : public SCompoundWidget
{
public:
    static constexpr float CardGap = 26.f, HintHeight = 40.f, Zoom = 1.85f;

    SLATE_BEGIN_ARGS(SHousePolaroidWall) : _Elapsed(0.f) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
        /** Seconds since the results came up. */
        SLATE_ATTRIBUTE(float, Elapsed)
        /** What to call somebody, as this player may see it. */
        SLATE_ARGUMENT(TFunction<FString(const FHousePlayerSummary&)>, NameOf)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    /** Hangs up whatever photos of this round there are now. */
    void Refresh();
    int32 Num() const { return Cards.Num(); }
    /** Keeps the photo under the pointer or the focus. False if there is none. */
    bool SaveCurrent();
    /** The first card, for the focus to come to. */
    TSharedPtr<SWidget> GetFirst() const { return Cards.IsEmpty() ? nullptr : TSharedPtr<SWidget>(Cards[0].Button); }

    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;

private:
    struct FCard
    {
        int32 Slot = INDEX_NONE;
        FText Caption;
        FText Name;
        /** Its edge on the wall. */
        float Left = 0.f;
        TSharedPtr<SButton> Button;
        SConstraintCanvas::FSlot* Hook = nullptr;
    };

    UHouseHighlightCaptureSubsystem* GetFridge() const;
    const FCard* GetCurrent() const;
    TSharedRef<SWidget> BuildHint() const;
    void Save(const FCard& Card) const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    HouseMenu::FKit Kit;
    TAttribute<float> Elapsed;
    TFunction<FString(const FHousePlayerSummary&)> NameOf;
    TSharedPtr<SConstraintCanvas> Wall;
    TArray<FCard> Cards;
    /** Which photos hang there, so that they are only hung once. */
    FString Hung;
};
