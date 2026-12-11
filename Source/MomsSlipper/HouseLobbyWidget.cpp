#include "HouseLobbyWidget.h"
#include "AudioDevice.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HousePlayerState.h"
#include "Math/TransformCalculus2D.h"
#include "Misc/ConfigCacheIni.h"
#include "Rendering/DrawElementTypes.h"
#include "Rendering/SlateRenderTransform.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace HouseLobbyColors
{
    const FLinearColor DeepPlum(0.042f, 0.026f, 0.082f, 0.90f);
    const FLinearColor SubPlum(0.024f, 0.015f, 0.050f, 0.84f);
    const FLinearColor BorderSoft(0.34f, 0.25f, 0.52f, 0.88f);
    const FLinearColor BorderSubtle(0.22f, 0.16f, 0.36f, 0.80f);

    const FLinearColor Cream(1.0f, 0.960f, 0.870f, 1.0f);
    const FLinearColor MutedLavender(0.80f, 0.76f, 0.90f, 1.0f);
    const FLinearColor DimText(0.56f, 0.52f, 0.68f, 1.0f);

    const FLinearColor Gold(1.0f, 0.79f, 0.33f, 1.0f);
    const FLinearColor GoldHover(1.0f, 0.86f, 0.49f, 1.0f);
    const FLinearColor GoldPressed(0.89f, 0.66f, 0.21f, 1.0f);
    const FLinearColor GoldDisabled(0.32f, 0.27f, 0.18f, 0.65f);
    const FLinearColor InkOnGold(0.08f, 0.05f, 0.14f, 1.0f);

    const FLinearColor Mint(0.44f, 0.91f, 0.75f, 1.0f);
    const FLinearColor MintBgNormal(0.07f, 0.18f, 0.18f, 0.88f);
    const FLinearColor MintBgHover(0.10f, 0.26f, 0.25f, 0.96f);
    const FLinearColor MintBgPressed(0.05f, 0.13f, 0.13f, 0.96f);
    const FLinearColor MintBorder(0.36f, 0.82f, 0.66f, 0.78f);

    const FLinearColor Rose(1.0f, 0.47f, 0.54f, 1.0f);

    const FLinearColor SecondaryNormal(0.095f, 0.068f, 0.168f, 0.86f);
    const FLinearColor SecondaryHover(0.155f, 0.112f, 0.265f, 0.96f);
    const FLinearColor SecondaryPressed(0.070f, 0.048f, 0.125f, 0.96f);
    const FLinearColor SecondaryDisabled(0.06f, 0.045f, 0.10f, 0.58f);

    const FLinearColor SubtleNormal(0.065f, 0.045f, 0.118f, 0.74f);
    const FLinearColor SubtleHover(0.125f, 0.088f, 0.215f, 0.92f);
    const FLinearColor SubtlePressed(0.050f, 0.035f, 0.092f, 0.92f);

    const FLinearColor RowNormal(0.070f, 0.048f, 0.126f, 0.84f);
    const FLinearColor RowHover(0.125f, 0.088f, 0.215f, 0.96f);
    const FLinearColor RowSelected(0.168f, 0.120f, 0.270f, 0.98f);
}

namespace
{
    const TCHAR* AudioConfigSection = TEXT("/Script/MomsSlipper.AudioSettings");

    TSharedPtr<SWidget> FindFirstFocusable(const TSharedRef<SWidget>& Widget)
    {
        if (!Widget->GetVisibility().IsVisible() || !Widget->IsEnabled())
        {
            return nullptr;
        }
        if (Widget->SupportsKeyboardFocus() && Widget->GetType() != FName(TEXT("SEditableTextBox")))
        {
            return Widget;
        }
        FChildren* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
        {
            if (TSharedPtr<SWidget> Match = FindFirstFocusable(Children->GetChildAt(Index)))
            {
                return Match;
            }
        }
        return nullptr;
    }

    float EaseOutCubic(float T)
    {
        const float Clamped = FMath::Clamp(T, 0.f, 1.f);
        const float Inv = 1.f - Clamped;
        return 1.f - Inv * Inv * Inv;
    }

    FString WindowModeToLabel(EWindowMode::Type Mode)
    {
        switch (Mode)
        {
        case EWindowMode::Fullscreen:
            return TEXT("FULLSCREEN");
        case EWindowMode::WindowedFullscreen:
            return TEXT("BORDERLESS");
        default:
            return TEXT("WINDOWED");
        }
    }

    FString QualityLevelToLabel(int32 Level)
    {
        switch (Level)
        {
        case 0:
            return TEXT("LOW");
        case 1:
            return TEXT("MEDIUM");
        case 2:
            return TEXT("HIGH");
        case 3:
            return TEXT("EPIC");
        default:
            return TEXT("CUSTOM");
        }
    }

    FString FrameRateToLabel(float Limit)
    {
        if (Limit <= 0.f)
        {
            return TEXT("UNLIMITED");
        }
        return FString::Printf(TEXT("%d FPS"), FMath::RoundToInt(Limit));
    }
}

class SHouseCenteredBackdrop : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseCenteredBackdrop) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        TimeSeconds = 0.0;
        GlowBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor::White, 64.f);
    }

    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(1280.f, 720.f);
    }

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
    {
        TimeSeconds += InDeltaTime;
    }

    virtual int32 OnPaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override
    {
        const FVector2f Size = AllottedGeometry.GetLocalSize();

        // Soft, airy edge vignette so the live 3D house remains bright and inviting behind the centered UI.
        TArray<FSlateGradientStop> HorizontalStops;
        HorizontalStops.Emplace(FVector2f(0.0f, 0.0f), FLinearColor(0.018f, 0.011f, 0.040f, 0.62f));
        HorizontalStops.Emplace(FVector2f(Size.X * 0.25f, 0.0f), FLinearColor(0.024f, 0.015f, 0.052f, 0.22f));
        HorizontalStops.Emplace(FVector2f(Size.X * 0.50f, 0.0f), FLinearColor(0.026f, 0.016f, 0.056f, 0.26f));
        HorizontalStops.Emplace(FVector2f(Size.X * 0.75f, 0.0f), FLinearColor(0.024f, 0.015f, 0.052f, 0.22f));
        HorizontalStops.Emplace(FVector2f(Size.X, 0.0f), FLinearColor(0.018f, 0.011f, 0.040f, 0.62f));
        FSlateDrawElement::MakeGradient(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            MoveTemp(HorizontalStops),
            Orient_Vertical,
            ESlateDrawEffect::None);

        TArray<FSlateGradientStop> VerticalStops;
        VerticalStops.Emplace(FVector2f(0.0f, 0.0f), FLinearColor(0.014f, 0.009f, 0.032f, 0.48f));
        VerticalStops.Emplace(FVector2f(0.0f, Size.Y * 0.26f), FLinearColor(0.014f, 0.009f, 0.032f, 0.0f));
        VerticalStops.Emplace(FVector2f(0.0f, Size.Y * 0.74f), FLinearColor(0.014f, 0.009f, 0.032f, 0.0f));
        VerticalStops.Emplace(FVector2f(0.0f, Size.Y), FLinearColor(0.014f, 0.009f, 0.032f, 0.56f));
        FSlateDrawElement::MakeGradient(
            OutDrawElements,
            LayerId + 1,
            AllottedGeometry.ToPaintGeometry(),
            MoveTemp(VerticalStops),
            Orient_Horizontal,
            ESlateDrawEffect::None);

        // Gentle warm ambient bokeh orbs drifting slowly in the background.
        struct FMote { float BaseX; float BaseY; float Radius; float Speed; float Phase; FLinearColor Color; };
        const FMote Motes[] =
        {
            { 0.14f, 0.24f, 46.f, 0.42f, 0.2f, FLinearColor(1.0f, 0.79f, 0.33f, 0.07f) },
            { 0.19f, 0.74f, 64.f, 0.34f, 1.5f, FLinearColor(1.0f, 0.47f, 0.54f, 0.06f) },
            { 0.09f, 0.50f, 26.f, 0.58f, 2.8f, FLinearColor(0.44f, 0.91f, 0.75f, 0.09f) },
            { 0.86f, 0.26f, 56.f, 0.38f, 0.9f, FLinearColor(0.44f, 0.91f, 0.75f, 0.07f) },
            { 0.82f, 0.72f, 40.f, 0.50f, 3.4f, FLinearColor(1.0f, 0.79f, 0.33f, 0.08f) },
            { 0.91f, 0.48f, 22.f, 0.62f, 4.2f, FLinearColor(1.0f, 0.47f, 0.54f, 0.09f) },
            { 0.33f, 0.18f, 18.f, 0.70f, 2.1f, FLinearColor(1.0f, 0.95f, 0.84f, 0.07f) },
            { 0.68f, 0.82f, 20.f, 0.64f, 5.0f, FLinearColor(1.0f, 0.95f, 0.84f, 0.07f) }
        };

        const float T = static_cast<float>(TimeSeconds);
        for (const FMote& M : Motes)
        {
            const float DriftX = FMath::Sin(T * M.Speed + M.Phase) * 20.f;
            const float DriftY = FMath::Cos(T * M.Speed * 0.75f + M.Phase) * 24.f;
            const float Pulse = 0.75f + 0.25f * FMath::Sin(T * (M.Speed * 1.6f) + M.Phase);
            const FVector2f BoxSize(M.Radius, M.Radius);
            const FVector2f Pos(Size.X * M.BaseX + DriftX - M.Radius * 0.5f, Size.Y * M.BaseY + DriftY - M.Radius * 0.5f);

            FLinearColor MoteColor = M.Color;
            MoteColor.A *= Pulse;

            FSlateDrawElement::MakeBox(
                OutDrawElements,
                LayerId + 2,
                AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)),
                GlowBrush.Get(),
                ESlateDrawEffect::None,
                MoteColor);
        }

        return LayerId + 3;
    }

private:
    double TimeSeconds = 0.0;
    TSharedPtr<FSlateBrush> GlowBrush;
};

class SAccentGradientBar : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SAccentGradientBar) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&) {}

    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(100.f, 3.f);
    }

    virtual int32 OnPaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override
    {
        using namespace HouseLobbyColors;
        const FVector2f Size = AllottedGeometry.GetLocalSize();
        TArray<FSlateGradientStop> Stops;
        Stops.Emplace(FVector2f(0.0f, 0.0f), Rose);
        Stops.Emplace(FVector2f(Size.X * 0.5f, 0.0f), Gold);
        Stops.Emplace(FVector2f(Size.X, 0.0f), Mint);
        FSlateDrawElement::MakeGradient(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            MoveTemp(Stops),
            Orient_Vertical,
            ESlateDrawEffect::None,
            FVector4f(2.f, 2.f, 0.f, 0.f));
        return LayerId + 1;
    }
};

