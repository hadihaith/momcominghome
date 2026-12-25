#include "HouseTutorialWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HouseHUD.h"
#include "HouseBindings.h"
#include "HouseKeycapWidget.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr int32 LessonCount = static_cast<int32>(EHouseTutorialStep::Done) - static_cast<int32>(EHouseTutorialStep::Scramble);
    const FLinearColor ConfettiColors[] = {HouseHud::Gold, HouseHud::Coral, HouseHud::Mint, HouseHud::Cream, FLinearColor(0.48f, 0.56f, 1.f), FLinearColor(1.f, 0.45f, 0.72f)};
    constexpr float PopSeconds = 0.35f;

    TSharedRef<STextBlock> Words(const TCHAR* Text, const FSlateFontInfo& Font, const FLinearColor& Color)
    {
        return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font).ColorAndOpacity(Color);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Confetti and splash
// ---------------------------------------------------------------------------------------------------------------

void SHouseTutorialFx::Burst(const FVector2f Place, const int32 Count, const float Speed)
{
    constexpr int32 MaxBits = 220;
    for (int32 Index = 0; Index < Count && Bits.Num() < MaxBits; ++Index)
    {
        const float Angle = FMath::FRandRange(0.f, UE_TWO_PI);
        const float Pace = Speed * FMath::FRandRange(0.35f, 1.f);
        FBit& Bit = Bits.AddDefaulted_GetRef();
        Bit.Place = Place;
        Bit.Speed = FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Pace - FVector2f(0.f, 0.45f * Speed);
        Bit.Color = ConfettiColors[FMath::RandHelper(UE_ARRAY_COUNT(ConfettiColors))];
        Bit.Size = FMath::FRandRange(5.f, 10.f);
        Bit.Spin = FMath::FRandRange(4.f, 12.f);
        Bit.Life = FMath::FRandRange(0.8f, 1.7f);
    }
}

void SHouseTutorialFx::Advance(const FHouseHudView&, const AHouseHUD& HUD, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    for (FBit& Bit : Bits)
    {
        Bit.Age += DeltaSeconds;
        Bit.Speed.X *= FMath::Exp(-1.6f * DeltaSeconds);
        Bit.Speed.Y += 620.f * DeltaSeconds;
        Bit.Speed.Y = FMath::Min(Bit.Speed.Y, 300.f);
        Bit.Place += Bit.Speed * DeltaSeconds;
    }
    Bits.RemoveAllSwap([](const FBit& Bit) { return Bit.Age >= Bit.Life; });
    const UHouseTutorialDirector* Director = UHouseTutorialDirector::Get(HUD.GetWorld());
    Splash = Director ? Director->GetSplash() : FHouseTutorialSplash();
}

