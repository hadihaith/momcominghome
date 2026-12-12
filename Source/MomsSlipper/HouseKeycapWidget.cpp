#include "HouseKeycapWidget.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Input/HittestGrid.h"
#include "Misc/AutomationTest.h"
#include "Types/PaintArgs.h"
#include "Widgets/SWindow.h"
#endif

namespace
{
    const FLinearColor CapBevelDark(0.03f, 0.035f, 0.05f, 0.98f);
    const FLinearColor CapFaceGraphite(0.14f, 0.16f, 0.21f, 0.98f);
    const FLinearColor CapFacePressed(0.95f, 0.78f, 0.30f, 0.96f);
    const FLinearColor CapCream(0.97f, 0.94f, 0.86f);
    const FLinearColor CapGold(1.0f, 0.80f, 0.28f);
    const FLinearColor CapRose(1.0f, 0.34f, 0.40f);
    const FLinearColor CapMint(0.42f, 0.86f, 0.72f);
    const FLinearColor CapMuted(0.55f, 0.57f, 0.62f);

    class SMouseButtonGlyph : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMouseButtonGlyph)
            : _Button(EHouseMouseButton::Left)
            , _Size(20.f)
        {}
            SLATE_ARGUMENT(EHouseMouseButton, Button)
            SLATE_ATTRIBUTE(FLinearColor, AccentColor)
            SLATE_ATTRIBUTE(FLinearColor, OutlineColor)
            SLATE_ARGUMENT(float, Size)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            Button = InArgs._Button;
            AccentAttr = InArgs._AccentColor;
            OutlineAttr = InArgs._OutlineColor;
            GlyphSize = InArgs._Size;
        }

        virtual FVector2D ComputeDesiredSize(float) const override
        {
            return FVector2D(GlyphSize * 0.78f, GlyphSize);
        }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const FVector2f Box = Geometry.GetLocalSize();
            auto Pt = [&](float X, float Y) { return FVector2f(X * Box.X, Y * Box.Y); };
            const FLinearColor Outline = OutlineAttr.Get(CapCream);
            const FLinearColor Accent = AccentAttr.Get(CapGold);

            const bool bLeft = Button == EHouseMouseButton::Left;
            const float FillLeft = bLeft ? 0.16f : 0.52f;
            const float FillRight = bLeft ? 0.48f : 0.84f;
            for (int32 Row = 0; Row < 6; ++Row)
            {
                const float Y = FMath::Lerp(0.14f, 0.41f, Row / 5.f);
                const float LeftInset = bLeft ? (0.16f + (1.f - Row / 5.f) * 0.08f) : FillLeft;
                const float RightInset = bLeft ? FillRight : (0.84f - (1.f - Row / 5.f) * 0.08f);
                TArray<FVector2f> Bar = { Pt(LeftInset, Y), Pt(RightInset, Y) };
                FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Bar), ESlateDrawEffect::None, Accent, true, 1.8f);
            }

            TArray<FVector2f> Shell;
            Shell.Reserve(19);
            for (int32 i = 0; i <= 8; ++i)
            {
                const float Angle = FMath::DegreesToRadians(180.f + (180.f * i) / 8.f);
                Shell.Add(Pt(0.50f + 0.36f * FMath::Cos(Angle), 0.36f + 0.28f * FMath::Sin(Angle)));
            }
            for (int32 i = 0; i <= 8; ++i)
            {
                const float Angle = FMath::DegreesToRadians((180.f * i) / 8.f);
                Shell.Add(Pt(0.50f + 0.36f * FMath::Cos(Angle), 0.66f + 0.26f * FMath::Sin(Angle)));
            }
            const FVector2f FirstPoint = Shell[0];
            Shell.Add(FirstPoint);
            FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Shell), ESlateDrawEffect::None, Outline, true, 1.5f);

            TArray<FVector2f> Horizon = { Pt(0.15f, 0.44f), Pt(0.85f, 0.44f) };
            FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Horizon), ESlateDrawEffect::None, Outline.CopyWithNewOpacity(0.75f), true, 1.2f);
            TArray<FVector2f> Split = { Pt(0.50f, 0.09f), Pt(0.50f, 0.44f) };
            FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Split), ESlateDrawEffect::None, Outline.CopyWithNewOpacity(0.75f), true, 1.2f);
            TArray<FVector2f> Wheel = { Pt(0.50f, 0.19f), Pt(0.50f, 0.31f) };
            FSlateDrawElement::MakeLines(Elements, Layer + 2, Geometry.ToPaintGeometry(), MoveTemp(Wheel), ESlateDrawEffect::None, CapCream, true, 2.2f);
            return Layer + 2;
        }

    private:
        EHouseMouseButton Button = EHouseMouseButton::Left;
        TAttribute<FLinearColor> AccentAttr;
        TAttribute<FLinearColor> OutlineAttr;
        float GlyphSize = 20.f;
    };
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseMouseGlyphPaintTest, "MomsSlipper.Gameplay.MouseGlyphPaint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseMouseGlyphPaintTest::RunTest(const FString& Parameters)
{
    const TSharedRef<SWindow> Window = SNew(SWindow).ClientSize(FVector2D(48, 32));
    FSlateWindowElementList Elements(Window);
    FHittestGrid Grid;
    const FPaintArgs Args(nullptr, Grid, FVector2f::ZeroVector, 0.0, 0.f);
    const FGeometry Geometry = FGeometry::MakeRoot(FVector2f(24, 28), FSlateLayoutTransform());
    const TSharedRef<SMouseButtonGlyph> Glyph = SNew(SMouseButtonGlyph).Button(EHouseMouseButton::Left);
    TestEqual(TEXT("Mom's left-mouse glyph paints through its final draw layer"),
        Glyph->OnPaint(Args, Geometry, FSlateRect(0, 0, 24, 28), Elements, 0, FWidgetStyle(), true), 2);
    return true;
}
#endif