class SAnimatedMenuButton : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SAnimatedMenuButton)
        : _ButtonStyle(nullptr)
        , _GlowColor(FLinearColor(1.f, 0.79f, 0.33f, 0.4f))
        , _bPrimaryPulse(false)
        , _bEnabled(true)
    {}
        SLATE_ARGUMENT(const FButtonStyle*, ButtonStyle)
        SLATE_ARGUMENT(FLinearColor, GlowColor)
        SLATE_ARGUMENT(bool, bPrimaryPulse)
        SLATE_ATTRIBUTE(bool, bEnabled)
        SLATE_EVENT(FOnClicked, OnClicked)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        GlowColor = InArgs._GlowColor;
        bPrimaryPulse = InArgs._bPrimaryPulse;
        GlowBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor::White, 16.f);

        SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

        ChildSlot
        [
            SNew(SOverlay)
            + SOverlay::Slot()
            .Padding(FMargin(-3.f, -2.f))
            [
                SNew(SImage)
                .Image(GlowBrush.Get())
                .Visibility(EVisibility::HitTestInvisible)
                .ColorAndOpacity_Lambda([this]()
                {
                    const bool bCanInteract = ButtonWidget.IsValid() && ButtonWidget->IsEnabled();
                    if (!bCanInteract)
                    {
                        return FLinearColor::Transparent;
                    }
                    const float IdlePulse = bPrimaryPulse ? (0.10f + 0.07f * FMath::Sin(TimeSeconds * 2.6f)) : 0.0f;
                    const float FocusAlpha = ButtonWidget->HasAnyUserFocus().IsSet() ? 0.62f : 0.f;
                    const float Alpha = FMath::Clamp(IdlePulse + FocusAlpha + HoverAlpha * 0.28f - PressAlpha * 0.10f, 0.f, 0.82f);
                    return FLinearColor(GlowColor.R, GlowColor.G, GlowColor.B, Alpha);
                })
            ]
            + SOverlay::Slot()
            [
                SAssignNew(ButtonWidget, SButton)
                .ButtonStyle(InArgs._ButtonStyle)
                .IsEnabled(InArgs._bEnabled)
                .OnClicked(InArgs._OnClicked)
                [
                    InArgs._Content.Widget
                ]
            ]
        ];
    }

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
    {
        SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
        TimeSeconds += InDeltaTime;

        const bool bEnabled = ButtonWidget.IsValid() && ButtonWidget->IsEnabled();
        const float TargetHover = (bEnabled && ButtonWidget->IsHovered()) ? 1.f : 0.f;
        const float TargetPress = (bEnabled && ButtonWidget->IsPressed()) ? 1.f : 0.f;

        HoverAlpha = FMath::FInterpTo(HoverAlpha, TargetHover, InDeltaTime, 14.f);
        PressAlpha = FMath::FInterpTo(PressAlpha, TargetPress, InDeltaTime, 22.f);

    }

private:
    TSharedPtr<SButton> ButtonWidget;
    TSharedPtr<FSlateBrush> GlowBrush;
    FLinearColor GlowColor = FLinearColor::White;
    bool bPrimaryPulse = false;
    float HoverAlpha = 0.f;
    float PressAlpha = 0.f;
    float TimeSeconds = 0.f;
};

class SAnimatedEntrance : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SAnimatedEntrance)
        : _Alpha(1.f)
    {}
        SLATE_ATTRIBUTE(float, Alpha)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        AlphaAttr = InArgs._Alpha;

        ChildSlot
        [
            InArgs._Content.Widget
        ];

        ApplyAnim();
    }

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
    {
        SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
        ApplyAnim();
    }

private:
    void ApplyAnim()
    {
        const float A = FMath::Clamp(AlphaAttr.Get(1.f), 0.f, 1.f);
        SetRenderOpacity(A);
    }

    TAttribute<float> AlphaAttr;
};

void SHouseLobbyWidget::InitStyles()
{
    using namespace HouseLobbyColors;

    MainCardBrush = MakeShared<FSlateRoundedBoxBrush>(DeepPlum, 20.f, BorderSoft, 1.4f);
    SubPanelBrush = MakeShared<FSlateRoundedBoxBrush>(SubPlum, 12.f, BorderSubtle, 1.0f);

    GoldPillBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 0.79f, 0.33f, 0.16f), 10.f, FLinearColor(1.0f, 0.79f, 0.33f, 0.56f), 1.0f);
    MintPillBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(0.44f, 0.91f, 0.75f, 0.15f), 10.f, FLinearColor(0.44f, 0.91f, 0.75f, 0.52f), 1.0f);
    RosePillBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 0.47f, 0.54f, 0.16f), 10.f, FLinearColor(1.0f, 0.47f, 0.54f, 0.52f), 1.0f);
    DarkPillBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(0.042f, 0.028f, 0.084f, 0.82f), 14.f, BorderSubtle, 1.0f);
    KeyCapBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 1.0f, 1.0f, 0.14f), 6.f, FLinearColor(1.0f, 1.0f, 1.0f, 0.24f), 1.0f);
    StatusDotBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor::White, 4.f);
    CalloutBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 0.47f, 0.54f, 0.12f), 10.f, FLinearColor(1.0f, 0.47f, 0.54f, 0.42f), 1.0f);
    ScoreBoxBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(0.082f, 0.056f, 0.150f, 0.90f), 12.f, BorderSubtle, 1.0f);

    EmblemHaloBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 0.79f, 0.33f, 0.16f), 36.f, FLinearColor(1.0f, 0.79f, 0.33f, 0.45f), 1.5f);
    SlipperSoleBrush = MakeShared<FSlateRoundedBoxBrush>(Rose, 13.f, Cream, 1.5f);
    SlipperStrapBrush = MakeShared<FSlateRoundedBoxBrush>(Gold, 8.f, FLinearColor(1.0f, 0.94f, 0.76f, 0.9f), 1.0f);
    SlipperHighlightBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 0.95f, 0.85f, 0.38f), 4.f);
    SpeedStreakBrush = MakeShared<FSlateRoundedBoxBrush>(FLinearColor(1.0f, 0.79f, 0.33f, 0.82f), 2.f);

    GoldButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(Gold, 14.f, FLinearColor(1.0f, 0.93f, 0.74f, 0.70f), 1.2f))
        .SetHovered(FSlateRoundedBoxBrush(GoldHover, 14.f, FLinearColor(1.0f, 0.97f, 0.85f, 0.95f), 1.6f))
        .SetPressed(FSlateRoundedBoxBrush(GoldPressed, 14.f, FLinearColor(1.0f, 0.85f, 0.50f, 0.70f), 1.2f))
        .SetDisabled(FSlateRoundedBoxBrush(GoldDisabled, 14.f, FLinearColor(0.45f, 0.38f, 0.25f, 0.30f), 1.0f))
        .SetNormalPadding(FMargin(18.f, 15.f))
        .SetPressedPadding(FMargin(18.f, 16.f, 18.f, 14.f));

    MintButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(MintBgNormal, 14.f, MintBorder, 1.3f))
        .SetHovered(FSlateRoundedBoxBrush(MintBgHover, 14.f, Mint, 1.7f))
        .SetPressed(FSlateRoundedBoxBrush(MintBgPressed, 14.f, MintBorder, 1.3f))
        .SetDisabled(FSlateRoundedBoxBrush(SecondaryDisabled, 14.f, BorderSubtle, 1.0f))
        .SetNormalPadding(FMargin(18.f, 14.f))
        .SetPressedPadding(FMargin(18.f, 15.f, 18.f, 13.f));

    SecondaryButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(SecondaryNormal, 14.f, BorderSoft, 1.2f))
        .SetHovered(FSlateRoundedBoxBrush(SecondaryHover, 14.f, FLinearColor(0.58f, 0.46f, 0.82f, 0.92f), 1.5f))
        .SetPressed(FSlateRoundedBoxBrush(SecondaryPressed, 14.f, BorderSoft, 1.2f))
        .SetDisabled(FSlateRoundedBoxBrush(SecondaryDisabled, 14.f, BorderSubtle, 1.0f))
        .SetNormalPadding(FMargin(16.f, 13.f))
        .SetPressedPadding(FMargin(16.f, 14.f, 16.f, 12.f));

    SubtleButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(SubtleNormal, 14.f, BorderSubtle, 1.0f))
        .SetHovered(FSlateRoundedBoxBrush(SubtleHover, 14.f, BorderSoft, 1.3f))
        .SetPressed(FSlateRoundedBoxBrush(SubtlePressed, 14.f, BorderSubtle, 1.0f))
        .SetDisabled(FSlateRoundedBoxBrush(SecondaryDisabled, 14.f, BorderSubtle, 1.0f))
        .SetNormalPadding(FMargin(16.f, 12.f))
        .SetPressedPadding(FMargin(16.f, 13.f, 16.f, 11.f));

    TabActiveButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(1.0f, 0.79f, 0.33f, 0.20f), 10.f, Gold, 1.4f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.0f, 0.79f, 0.33f, 0.28f), 10.f, GoldHover, 1.5f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(1.0f, 0.79f, 0.33f, 0.16f), 10.f, GoldPressed, 1.4f))
        .SetNormalPadding(FMargin(12.f, 9.f))
        .SetPressedPadding(FMargin(12.f, 10.f, 12.f, 8.f));

    TabInactiveButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(SubtleNormal, 10.f, BorderSubtle, 1.0f))
        .SetHovered(FSlateRoundedBoxBrush(SubtleHover, 10.f, BorderSoft, 1.2f))
        .SetPressed(FSlateRoundedBoxBrush(SubtlePressed, 10.f, BorderSubtle, 1.0f))
        .SetNormalPadding(FMargin(12.f, 9.f))
        .SetPressedPadding(FMargin(12.f, 10.f, 12.f, 8.f));

    LobbyRowStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(RowNormal, 10.f, BorderSubtle, 1.0f))
        .SetHovered(FSlateRoundedBoxBrush(RowHover, 10.f, FLinearColor(0.50f, 0.40f, 0.74f, 0.85f), 1.2f))
        .SetPressed(FSlateRoundedBoxBrush(RowSelected, 10.f, Gold, 1.5f))
        .SetNormalPadding(FMargin(14.f, 10.f))
        .SetPressedPadding(FMargin(14.f, 11.f, 14.f, 9.f));

    LobbyRowSelectedStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(RowSelected, 10.f, Gold, 1.5f))
        .SetHovered(FSlateRoundedBoxBrush(RowSelected, 10.f, GoldHover, 1.8f))
        .SetPressed(FSlateRoundedBoxBrush(RowSelected, 10.f, GoldPressed, 1.5f))
        .SetNormalPadding(FMargin(14.f, 10.f))
        .SetPressedPadding(FMargin(14.f, 11.f, 14.f, 9.f));

    RoleAssignButtonStyle = FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(FLinearColor(1.0f, 0.79f, 0.33f, 0.14f), 8.f, FLinearColor(1.0f, 0.79f, 0.33f, 0.52f), 1.0f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.0f, 0.79f, 0.33f, 0.28f), 8.f, GoldHover, 1.3f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(1.0f, 0.79f, 0.33f, 0.10f), 8.f, GoldPressed, 1.0f))
        .SetNormalPadding(FMargin(10.f, 4.f))
        .SetPressedPadding(FMargin(10.f, 5.f, 10.f, 3.f));
}

