#include "HouseLullabyLockWidget.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseKeycapWidget.h"
#include "InputCoreTypes.h"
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

namespace
{
    const FLinearColor LockCardInk(0.03f, 0.035f, 0.055f, 0.92f);
    const FLinearColor LockPanelInk(0.07f, 0.08f, 0.115f, 0.94f);
    const FLinearColor LockBorderIdle(0.46f, 0.40f, 0.30f, 0.58f);
    const FLinearColor LockCream(0.97f, 0.93f, 0.84f);
    const FLinearColor LockGold(1.0f, 0.80f, 0.28f);
    const FLinearColor LockMint(0.45f, 0.85f, 0.72f);
    const FLinearColor LockRose(1.0f, 0.34f, 0.40f);
    const FLinearColor LockMuted(0.65f, 0.66f, 0.70f);
    const FLinearColor LockSlotDim(0.14f, 0.16f, 0.22f, 0.95f);

    FSlateFontInfo LockFont(int32 Size, bool bStrong = false, int32 Tracking = 0)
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

    const FSlateBrush* LockWhiteBrush()
    {
        return FCoreStyle::Get().GetBrush("WhiteBrush");
    }

    class SLullabySymbolGlyph : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SLullabySymbolGlyph)
            : _Size(26.f)
        {}
            SLATE_ATTRIBUTE(uint8, Note)
            SLATE_ATTRIBUTE(FLinearColor, Color)
            SLATE_ARGUMENT(float, Size)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            NoteAttr = InArgs._Note;
            ColorAttr = InArgs._Color;
            GlyphSize = InArgs._Size;
        }

        virtual FVector2D ComputeDesiredSize(float) const override
        {
            return FVector2D(GlyphSize, GlyphSize);
        }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const uint8 Note = NoteAttr.Get(0);
            const FLinearColor Tint = ColorAttr.Get(LockCream);
            const FVector2f Box = Geometry.GetLocalSize();
            const float Side = FMath::Min(Box.X, Box.Y);
            const FVector2f Origin = (Box - FVector2f(Side, Side)) * 0.5f;
            auto Pt = [&](float X, float Y) { return Origin + FVector2f(X * Side, Y * Side); };
            const float Stroke = FMath::Clamp(Side * 0.095f, 1.5f, 3.0f);

            if (Note == 1)
            {
                TArray<FVector2f> Points;
                constexpr int32 OuterSteps = 12;
                for (int32 i = 0; i <= OuterSteps; ++i)
                {
                    const float Angle = FMath::DegreesToRadians(-68.f + (214.f * i) / OuterSteps);
                    Points.Add(Pt(0.52f + 0.36f * FMath::Cos(Angle), 0.50f + 0.36f * FMath::Sin(Angle)));
                }
                constexpr int32 InnerSteps = 10;
                for (int32 i = 0; i <= InnerSteps; ++i)
                {
                    const float Angle = FMath::DegreesToRadians(148.f - (196.f * i) / InnerSteps);
                    Points.Add(Pt(0.64f + 0.26f * FMath::Cos(Angle), 0.44f + 0.26f * FMath::Sin(Angle)));
                }
                FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Tint, true, Stroke);
            }
            else if (Note == 2)
            {
                TArray<FVector2f> Points;
                for (int32 i = 0; i <= 10; ++i)
                {
                    const float Radius = (i % 2 == 0) ? 0.41f : 0.17f;
                    const float Angle = FMath::DegreesToRadians(-90.f + i * 36.f);
                    Points.Add(Pt(0.50f + Radius * FMath::Cos(Angle), 0.53f + Radius * FMath::Sin(Angle)));
                }
                FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Tint, true, Stroke);
            }
            else if (Note == 3)
            {
                TArray<FVector2f> Points;
                Points.Add(Pt(0.24f, 0.72f));
                Points.Add(Pt(0.76f, 0.72f));
                for (int32 i = 0; i <= 6; ++i)
                {
                    const float Angle = FMath::DegreesToRadians(90.f - i * 32.f);
                    Points.Add(Pt(0.74f + 0.15f * FMath::Cos(Angle), 0.57f + 0.15f * FMath::Sin(Angle)));
                }
                for (int32 i = 0; i <= 8; ++i)
                {
                    const float Angle = FMath::DegreesToRadians(10.f - i * 24.f);
                    Points.Add(Pt(0.51f + 0.23f * FMath::Cos(Angle), 0.44f + 0.22f * FMath::Sin(Angle)));
                }
                for (int32 i = 0; i <= 6; ++i)
                {
                    const float Angle = FMath::DegreesToRadians(-110.f - i * 26.f);
                    Points.Add(Pt(0.26f + 0.14f * FMath::Cos(Angle), 0.58f + 0.14f * FMath::Sin(Angle)));
                }
                Points.Add(Pt(0.24f, 0.72f));
                FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Tint, true, Stroke);
            }
            else
            {
                TArray<FVector2f> Diamond = {
                    Pt(0.50f, 0.26f), Pt(0.74f, 0.50f), Pt(0.50f, 0.74f), Pt(0.26f, 0.50f), Pt(0.50f, 0.26f)
                };
                FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Diamond, ESlateDrawEffect::None, Tint, true, 1.5f);
            }
            return Layer;
        }

    private:
        TAttribute<uint8> NoteAttr;
        TAttribute<FLinearColor> ColorAttr;
        float GlyphSize = 26.f;
    };
}

