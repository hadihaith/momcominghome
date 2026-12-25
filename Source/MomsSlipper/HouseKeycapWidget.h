#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Widgets/SCompoundWidget.h"

enum class EHouseAction : uint8;

enum class EHouseKeycapStyle : uint8
{
    Neutral,
    Highlight,
    Danger,
    Mint,
    Muted
};

/**
 * One key, or one gamepad button. Give it an action and it shows whatever that action is on right now: another binding or another
 * device changes it at once.
 */
class SKeycapBadge : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SKeycapBadge)
        : _Style(EHouseKeycapStyle::Neutral)
        , _bPressed(false)
        , _bUnavailable(false)
        , _CooldownRatio(0.f)
        , _CooldownSeconds(0.f)
        , _Compact(false)
    {}
        SLATE_ATTRIBUTE(EHouseAction, Action)
        /** A fixed key, for when no action is given. */
        SLATE_ATTRIBUTE(FKey, Key)
        SLATE_ATTRIBUTE(EHouseKeycapStyle, Style)
        SLATE_ATTRIBUTE(bool, bPressed)
        SLATE_ATTRIBUTE(bool, bUnavailable)
        SLATE_ATTRIBUTE(float, CooldownRatio)
        SLATE_ATTRIBUTE(float, CooldownSeconds)
        SLATE_ARGUMENT(bool, Compact)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    /** Several actions side by side, with a slash for EHouseAction::None. A key two of them share is shown once, and one without a key not at all. */
    static TSharedRef<SWidget> MakeRow(TConstArrayView<EHouseAction> Actions, bool bCompact, EHouseKeycapStyle Style = EHouseKeycapStyle::Neutral);
    /** The key and what it does, gone while the device in use has no key for it. */
    static TSharedRef<SWidget> MakeHint(TConstArrayView<EHouseAction> Actions, TAttribute<FText> Words, const FSlateFontInfo& Font, const FLinearColor& Color,
        float Gap = 7.f);

    const FKey& GetKey() const { return Key; }
    const FText& GetLabel() const { return Label; }
    /** Reads the key again, which happens by itself before every layout. */
    void Refresh();

protected:
    virtual bool CustomPrepass(float) override { Refresh(); return true; }

private:
    FSlateRoundedBoxBrush OuterBevelBrush = FSlateRoundedBoxBrush(FLinearColor::White, 5.f);
    FSlateRoundedBoxBrush InnerFaceBrush = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
    FSlateRoundedBoxBrush OuterRoundBrush = FSlateRoundedBoxBrush(FLinearColor::White, 13.f);
    FSlateRoundedBoxBrush InnerRoundBrush = FSlateRoundedBoxBrush(FLinearColor::White, 12.f);
    TAttribute<EHouseAction> ActionAttr;
    TAttribute<FKey> KeyAttr;
    FKey Key;
    FText Label;
    /** A drawing instead of a word: a mouse, a D-pad or a stick. */
    bool bDrawn = false;
    bool bRound = false;
    TAttribute<EHouseKeycapStyle> StyleAttr;
    TAttribute<bool> PressedAttr;
    TAttribute<bool> UnavailableAttr;
    TAttribute<float> CooldownRatioAttr;
    TAttribute<float> CooldownSecondsAttr;
    bool bCompact = false;
};