FSlateFontInfo SKeycapBadge::UiFont(int32 Size, bool bStrong, int32 Tracking)
{
    static const TSharedRef<FCompositeFont> Family = []
    {
        const TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
        const FString Folder = FPaths::ProjectContentDir() / TEXT("Slate/Fonts");
        Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Regular")), Folder / TEXT("Barlow-Regular.ttf"),
            EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
        Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Semibold")), Folder / TEXT("Barlow-SemiBold.ttf"),
            EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
        return Composite;
    }();
    FSlateFontInfo Result(Family, Size, bStrong ? FName(TEXT("Semibold")) : FName(TEXT("Regular")));
    Result.LetterSpacing = Tracking;
    return Result;
}

void SKeycapBadge::Construct(const FArguments& InArgs)
{
    KeyLabelAttr = InArgs._KeyLabel;
    MouseButton = InArgs._MouseButton;
    StyleAttr = InArgs._Style;
    PressedAttr = InArgs._bPressed;
    UnavailableAttr = InArgs._bUnavailable;
    CooldownRatioAttr = InArgs._CooldownRatio;
    CooldownSecondsAttr = InArgs._CooldownSeconds;
    bCompact = InArgs._Compact;

    const float BaseHeight = bCompact ? 22.f : 28.f;
    const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

    auto ResolvedBevelColor = [this]()
    {
        const bool bPressed = PressedAttr.Get(false);
        const bool bUnavail = UnavailableAttr.Get(false);
        const EHouseKeycapStyle Style = StyleAttr.Get(EHouseKeycapStyle::Neutral);
        if (bPressed) { return CapGold; }
        if (bUnavail || Style == EHouseKeycapStyle::Muted) { return CapBevelDark; }
        switch (Style)
        {
        case EHouseKeycapStyle::Highlight: return CapGold.CopyWithNewOpacity(0.88f);
        case EHouseKeycapStyle::Danger: return CapRose.CopyWithNewOpacity(0.92f);
        case EHouseKeycapStyle::Mint: return CapMint.CopyWithNewOpacity(0.88f);
        default: return FLinearColor(0.24f, 0.27f, 0.34f, 0.96f);
        }
    };

    auto ResolvedFaceColor = [this]()
    {
        const bool bPressed = PressedAttr.Get(false);
        const bool bUnavail = UnavailableAttr.Get(false);
        const EHouseKeycapStyle Style = StyleAttr.Get(EHouseKeycapStyle::Neutral);
        if (bPressed) { return CapFacePressed; }
        if (bUnavail || Style == EHouseKeycapStyle::Muted) { return FLinearColor(0.09f, 0.10f, 0.14f, 0.92f); }
        switch (Style)
        {
        case EHouseKeycapStyle::Highlight: return FLinearColor(0.22f, 0.18f, 0.10f, 0.98f);
        case EHouseKeycapStyle::Danger: return FLinearColor(0.26f, 0.09f, 0.12f, 0.98f);
        case EHouseKeycapStyle::Mint: return FLinearColor(0.10f, 0.22f, 0.19f, 0.98f);
        default: return CapFaceGraphite;
        }
    };

    auto ResolvedTextColor = [this]()
    {
        const bool bPressed = PressedAttr.Get(false);
        const bool bUnavail = UnavailableAttr.Get(false);
        const EHouseKeycapStyle Style = StyleAttr.Get(EHouseKeycapStyle::Neutral);
        if (bPressed) { return FLinearColor(0.04f, 0.04f, 0.06f); }
        if (bUnavail || Style == EHouseKeycapStyle::Muted) { return CapMuted.CopyWithNewOpacity(0.55f); }
        switch (Style)
        {
        case EHouseKeycapStyle::Highlight: return CapGold;
        case EHouseKeycapStyle::Danger: return CapRose;
        case EHouseKeycapStyle::Mint: return CapMint;
        default: return CapCream;
        }
    };

    TSharedRef<SWidget> CenterContent = (MouseButton != EHouseMouseButton::None)
        ? StaticCastSharedRef<SWidget>(
            SNew(SMouseButtonGlyph)
            .Button(MouseButton)
            .Size(bCompact ? 16.f : 20.f)
            .AccentColor_Lambda([this]
            {
                const bool bUnavail = UnavailableAttr.Get(false);
                const EHouseKeycapStyle Style = StyleAttr.Get(EHouseKeycapStyle::Neutral);
                if (bUnavail || Style == EHouseKeycapStyle::Muted) { return CapMuted.CopyWithNewOpacity(0.4f); }
                if (Style == EHouseKeycapStyle::Danger) { return CapRose; }
                return CapGold;
            })
            .OutlineColor_Lambda([this]
            {
                const bool bPressed = PressedAttr.Get(false);
                const bool bUnavail = UnavailableAttr.Get(false);
                if (bPressed) { return FLinearColor(0.05f, 0.05f, 0.07f); }
                return bUnavail ? CapMuted.CopyWithNewOpacity(0.55f) : CapCream;
            }))
        : StaticCastSharedRef<SWidget>(
            SNew(STextBlock)
            .Text(KeyLabelAttr)
            .Font(UiFont(bCompact ? 11 : 13, true, 25))
            .ColorAndOpacity_Lambda(ResolvedTextColor));

    ChildSlot
    [
        SNew(SBox)
        .MinDesiredWidth_Lambda([this]
        {
            if (MouseButton != EHouseMouseButton::None)
            {
                return bCompact ? 26.f : 32.f;
            }
            const int32 Len = KeyLabelAttr.Get(FText::GetEmpty()).ToString().Len();
            const float CharW = bCompact ? 6.8f : 8.2f;
            const float MinBase = bCompact ? 22.f : 28.f;
            return Len <= 1 ? MinBase : FMath::Max(MinBase, Len * CharW + (bCompact ? 11.f : 14.f));
        })
        .HeightOverride(BaseHeight + 4.f)
        .VAlign(VAlign_Bottom)
        [
            SNew(SBox)
            .HeightOverride_Lambda([this, BaseHeight]
            {
                return PressedAttr.Get(false) ? (BaseHeight + 2.f) : (BaseHeight + 4.f);
            })
            [
                SNew(SBorder)
                .BorderImage(&OuterBevelBrush)
                .BorderBackgroundColor_Lambda(ResolvedBevelColor)
                .Padding_Lambda([this]
                {
                    return PressedAttr.Get(false) ? FMargin(1.f, 1.f, 1.f, 1.5f) : FMargin(1.5f, 1.f, 1.5f, 3.5f);
                })
                [
                    SNew(SOverlay)

                    + SOverlay::Slot()
                    [
                        SNew(SBorder)
                        .BorderImage(&InnerFaceBrush)
                        .BorderBackgroundColor_Lambda(ResolvedFaceColor)
                    ]

                    + SOverlay::Slot().VAlign(VAlign_Top)
                    [
                        SNew(SBox).HeightOverride(1.f).Padding(FMargin(2.f, 0.f))
                        [
                            SNew(SBorder)
                            .BorderImage(White)
                            .BorderBackgroundColor_Lambda([this]
                            {
                                return PressedAttr.Get(false) ? FLinearColor::Transparent : FLinearColor(1.f, 1.f, 1.f, 0.22f);
                            })
                        ]
                    ]

                    + SOverlay::Slot()
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot()
                        .FillHeight(TAttribute<float>::CreateLambda([this]
                        {
                            const float Ratio = FMath::Clamp(CooldownRatioAttr.Get(0.f), 0.f, 1.f);
                            return FMath::Max(0.0001f, 1.f - Ratio);
                        }))
                        [SNew(SSpacer)]
                        + SVerticalBox::Slot()
                        .FillHeight(TAttribute<float>::CreateLambda([this]
                        {
                            return FMath::Max(0.0001f, FMath::Clamp(CooldownRatioAttr.Get(0.f), 0.f, 1.f));
                        }))
                        [
                            SNew(SBorder)
                            .BorderImage(White)
                            .BorderBackgroundColor_Lambda([this]
                            {
                                return CooldownRatioAttr.Get(0.f) > 0.01f
                                    ? CapGold.CopyWithNewOpacity(0.32f)
                                    : FLinearColor::Transparent;
                            })
                        ]
                    ]

                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(5.f, 0.f))
                    [
                        SNew(SBox)
                        .Visibility_Lambda([this]
                        {
                            return CooldownSecondsAttr.Get(0.f) >= 0.1f ? EVisibility::Collapsed : EVisibility::Visible;
                        })
                        [CenterContent]
                    ]

                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(4.f, 0.f))
                    [
                        SNew(STextBlock)
                        .Visibility_Lambda([this]
                        {
                            return CooldownSecondsAttr.Get(0.f) >= 0.1f ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        .Text_Lambda([this]
                        {
                            return FText::FromString(FString::Printf(TEXT("%.1f"), CooldownSecondsAttr.Get(0.f)));
                        })
                        .Font(UiFont(bCompact ? 10 : 11, true))
                        .ColorAndOpacity(CapGold)
                    ]
                ]
            ]
        ]
    ];
}