void SHouseLullabyLockWidget::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);

    auto MakeSlotWidget = [this](int32 SlotIdx)
    {
        return SNew(SBox)
            .WidthOverride(42.f)
            .HeightOverride(42.f)
            .Padding(FMargin(3.f, 0.f))
            .Visibility_Lambda([this, SlotIdx]
            {
                return SlotIdx < static_cast<int32>(Visual.SequenceLength) ? EVisibility::Visible : EVisibility::Collapsed;
            })
            [
                SNew(SBorder)
                .BorderImage(LockWhiteBrush())
                .Padding(FMargin(2.f))
                .BorderBackgroundColor_Lambda([this, SlotIdx]
                {
                    if (Visual.State == EPlaypenLockState::UnlockedBurst) { return LockGold; }
                    if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                    if (Visual.State == EPlaypenLockState::ShowingCues && SlotIdx == Visual.CurrentHighlightIndex)
                    {
                        const uint8 Note = Sequence.IsValidIndex(SlotIdx) ? Sequence[SlotIdx] : 1;
                        return AHouseCage::NoteColor(Note - 1);
                    }
                    if (Visual.State == EPlaypenLockState::AwaitingInput && SlotIdx == static_cast<int32>(Visual.Progress))
                    {
                        return LockCream;
                    }
                    if (SlotIdx < static_cast<int32>(Visual.Progress))
                    {
                        return LockGold.CopyWithNewOpacity(0.85f);
                    }
                    return LockBorderIdle.CopyWithNewOpacity(0.45f);
                })
                [
                    SNew(SBorder)
                    .BorderImage(LockWhiteBrush())
                    .HAlign(HAlign_Center)
                    .VAlign(VAlign_Center)
                    .BorderBackgroundColor_Lambda([this, SlotIdx]
                    {
                        if (Visual.State == EPlaypenLockState::ShowingCues && SlotIdx == Visual.CurrentHighlightIndex)
                        {
                            const uint8 Note = Sequence.IsValidIndex(SlotIdx) ? Sequence[SlotIdx] : 1;
                            return AHouseCage::NoteColor(Note - 1).CopyWithNewOpacity(0.32f);
                        }
                        if (SlotIdx < static_cast<int32>(Visual.Progress))
                        {
                            return LockGold.CopyWithNewOpacity(0.22f);
                        }
                        return LockSlotDim;
                    })
                    [
                        SNew(SLullabySymbolGlyph)
                        .Size(22.f)
                        .Note_Lambda([this, SlotIdx]
                        {
                            if (!Sequence.IsValidIndex(SlotIdx)) { return static_cast<uint8>(0); }
                            if (Visual.State == EPlaypenLockState::ShowingCues)
                            {
                                return (SlotIdx == Visual.CurrentHighlightIndex) ? Sequence[SlotIdx] : static_cast<uint8>(0);
                            }
                            if (Visual.State == EPlaypenLockState::UnlockedBurst || SlotIdx < static_cast<int32>(Visual.Progress))
                            {
                                return Sequence[SlotIdx];
                            }
                            return static_cast<uint8>(0);
                        })
                        .Color_Lambda([this, SlotIdx]
                        {
                            if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                            if (Visual.State == EPlaypenLockState::UnlockedBurst) { return LockGold; }
                            if (Visual.State == EPlaypenLockState::ShowingCues && SlotIdx == Visual.CurrentHighlightIndex && Sequence.IsValidIndex(SlotIdx))
                            {
                                return AHouseCage::NoteColor(Sequence[SlotIdx] - 1);
                            }
                            if (SlotIdx < static_cast<int32>(Visual.Progress) && Sequence.IsValidIndex(SlotIdx))
                            {
                                return AHouseCage::NoteColor(Sequence[SlotIdx] - 1);
                            }
                            return LockMuted.CopyWithNewOpacity(0.48f);
                        })
                    ]
                ]
            ];
    };

    auto MakeNoteKeyTile = [this](uint8 NoteValue, const TCHAR* KeyText, const TCHAR* NameText, const TCHAR* PadText)
    {
        const int32 ColorIdx = NoteValue - 1;
        return SNew(SBox)
            .WidthOverride(118.f)
            .Padding(FMargin(4.f, 0.f))
            .RenderTransform_Lambda([this, NoteValue]
            {
                const float P = (Visual.ActiveNote == NoteValue) ? Visual.Pulse : 0.f;
                const float OffsetY = Visual.bShowingCue ? (-3.f * P) : (3.f * P);
                return FSlateRenderTransform(FVector2f(0.f, OffsetY));
            })
            [
                SNew(SBorder)
                .BorderImage(LockWhiteBrush())
                .Padding(FMargin(1.5f))
                .BorderBackgroundColor_Lambda([this, NoteValue, ColorIdx]
                {
                    const FLinearColor Base = AHouseCage::NoteColor(ColorIdx);
                    const bool bHit = (Visual.ActiveNote == NoteValue);
                    const float P = bHit ? Visual.Pulse : 0.f;
                    if (bHit && Visual.bWrong) { return LockRose; }
                    return FMath::Lerp(Base.CopyWithNewOpacity(0.42f), Base, P);
                })
                [
                    SNew(SBorder)
                    .BorderImage(LockWhiteBrush())
                    .Padding(FMargin(8.f, 7.f))
                    .BorderBackgroundColor_Lambda([this, NoteValue, ColorIdx]
                    {
                        const FLinearColor Base = AHouseCage::NoteColor(ColorIdx);
                        const bool bHit = (Visual.ActiveNote == NoteValue);
                        const float P = bHit ? Visual.Pulse : 0.f;
                        const FLinearColor Target = (bHit && Visual.bWrong) ? LockRose.CopyWithNewOpacity(0.55f) : Base.CopyWithNewOpacity(0.45f);
                        return FMath::Lerp(LockPanelInk, Target, P);
                    })
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 4)
                        [
                            SNew(SLullabySymbolGlyph)
                            .Size(26.f)
                            .Note(NoteValue)
                            .Color_Lambda([this, NoteValue, ColorIdx]
                            {
                                const bool bHit = (Visual.ActiveNote == NoteValue);
                                if (bHit && Visual.bWrong) { return LockRose; }
                                const FLinearColor Base = AHouseCage::NoteColor(ColorIdx);
                                return FMath::Lerp(Base.CopyWithNewOpacity(0.82f), FLinearColor::White, bHit ? Visual.Pulse * 0.65f : 0.f);
                            })
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(KeyText))
                                .Compact(true)
                                .Style_Lambda([this, NoteValue]
                                {
                                    if (Visual.ActiveNote == NoteValue)
                                    {
                                        return Visual.bWrong ? EHouseKeycapStyle::Danger : EHouseKeycapStyle::Highlight;
                                    }
                                    return EHouseKeycapStyle::Neutral;
                                })
                                .bPressed_Lambda([this, NoteValue]
                                {
                                    const bool bDown = NoteValue == 1 ? bKeyOneDown : (NoteValue == 2 ? bKeyTwoDown : bKeyThreeDown);
                                    return bDown || (Visual.ActiveNote == NoteValue && !Visual.bShowingCue && Visual.Pulse > 0.25f);
                                })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(NameText))
                                .Font(LockFont(13, true, 50))
                                .ColorAndOpacity(LockCream)
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(PadText))
                                .Font(LockFont(10, false))
                                .ColorAndOpacity(LockMuted)
                            ]
                        ]
                    ]
                ]
            ];
    };

    ChildSlot
    [
        SNew(SBox)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Bottom)
        .Padding(FMargin(0.f, 0.f, 0.f, 74.f))
        .Visibility_Lambda([this] { return Mode == EDisplayMode::Hidden ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
        [
            SNew(SOverlay)

            + SOverlay::Slot()
            [
                SNew(SBox)
                .Visibility_Lambda([this] { return Mode == EDisplayMode::Prompt ? EVisibility::Visible : EVisibility::Collapsed; })
                [
                    SNew(SBorder)
                    .BorderImage(LockWhiteBrush())
                    .BorderBackgroundColor_Lambda([this]
                    {
                        return Visual.State == EPlaypenLockState::CooldownPenalty ? LockRose.CopyWithNewOpacity(0.8f) : LockGold.CopyWithNewOpacity(0.75f);
                    })
                    .Padding(FMargin(1.5f))
                    [
                        SNew(SBorder)
                        .BorderImage(LockWhiteBrush())
                        .BorderBackgroundColor(LockCardInk)
                        .Padding(FMargin(16.f, 10.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)
                                [
                                    SNew(SBox)
                                    .Visibility_Lambda([this]
                                    {
                                        return Visual.State == EPlaypenLockState::Idle ? EVisibility::Visible : EVisibility::Collapsed;
                                    })
                                    [
                                        SNew(SKeycapBadge)
                                        .KeyLabel(FText::FromString(TEXT("E")))
                                        .Style(EHouseKeycapStyle::Highlight)
                                        .bPressed_Lambda([this] { return bKeyEDown; })
                                    ]
                                ]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Font(LockFont(15, true, 30))
                                    .ColorAndOpacity_Lambda([this]
                                    {
                                        return Visual.State == EPlaypenLockState::CooldownPenalty ? LockRose : LockGold;
                                    })
                                    .Text_Lambda([this]
                                    {
                                        if (Visual.State == EPlaypenLockState::CooldownPenalty)
                                        {
                                            return FText::FromString(FString::Printf(TEXT("LOCK JAMMED!   Retry in %.1fs"), Visual.TimeRemaining));
                                        }
                                        if (Visual.State == EPlaypenLockState::ShowingCues || Visual.State == EPlaypenLockState::AwaitingInput)
                                        {
                                            const FString Name = RescuerName.IsEmpty() ? TEXT("Another baby") : RescuerName;
                                            return FText::FromString(FString::Printf(TEXT("%s is picking the Lullaby Lock (%d/%d)"),
                                                *Name, Visual.Progress, Visual.SequenceLength));
                                        }
                                        const TCHAR* Unit = PrisonerCount == 1 ? TEXT("KID") : TEXT("KIDS");
                                        return FText::FromString(FString::Printf(TEXT("PICK LULLABY LOCK   •   FREE %d %s"), PrisonerCount, Unit));
                                    })
                                ]
                            ]
                        ]
                    ]
                ]
            ]

            + SOverlay::Slot()
            [
                SNew(SBox)
                .Visibility_Lambda([this] { return Mode == EDisplayMode::Solver ? EVisibility::Visible : EVisibility::Collapsed; })
                .RenderTransform_Lambda([this]
                {
                    return FSlateRenderTransform(FVector2f(Visual.ShakeOffset * 10.f, 0.f));
                })
                [
                    SNew(SBorder)
                    .BorderImage(LockWhiteBrush())
                    .Padding(FMargin(1.5f))
                    .BorderBackgroundColor_Lambda([this]
                    {
                        if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                        if (Visual.State == EPlaypenLockState::UnlockedBurst) { return LockGold; }
                        if (Visual.State == EPlaypenLockState::AwaitingInput) { return LockMint.CopyWithNewOpacity(0.85f); }
                        return LockGold.CopyWithNewOpacity(0.75f);
                    })
                    [
                        SNew(SBorder)
                        .BorderImage(LockWhiteBrush())
                        .BorderBackgroundColor(LockCardInk)
                        .Padding(FMargin(18.f, 12.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 2)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("LULLABY LOCK")))
                                .Font(LockFont(11, true, 140))
                                .ColorAndOpacity(LockMuted)
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
                            [
                                SNew(STextBlock)
                                .Font(LockFont(16, true, 25))
                                .ColorAndOpacity_Lambda([this]
                                {
                                    if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                                    if (Visual.State == EPlaypenLockState::AwaitingInput) { return LockMint; }
                                    if (Visual.State == EPlaypenLockState::UnlockedBurst) { return LockGold; }
                                    return LockGold;
                                })
                                .Text_Lambda([this]
                                {
                                    if (Visual.State == EPlaypenLockState::CooldownPenalty)
                                    {
                                        return FText::FromString(FString::Printf(TEXT("LOCK JAMMED! MOM HEARD THAT!   %.1fs"), Visual.TimeRemaining));
                                    }
                                    if (Visual.State == EPlaypenLockState::UnlockedBurst)
                                    {
                                        return FText::FromString(TEXT("JAILBREAK!"));
                                    }
                                    if (Visual.State == EPlaypenLockState::ShowingCues)
                                    {
                                        return FText::FromString(TEXT("WATCH THE LULLABY..."));
                                    }
                                    return FText::FromString(FString::Printf(TEXT("REPEAT NOW!   (%d / %d)   %ds"),
                                        Visual.Progress, Visual.SequenceLength, FMath::CeilToInt32(Visual.TimeRemaining)));
                                })
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth()[MakeSlotWidget(0)]
                                + SHorizontalBox::Slot().AutoWidth()[MakeSlotWidget(1)]
                                + SHorizontalBox::Slot().AutoWidth()[MakeSlotWidget(2)]
                                + SHorizontalBox::Slot().AutoWidth()[MakeSlotWidget(3)]
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth()[MakeNoteKeyTile(1, TEXT("1"), TEXT("MOON"), TEXT("X"))]
                                + SHorizontalBox::Slot().AutoWidth()[MakeNoteKeyTile(2, TEXT("2"), TEXT("STAR"), TEXT("Y"))]
                                + SHorizontalBox::Slot().AutoWidth()[MakeNoteKeyTile(3, TEXT("3"), TEXT("CLOUD"), TEXT("B"))]
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
                            [
                                SNew(SBox)
                                .HeightOverride(4.f)
                                [
                                    SNew(SOverlay)
                                    + SOverlay::Slot()
                                    [
                                        SNew(SBorder).BorderImage(LockWhiteBrush()).BorderBackgroundColor(LockSlotDim)
                                    ]
                                    + SOverlay::Slot()
                                    [
                                        SNew(SHorizontalBox)
                                        + SHorizontalBox::Slot()
                                        .FillWidth(TAttribute<float>::CreateLambda([this]
                                        {
                                            return FMath::Clamp(Visual.TimeRatio, 0.0001f, 1.f);
                                        }))
                                        [
                                            SNew(SBorder)
                                            .BorderImage(LockWhiteBrush())
                                            .BorderBackgroundColor_Lambda([this]
                                            {
                                                if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                                                if (Visual.State == EPlaypenLockState::AwaitingInput) { return LockMint; }
                                                return LockGold;
                                            })
                                        ]
                                        + SHorizontalBox::Slot()
                                        .FillWidth(TAttribute<float>::CreateLambda([this]
                                        {
                                            return FMath::Max(0.0001f, 1.f - FMath::Clamp(Visual.TimeRatio, 0.f, 1.f));
                                        }))
                                        [SNew(SSpacer)]
                                    ]
                                ]
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
                                [SNew(SKeycapBadge).KeyLabel(FText::FromString(TEXT("1"))).Compact(true).bPressed_Lambda([this] { return bKeyOneDown; })]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 3, 0)
                                [SNew(SKeycapBadge).KeyLabel(FText::FromString(TEXT("2"))).Compact(true).bPressed_Lambda([this] { return bKeyTwoDown; })]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
                                [SNew(SKeycapBadge).KeyLabel(FText::FromString(TEXT("3"))).Compact(true).bPressed_Lambda([this] { return bKeyThreeDown; })]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
                                [SNew(STextBlock).Text(FText::FromString(TEXT("PLAY NOTES"))).Font(LockFont(11, true, 30)).ColorAndOpacity(LockMuted)]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
                                [SNew(SKeycapBadge).KeyLabel(FText::FromString(TEXT("ESC"))).Compact(true).bPressed_Lambda([this] { return bKeyEscDown; })]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                                [SNew(STextBlock).Text(FText::FromString(TEXT("OR MOVE AWAY  CANCEL"))).Font(LockFont(11, true, 30)).ColorAndOpacity(LockMuted)]
                            ]
                        ]
                    ]
                ]
            ]

            + SOverlay::Slot()
            [
                SNew(SBox)
                .Visibility_Lambda([this] { return Mode == EDisplayMode::Detained ? EVisibility::Visible : EVisibility::Collapsed; })
                [
                    SNew(SBorder)
                    .BorderImage(LockWhiteBrush())
                    .BorderBackgroundColor_Lambda([this]
                    {
                        if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                        if (Visual.State == EPlaypenLockState::ShowingCues || Visual.State == EPlaypenLockState::AwaitingInput) { return LockMint; }
                        return LockGold.CopyWithNewOpacity(0.7f);
                    })
                    .Padding(FMargin(1.5f))
                    [
                        SNew(SBorder)
                        .BorderImage(LockWhiteBrush())
                        .BorderBackgroundColor(LockCardInk)
                        .Padding(FMargin(18.f, 10.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 4)
                            [
                                SNew(STextBlock)
                                .Font(LockFont(15, true, 25))
                                .ColorAndOpacity_Lambda([this]
                                {
                                    if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                                    if (Visual.State == EPlaypenLockState::ShowingCues || Visual.State == EPlaypenLockState::AwaitingInput) { return LockMint; }
                                    return LockGold;
                                })
                                .Text_Lambda([this]
                                {
                                    if (Visual.State == EPlaypenLockState::CooldownPenalty)
                                    {
                                        return FText::FromString(TEXT("LOCK JAMMED! MOM HEARD THE ALARM!"));
                                    }
                                    if (Visual.State == EPlaypenLockState::ShowingCues || Visual.State == EPlaypenLockState::AwaitingInput)
                                    {
                                        const FString Name = RescuerName.IsEmpty() ? TEXT("A teammate") : RescuerName;
                                        return FText::FromString(FString::Printf(TEXT("RESCUE IN PROGRESS!   %s is picking the lock (%d/%d)"),
                                            *Name, Visual.Progress, Visual.SequenceLength));
                                    }
                                    return FText::FromString(TEXT("LOCKED IN THE PLAYPEN   —   A free baby must pick the Lullaby Lock"));
                                })
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
                                [
                                    SNew(SKeycapBadge)
                                    .KeyLabel(FText::FromString(TEXT("V")))
                                    .Compact(true)
                                    .Style_Lambda([this] { return bKeyVDown ? EHouseKeycapStyle::Mint : EHouseKeycapStyle::Neutral; })
                                    .bPressed_Lambda([this] { return bKeyVDown; })
                                ]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text(FText::FromString(TEXT("Hold to warn teammates over proximity voice")))
                                    .Font(LockFont(12, false))
                                    .ColorAndOpacity(LockMuted)
                                ]
                            ]
                        ]
                    ]
                ]
            ]

            + SOverlay::Slot()
            [
                SNew(SBox)
                .Visibility_Lambda([this] { return Mode == EDisplayMode::Grace ? EVisibility::Visible : EVisibility::Collapsed; })
                [
                    SNew(SBorder)
                    .BorderImage(LockWhiteBrush())
                    .BorderBackgroundColor(LockGold)
                    .Padding(FMargin(1.5f))
                    [
                        SNew(SBorder)
                        .BorderImage(LockWhiteBrush())
                        .BorderBackgroundColor(LockCardInk)
                        .Padding(FMargin(16.f, 8.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 5)
                            [
                                SNew(STextBlock)
                                .Font(LockFont(14, true, 30))
                                .ColorAndOpacity(LockGold)
                                .Text_Lambda([this]
                                {
                                    return FText::FromString(FString::Printf(TEXT("JAILBREAK BOOST!   %.1fs   (BONK IMMUNE)"), GraceRemaining));
                                })
                            ]
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(SBox)
                                .WidthOverride(240.f)
                                .HeightOverride(4.f)
                                [
                                    SNew(SOverlay)
                                    + SOverlay::Slot()
                                    [
                                        SNew(SBorder).BorderImage(LockWhiteBrush()).BorderBackgroundColor(LockSlotDim)
                                    ]
                                    + SOverlay::Slot()
                                    [
                                        SNew(SHorizontalBox)
                                        + SHorizontalBox::Slot()
                                        .FillWidth(TAttribute<float>::CreateLambda([this]
                                        {
                                            return FMath::Clamp(GraceRemaining / HousePlaypenTiming::JailbreakGrace, 0.0001f, 1.f);
                                        }))
                                        [
                                            SNew(SBorder).BorderImage(LockWhiteBrush()).BorderBackgroundColor(LockGold)
                                        ]
                                        + SHorizontalBox::Slot()
                                        .FillWidth(TAttribute<float>::CreateLambda([this]
                                        {
                                            return FMath::Max(0.0001f, 1.f - FMath::Clamp(GraceRemaining / HousePlaypenTiming::JailbreakGrace, 0.f, 1.f));
                                        }))
                                        [SNew(SSpacer)]
                                    ]
                                ]
                            ]
                        ]
                    ]
                ]
            ]
        ]
    ];
}

void SHouseLullabyLockWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Mode = EDisplayMode::Hidden;

    AHouseHUD* HUD = OwnerHUD.Get();
    const APlayerController* PC = HUD ? HUD->GetOwningPlayerController() : nullptr;
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const AHouseGameState* GameState = World ? World->GetGameState<AHouseGameState>() : nullptr;
    if (!PC || !World || !GameState || GameState->Round.Phase != EHousePhase::Hunt)
    {
        return;
    }

    AHouseHider* Hider = Cast<AHouseHider>(PC->GetPawn());
    if (!Hider)
    {
        return;
    }

    bKeyOneDown = PC->IsInputKeyDown(EKeys::One);
    bKeyTwoDown = PC->IsInputKeyDown(EKeys::Two);
    bKeyThreeDown = PC->IsInputKeyDown(EKeys::Three);
    bKeyEDown = PC->IsInputKeyDown(EKeys::E);
    bKeyEscDown = PC->IsInputKeyDown(EKeys::Escape);
    bKeyVDown = PC->IsInputKeyDown(EKeys::V);

    const double LocalNow = World->GetTimeSeconds();
    const bool bCaged = Hider->Detention == EHouseDetention::Caged;
    if (!bCaged && Hider->Detention != EHouseDetention::Free)
    {
        return;
    }

    const AHouseHUD::FPlaypenPrompt& Playpen = HUD->GetPlaypenPrompt(*Hider);
    const AHouseCage* Cage = Playpen.Cage.Get();
    if (Cage && (bCaged || Playpen.bSolving || Playpen.PrisonerCount > 0))
    {
        Mode = bCaged ? EDisplayMode::Detained : (Playpen.bSolving ? EDisplayMode::Solver : EDisplayMode::Prompt);
        Visual = Cage->LockVisual(LocalNow);
        Sequence = Cage->GetLockData().Sequence;
        PrisonerCount = Playpen.PrisonerCount;
        const AHouseHider* Rescuer = Playpen.bSolving ? nullptr : Cage->GetLockData().ActiveRescuer.Get();
        const APlayerState* PS = Rescuer ? Rescuer->GetPlayerState() : nullptr;
        RescuerName = PS ? PS->GetPlayerName() : FString();
        return;
    }
    if (bCaged)
    {
        Mode = EDisplayMode::Detained;
        Visual = {};
        PrisonerCount = 0;
        Sequence.Reset();
        RescuerName.Reset();
        return;
    }

    if (Hider->HasJailbreakGrace())
    {
        Mode = EDisplayMode::Grace;
        GraceRemaining = Hider->GetJailbreakGraceRemaining();
    }
}