void SHouseLobbyWidget::LoadSavedSettings()
{
    if (GConfig)
    {
        float SavedVol = 1.0f;
        if (GConfig->GetFloat(AudioConfigSection, TEXT("MasterVolume"), SavedVol, GGameUserSettingsIni))
        {
            MasterVolume = FMath::Clamp(SavedVol, 0.f, 1.f);
        }
        bool SavedMute = false;
        if (GConfig->GetBool(AudioConfigSection, TEXT("bAudioMuted"), SavedMute, GGameUserSettingsIni))
        {
            bAudioMuted = SavedMute;
        }
    }
    ApplyAudioSettings();

    if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        PendingWindowMode = Settings->GetFullscreenMode();
        const int32 Scalability = Settings->GetOverallScalabilityLevel();
        PendingQualityLevel = Scalability;
        bPendingVSync = Settings->IsVSyncEnabled();
        PendingFrameRateLimit = Settings->GetFrameRateLimit();
    }
}

void SHouseLobbyWidget::ApplyAudioSettings()
{
    const float EffectiveVolume = bAudioMuted ? 0.f : FMath::Clamp(MasterVolume, 0.f, 1.f);
    if (const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr)
    {
        if (FAudioDeviceHandle AudioDevice = World->GetAudioDevice())
        {
            AudioDevice->SetTransientPrimaryVolume(EffectiveVolume);
        }
    }

    if (GConfig)
    {
        GConfig->SetFloat(AudioConfigSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
        GConfig->SetBool(AudioConfigSection, TEXT("bAudioMuted"), bAudioMuted, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}

void SHouseLobbyWidget::ApplyVideoSettings()
{
    if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        Settings->SetFullscreenMode(PendingWindowMode);
        if (PendingQualityLevel != INDEX_NONE)
        {
            Settings->SetOverallScalabilityLevel(PendingQualityLevel);
        }
        Settings->SetVSyncEnabled(bPendingVSync);
        Settings->SetFrameRateLimit(PendingFrameRateLimit);
        Settings->ApplySettings(false);
        Settings->SaveSettings();
        OptionsFeedback = TEXT("Video settings applied and saved.");
    }
}

void SHouseLobbyWidget::SetSubView(EHomeSubView NewView)
{
    if (ActiveSubView != NewView)
    {
        ActiveSubView = NewView;
        SubViewElapsed = 0.f;
        OptionsFeedback.Reset();
        RestoredListFocus.Reset();
        bFocusActiveView = true;
    }
}

void SHouseLobbyWidget::SetOptionsTab(EOptionsTab NewTab)
{
    if (ActiveOptionsTab != NewTab)
    {
        ActiveOptionsTab = NewTab;
        OptionsFeedback.Reset();
        if (OwnerHUD.IsValid())
        {
            OwnerHUD->PlayUiTab();
        }
    }
}

float SHouseLobbyWidget::GetStaggerAlpha(float Elapsed, float Delay, float Duration) const
{
    return EaseOutCubic((Elapsed - Delay) / FMath::Max(0.01f, Duration));
}

void SHouseLobbyWidget::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    InitStyles();
    LoadSavedSettings();

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SHouseCenteredBackdrop)
            .Visibility(EVisibility::HitTestInvisible)
        ]
        // Minimal Top Utility Bar
        + SOverlay::Slot()
        .VAlign(VAlign_Top)
        .Padding(FMargin(28.f, 22.f))
        [
            SNew(SBox)
            .Visibility(EVisibility::HitTestInvisible)
            [
                BuildTopBar()
            ]
        ]
        // Dead-Center Hero & Menu Stack
        + SOverlay::Slot()
        .Padding(FMargin(24.f, 58.f, 24.f, 20.f))
        [
            SNew(SScaleBox)
            .Stretch(EStretch::ScaleToFit)
            .StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            .Clipping(EWidgetClipping::ClipToBounds)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                .Padding(0.f, 0.f, 0.f, 26.f)
                [
                    BuildHeroHeader()
                ]
                // Standalone: Main Centered Menu (4 animated buttons)
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                [
                    SNew(SBox)
                    .WidthOverride(330.f)
                    .Visibility_Lambda([this]()
                    {
                        return (IsStandaloneTitle() && ActiveSubView == EHomeSubView::MainMenu)
                            ? EVisibility::Visible
                            : EVisibility::Collapsed;
                    })
                    [
                        BuildStandaloneMainView()
                    ]
                ]
                // Standalone: Join Lobby / Browser Sub-View
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                [
                    SNew(SBox)
                    .WidthOverride(500.f)
                    .Visibility_Lambda([this]()
                    {
                        return (IsStandaloneTitle() && ActiveSubView == EHomeSubView::Browser)
                            ? EVisibility::Visible
                            : EVisibility::Collapsed;
                    })
                    [
                        BuildBrowserView()
                    ]
                ]
                // Standalone: Options Sub-View (Sound, Video, Controls)
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                [
                    SNew(SBox)
                    .WidthOverride(540.f)
                    .Visibility_Lambda([this]()
                    {
                        return (IsStandaloneTitle() && ActiveSubView == EHomeSubView::Options)
                            ? EVisibility::Visible
                            : EVisibility::Collapsed;
                    })
                    [
                        BuildOptionsView()
                    ]
                ]
                // Connected Lobby View
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                [
                    SNew(SBox)
                    .WidthOverride(520.f)
                    .Visibility_Lambda([this]()
                    {
                        return IsStandaloneTitle() ? EVisibility::Collapsed : EVisibility::Visible;
                    })
                    [
                        BuildConnectedPanel()
                    ]
                ]
            ]
        ]
    ];

    RefreshDynamicLists();
}

void SHouseLobbyWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

    const bool bVisible = GetVisibility() != EVisibility::Collapsed;
    if (bVisible && !bWasVisible)
    {
        IntroElapsed = 0.f;
        SubViewElapsed = 0.f;
        ActiveSubView = EHomeSubView::MainMenu;
        bFocusActiveView = true;
    }
    bWasVisible = bVisible;

    if (!bVisible)
    {
        return;
    }

    const float ClampedDelta = FMath::Min(InDeltaTime, 0.05f);
    AnimTime += ClampedDelta;
    IntroElapsed += ClampedDelta;
    SubViewElapsed += ClampedDelta;

    const bool bStandalone = IsStandaloneTitle();
    if (bStandalone != bWasStandalone)
    {
        bWasStandalone = bStandalone;
        IntroElapsed = 0.f;
        SubViewElapsed = 0.f;
        bFocusActiveView = true;
        if (bStandalone)
        {
            ActiveSubView = EHomeSubView::MainMenu;
        }
    }

    // If the user triggered F2 (Find Lobbies) via keyboard shortcut while on MainMenu, open Join Lobby view.
    if (bStandalone)
    {
        if (const UHouseGameInstance* Instance = GetHouseGameInstance())
        {
            const bool bBusy = Instance->IsLobbyBusy();
            const int32 LobbyCount = Instance->GetLobbyNames().Num();
            const FString Status = Instance->GetLobbyStatus();
            if (ActiveSubView == EHomeSubView::MainMenu &&
                ((bBusy && !bWasLobbyBusy && Status.Contains(TEXT("Searching"))) ||
                 (LobbyCount > 0 && LobbyCount != LastLobbyCount)))
            {
                SetSubView(EHomeSubView::Browser);
            }
            bWasLobbyBusy = bBusy;
            LastLobbyCount = LobbyCount;
        }
    }

    RefreshDynamicLists();
    if (bFocusActiveView)
    {
        FocusActiveView();
    }
}

void SHouseLobbyWidget::FocusActiveView()
{
    AHouseController* Player = GetLocalController();
    ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
    const TSharedPtr<FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
    if (User)
    {
        TSharedPtr<SWidget> Target = RestoredListFocus.Pin();
        if (!Target)
        {
            Target = FindFirstFocusable(ChildSlot.GetWidget());
        }
        bFocusActiveView = !User->SetFocus(Target ? Target.ToSharedRef() : AsShared(), EFocusCause::Navigation);
        if (!bFocusActiveView)
        {
            RestoredListFocus.Reset();
        }
    }
}

FReply SHouseLobbyWidget::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
    const FKey Key = KeyEvent.GetKey();
    if (IsStandaloneTitle() && ActiveSubView != EHomeSubView::MainMenu &&
        (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right))
    {
        return HandleBackToMainClicked();
    }
    return SCompoundWidget::OnPreviewKeyDown(MyGeometry, KeyEvent);
}

