#pragma once

#include "CoreMinimal.h"
#include "Engine/DPICustomScalingRule.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/SlateRect.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SCompoundWidget.h"
#include "HouseUIStyle.generated.h"

/** What the player chose about the size and the edges of every menu and the HUD. Saved per PC in GameUserSettings.ini. */
struct FHouseUiSettings
{
    static constexpr float MinScale = .85f;
    static constexpr float MaxScale = 1.25f;
    static constexpr float MaxMargin = .10f;

    /** Multiplies the size that goes with the resolution. */
    float Scale = 1.f;
    /** Kept free along every edge, as a share of the screen: for televisions that cut them off. */
    float SafeMargin = 0.f;

    /** Shared instance, loaded on first use. */
    static FHouseUiSettings& Get();
    void Save() const;
    /** Hands Scale to the engine, which sizes every viewport widget with it. */
    void Apply() const;
};

/** The one look of menus and HUD: a palette, three kinds of type and the handwriting on the fridge, one sheet of dark frosted glass, and how things move. */
struct FHouseUIStyle
{
    // Late sun indoors, a plum evening outside.
    static constexpr FLinearColor Cream{1.f, .91f, .76f};
    static constexpr FLinearColor Gold{1.f, .64f, .16f};
    static constexpr FLinearColor Amber{1.f, .40f, .04f};
    static constexpr FLinearColor Coral{1.f, .20f, .12f};
    static constexpr FLinearColor Mint{.42f, .84f, .62f};
    static constexpr FLinearColor Muted{.70f, .59f, .66f};
    static constexpr FLinearColor Ink{.034f, .014f, .052f};
    static constexpr FLinearColor Dusk{.030f, .018f, .095f};
    /** The hairline round every panel. */
    static constexpr FLinearColor Line{1.f, .60f, .26f, .34f};

    static constexpr float GlassOpacity = .78f;
    static constexpr float BlurStrength = 7.f;
    static constexpr float ButtonRadius = 7.f;
    static constexpr float PanelRadius = 12.f;

    /** From the safe frame to whatever stands nearest its edge. */
    static constexpr float EdgeX = 40.f;
    static constexpr float EdgeY = 24.f;
    static constexpr float PanelPadding = 22.f;
    static constexpr float Gap = 8.f;

    /** Highlights keep up with the hand; what is shown for a moment comes at once and leaves gently. */
    static constexpr float HoverSeconds = .08f;
    static constexpr float FadeInSeconds = .12f;
    static constexpr float FadeOutSeconds = .6f;

    /** Slate counts in points: this is more than 12 pixels tall at 720p, even with the UI Scale turned all the way down. */
    static constexpr int32 SmallestText = 14;
    static constexpr int32 HeadingSize = 34;
    static constexpr int32 RailSize = 25;
    static constexpr int32 ButtonSize = 17;
    static constexpr int32 LabelSize = 16;

    /** Headlines, the winner and the clock. */
    static FSlateFontInfo Display(int32 Size = HeadingSize, int32 Outline = 0);
    /** Anything that can be pressed, or asks for it. */
    static FSlateFontInfo Action(int32 Size = ButtonSize);
    /** Names, labels and values. */
    static FSlateFontInfo Meta(int32 Size = SmallestText);
    /** Mom's felt tip, under the Polaroids on the fridge. */
    static FSlateFontInfo Marker(int32 Size);
    /** The game's own logo, and nothing else. */
    static FSlateFontInfo Logo(int32 Size, int32 Tracking);

    static const FSlateBrush* GetGlass();
    /** A gold line round whatever the keyboard or the controller is on. */
    static const FSlateBrush* GetFocusBrush();
    static float EaseOut(float Alpha);
};

/** Where menus and the HUD may go on one screen, in Slate units. Scrims, blurs, vignettes and cinema bars ignore it and fill the screen. */
struct FHouseUiFrame
{
    static constexpr float LowestScale = .78f;
    static constexpr float HighestScale = 2.f;
    /** Wider screens keep their sides for the house. */
    static constexpr float WidestAspect = 1.85f;
    static constexpr float RailWidth = 420.f;
    static constexpr float PaneWidth = 640.f;
    static constexpr float PaneGap = 18.f;

    FSlateRect Safe;
    /** The menu's column on the left, and the one pane that opens beside it. */
    FSlateRect Rail;
    FSlateRect Pane;

    /** Pixels per Slate unit on a screen of this size, before the player's UI Scale. */
    static float GetScale(FIntPoint Pixels);
    static FHouseUiFrame Fit(FVector2f Canvas, float Margin);
    static FHouseUiFrame Fit(const FVector2f Canvas) { return Fit(Canvas, FHouseUiSettings::Get().SafeMargin); }
    float GetSafeWidth() const { return Safe.Right - Safe.Left; }
    float GetSafeHeight() const { return Safe.Bottom - Safe.Top; }
};

/** The engine asks this for the scale of every viewport widget, in real pixels, and takes Windows' own scaling out itself. */
UCLASS()
class UHouseUiScaleRule final : public UDPICustomScalingRule
{
    GENERATED_BODY()

public:
    virtual float GetDPIScaleBasedOnSize(FIntPoint Size) const override { return FHouseUiFrame::GetScale(Size); }
};

/** Which part of the screen a widget may use. */
enum class EHouseUiArea : uint8 { Safe, Rail, Pane };

/** Covers the screen and gives its content one part of the safe frame. */
class SHouseSafeZoneContainer final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseSafeZoneContainer) : _Area(EHouseUiArea::Safe) { _Visibility = EVisibility::SelfHitTestInvisible; }
        SLATE_ARGUMENT(EHouseUiArea, Area)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    virtual void OnArrangeChildren(const FGeometry& Geometry, FArrangedChildren& Arranged) const override;

private:
    EHouseUiArea Area = EHouseUiArea::Safe;
};
