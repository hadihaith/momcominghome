#include "HouseKeycapWidget.h"
#include "HouseBindings.h"
#include "HouseUIStyle.h"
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

    bool IsDPad(const FKey& Key)
    {
        return Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right;
    }

    bool IsArrow(const FKey& Key) { return Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right; }

    bool IsDrawn(const FKey& Key) { return Key == EKeys::LeftMouseButton || Key == EKeys::RightMouseButton || IsDPad(Key) || IsArrow(Key); }

    /** The four face buttons wear the colours of the pad itself. */
    bool FindFaceColor(const FKey& Key, FLinearColor& Out)
    {
        if (Key == EKeys::Gamepad_FaceButton_Bottom) { Out = FLinearColor(0.36f, 0.84f, 0.36f); }
        else if (Key == EKeys::Gamepad_FaceButton_Right) { Out = FLinearColor(1.f, 0.34f, 0.30f); }
        else if (Key == EKeys::Gamepad_FaceButton_Left) { Out = FLinearColor(0.32f, 0.64f, 1.f); }
        else if (Key == EKeys::Gamepad_FaceButton_Top) { Out = FLinearColor(1.f, 0.78f, 0.20f); }
        else { return false; }
        return true;
    }

    /** The keys that are easier to draw than to name. */
    class SKeyGlyph : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SKeyGlyph)
            : _Size(20.f)
        {}
            SLATE_ATTRIBUTE(FKey, Key)
            SLATE_ATTRIBUTE(FLinearColor, AccentColor)
            SLATE_ATTRIBUTE(FLinearColor, OutlineColor)
            SLATE_ARGUMENT(float, Size)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            KeyAttr = InArgs._Key;
            AccentAttr = InArgs._AccentColor;
            OutlineAttr = InArgs._OutlineColor;
            GlyphSize = InArgs._Size;
        }

        virtual FVector2D ComputeDesiredSize(float) const override
        {
            const FKey Key = KeyAttr.Get();
            return FVector2D(IsDPad(Key) || IsArrow(Key) ? GlyphSize : GlyphSize * 0.78f, GlyphSize);
        }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const FKey Key = KeyAttr.Get();
            return IsDPad(Key) ? PaintDPad(Key, Geometry, Elements, Layer) : IsArrow(Key) ? PaintArrow(Key, Geometry, Elements, Layer)
                : PaintMouse(Key == EKeys::LeftMouseButton, Geometry, Elements, Layer);
        }

    private:
        int32 PaintDPad(const FKey& Key, const FGeometry& Geometry, FSlateWindowElementList& Elements, const int32 Layer) const
        {
            const FVector2f Middle = 0.5f * Geometry.GetLocalSize();
            const float Arm = 0.33f * GlyphSize;
            const auto Box = [&](const FVector2f& At, const FLinearColor& Color, const int32 On)
            {
                const FVector2f Size(Arm - 0.8f, Arm - 0.8f);
                FSlateDrawElement::MakeBox(Elements, On, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Middle + At * Arm - 0.5f * Size)),
                    FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
            };
            const FLinearColor Outline = OutlineAttr.Get(CapCream).CopyWithNewOpacity(0.45f);
            const FLinearColor Accent = AccentAttr.Get(CapGold);
            Box(FVector2f(0.f, 0.f), Outline, Layer);
            Box(FVector2f(0.f, -1.f), Key == EKeys::Gamepad_DPad_Up ? Accent : Outline, Layer);
            Box(FVector2f(0.f, 1.f), Key == EKeys::Gamepad_DPad_Down ? Accent : Outline, Layer);
            Box(FVector2f(-1.f, 0.f), Key == EKeys::Gamepad_DPad_Left ? Accent : Outline, Layer);
            Box(FVector2f(1.f, 0.f), Key == EKeys::Gamepad_DPad_Right ? Accent : Outline, Layer);
            return Layer;
        }

        int32 PaintArrow(const FKey& Key, const FGeometry& Geometry, FSlateWindowElementList& Elements, const int32 Layer) const
        {
            const FVector2f Middle = 0.5f * Geometry.GetLocalSize();
            const FVector2f Way = Key == EKeys::Up ? FVector2f(0.f, -1.f) : Key == EKeys::Down ? FVector2f(0.f, 1.f) : Key == EKeys::Left ? FVector2f(-1.f, 0.f) : FVector2f(1.f, 0.f);
            const FVector2f Side(-Way.Y, Way.X);
            const auto At = [&](const float Ahead, const float Across) { return Middle + GlyphSize * (Ahead * Way + Across * Side); };
            const FLinearColor Color = OutlineAttr.Get(CapCream);
            FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), TArray<FVector2f>{At(-0.34f, 0.f), At(0.32f, 0.f)}, ESlateDrawEffect::None, Color, true, 2.f);
            FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), TArray<FVector2f>{At(0.04f, -0.29f), At(0.34f, 0.f), At(0.04f, 0.29f)},
                ESlateDrawEffect::None, Color, true, 2.f);
            return Layer;
        }

        int32 PaintMouse(const bool bLeft, const FGeometry& Geometry, FSlateWindowElementList& Elements, const int32 Layer) const
        {
            const FVector2f Box = Geometry.GetLocalSize();
            auto Pt = [&](float X, float Y) { return FVector2f(X * Box.X, Y * Box.Y); };
            const FLinearColor Outline = OutlineAttr.Get(CapCream);
            const FLinearColor Accent = AccentAttr.Get(CapGold);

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

        TAttribute<FKey> KeyAttr;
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
    const TSharedRef<SKeyGlyph> Glyph = SNew(SKeyGlyph).Key(EKeys::LeftMouseButton);
    TestEqual(TEXT("Mom's left-mouse glyph paints through its final draw layer"),
        Glyph->OnPaint(Args, Geometry, FSlateRect(0, 0, 24, 28), Elements, 0, FWidgetStyle(), true), 2);
    return true;
}
#endif