FReply SHouseLobbyWidget::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    return FReply::Handled();
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildTopBar()
{
    using namespace HouseLobbyColors;

    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            BuildStatusBadge()
        ]
        + SHorizontalBox::Slot()
        .FillWidth(1.f)
        [
            SNew(SSpacer)
        ]
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SNew(SBorder)
            .BorderImage(DarkPillBrush.Get())
            .Padding(FMargin(14.f, 7.f))
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("1 ANGRY MOM  VS  7 PANICKING KIDS  \u2022  v0.2")))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                .ColorAndOpacity(MutedLavender)
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildStatusBadge()
{
    using namespace HouseLobbyColors;

    return SNew(SBorder)
        .BorderImage(DarkPillBrush.Get())
        .Padding(FMargin(13.f, 7.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            .Padding(0.f, 0.f, 8.f, 0.f)
            [
                SNew(SBox)
                .WidthOverride(8.f)
                .HeightOverride(8.f)
                [
                    SNew(SImage)
                    .Image(StatusDotBrush.Get())
                    .ColorAndOpacity_Lambda([this]()
                    {
                        FLinearColor Base = Rose;
                        const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
                        if (World && World->IsPlayInEditor())
                        {
                            Base = MutedLavender;
                        }
                        else if (UHouseGameInstance* Instance = GetHouseGameInstance())
                        {
                            if (Instance->IsLanPlay())
                            {
                                Base = Gold;
                            }
                            else if (Instance->IsOnlineServiceReady())
                            {
                                Base = Mint;
                            }
                        }
                        const float Pulse = 0.65f + 0.35f * FMath::Sin(static_cast<float>(AnimTime) * 3.2f);
                        return FLinearColor(Base.R, Base.G, Base.B, Pulse);
                    })
                ]
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text_Lambda([this]()
                {
                    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
                    if (World && World->IsPlayInEditor())
                    {
                        return FText::FromString(TEXT("EDITOR PLAY"));
                    }
                    UHouseGameInstance* Instance = GetHouseGameInstance();
                    if (Instance && Instance->IsLanPlay())
                    {
                        return FText::FromString(TEXT("LAN MODE"));
                    }
                    if (Instance && Instance->IsOnlineServiceReady())
                    {
                        return FText::FromString(TEXT("STEAM READY"));
                    }
                    return FText::FromString(TEXT("STEAM OFFLINE"));
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                .ColorAndOpacity(Cream)
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildSlipperEmblem()
{
    return SNew(SBox)
        .WidthOverride(104.f)
        .HeightOverride(66.f)
        [
            SNew(SOverlay)
            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SBox)
                .WidthOverride(64.f)
                .HeightOverride(64.f)
                .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                .RenderTransform_Lambda([this]()
                {
                    const float Pulse = 1.0f + 0.08f * FMath::Sin(static_cast<float>(AnimTime) * 2.4f);
                    return FSlateRenderTransform(FScale2D(Pulse, Pulse));
                })
                [
                    SNew(SImage)
                    .Image(EmblemHaloBrush.Get())
                ]
            ]
            + SOverlay::Slot()
            .HAlign(HAlign_Left)
            .VAlign(VAlign_Center)
            .Padding(6.f, 0.f, 0.f, 0.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(6.f, 0.f, 0.f, 5.f)
                [
                    SNew(SBox).WidthOverride(18.f).HeightOverride(3.f)
                    .RenderTransform_Lambda([this]()
                    {
                        const float Shift = FMath::Sin(static_cast<float>(AnimTime) * 5.0f) * 3.f;
                        return FSlateRenderTransform(FVector2D(Shift, 0.f));
                    })
                    [
                        SNew(SImage).Image(SpeedStreakBrush.Get())
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 5.f)
                [
                    SNew(SBox).WidthOverride(24.f).HeightOverride(3.f)
                    .RenderTransform_Lambda([this]()
                    {
                        const float Shift = FMath::Sin(static_cast<float>(AnimTime) * 5.0f + 1.1f) * 4.f;
                        return FSlateRenderTransform(FVector2D(Shift, 0.f));
                    })
                    [
                        SNew(SImage).Image(SpeedStreakBrush.Get())
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(8.f, 0.f, 0.f, 0.f)
                [
                    SNew(SBox).WidthOverride(15.f).HeightOverride(3.f)
                    .RenderTransform_Lambda([this]()
                    {
                        const float Shift = FMath::Sin(static_cast<float>(AnimTime) * 5.0f + 2.2f) * 3.f;
                        return FSlateRenderTransform(FVector2D(Shift, 0.f));
                    })
                    [
                        SNew(SImage).Image(SpeedStreakBrush.Get())
                    ]
                ]
            ]
            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            .Padding(12.f, 0.f, 0.f, 0.f)
            [
                SNew(SBox)
                .WidthOverride(58.f)
                .HeightOverride(26.f)
                .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                .RenderTransform_Lambda([this]()
                {
                    const float T = static_cast<float>(AnimTime);
                    const float BobY = FMath::Sin(T * 4.2f) * 5.5f;
                    const float TiltDeg = -13.f + FMath::Cos(T * 3.6f) * 9.5f;
                    return FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(TiltDeg)), FVector2D(0.f, BobY));
                })
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()
                    [
                        SNew(SImage)
                        .Image(SlipperSoleBrush.Get())
                    ]
                    + SOverlay::Slot()
                    .HAlign(HAlign_Right)
                    .VAlign(VAlign_Center)
                    .Padding(0.f, 2.f, 11.f, 2.f)
                    [
                        SNew(SBox)
                        .WidthOverride(22.f)
                        .HeightOverride(22.f)
                        [
                            SNew(SImage)
                            .Image(SlipperStrapBrush.Get())
                        ]
                    ]
                    + SOverlay::Slot()
                    .HAlign(HAlign_Left)
                    .VAlign(VAlign_Top)
                    .Padding(9.f, 4.f, 0.f, 0.f)
                    [
                        SNew(SBox)
                        .WidthOverride(15.f)
                        .HeightOverride(4.f)
                        [
                            SNew(SImage)
                            .Image(SlipperHighlightBrush.Get())
                        ]
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildHeroHeader()
{
    using namespace HouseLobbyColors;

    return SNew(SAnimatedEntrance)
        .Alpha_Lambda([this]() { return GetStaggerAlpha(IntroElapsed, 0.0f, 0.45f); })
        [
            SNew(SVerticalBox)
            // Flashing meme hazard pill
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign(HAlign_Center)
            .Padding(0.f, 0.f, 0.f, 8.f)
            [
                SNew(SBorder)
                .BorderImage(RosePillBrush.Get())
                .Padding(FMargin(12.f, 4.f))
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .VAlign(VAlign_Center)
                    .Padding(0.f, 0.f, 7.f, 0.f)
                    [
                        SNew(SBox)
                        .WidthOverride(7.f)
                        .HeightOverride(7.f)
                        [
                            SNew(SImage)
                            .Image(StatusDotBrush.Get())
                            .ColorAndOpacity_Lambda([this]()
                            {
                                const float Blink = 0.35f + 0.65f * FMath::Abs(FMath::Sin(static_cast<float>(AnimTime) * 4.5f));
                                return FLinearColor(Rose.R, Rose.G, Rose.B, Blink);
                            })
                        ]
                    ]
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("ALERT: CAR IN DRIVEWAY")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                        .ColorAndOpacity(Rose)
                    ]
                ]
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign(HAlign_Center)
            .Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildSlipperEmblem()
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign(HAlign_Center)
            [
                SNew(SBox)
                .RenderTransformPivot(FVector2D(0.5f, 0.5f))
                .RenderTransform_Lambda([this]()
                {
                    const float BobY = FMath::Sin(static_cast<float>(AnimTime) * 1.8f) * 2.5f;
                    return FSlateRenderTransform(FVector2D(0.f, BobY));
                })
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("MOM'S ")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 50))
                        .ColorAndOpacity(Cream)
                        .ShadowOffset(FVector2D(0.f, 5.f))
                        .ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.72f))
                    ]
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("COMING HOME")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 50))
                        .ColorAndOpacity(Gold)
                        .ShadowOffset(FVector2D(0.f, 5.f))
                        .ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.72f))
                    ]
                ]
            ]
            // Rotating funny meme tagline ticker
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign(HAlign_Center)
            .Padding(0.f, 6.f, 0.f, 0.f)
            [
                SNew(STextBlock)
                .Text_Lambda([this]()
                {
                    static const TCHAR* Taglines[] = {
                        TEXT("DID YOU THAW THE CHICKEN?!"),
                        TEXT("THE GARAGE DOOR JUST OPENED \u2014 RUN!"),
                        TEXT("SHE JUST CALLED YOUR FULL GOVERNMENT NAME"),
                        TEXT("ACT NATURAL. NOBODY MOVE. DON'T SNEEZE."),
                        TEXT("WHO LEFT A CUP WITHOUT A COASTER?!"),
                        TEXT("PLAY DEAD. IT MIGHT ACTUALLY WORK.")
                    };
                    const int32 Index = static_cast<int32>(AnimTime / 4.2) % UE_ARRAY_COUNT(Taglines);
                    return FText::FromString(Taglines[Index]);
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity_Lambda([this]()
                {
                    const float SlotTime = FMath::Fmod(static_cast<float>(AnimTime), 4.2f);
                    const float FadeIn = FMath::Clamp(SlotTime / 0.35f, 0.f, 1.f);
                    const float FadeOut = FMath::Clamp((4.2f - SlotTime) / 0.35f, 0.f, 1.f);
                    return FLinearColor(MutedLavender.R, MutedLavender.G, MutedLavender.B, FMath::Min(FadeIn, FadeOut));
                })
                .ShadowOffset(FVector2D(0.f, 2.f))
                .ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.65f))
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildCenteredMenuButton(
    const FButtonStyle& Style,
    TAttribute<FText> Label,
    const FString& KeyBadge,
    const FLinearColor& TextColor,
    const FLinearColor& BadgeBg,
    const FLinearColor& BadgeFg,
    const FLinearColor& GlowColor,
    TAttribute<bool> bEnabled,
    bool bPrimaryPulse,
    float StaggerDelay,
    FOnClicked OnClicked)
{
    return SNew(SAnimatedEntrance)
        .Alpha_Lambda([this, StaggerDelay]() { return GetStaggerAlpha(SubViewElapsed, StaggerDelay, 0.36f); })
        [
            SNew(SAnimatedMenuButton)
            .ButtonStyle(&Style)
            .GlowColor(GlowColor)
            .bPrimaryPulse(bPrimaryPulse)
            .bEnabled(bEnabled)
            .OnClicked(OnClicked)
            [
                SNew(SOverlay)
                + SOverlay::Slot()
                .HAlign(HAlign_Center)
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(Label)
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
                    .ColorAndOpacity(TextColor)
                    .Justification(ETextJustify::Center)
                ]
                + SOverlay::Slot()
                .HAlign(HAlign_Right)
                .VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(KeyCapBrush.Get())
                    .BorderBackgroundColor(BadgeBg)
                    .Padding(FMargin(7.f, 2.f))
                    .Visibility(KeyBadge.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(KeyBadge))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                        .ColorAndOpacity(BadgeFg)
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildStandaloneMainView()
{
    using namespace HouseLobbyColors;

    return SNew(SVerticalBox)
        // 1. Host Lobby
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 12.f)
        [
            BuildCenteredMenuButton(
                GoldButtonStyle,
                TAttribute<FText>::CreateLambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return FText::FromString(Instance && Instance->IsLobbyBusy() ? TEXT("OPENING...") : TEXT("HOST LOBBY"));
                }),
                TEXT("F1"),
                InkOnGold,
                FLinearColor(0.08f, 0.05f, 0.14f, 0.22f),
                InkOnGold,
                Gold,
                TAttribute<bool>::CreateLambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return !Instance || !Instance->IsLobbyBusy();
                }),
                true,
                0.08f,
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleHostClicked))
        ]
        // 2. Join Lobby
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 12.f)
        [
            BuildCenteredMenuButton(
                MintButtonStyle,
                TAttribute<FText>::CreateLambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return FText::FromString(Instance && Instance->IsLobbyBusy() ? TEXT("SCANNING...") : TEXT("JOIN LOBBY"));
                }),
                TEXT("F2"),
                Mint,
                FLinearColor(0.44f, 0.91f, 0.75f, 0.18f),
                Mint,
                Mint,
                TAttribute<bool>::CreateLambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return !Instance || !Instance->IsLobbyBusy();
                }),
                false,
                0.15f,
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleFindClicked))
        ]
        // 3. Options
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 12.f)
        [
            BuildCenteredMenuButton(
                SecondaryButtonStyle,
                FText::FromString(TEXT("OPTIONS")),
                FString(),
                Cream,
                FLinearColor::Transparent,
                Cream,
                FLinearColor(0.62f, 0.50f, 0.90f, 1.f),
                true,
                false,
                0.22f,
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleOptionsClicked))
        ]
        // 4. Exit
        + SVerticalBox::Slot()
        .AutoHeight()
        [
            BuildCenteredMenuButton(
                SubtleButtonStyle,
                FText::FromString(TEXT("EXIT")),
                FString(),
                MutedLavender,
                FLinearColor::Transparent,
                MutedLavender,
                Rose,
                true,
                false,
                0.29f,
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleQuitClicked))
        ]
        // Subtle status toast only when active
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(0.f, 16.f, 0.f, 0.f)
        [
            SNew(SBorder)
            .BorderImage(DarkPillBrush.Get())
            .Padding(FMargin(16.f, 8.f))
            .Visibility_Lambda([this]()
            {
                const UHouseGameInstance* Instance = GetHouseGameInstance();
                return (Instance && !Instance->GetLobbyStatus().IsEmpty()) ? EVisibility::Visible : EVisibility::Collapsed;
            })
            [
                SNew(STextBlock)
                .Text_Lambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return FText::FromString(Instance ? Instance->GetLobbyStatus() : FString());
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                .ColorAndOpacity_Lambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    const FString Status = Instance ? Instance->GetLobbyStatus() : FString();
                    if (Status.Contains(TEXT("unavailable")) || Status.Contains(TEXT("failed")) || Status.Contains(TEXT("Could not")))
                    {
                        return Rose;
                    }
                    return Gold;
                })
                .Justification(ETextJustify::Center)
                .AutoWrapText(true)
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildJoinCodeRow()
{
    using namespace HouseLobbyColors;
    return SNew(SHorizontalBox)
        .Visibility_Lambda([this]()
        {
            const UHouseGameInstance* Instance = GetHouseGameInstance();
            return Instance && !Instance->IsLanPlay() ? EVisibility::Visible : EVisibility::Collapsed;
        })
        + SHorizontalBox::Slot()
        .FillWidth(1.f)
        .VAlign(VAlign_Center)
        .Padding(0.f, 0.f, 8.f, 0.f)
        [
            SAssignNew(JoinCodeInput, SEditableTextBox)
            .HintText(FText::FromString(TEXT("Paste a join code")))
            .SelectAllTextWhenFocused(true)
            .OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Commit)
            {
                if (Commit == ETextCommit::OnEnter)
                {
                    HandleJoinCodeClicked();
                }
            })
        ]
        + SHorizontalBox::Slot()
        .AutoWidth()
        [
            BuildCenteredMenuButton(SecondaryButtonStyle, FText::FromString(TEXT("JOIN BY CODE")),
                FString(), Cream, FLinearColor::Transparent, Cream, Mint,
                TAttribute<bool>::CreateLambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return Instance && !Instance->IsLobbyBusy() && JoinCodeInput.IsValid() && !JoinCodeInput->GetText().IsEmpty();
                }),
                false, 0.f, FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleJoinCodeClicked))
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildBrowserView()
{
    using namespace HouseLobbyColors;

    return SNew(SAnimatedEntrance)
        .Alpha_Lambda([this]() { return GetStaggerAlpha(SubViewElapsed, 0.0f, 0.30f); })
        [
            SNew(SBorder)
            .BorderImage(MainCardBrush.Get())
            .Padding(0.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SNew(SBox)
                    .HeightOverride(3.f)
                    [
                        SNew(SAccentGradientBar)
                    ]
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                .Padding(FMargin(22.f, 18.f, 22.f, 20.f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 6.f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        .VAlign(VAlign_Center)
                        [
                            SNew(STextBlock)
                            .Text(FText::FromString(TEXT("JOIN LOBBY")))
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
                            .ColorAndOpacity(Cream)
                        ]
                        + SHorizontalBox::Slot()
                        .AutoWidth()
                        .VAlign(VAlign_Center)
                        [
                            SNew(STextBlock)
                            .Text_Lambda([this]()
                            {
                                const UHouseGameInstance* Instance = GetHouseGameInstance();
                                if (Instance && Instance->IsLobbyBusy())
                                {
                                    const int32 Dots = (static_cast<int32>(AnimTime * 3.0) % 3) + 1;
                                    return FText::FromString(FString(TEXT("WORKING")) + FString::ChrN(Dots, TEXT('.')));
                                }
                                const int32 Count = Instance ? Instance->GetLobbyNames().Num() : 0;
                                return FText::FromString(FString::Printf(TEXT("%d FOUND"), Count));
                            })
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                            .ColorAndOpacity(Mint)
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 10.f)
                    [
                        SNew(STextBlock)
                        .Text_Lambda([this]()
                        {
                            const UHouseGameInstance* Instance = GetHouseGameInstance();
                            const FString Status = Instance ? Instance->GetLobbyStatus() : FString();
                            return FText::FromString(Status.IsEmpty()
                                ? TEXT("Select an open house to join, or refresh to scan again.")
                                : Status);
                        })
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                        .ColorAndOpacity_Lambda([this]()
                        {
                            const UHouseGameInstance* Instance = GetHouseGameInstance();
                            const FString Status = Instance ? Instance->GetLobbyStatus() : FString();
                            if (Status.Contains(TEXT("unavailable")) || Status.Contains(TEXT("failed")) || Status.Contains(TEXT("Could not")))
                            {
                                return Rose;
                            }
                            return Status.IsEmpty() ? DimText : Gold;
                        })
                        .AutoWrapText(true)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 8.f)
                    [
                        BuildJoinCodeRow()
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 12.f)
                    [
                        SNew(SBorder)
                        .BorderImage(SubPanelBrush.Get())
                        .Padding(FMargin(10.f, 10.f))
                        [
                            SNew(SBox)
                            .MinDesiredHeight(110.f)
                            .MaxDesiredHeight(180.f)
                            [
                                SNew(SScrollBox)
                                .ScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll)
                                + SScrollBox::Slot()
                                [
                                    SAssignNew(LobbyListBox, SVerticalBox)
                                ]
                            ]
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        .Padding(0.f, 0.f, 8.f, 0.f)
                        [
                            BuildCenteredMenuButton(
                                GoldButtonStyle,
                                FText::FromString(TEXT("JOIN")),
                                TEXT("J"),
                                InkOnGold,
                                FLinearColor(0.08f, 0.05f, 0.14f, 0.22f),
                                InkOnGold,
                                Gold,
                                TAttribute<bool>::CreateLambda([this]()
                                {
                                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                                    const AHouseController* Player = GetLocalController();
                                    return Instance && Player && !Instance->IsLobbyBusy() &&
                                        Instance->GetLobbyInfos().IsValidIndex(Player->SelectedLobby);
                                }),
                                false,
                                0.05f,
                                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleJoinSelectedClicked))
                        ]
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        .Padding(0.f, 0.f, 8.f, 0.f)
                        [
                            BuildCenteredMenuButton(
                                MintButtonStyle,
                                FText::FromString(TEXT("REFRESH")),
                                TEXT("F2"),
                                Mint,
                                FLinearColor(0.44f, 0.91f, 0.75f, 0.18f),
                                Mint,
                                Mint,
                                TAttribute<bool>::CreateLambda([this]()
                                {
                                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                                    return !Instance || !Instance->IsLobbyBusy();
                                }),
                                false,
                                0.10f,
                                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleRefreshBrowserClicked))
                        ]
                        + SHorizontalBox::Slot()
                        .AutoWidth()
                        [
                            SNew(SBox)
                            .WidthOverride(96.f)
                            [
                                BuildCenteredMenuButton(
                                    SubtleButtonStyle,
                                    FText::FromString(TEXT("BACK")),
                                    FString(),
                                    MutedLavender,
                                    FLinearColor::Transparent,
                                    MutedLavender,
                                    BorderSoft,
                                    true,
                                    false,
                                    0.15f,
                                    FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleBackToMainClicked))
                            ]
                        ]
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildOptionsTabButton(const FString& Label, EOptionsTab Tab)
{
    using namespace HouseLobbyColors;

    return SNew(SButton)
        .ButtonStyle(&TabInactiveButtonStyle)
        .ButtonColorAndOpacity_Lambda([this, Tab]()
        {
            return ActiveOptionsTab == Tab
                ? FLinearColor(1.0f, 0.79f, 0.33f, 0.85f)
                : FLinearColor::White;
        })
        .OnClicked_Lambda([this, Tab]()
        {
            SetOptionsTab(Tab);
            return FReply::Handled();
        })
        [
            SNew(SBox)
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            .Padding(FMargin(0.f, 2.f))
            [
                SNew(STextBlock)
                .Text(FText::FromString(Label))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity_Lambda([this, Tab]()
                {
                    return ActiveOptionsTab == Tab ? Gold : MutedLavender;
                })
                .Justification(ETextJustify::Center)
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildSettingCycleRow(
    const FString& Label,
    TAttribute<FText> ValueText,
    FOnClicked OnCycle)
{
    using namespace HouseLobbyColors;

    return SNew(SBorder)
        .BorderImage(DarkPillBrush.Get())
        .Padding(FMargin(14.f, 8.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(Label))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity(Cream)
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(SBox)
                .WidthOverride(148.f)
                [
                    SNew(SButton)
                    .ButtonStyle(&LobbyRowStyle)
                    .OnClicked(OnCycle)
                    [
                        SNew(SBox)
                        .HAlign(HAlign_Center)
                        .VAlign(VAlign_Center)
                        [
                            SNew(STextBlock)
                            .Text(ValueText)
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                            .ColorAndOpacity(Gold)
                            .Justification(ETextJustify::Center)
                        ]
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildControlBindingRow(const FString& KeyText, const FString& ActionText) const
{
    using namespace HouseLobbyColors;

    return SNew(SBorder)
        .BorderImage(DarkPillBrush.Get())
        .Padding(FMargin(12.f, 7.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            .Padding(0.f, 0.f, 12.f, 0.f)
            [
                SNew(SBox)
                .WidthOverride(92.f)
                [
                    SNew(SBorder)
                    .BorderImage(KeyCapBrush.Get())
                    .Padding(FMargin(8.f, 3.f))
                    .HAlign(HAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(KeyText))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                        .ColorAndOpacity(Gold)
                        .Justification(ETextJustify::Center)
                    ]
                ]
            ]
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(ActionText))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
                .ColorAndOpacity(Cream)
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildSoundOptionsTab()
{
    using namespace HouseLobbyColors;

    return SNew(SVerticalBox)
        // Master Volume Slider
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 10.f)
        [
            SNew(SBorder)
            .BorderImage(DarkPillBrush.Get())
            .Padding(FMargin(14.f, 11.f))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                .Padding(0.f, 0.f, 0.f, 8.f)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot()
                    .FillWidth(1.f)
                    .VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("MASTER VOLUME")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                        .ColorAndOpacity(Cream)
                    ]
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text_Lambda([this]()
                        {
                            if (bAudioMuted)
                            {
                                return FText::FromString(TEXT("MUTED"));
                            }
                            return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(MasterVolume * 100.f)));
                        })
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                        .ColorAndOpacity_Lambda([this]() { return bAudioMuted ? Rose : Gold; })
                    ]
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SNew(SSlider)
                    .Value_Lambda([this]() { return MasterVolume; })
                    .MinValue(0.f)
                    .MaxValue(1.f)
                    .StepSize(0.05f)
                    .SliderBarColor(BorderSoft)
                    .SliderHandleColor(Gold)
                    .OnValueChanged_Lambda([this](float NewValue)
                    {
                        MasterVolume = FMath::Clamp(NewValue, 0.f, 1.f);
                        if (MasterVolume > 0.f && bAudioMuted)
                        {
                            bAudioMuted = false;
                        }
                        ApplyAudioSettings();
                    })
                ]
            ]
        ]
        // Mute Toggle
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 10.f)
        [
            BuildSettingCycleRow(
                TEXT("AUDIO OUTPUT"),
                TAttribute<FText>::CreateLambda([this]()
                {
                    return FText::FromString(bAudioMuted ? TEXT("MUTED") : TEXT("ENABLED"));
                }),
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleToggleMuteClicked))
        ]
        // Voice Chat Info
        + SVerticalBox::Slot()
        .AutoHeight()
        [
            SNew(SBorder)
            .BorderImage(DarkPillBrush.Get())
            .Padding(FMargin(14.f, 10.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .FillWidth(1.f)
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("PROXIMITY VOICE CHAT")))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                    .ColorAndOpacity(Cream)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(MintPillBrush.Get())
                    .Padding(FMargin(10.f, 4.f))
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("PUSH-TO-TALK  [HOLD V]")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                        .ColorAndOpacity(Mint)
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildVideoOptionsTab()
{
    using namespace HouseLobbyColors;

    return SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 8.f)
        [
            BuildSettingCycleRow(
                TEXT("DISPLAY MODE"),
                TAttribute<FText>::CreateLambda([this]() { return FText::FromString(WindowModeToLabel(PendingWindowMode)); }),
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleCycleWindowMode))
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 8.f)
        [
            BuildSettingCycleRow(
                TEXT("GRAPHICS QUALITY"),
                TAttribute<FText>::CreateLambda([this]() { return FText::FromString(QualityLevelToLabel(PendingQualityLevel)); }),
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleCycleQuality))
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 8.f)
        [
            BuildSettingCycleRow(
                TEXT("V-SYNC"),
                TAttribute<FText>::CreateLambda([this]() { return FText::FromString(bPendingVSync ? TEXT("ON") : TEXT("OFF")); }),
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleToggleVSync))
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 12.f)
        [
            BuildSettingCycleRow(
                TEXT("FRAME RATE LIMIT"),
                TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FrameRateToLabel(PendingFrameRateLimit)); }),
                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleCycleFrameRate))
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        [
            SNew(SBox)
            .WidthOverride(220.f)
            [
                BuildCenteredMenuButton(
                    MintButtonStyle,
                    FText::FromString(TEXT("APPLY VIDEO")),
                    FString(),
                    Mint,
                    FLinearColor::Transparent,
                    Mint,
                    Mint,
                    true,
                    false,
                    0.05f,
                    FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleApplyVideoClicked))
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildControlsOptionsTab()
{
    return SNew(SBox)
        .MaxDesiredHeight(230.f)
        [
            SNew(SScrollBox)
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("WASD"), TEXT("Move around the house"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("MOUSE"), TEXT("Look around"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("SPACE"), TEXT("Jump / auto-mantle ledge"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("E"), TEXT("Enter or leave hiding spot"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("Q"), TEXT("YEET a prop (Kids, Panic Mode)"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("R"), TEXT("Faint / Play dead (Kids)"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("C"), TEXT("Panic dodge roll (Kids)"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("1 - 5"), TEXT("Meme emotes & fake-dead poses (Kids)"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("F / G / H"), TEXT("Suppress sneeze when dusty"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("LMB"), TEXT("Launch tactical slipper (Hunt)"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("HOLD V"), TEXT("Panic push-to-talk"))
            ]
            + SScrollBox::Slot().Padding(0.f, 0.f, 0.f, 6.f)
            [
                BuildControlBindingRow(TEXT("F1 / F2"), TEXT("Host / Find lobby"))
            ]
            + SScrollBox::Slot()
            [
                BuildControlBindingRow(TEXT("J / I / F4"), TEXT("Join / Invite / Leave lobby"))
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildOptionsView()
{
    using namespace HouseLobbyColors;

    return SNew(SAnimatedEntrance)
        .Alpha_Lambda([this]() { return GetStaggerAlpha(SubViewElapsed, 0.0f, 0.30f); })
        [
            SNew(SBorder)
            .BorderImage(MainCardBrush.Get())
            .Padding(0.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SNew(SBox)
                    .HeightOverride(3.f)
                    [
                        SNew(SAccentGradientBar)
                    ]
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                .Padding(FMargin(22.f, 18.f, 22.f, 20.f))
                [
                    SNew(SVerticalBox)
                    // Title
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Center)
                    .Padding(0.f, 0.f, 0.f, 14.f)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("OPTIONS")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
                        .ColorAndOpacity(Cream)
                    ]
                    // Category Tabs: Sound | Video | Controls
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 14.f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        .Padding(0.f, 0.f, 6.f, 0.f)
                        [
                            BuildOptionsTabButton(TEXT("SOUND"), EOptionsTab::Sound)
                        ]
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        .Padding(0.f, 0.f, 6.f, 0.f)
                        [
                            BuildOptionsTabButton(TEXT("VIDEO"), EOptionsTab::Video)
                        ]
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        [
                            BuildOptionsTabButton(TEXT("CONTROLS"), EOptionsTab::Controls)
                        ]
                    ]
                    // Active Tab Content Panel
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 14.f)
                    [
                        SNew(SBorder)
                        .BorderImage(SubPanelBrush.Get())
                        .Padding(FMargin(14.f, 14.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            [
                                SNew(SBox)
                                .Visibility_Lambda([this]() { return ActiveOptionsTab == EOptionsTab::Sound ? EVisibility::Visible : EVisibility::Collapsed; })
                                [
                                    BuildSoundOptionsTab()
                                ]
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            [
                                SNew(SBox)
                                .Visibility_Lambda([this]() { return ActiveOptionsTab == EOptionsTab::Video ? EVisibility::Visible : EVisibility::Collapsed; })
                                [
                                    BuildVideoOptionsTab()
                                ]
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            [
                                SNew(SBox)
                                .Visibility_Lambda([this]() { return ActiveOptionsTab == EOptionsTab::Controls ? EVisibility::Visible : EVisibility::Collapsed; })
                                [
                                    BuildControlsOptionsTab()
                                ]
                            ]
                        ]
                    ]
                    // Feedback line (e.g. "Video settings applied and saved.")
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Center)
                    .Padding(0.f, 0.f, 0.f, 12.f)
                    [
                        SNew(STextBlock)
                        .Visibility_Lambda([this]() { return OptionsFeedback.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
                        .Text_Lambda([this]() { return FText::FromString(OptionsFeedback); })
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                        .ColorAndOpacity(Mint)
                        .Justification(ETextJustify::Center)
                    ]
                    // Centered Back Button
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Center)
                    [
                        SNew(SBox)
                        .WidthOverride(190.f)
                        [
                            BuildCenteredMenuButton(
                                SecondaryButtonStyle,
                                FText::FromString(TEXT("BACK")),
                                FString(),
                                Cream,
                                FLinearColor::Transparent,
                                Cream,
                                Gold,
                                true,
                                false,
                                0.08f,
                                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleBackToMainClicked))
                        ]
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildLobbyPrivacyRow()
{
    using namespace HouseLobbyColors;
    return SNew(SVerticalBox)
        .Visibility_Lambda([this]()
        {
            const UHouseGameInstance* Instance = GetHouseGameInstance();
            return IsSteamHost() && Instance && !Instance->GetHostedLobbyCode().IsEmpty()
                ? EVisibility::Visible : EVisibility::Collapsed;
        })
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 5.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text_Lambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return FText::FromString(Instance && Instance->IsHostedLobbyPublic() ? TEXT("Visibility   Public") : TEXT("Visibility   Private"));
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                .ColorAndOpacity(Cream)
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            [
                BuildCenteredMenuButton(SecondaryButtonStyle, TAttribute<FText>::CreateLambda([this]()
                    {
                        const UHouseGameInstance* Instance = GetHouseGameInstance();
                        return FText::FromString(Instance && Instance->IsHostedLobbyPublic() ? TEXT("MAKE PRIVATE") : TEXT("MAKE PUBLIC"));
                    }),
                    FString(), Cream, FLinearColor::Transparent, Cream, Mint,
                    TAttribute<bool>::CreateLambda([this]()
                    {
                        const UHouseGameInstance* Instance = GetHouseGameInstance();
                        return Instance && !Instance->IsLobbyBusy();
                    }),
                    false, 0.f, FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleToggleLobbyVisibilityClicked))
            ]
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .FillWidth(1.f)
            .VAlign(VAlign_Center)
            .Padding(0.f, 0.f, 8.f, 0.f)
            [
                SNew(STextBlock)
                .Text_Lambda([this]()
                {
                    const UHouseGameInstance* Instance = GetHouseGameInstance();
                    return FText::FromString(Instance ? Instance->GetHostedLobbyCode() : FString());
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                .ColorAndOpacity(MutedLavender)
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            [
                BuildCenteredMenuButton(SubtleButtonStyle, TAttribute<FText>::CreateLambda([this]()
                    {
                        const UHouseGameInstance* Instance = GetHouseGameInstance();
                        const bool bCopied = Instance && !LastCopiedCode.IsEmpty() && LastCopiedCode == Instance->GetHostedLobbyCode();
                        return FText::FromString(bCopied ? TEXT("CODE COPIED") : TEXT("COPY JOIN CODE"));
                    }),
                    FString(), Mint, FLinearColor::Transparent, Cream, Mint, true,
                    false, 0.f, FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleCopyLobbyCodeClicked))
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildConnectedPanel()
{
    using namespace HouseLobbyColors;

    return SNew(SAnimatedEntrance)
        .Alpha_Lambda([this]() { return GetStaggerAlpha(IntroElapsed, 0.08f, 0.36f); })
        [
            SNew(SBorder)
            .BorderImage(MainCardBrush.Get())
            .Padding(0.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SNew(SBox)
                    .HeightOverride(3.f)
                    [
                        SNew(SAccentGradientBar)
                    ]
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                .Padding(FMargin(22.f, 18.f, 22.f, 20.f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 12.f)
                    [
                        SNew(SBorder)
                        .BorderImage(ScoreBoxBrush.Get())
                        .Padding(FMargin(14.f, 10.f))
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot()
                            .FillWidth(1.f)
                            .HAlign(HAlign_Center)
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text(FText::FromString(TEXT("MOM")))
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                                    .ColorAndOpacity(Gold)
                                ]
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]()
                                    {
                                        const AHouseGameState* State = GetHouseGameState();
                                        return FText::AsNumber(State ? State->Round.MomWins : 0);
                                    })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
                                    .ColorAndOpacity(Cream)
                                ]
                            ]
                            + SHorizontalBox::Slot()
                            .FillWidth(1.3f)
                            .HAlign(HAlign_Center)
                            .VAlign(VAlign_Center)
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]()
                                    {
                                        const AHouseGameState* State = GetHouseGameState();
                                        return State && State->Round.RoundNumber > 0
                                            ? FText::FromString(FString::Printf(TEXT("ROUND %d"), State->Round.RoundNumber))
                                            : FText::FromString(TEXT("LOBBY"));
                                    })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                                    .ColorAndOpacity(MutedLavender)
                                ]
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]()
                                    {
                                        const AHouseGameState* State = GetHouseGameState();
                                        const int32 Players = State ? State->PlayerArray.Num() : 1;
                                        return FText::FromString(FString::Printf(TEXT("%d / 8 PLAYERS"), Players));
                                    })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                                    .ColorAndOpacity(DimText)
                                ]
                            ]
                            + SHorizontalBox::Slot()
                            .FillWidth(1.f)
                            .HAlign(HAlign_Center)
                            [
                                SNew(SVerticalBox)
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text(FText::FromString(TEXT("THE KIDS")))
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                                    .ColorAndOpacity(Mint)
                                ]
                                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]()
                                    {
                                        const AHouseGameState* State = GetHouseGameState();
                                        return FText::AsNumber(State ? State->Round.KidsWins : 0);
                                    })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
                                    .ColorAndOpacity(Cream)
                                ]
                            ]
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 12.f)
                    [
                        SNew(SBorder)
                        .BorderImage(SubPanelBrush.Get())
                        .Padding(FMargin(12.f, 10.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .Padding(2.f, 0.f, 2.f, 8.f)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot()
                                .FillWidth(1.f)
                                .VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text(FText::FromString(TEXT("HOUSE ROSTER")))
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                                    .ColorAndOpacity(MutedLavender)
                                ]
                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]()
                                    {
                                        const AHouseGameState* State = GetHouseGameState();
                                        const int32 Players = State ? State->PlayerArray.Num() : 1;
                                        if (Players < 2)
                                        {
                                            return FText::FromString(TEXT("Invite a friend to swap roles"));
                                        }
                                        if (IsMomPlayer())
                                        {
                                            return FText::FromString(TEXT("Click GIVE MOM to pass the slipper"));
                                        }
                                        if (IsHostPlayer())
                                        {
                                            return FText::FromString(TEXT("Click MAKE MOM or BE MOM to assign"));
                                        }
                                        return FText::FromString(TEXT("Mom or Host can pass the Mom role"));
                                    })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                                    .ColorAndOpacity_Lambda([this]()
                                    {
                                        const AHouseGameState* State = GetHouseGameState();
                                        const int32 Players = State ? State->PlayerArray.Num() : 1;
                                        return (Players >= 2 && CanAssignMom()) ? Gold : DimText;
                                    })
                                ]
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            [
                                SNew(SBox)
                                .MinDesiredHeight(72.f)
                                .MaxDesiredHeight(176.f)
                                [
                                    SNew(SScrollBox)
                                    .ScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll)
                                    + SScrollBox::Slot()
                                    [
                                        SAssignNew(RosterListBox, SVerticalBox)
                                    ]
                                ]
                            ]
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 12.f)
                    [
                        SNew(SBorder)
                        .BorderImage(CalloutBrush.Get())
                        .Padding(FMargin(12.f, 8.f))
                        .Visibility_Lambda([this]()
                        {
                            const AHouseGameState* State = GetHouseGameState();
                            const UHouseGameInstance* Instance = GetHouseGameInstance();
                            const bool bHasResult = State && !State->Round.Result.IsEmpty();
                            const bool bHasStatus = IsSteamHost() && Instance && !Instance->GetLobbyStatus().IsEmpty();
                            return (bHasResult || bHasStatus) ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [
                            SNew(STextBlock)
                            .Text_Lambda([this]()
                            {
                                const AHouseGameState* State = GetHouseGameState();
                                if (State && !State->Round.Result.IsEmpty())
                                {
                                    return FText::FromString(State->Round.Result);
                                }
                                const UHouseGameInstance* Instance = GetHouseGameInstance();
                                return FText::FromString(Instance ? Instance->GetLobbyStatus() : FString());
                            })
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                            .ColorAndOpacity_Lambda([this]()
                            {
                                const AHouseGameState* State = GetHouseGameState();
                                if (State && !State->Round.Result.IsEmpty())
                                {
                                    return State->Round.Result.Contains(TEXT("is now Mom!")) ? Gold : Rose;
                                }
                                return Gold;
                            })
                            .Justification(ETextJustify::Center)
                            .AutoWrapText(true)
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 10.f)
                    [
                        SNew(SBox)
                        .Visibility_Lambda([this]() { return IsHostPlayer() ? EVisibility::Visible : EVisibility::Collapsed; })
                        [
                            BuildCenteredMenuButton(
                                GoldButtonStyle,
                                TAttribute<FText>::CreateLambda([this]()
                                {
                                    const AHouseGameState* State = GetHouseGameState();
                                    const int32 Players = State ? State->PlayerArray.Num() : 1;
                                    return FText::FromString(Players < 2 ? TEXT("WAITING FOR VICTIMS...") : TEXT("START THE CHAOS"));
                                }),
                                TEXT("ENTER"),
                                InkOnGold,
                                FLinearColor(0.08f, 0.05f, 0.14f, 0.22f),
                                InkOnGold,
                                Gold,
                                true,
                                true,
                                0.10f,
                                FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleStartRoundClicked))
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 10.f)
                    [
                        SNew(SBorder)
                        .BorderImage_Lambda([this]() { return IsMomPlayer() ? GoldPillBrush.Get() : MintPillBrush.Get(); })
                        .Padding(FMargin(14.f, 12.f))
                        .Visibility_Lambda([this]() { return IsHostPlayer() ? EVisibility::Collapsed : EVisibility::Visible; })
                        [
                            SNew(STextBlock)
                            .Text_Lambda([this]()
                            {
                                static const TCHAR* KidWaitLines[] = {
                                    TEXT("Hiding the evidence while Mom parks"),
                                    TEXT("Pretending to do homework"),
                                    TEXT("Defrosting the chicken at 1000% microwave")
                                };
                                static const TCHAR* MomWaitLines[] = {
                                    TEXT("You're Mom! Warming up the chancla"),
                                    TEXT("You're Mom! Waiting for the host to start"),
                                    TEXT("You're Mom! Checking if the chicken is thawed")
                                };
                                const bool bMom = IsMomPlayer();
                                const int32 Index = static_cast<int32>(AnimTime / 3.5) % 3;
                                const int32 Dots = (static_cast<int32>(AnimTime * 2.0) % 3) + 1;
                                const TCHAR* Line = bMom ? MomWaitLines[Index] : KidWaitLines[Index];
                                return FText::FromString(FString(Line) + FString::ChrN(Dots, TEXT('.')));
                            })
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
                            .ColorAndOpacity_Lambda([this]() { return IsMomPlayer() ? Gold : Mint; })
                            .Justification(ETextJustify::Center)
                        ]
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(0.f, 0.f, 0.f, 8.f)
                    [
                        BuildLobbyPrivacyRow()
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        .Padding(0.f, 0.f, 8.f, 0.f)
                        [
                            SNew(SBox)
                            .Visibility_Lambda([this]() { return IsSteamHost() ? EVisibility::Visible : EVisibility::Collapsed; })
                            [
                                BuildCenteredMenuButton(
                                    SecondaryButtonStyle,
                                    FText::FromString(TEXT("INVITE")),
                                    TEXT("I"),
                                    Cream,
                                    FLinearColor(1.f, 1.f, 1.f, 0.12f),
                                    Cream,
                                    Mint,
                                    true,
                                    false,
                                    0.16f,
                                    FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleInviteClicked))
                            ]
                        ]
                        + SHorizontalBox::Slot()
                        .FillWidth(1.f)
                        [
                            SNew(SBox)
                            .Visibility_Lambda([this]() { return CanLeaveLobby() ? EVisibility::Visible : EVisibility::Collapsed; })
                            [
                                BuildCenteredMenuButton(
                                    SubtleButtonStyle,
                                    FText::FromString(TEXT("LEAVE")),
                                    TEXT("F4"),
                                    Rose,
                                    FLinearColor(1.0f, 0.47f, 0.54f, 0.16f),
                                    Rose,
                                    Rose,
                                    true,
                                    false,
                                    0.20f,
                                    FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleLeaveClicked))
                            ]
                        ]
                    ]
                ]
            ]
        ];
}

void SHouseLobbyWidget::RefreshDynamicLists()
{
    if (IsStandaloneTitle())
    {
        RebuildLobbyList(GetHouseGameInstance(), GetLocalController());
    }
    else
    {
        RebuildRosterList(GetHouseGameState(), GetLocalPlayerState());
    }
}

void SHouseLobbyWidget::RebuildLobbyList(UHouseGameInstance* Instance, AHouseController* Player)
{
    using namespace HouseLobbyColors;
    if (!LobbyListBox.IsValid())
    {
        return;
    }

    const TArray<FHouseLobbyInfo> Infos = Instance ? Instance->GetLobbyInfos() : TArray<FHouseLobbyInfo>();
    const int32 Selected = Player ? Player->SelectedLobby : 0;
    FString Key = FString::Printf(TEXT("%d|"), Selected);
    for (const FHouseLobbyInfo& Info : Infos)
    {
        Key += FString::Printf(TEXT("%s:%d:%d:%d:%d;"), *Info.HostName, Info.OpenSlots, Info.MaxSlots, Info.PingMs, Info.bFriendLobby);
    }
    if (Key == CachedLobbyKey)
    {
        return;
    }
    CachedLobbyKey = MoveTemp(Key);
    const bool bRestoreFocus = LobbyListBox->HasFocusedDescendants() || RestoredListFocus.IsValid();
    if (bRestoreFocus)
    {
        RestoredListFocus.Reset();
        bFocusActiveView = true;
    }
    LobbyListBox->ClearChildren();

    if (Infos.IsEmpty())
    {
        LobbyListBox->AddSlot()
        .AutoHeight()
        .Padding(0.f, 34.f)
        .HAlign(HAlign_Center)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("No open houses found yet.")))
            .Font(FCoreStyle::GetDefaultFontStyle("Italic", 10))
            .ColorAndOpacity(DimText)
        ];
        return;
    }

    for (int32 Index = 0; Index < Infos.Num(); ++Index)
    {
        const FHouseLobbyInfo& Info = Infos[Index];
        const bool bSelected = Index == Selected;
        const int32 Occupied = FMath::Max(1, Info.MaxSlots - Info.OpenSlots);
        const FString SlotsText = FString::Printf(TEXT("%d / %d"), Occupied, FMath::Max(Occupied, Info.MaxSlots));
        const FString PingText = (Info.PingMs > 0 && Info.PingMs < 9999)
            ? FString::Printf(TEXT("%d ms"), Info.PingMs)
            : FString();

        TSharedPtr<SButton> RowButton;
        LobbyListBox->AddSlot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 6.f)
        [
            SAssignNew(RowButton, SButton)
            .ButtonStyle(bSelected ? &LobbyRowSelectedStyle : &LobbyRowStyle)
            .OnClicked(FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleSelectAndJoinLobby, Index))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .FillWidth(1.f)
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(Info.HostName.IsEmpty() ? TEXT("Unnamed House") : Info.HostName))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                    .ColorAndOpacity(bSelected ? Gold : Cream)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("FRIEND")))
                    .Visibility(Info.bFriendLobby ? EVisibility::Visible : EVisibility::Collapsed)
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                    .ColorAndOpacity(Mint)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                .Padding(8.f, 0.f)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(PingText))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                    .ColorAndOpacity(DimText)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(bSelected ? GoldPillBrush.Get() : DarkPillBrush.Get())
                    .Padding(FMargin(8.f, 3.f))
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(bSelected ? FString::Printf(TEXT("%s  \u2022  JOIN"), *SlotsText) : SlotsText))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
                        .ColorAndOpacity(bSelected ? Gold : MutedLavender)
                    ]
                ]
            ]
        ];
        if (bRestoreFocus && bSelected)
        {
            RestoredListFocus = RowButton;
        }
    }
}

