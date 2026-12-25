#include "HouseLullabyLockWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseHudPaint.h"
#include "HouseBindings.h"
#include "HouseKeycapWidget.h"
#include "HousePlayerState.h"
#include "InputCoreTypes.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor LockCardInk = HouseHud::Ink.CopyWithNewOpacity(0.92f);
    const FLinearColor LockPanelInk(0.065f, 0.034f, 0.090f, 0.94f);
    const FLinearColor LockBorderIdle(0.46f, 0.34f, 0.36f, 0.58f);
    const FLinearColor LockCream = HouseHud::Cream;
    const FLinearColor LockGold = HouseHud::Gold;
    const FLinearColor LockMint = HouseHud::Mint;
    const FLinearColor LockRose = HouseHud::Coral;
    const FLinearColor LockMuted = HouseHud::Muted;
    const FLinearColor LockSlotDim(0.120f, 0.070f, 0.150f, 0.95f);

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
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            static constexpr EHouseIcon Notes[] = {EHouseIcon::Moon, EHouseIcon::Star, EHouseIcon::Cloud};
            const FHouseHudPainter Painter(Geometry, Elements, Layer, Style);
            const FVector2f Middle = 0.5f * Painter.GetSize();
            const float Side = 2.f * FMath::Min(Middle.X, Middle.Y);
            const uint8 Note = NoteAttr.Get(0);
            if (Note >= 1 && Note <= UE_ARRAY_COUNT(Notes))
            {
                Painter.Icon(Notes[Note - 1], Middle, Side, ColorAttr.Get(LockCream));
            }
            else
            {
                Painter.Disc(Middle, 0.16f * Side, ColorAttr.Get(LockCream));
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
                .BorderImage(HouseHud::GetRoundBrush(8))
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
                    .BorderImage(HouseHud::GetRoundBrush(8))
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

    auto MakeNoteKeyTile = [this](uint8 NoteValue, const EHouseAction Action, const TCHAR* NameText)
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
                .BorderImage(HouseHud::GetRoundBrush(12))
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
                    .BorderImage(HouseHud::GetRoundBrush(12))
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
                                .Action(Action)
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
                                .Font(HouseHud::TitleFont(15))
                                .ColorAndOpacity(LockCream)
                            ]
                        ]
                    ]
                ]
            ];
    };

    const TSharedRef<SHorizontalBox> Slots = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < HousePlaypenTiming::MaxCues; ++Index) { Slots->AddSlot().AutoWidth()[MakeSlotWidget(Index)]; }

    ChildSlot
    [
        SNew(SHouseSafeZoneContainer)
        [SNew(SBox)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Bottom)
        .Padding(FMargin(0.f, 0.f, 0.f, 74.f))
        .Visibility_Lambda([this] { return Mode == EDisplayMode::Hidden ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
        [
            SNew(SOverlay)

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
                    .BorderImage(HouseHud::GetRoundBrush(16))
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
                        .BorderImage(HouseHud::GetRoundBrush(14))
                        .BorderBackgroundColor(LockCardInk)
                        .Padding(FMargin(18.f, 12.f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
                            [
                                SNew(STextBlock)
                                .Font(HouseHud::TitleFont(16))
                                .ColorAndOpacity_Lambda([this]
                                {
                                    if (Visual.State == EPlaypenLockState::CooldownPenalty) { return LockRose; }
                                    if (Visual.State == EPlaypenLockState::AwaitingInput) { return LockMint; }
                                    if (Visual.State == EPlaypenLockState::UnlockedBurst) { return LockGold; }
                                    return LockGold;
                                })
                                .Text_Lambda([this] { return StatusLine; })
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 10)
                            [
                                Slots
                            ]
                            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 8)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().AutoWidth()[MakeNoteKeyTile(1, EHouseAction::Note1, TEXT("MOON"))]
                                + SHorizontalBox::Slot().AutoWidth()[MakeNoteKeyTile(2, EHouseAction::Note2, TEXT("STAR"))]
                                + SHorizontalBox::Slot().AutoWidth()[MakeNoteKeyTile(3, EHouseAction::Note3, TEXT("CLOUD"))]
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
                            [
                                SNew(SBox)
                                .HeightOverride(4.f)
                                [
                                    SNew(SOverlay)
                                    + SOverlay::Slot()
                                    [
                                        SNew(SBorder).BorderImage(HouseHud::GetRoundBrush(4)).BorderBackgroundColor(LockSlotDim)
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
                                            .BorderImage(HouseHud::GetRoundBrush(4))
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
                    .BorderImage(HouseHud::GetRoundBrush(14))
                    .BorderBackgroundColor_Lambda([this]
                    {
                        const FLinearColor& Rim = Visual.State == EPlaypenLockState::CooldownPenalty ? LockRose : LockGold;
                        return Rim.CopyWithNewOpacity(0.35f + 0.5f * HouseHud::Pulse(FPlatformTime::Seconds(), HouseHud::RescuePulse));
                    })
                    .Padding(FMargin(1.5f))
                    [
                        SNew(SBorder)
                        .BorderImage(HouseHud::GetRoundBrush(12))
                        .BorderBackgroundColor(LockCardInk)
                        .Padding(FMargin(11.f, 3.f))
                        [
                            SNew(STextBlock)
                            .Font(HouseHud::TitleFont(FHouseUIStyle::SmallestText))
                            .ColorAndOpacity_Lambda([this] { return Visual.State == EPlaypenLockState::CooldownPenalty ? LockRose : LockGold; })
                            .Text_Lambda([this] { return StatusLine; })
                        ]
                    ]
                ]
            ]
        ]]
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

    bKeyOneDown = HouseKeys::IsDown(*PC, EHouseAction::Note1);
    bKeyTwoDown = HouseKeys::IsDown(*PC, EHouseAction::Note2);
    bKeyThreeDown = HouseKeys::IsDown(*PC, EHouseAction::Note3);

    const double LocalNow = World->GetTimeSeconds();
    const bool bCaged = Hider->Detention == EHouseDetention::Caged;
    if (!bCaged && Hider->Detention != EHouseDetention::Free)
    {
        return;
    }
    if (const AHousePlayerState* Player = Hider->GetPlayerState<AHousePlayerState>(); bCaged && Player && Player->SwitchesSidesAt > 0.0)
    {
        // Tattletale: nobody is coming.
        return;
    }

    // The way in is a key prompt like any other: see SHouseControlsHudWidget. A captive only hears of it when somebody is at the lock.
    const AHouseHUD::FPlaypenPrompt& Playpen = HUD->GetPlaypenPrompt(*Hider);
    const AHouseCage* Cage = Playpen.Cage.Get();
    if (!Cage || (!bCaged && !Playpen.bSolving))
    {
        return;
    }
    Visual = Cage->LockVisual(LocalNow);
    if (bCaged && (Visual.State == EPlaypenLockState::Idle || HUD->IsPauseOpen()))
    {
        return;
    }
    Mode = bCaged ? EDisplayMode::Detained : EDisplayMode::Solver;
    Sequence = Cage->GetLockData().Sequence;
    UpdateStatusLine();
}

void SHouseLullabyLockWidget::UpdateStatusLine()
{
    const bool bJammed = Visual.State == EPlaypenLockState::CooldownPenalty;
    // Whole tenths while it is jammed, whole seconds while notes are due, and nothing otherwise.
    const int32 Countdown = bJammed ? FMath::CeilToInt32(Visual.TimeRemaining * 10.f)
        : Mode == EDisplayMode::Solver && Visual.State == EPlaypenLockState::AwaitingInput ? FMath::CeilToInt32(Visual.TimeRemaining) : 0;
    const FStatusKey Key{Mode, Visual.State, Countdown};
    if (Key == StatusKey)
    {
        return;
    }
    StatusKey = Key;
    StatusLine = FText::FromString(bJammed ? FString::Printf(TEXT("JAMMED %.1fs"), Countdown / 10.f)
        : Visual.State == EPlaypenLockState::UnlockedBurst ? FString(TEXT("JAILBREAK!"))
        : Mode == EDisplayMode::Detained ? FString(TEXT("RESCUE IN PROGRESS!"))
        : Visual.State == EPlaypenLockState::ShowingCues ? FString(TEXT("WATCH..."))
        : FString::Printf(TEXT("REPEAT! %ds"), Countdown));
}