void SHouseTutorialFx::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    const FVector2f Size = Painter.GetSize();
    if (Splash.IsOn())
    {
        const float In = FMath::Clamp(Splash.Age / FHouseTutorialSplash::CoverSeconds, 0.f, 1.f);
        const float Out = FMath::Clamp((FHouseTutorialSplash::TotalSeconds - Splash.Age) / (FHouseTutorialSplash::TotalSeconds - FHouseTutorialSplash::LeaveAt), 0.f, 1.f);
        const FVector2f Middle = 0.5f * Size;
        const FLinearColor Accent = Splash.bMom ? Coral : Gold;
        // The curtain is shut before anybody is swapped behind it.
        const FHouseHudPainter Curtain = Painter.Group(FVector2f::ZeroVector, 1.f, FVector2f::ZeroVector, FMath::Min(In * 1.4f, Out));
        Curtain.Box(FVector2f::ZeroVector, Size, 0.f, Ink);
        // Slow rays turn behind the title.
        for (int32 Index = 0; Index < 12; ++Index)
        {
            const float Angle = static_cast<float>(Time) * 0.25f + UE_TWO_PI * Index / 12.f;
            const FVector2f Way(FMath::Cos(Angle), FMath::Sin(Angle));
            Curtain.Above(1).Stroke(Middle + Way * 190.f, Middle + Way * 0.8f * Size.X, 46.f, Accent.CopyWithNewOpacity(0.10f));
        }
        const float Pop = 0.4f + 0.6f * EaseOutBack(In);
        const FHouseHudPainter Front = Painter.Above(3).Group(FVector2f::ZeroVector, Pop, Middle, FMath::Min(In, Out));
        Front.Disc(Middle - FVector2f(0.f, 118.f), 62.f, Accent.CopyWithNewOpacity(0.18f), Accent, 3.f);
        Front.Above(1).Icon(Splash.Icon, Middle - FVector2f(0.f, 118.f), 74.f, Accent, 7.f * FMath::Sin(static_cast<float>(Time) * 5.f));
        Front.Above(1).Text(Splash.Title, TitleFont(74, 4), Middle, Cream, FHouseHudPainter::EAlign::Center);
        Front.Above(1).Text(Splash.Subtitle, BodyFont(22), Middle + FVector2f(0.f, 68.f), Accent, FHouseHudPainter::EAlign::Center);
    }
    const FHouseHudPainter Party = Painter.Above(6);
    for (const FBit& Bit : Bits)
    {
        // Turning over in the air: the paper narrows and widens.
        const FVector2f Paper(Bit.Size * FMath::Max(0.2f, FMath::Abs(FMath::Cos(Bit.Age * Bit.Spin))), Bit.Size * 1.5f);
        Party.Box(Bit.Place - 0.5f * Paper, Paper, 1.5f, Bit.Color.CopyWithNewOpacity(FMath::Clamp(3.f * (1.f - Bit.Age / Bit.Life), 0.f, 1.f)));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The cards
// ---------------------------------------------------------------------------------------------------------------

void SHouseTutorialWidget::Construct(const FArguments& InArgs)
{
    using namespace HouseHud;
    OwnerHUD = InArgs._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);
    CardBrush.OutlineSettings.Color = FSlateColor(HouseHud::Line);
    CardBrush.OutlineSettings.Width = 1.5f;
    CalloutBrush.OutlineSettings.Color = FSlateColor(Coral);
    CalloutBrush.OutlineSettings.Width = 3.f;
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [SNew(SHouseSafeZoneContainer)[SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(28.f, 26.f))[BuildCard()]]]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 0.f, 0.f, 190.f)
        [
            SNew(SBorder).BorderImage(&CalloutBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(0.9f)).Padding(FMargin(26.f, 14.f))
            .Visibility_Lambda([this] { return bSlipperComing ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            .RenderTransformPivot(FVector2D(0.5, 0.5))
            .RenderTransform_Lambda([this] { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(1.f + 0.07f * Pulse(Time, 3.f))); })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
                [
                    SNew(SBox).WidthOverride(46.f).HeightOverride(46.f)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SKeycapBadge).Action(EHouseAction::Roll).Style(EHouseKeycapStyle::Danger)]]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(TEXT("DODGE ROLL!"), TitleFont(38), Cream)]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[BuildFinish()]
        + SOverlay::Slot()[SAssignNew(Fx, SHouseTutorialFx)]
    ];
}

const UHouseTutorialDirector* SHouseTutorialWidget::GetDirector() const
{
    const AHouseHUD* HUD = OwnerHUD.Get();
    return HUD ? UHouseTutorialDirector::Get(HUD->GetWorld()) : nullptr;
}

FLinearColor SHouseTutorialWidget::GetAccent() const { return UHouseTutorialDirector::IsMomStep(Step) ? HouseHud::Coral : HouseHud::Gold; }