TSharedRef<SWidget> SKeycapBadge::MakeRow(const TConstArrayView<EHouseAction> Actions, const bool bCompact, const EHouseKeycapStyle Style)
{
    const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < Actions.Num(); ++Index)
    {
        const EHouseAction Action = Actions[Index];
        const auto Slot = [&Row, Index](const TSharedRef<SWidget>& Content, TAttribute<EVisibility> Visibility)
        {
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).Padding(FMargin(Index == 0 ? 0.f : 4.f, 0.f, 0.f, 0.f)).Visibility(MoveTemp(Visibility))[Content]];
        };
        if (Action == EHouseAction::None)
        {
            Slot(SNew(STextBlock).Text(FText::FromString(TEXT("/"))).Font(FHouseUIStyle::Action(FHouseUIStyle::SmallestText)).ColorAndOpacity(CapMuted), EVisibility::HitTestInvisible);
            continue;
        }
        // The four ways to walk are one stick.
        const TArray<EHouseAction, TInlineAllocator<4>> Before(Actions.Left(Index));
        Slot(SNew(SKeycapBadge).Action(Action).Style(Style).Compact(bCompact), TAttribute<EVisibility>::CreateLambda([Action, Before]
        {
            const FKey& Mine = HouseKeys::Shown(Action);
            const bool bSaid = Before.ContainsByPredicate([&Mine](const EHouseAction Each) { return Each != EHouseAction::None && HouseKeys::Shown(Each) == Mine; });
            return Mine.IsValid() && !bSaid ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
        }));
    }
    return Row;
}

TSharedRef<SWidget> SKeycapBadge::MakeHint(const TConstArrayView<EHouseAction> Actions, TAttribute<FText> Words, const FSlateFontInfo& Font,
    const FLinearColor& Color, const float Gap)
{
    return SNew(SHorizontalBox)
        .Visibility_Lambda([First = Actions[0]] { return HouseKeys::Shown(First).IsValid() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, Gap, 0)[MakeRow(Actions, true)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(MoveTemp(Words)).Font(Font).ColorAndOpacity(Color)];
}

void SKeycapBadge::Refresh()
{
    const FKey Now = ActionAttr.IsSet() ? HouseKeys::Shown(ActionAttr.Get()) : KeyAttr.Get();
    if (Now != Key || Label.IsEmpty())
    {
        Key = Now;
        Label = HouseKeys::Label(Key);
        bDrawn = IsDrawn(Key);
        FLinearColor Face;
        bRound = FindFaceColor(Key, Face);
    }
}

void SKeycapBadge::Construct(const FArguments& InArgs)
{
    ActionAttr = InArgs._Action;
    KeyAttr = InArgs._Key;
    StyleAttr = InArgs._Style;
    PressedAttr = InArgs._bPressed;
    UnavailableAttr = InArgs._bUnavailable;
    CooldownRatioAttr = InArgs._CooldownRatio;
    CooldownSecondsAttr = InArgs._CooldownSeconds;
    bCompact = InArgs._Compact;
    bHasCustomPrepass = true;
    Refresh();

    const float BaseHeight = bCompact ? 25.f : 29.f;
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
        case EHouseKeycapStyle::Danger: return CapRose;
        default: break;
        }
        FLinearColor Face;
        return FindFaceColor(Key, Face) ? Face : Style == EHouseKeycapStyle::Highlight ? CapGold : Style == EHouseKeycapStyle::Mint ? CapMint : CapCream;
    };

    const TSharedRef<SWidget> CenterContent = SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SKeyGlyph)
            .Visibility_Lambda([this] { return bDrawn ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            .Key_Lambda([this] { return Key; })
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
            })
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(STextBlock)
            .Visibility_Lambda([this] { return bDrawn ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
            .Text_Lambda([this] { return Label; })
            .Font(FHouseUIStyle::Action(FHouseUIStyle::SmallestText))
            .ColorAndOpacity_Lambda(ResolvedTextColor)
        ];

    ChildSlot
    [
        SNew(SBox)
        .MinDesiredWidth_Lambda([this]
        {
            if (bDrawn || bRound)
            {
                return bCompact ? 28.f : 33.f;
            }
            const int32 Len = Label.ToString().Len();
            const float MinBase = bCompact ? 25.f : 29.f;
            return Len <= 1 ? MinBase : FMath::Max(MinBase, Len * 8.4f + (bCompact ? 11.f : 14.f));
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
                .BorderImage_Lambda([this]() -> const FSlateBrush* { return bRound ? &OuterRoundBrush : &OuterBevelBrush; })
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
                        .BorderImage_Lambda([this]() -> const FSlateBrush* { return bRound ? &InnerRoundBrush : &InnerFaceBrush; })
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
                                return PressedAttr.Get(false) || bRound ? FLinearColor::Transparent : FLinearColor(1.f, 1.f, 1.f, 0.22f);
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
                        .Font(FHouseUIStyle::Action(FHouseUIStyle::SmallestText))
                        .ColorAndOpacity(CapGold)
                    ]
                ]
            ]
        ]
    ];
}
