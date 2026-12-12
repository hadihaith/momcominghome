#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

enum class EHouseKeycapStyle : uint8
{
    Neutral,
    Highlight,
    Danger,
    Mint,
    Muted
};

enum class EHouseMouseButton : uint8
{
    None,
    Left,
    Right
};

class SKeycapBadge : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SKeycapBadge)
        : _MouseButton(EHouseMouseButton::None)
        , _Style(EHouseKeycapStyle::Neutral)
        , _bPressed(false)
        , _bUnavailable(false)
        , _CooldownRatio(0.f)
        , _CooldownSeconds(0.f)
        , _Compact(false)
    {}
        SLATE_ATTRIBUTE(FText, KeyLabel)
        SLATE_ARGUMENT(EHouseMouseButton, MouseButton)
        SLATE_ATTRIBUTE(EHouseKeycapStyle, Style)
        SLATE_ATTRIBUTE(bool, bPressed)
        SLATE_ATTRIBUTE(bool, bUnavailable)
        SLATE_ATTRIBUTE(float, CooldownRatio)
        SLATE_ATTRIBUTE(float, CooldownSeconds)
        SLATE_ARGUMENT(bool, Compact)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    static FSlateFontInfo UiFont(int32 Size, bool bStrong = false, int32 Tracking = 0);

private:
    FSlateRoundedBoxBrush OuterBevelBrush = FSlateRoundedBoxBrush(FLinearColor::White, 5.f);
    FSlateRoundedBoxBrush InnerFaceBrush = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
    TAttribute<FText> KeyLabelAttr;
    TAttribute<EHouseKeycapStyle> StyleAttr;
    TAttribute<bool> PressedAttr;
    TAttribute<bool> UnavailableAttr;
    TAttribute<float> CooldownRatioAttr;
    TAttribute<float> CooldownSecondsAttr;
    EHouseMouseButton MouseButton = EHouseMouseButton::None;
    bool bCompact = false;
};