TSharedRef<SWidget> SHouseTutorialWidget::BuildCard()
{
    using namespace HouseHud;
    const TSharedRef<SHorizontalBox> Dots = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < LessonCount; ++Index)
    {
        const EHouseTutorialStep Lesson = static_cast<EHouseTutorialStep>(static_cast<int32>(EHouseTutorialStep::Scramble) + Index);
        Dots->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
        [
            SNew(SBox).HeightOverride(8.f).WidthOverride_Lambda([this, Lesson] { return Step == Lesson ? 22.f : 8.f; })
            [
                SNew(SImage).Image(GetRoundBrush(4)).ColorAndOpacity_Lambda([this, Lesson]
                {
                    return Step == Lesson ? GetAccent() : Lesson < Step ? Mint : Muted.CopyWithNewOpacity(0.35f);
                })
            ]
        ];
    }
    return SNew(SBorder).BorderImage(&CardBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(PanelOpacity)).Padding(FMargin(20.f, 16.f))
        .Visibility_Lambda([this] { return Step != EHouseTutorialStep::Waiting && !IsFinished() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        .RenderTransform_Lambda([this] { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(-60.f * (1.f - EaseOut(CardAge / 0.3f)), 0.f))); })
        .ColorAndOpacity_Lambda([this] { return FLinearColor(1.f, 1.f, 1.f, EaseOut(CardAge / 0.3f)); })
        [
            SNew(SBox).WidthOverride(350.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[SAssignNew(Act, STextBlock).Font(BodyFont(FHouseUIStyle::SmallestText))]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Dots]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 10)
                [SAssignNew(Title, STextBlock).Font(TitleFont(25)).ColorAndOpacity_Lambda([this] { return FSlateColor(GetAccent()); })]
                + SVerticalBox::Slot().AutoHeight()[SAssignNew(Lines, SVerticalBox)]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
                [
                    SAssignNew(Hint, STextBlock).Font(BodyFont(14)).ColorAndOpacity(Amber).AutoWrapText(true)
                    .Visibility_Lambda([this] { return Hint->GetText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 20, 0)[SKeycapBadge::MakeHint({EHouseAction::SkipStep}, FText::FromString(TEXT("SKIP STEP")), BodyFont(FHouseUIStyle::SmallestText), Muted)]
                    + SHorizontalBox::Slot().AutoWidth()[SKeycapBadge::MakeHint({EHouseAction::Menu}, FText::FromString(TEXT("MENU")), BodyFont(FHouseUIStyle::SmallestText), Muted)]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseTutorialWidget::BuildRow(const FHouseTutorialTask& Task, const int32 Index)
{
    using namespace HouseHud;
    const auto IsDone = [this, Index] { return Rows.IsValidIndex(Index) && Rows[Index].DoneAge >= 0.f; };
    const TSharedRef<SOverlay> Check = SNew(SOverlay)
        + SOverlay::Slot()
        [SNew(SImage).Image(GetRoundBrush(12)).ColorAndOpacity_Lambda([IsDone] { return IsDone() ? Mint : Muted.CopyWithNewOpacity(0.28f); })]
        + SOverlay::Slot().Padding(4.f)
        [
            SNew(SImage).Image(GetIcon(EHouseIcon::Star)).ColorAndOpacity(Ink)
            .Visibility_Lambda([IsDone] { return IsDone() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        ];
    Check->SetRenderTransformPivot(FVector2D(0.5, 0.5));
    Check->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([this, Index]
    {
        const float Age = Rows.IsValidIndex(Index) ? Rows[Index].DoneAge : -1.f;
        return TOptional<FSlateRenderTransform>(FSlateRenderTransform(Age < 0.f || Age >= PopSeconds ? 1.f : 0.3f + 0.7f * EaseOutBack(Age / PopSeconds)));
    }));
    Rows[Index].Check = Check;
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 11, 0)[SNew(SBox).WidthOverride(24.f).HeightOverride(24.f)[Check]]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)[SKeycapBadge::MakeRow(Task.Keys, true, EHouseKeycapStyle::Highlight)]
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
        [
            SNew(STextBlock).Text(FText::FromString(Task.Text)).Font(BodyFont(16)).AutoWrapText(true)
            .ColorAndOpacity_Lambda([IsDone] { return FSlateColor(IsDone() ? Mint : Cream); })
        ];
}

TSharedRef<SWidget> SHouseTutorialWidget::BuildFinish()
{
    using namespace HouseHud;
    const auto Choice = [](const EHouseAction Key, const TCHAR* Text, const FLinearColor& Color)
    {
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[SKeycapBadge::MakeRow({Key}, false, EHouseKeycapStyle::Highlight)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Text, TitleFont(17), Color)];
    };
    return SNew(SBorder).BorderImage(&CardBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(0.93f)).Padding(FMargin(52.f, 34.f))
        .Visibility_Lambda([this] { return IsFinished() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        .RenderTransformPivot(FVector2D(0.5, 0.5))
        .RenderTransform_Lambda([this] { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(0.6f + 0.4f * EaseOutBack(FinishAge / 0.45f))); })
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 12)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(SImage).Image(GetIcon(EHouseIcon::Star)).DesiredSizeOverride(FVector2D(38, 38)).ColorAndOpacity(Gold)]
                + SHorizontalBox::Slot().AutoWidth().Padding(12, 0)[SNew(SImage).Image(GetIcon(EHouseIcon::Star)).DesiredSizeOverride(FVector2D(60, 60)).ColorAndOpacity(Gold)]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[SNew(SImage).Image(GetIcon(EHouseIcon::Star)).DesiredSizeOverride(FVector2D(38, 38)).ColorAndOpacity(Gold)]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(TEXT("READY FOR BEDTIME CHAOS!"), TitleFont(42), Cream)]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 26)[Words(TEXT("Boot camp complete!"), BodyFont(18), Gold)]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 34, 0)[Choice(EHouseAction::Confirm, TEXT("RETURN TO HOME SCREEN"), Cream)]
                + SHorizontalBox::Slot().AutoWidth()[Choice(EHouseAction::Restart, TEXT("REPLAY TUTORIAL"), Muted)]
            ]
        ];
}