void SHouseLobbyWidget::RebuildRosterList(const AHouseGameState* State, const AHousePlayerState* LocalState)
{
    using namespace HouseLobbyColors;
    if (!RosterListBox.IsValid() || !State)
    {
        return;
    }

    const bool bHost = IsHostPlayer();
    const bool bLocalMom = IsMomPlayer();
    const bool bCanAssign = CanAssignMom();
    const int32 PlayerCount = State->PlayerArray.Num();

    FString Key = FString::Printf(TEXT("%d|%d|%d|%d|"), bHost ? 1 : 0, bLocalMom ? 1 : 0, bCanAssign ? 1 : 0, PlayerCount);
    for (const APlayerState* PS : State->PlayerArray)
    {
        const AHousePlayerState* HousePS = Cast<AHousePlayerState>(PS);
        if (!HousePS)
        {
            continue;
        }
        Key += FString::Printf(TEXT("%d:%s:%d:%d;"),
            HousePS->GetPlayerId(),
            *HousePS->GetPlayerName(),
            static_cast<int32>(HousePS->HouseRole),
            HousePS == LocalState ? 1 : 0);
    }
    if (Key == CachedRosterKey)
    {
        return;
    }
    CachedRosterKey = MoveTemp(Key);
    bFocusActiveView |= RosterListBox->HasFocusedDescendants();
    RosterListBox->ClearChildren();

    for (const APlayerState* PS : State->PlayerArray)
    {
        const AHousePlayerState* HousePS = Cast<AHousePlayerState>(PS);
        if (!HousePS)
        {
            continue;
        }

        const bool bIsLocal = HousePS == LocalState;
        const bool bMom = HousePS->HouseRole == EHouseRole::Seeker;
        const bool bWaiting = HousePS->HouseRole == EHouseRole::Waiting;
        const bool bShowAssignButton = bCanAssign && !bMom && PlayerCount >= 2;
        const FString RoleText = bMom ? TEXT("MOM") : (bWaiting ? TEXT("WAIT") : TEXT("KID"));
        const FLinearColor RoleColor = bMom ? Gold : (bWaiting ? MutedLavender : Mint);
        const FSlateBrush* RoleBrush = bMom ? GoldPillBrush.Get() : (bWaiting ? DarkPillBrush.Get() : MintPillBrush.Get());
        const FString PlayerName = HousePS->GetPlayerName().IsEmpty() ? TEXT("Player") : HousePS->GetPlayerName();
        const FString AssignLabel = bIsLocal ? TEXT("BE MOM") : (bLocalMom ? TEXT("GIVE MOM") : TEXT("MAKE MOM"));

        RosterListBox->AddSlot()
        .AutoHeight()
        .Padding(0.f, 0.f, 0.f, 6.f)
        [
            SNew(SBorder)
            .BorderImage(DarkPillBrush.Get())
            .Padding(FMargin(10.f, 7.f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                .Padding(0.f, 0.f, 10.f, 0.f)
                [
                    SNew(SBox)
                    .WidthOverride(52.f)
                    [
                        SNew(SBorder)
                        .BorderImage(RoleBrush)
                        .Padding(FMargin(6.f, 3.f))
                        .HAlign(HAlign_Center)
                        [
                            SNew(STextBlock)
                            .Text(FText::FromString(RoleText))
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                            .ColorAndOpacity(RoleColor)
                        ]
                    ]
                ]
                + SHorizontalBox::Slot()
                .FillWidth(1.f)
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(PlayerName))
                    .Font(FCoreStyle::GetDefaultFontStyle(bIsLocal ? "Bold" : "Regular", 11))
                    .ColorAndOpacity(Cream)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(GoldPillBrush.Get())
                    .Padding(FMargin(7.f, 2.f))
                    .Visibility(bIsLocal ? EVisibility::Visible : EVisibility::Collapsed)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("YOU")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                        .ColorAndOpacity(Gold)
                    ]
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Center)
                .Padding(8.f, 0.f, 0.f, 0.f)
                [
                    SNew(SBox)
                    .Visibility(bShowAssignButton ? EVisibility::Visible : EVisibility::Collapsed)
                    [
                        SNew(SButton)
                        .ButtonStyle(&RoleAssignButtonStyle)
                        .OnClicked(FOnClicked::CreateSP(this, &SHouseLobbyWidget::HandleAssignMomClicked, HousePS->GetPlayerId()))
                        [
                            SNew(STextBlock)
                            .Text(FText::FromString(AssignLabel))
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
                            .ColorAndOpacity(Gold)
                        ]
                    ]
                ]
            ]
        ];
    }
}