void SHouseTutorialWidget::WriteCard(const UHouseTutorialDirector& Director)
{
    using namespace HouseHud;
    Written = Director.GetRevision();
    CardAge = 0.f;
    Title->SetText(FText::FromString(UHouseTutorialDirector::GetTitle(Step)));
    Act->SetText(FText::FromString(UHouseTutorialDirector::IsMomStep(Step) ? TEXT("PART 2: BE MOM") : TEXT("PART 1: BE A KID")));
    Act->SetColorAndOpacity(Muted);
    Lines->ClearChildren();
    Rows.Reset();
    Rows.SetNum(Director.GetTasks().Num());
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        Lines->AddSlot().AutoHeight().Padding(0, 0, 0, 9)[BuildRow(Director.GetTasks()[Index], Index)];
    }
}

FVector2f SHouseTutorialWidget::FindPlace(const SWidget& Widget) const
{
    return FVector2f(Fx->GetCachedGeometry().AbsoluteToLocal(Widget.GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f))));
}

void SHouseTutorialWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Time += InDeltaTime;
    CardAge += InDeltaTime;
    const UHouseTutorialDirector* Director = GetDirector();
    if (!Director)
    {
        Step = EHouseTutorialStep::Waiting;
        return;
    }
    Step = Director->GetStep();
    bSlipperComing = Director->IsSlipperComing();
    if (Written != Director->GetRevision()) { WriteCard(*Director); }
    if (Hint->GetText().ToString() != Director->GetHint()) { Hint->SetText(FText::FromString(Director->GetHint())); }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        FRow& Row = Rows[Index];
        if (Row.DoneAge >= 0.f)
        {
            Row.DoneAge += InDeltaTime;
        }
        else if (Director->GetTasks()[Index].bDone)
        {
            Row.DoneAge = 0.f;
            Fx->Burst(FindPlace(*Row.Check), Index + 1 == Rows.Num() ? 60 : 26, 330.f);
        }
    }
    if (!IsFinished())
    {
        FinishAge = 0.f;
        NextRain = 0.f;
    }
    else
    {
        FinishAge += InDeltaTime;
        NextRain -= InDeltaTime;
        if (NextRain <= 0.f)
        {
            constexpr float RainEvery = 0.35f;
            NextRain = RainEvery;
            const FVector2f Size = AllottedGeometry.GetLocalSize();
            Fx->Burst(FVector2f(FMath::FRandRange(0.15f, 0.85f) * Size.X, FMath::FRandRange(0.08f, 0.3f) * Size.Y), 18, 360.f);
        }
    }
    Fx->Advance(View, *OwnerHUD, InDeltaTime);
}