AHouseController* SHouseLobbyWidget::GetLocalController() const
{
    return OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->PlayerOwner) : nullptr;
}

const AHouseGameState* SHouseLobbyWidget::GetHouseGameState() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World ? World->GetGameState<AHouseGameState>() : nullptr;
}

const AHousePlayerState* SHouseLobbyWidget::GetLocalPlayerState() const
{
    const AHouseController* Player = GetLocalController();
    return Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
}

UHouseGameInstance* SHouseLobbyWidget::GetHouseGameInstance() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World ? Cast<UHouseGameInstance>(World->GetGameInstance()) : nullptr;
}

bool SHouseLobbyWidget::IsStandaloneTitle() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World && World->GetNetMode() == NM_Standalone && !World->IsPlayInEditor();
}

bool SHouseLobbyWidget::IsHostPlayer() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    const AHouseController* Player = GetLocalController();
    return World && (World->GetNetMode() == NM_ListenServer || (Player && Player->HasAuthority()));
}

bool SHouseLobbyWidget::IsMomPlayer() const
{
    const AHousePlayerState* LocalState = GetLocalPlayerState();
    return LocalState && LocalState->HouseRole == EHouseRole::Seeker;
}

bool SHouseLobbyWidget::CanAssignMom() const
{
    return IsHostPlayer() || IsMomPlayer();
}

bool SHouseLobbyWidget::IsSteamHost() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    const UHouseGameInstance* Instance = GetHouseGameInstance();
    return World && !World->IsPlayInEditor() && IsHostPlayer() && Instance && !Instance->IsLanPlay();
}

bool SHouseLobbyWidget::CanLeaveLobby() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World && !World->IsPlayInEditor() && !IsStandaloneTitle();
}

FReply SHouseLobbyWidget::HandleHostClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyHost();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleFindClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    SetSubView(EHomeSubView::Browser);
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyFind();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleRefreshBrowserClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyFind();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleOptionsClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    LoadSavedSettings();
    SetSubView(EHomeSubView::Options);
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleBackToMainClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    SetSubView(EHomeSubView::MainMenu);
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleJoinSelectedClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyJoin(Player->SelectedLobby);
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleJoinCodeClicked()
{
    if (UHouseGameInstance* Instance = GetHouseGameInstance(); Instance && JoinCodeInput.IsValid())
    {
        Instance->JoinLobbyWithCode(JoinCodeInput->GetText().ToString());
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleSelectAndJoinLobby(int32 Index)
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    if (AHouseController* Player = GetLocalController())
    {
        if (Player->SelectedLobby == Index)
        {
            Player->LobbyJoin(Index);
        }
        else
        {
            Player->LobbySelect(Index);
            RefreshDynamicLists();
        }
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleStartRoundClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyStartRound();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleAssignMomClicked(int32 TargetPlayerId)
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyAssignMom(TargetPlayerId);
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleInviteClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyInvite();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleToggleLobbyVisibilityClicked()
{
    if (UHouseGameInstance* Instance = GetHouseGameInstance(); IsSteamHost() && Instance)
    {
        Instance->ToggleLobbyVisibility();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleCopyLobbyCodeClicked()
{
    const UHouseGameInstance* Instance = GetHouseGameInstance();
    if (IsSteamHost() && Instance && !Instance->GetHostedLobbyCode().IsEmpty())
    {
        LastCopiedCode = Instance->GetHostedLobbyCode();
        FPlatformApplicationMisc::ClipboardCopy(*LastCopiedCode);
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleLeaveClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyLeave();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleQuitClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    if (AHouseController* Player = GetLocalController())
    {
        Player->LobbyQuit();
    }
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleToggleMuteClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    bAudioMuted = !bAudioMuted;
    ApplyAudioSettings();
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleCycleWindowMode()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    if (PendingWindowMode == EWindowMode::Fullscreen)
    {
        PendingWindowMode = EWindowMode::WindowedFullscreen;
    }
    else if (PendingWindowMode == EWindowMode::WindowedFullscreen)
    {
        PendingWindowMode = EWindowMode::Windowed;
    }
    else
    {
        PendingWindowMode = EWindowMode::Fullscreen;
    }
    OptionsFeedback.Reset();
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleCycleQuality()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    PendingQualityLevel = PendingQualityLevel >= 0 && PendingQualityLevel < 3 ? PendingQualityLevel + 1 : 0;
    OptionsFeedback.Reset();
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleToggleVSync()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    bPendingVSync = !bPendingVSync;
    OptionsFeedback.Reset();
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleCycleFrameRate()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    if (PendingFrameRateLimit > 0.f && PendingFrameRateLimit < 90.f)
    {
        PendingFrameRateLimit = 120.f;
    }
    else if (PendingFrameRateLimit >= 90.f && PendingFrameRateLimit < 135.f)
    {
        PendingFrameRateLimit = 144.f;
    }
    else if (PendingFrameRateLimit >= 135.f)
    {
        PendingFrameRateLimit = 0.f;
    }
    else
    {
        PendingFrameRateLimit = 60.f;
    }
    OptionsFeedback.Reset();
    return FReply::Handled();
}

FReply SHouseLobbyWidget::HandleApplyVideoClicked()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
    ApplyVideoSettings();
    return FReply::Handled();
}
