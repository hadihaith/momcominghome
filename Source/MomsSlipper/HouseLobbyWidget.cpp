#include "HouseLobbyWidget.h"
#include "HouseBots.h"
#include "HouseChaosEvents.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseMatchRules.h"
#include "HouseHUD.h"
#include "HouseBindings.h"
#include "HouseInputDevice.h"
#include "HouseKeycapWidget.h"
#include "HousePlayerState.h"
#include "HouseRulesConfig.h"
#include "HouseSocialSettings.h"
#include "HouseGuideWidget.h"
#include "HouseSettingsPanel.h"
#include "HouseVoiceClips.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Rendering/DrawElementTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widgets/SWindow.h"
#endif

namespace
{
    using HouseMenu::Text;
    using HouseMenu::Font;
    using HouseMenu::Label;

    /** The line about a new Mom has her real name in it, whoever that is and whether or not they have arrived here yet. */
    FString HideNames(const FString& Line)
    {
        return FHouseSocialSettings::Get().HidesLobbyNames() && Line.EndsWith(HouseMatch::IsNowMom) ? FString(TEXT("There is a new Mom!")) : Line;
    }

    /** An eye that gets a strike through it while Streamer Mode hides the code. */
    class SStreamerEye : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SStreamerEye) {} SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(24.0, 18.0); }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const bool bHidden = FHouseSocialSettings::Get().bStreamerMode;
            const FLinearColor Color = bHidden ? HouseMenu::Gold : HouseMenu::Cream;
            const FVector2f Size = Geometry.GetLocalSize();
            const FVector2f Middle = Size * .5f;
            const FVector2f Half(11.f, 6.f);
            constexpr int32 Segments = 14;
            TArray<FVector2f> Lid;
            for (int32 Index = 0; Index <= Segments * 2; ++Index)
            {
                const bool bLower = Index > Segments;
                const float Across = bLower ? 2.f - static_cast<float>(Index) / Segments : static_cast<float>(Index) / Segments;
                const float Bulge = FMath::Sin(Across * UE_PI) * (bLower ? 1.f : -1.f);
                Lid.Emplace(Middle.X + (Across * 2.f - 1.f) * Half.X, Middle.Y + Bulge * Half.Y);
            }
            TArray<FVector2f> Pupil;
            for (int32 Index = 0; Index <= Segments; ++Index)
            {
                const float Angle = UE_TWO_PI * Index / Segments;
                Pupil.Emplace(Middle.X + FMath::Cos(Angle) * 2.4f, Middle.Y + FMath::Sin(Angle) * 2.4f);
            }
            const FPaintGeometry Paint = Geometry.ToPaintGeometry();
            FSlateDrawElement::MakeLines(Elements, Layer, Paint, MoveTemp(Lid), ESlateDrawEffect::None, Color, true, 1.6f);
            FSlateDrawElement::MakeLines(Elements, Layer, Paint, MoveTemp(Pupil), ESlateDrawEffect::None, Color, true, 2.4f);
            if (bHidden)
            {
                TArray<FVector2f> Strike{Middle + FVector2f(-8.f, 8.f), Middle + FVector2f(8.f, -8.f)};
                FSlateDrawElement::MakeLines(Elements, Layer + 1, Paint, MoveTemp(Strike), ESlateDrawEffect::None, Color, true, 2.f);
            }
            return Layer + 1;
        }
    };

    /** What the microphone hears right now, under a ring that runs out with the five seconds. */
    class SClipMeter : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SClipMeter) {}
            SLATE_ATTRIBUTE(float, Seconds)
            SLATE_ATTRIBUTE(float, Level)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args)
        {
            Seconds = Args._Seconds;
            Level = Args._Level;
            Segment = FSlateRoundedBoxBrush(FLinearColor::White, 2.f);
        }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(190.0, 24.0); }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const FVector2f Size = Geometry.GetLocalSize();
            const FPaintGeometry Whole = Geometry.ToPaintGeometry();
            const float Left = FMath::Clamp(1.f - Seconds.Get() / HouseClipTuning::MaxSeconds, 0.f, 1.f);
            const FLinearColor RingColor = Left < .2f ? HouseMenu::Coral : HouseMenu::Gold;
            const FVector2f Middle(12.f, Size.Y * .5f);
            auto Arc = [&](const float Share, const FLinearColor& Color, const int32 OnLayer)
            {
                constexpr int32 Segments = 36;
                const int32 Count = FMath::CeilToInt32(Segments * Share);
                if (Count < 1) { return; }
                TArray<FVector2f> Points;
                for (int32 Index = 0; Index <= Count; ++Index)
                {
                    const float Angle = -UE_HALF_PI + UE_TWO_PI * FMath::Min(Share, static_cast<float>(Index) / Segments);
                    Points.Emplace(Middle + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * 9.f);
                }
                FSlateDrawElement::MakeLines(Elements, OnLayer, Whole, MoveTemp(Points), ESlateDrawEffect::None, Color, true, 3.f);
            };
            Arc(1.f, HouseMenu::Muted.CopyWithNewOpacity(.25f), Layer);
            Arc(Left, RingColor, Layer + 1);

            constexpr int32 Bars = 16;
            const float Start = 78.f;
            const float Step = (Size.X - Start) / Bars;
            const int32 Lit = FMath::RoundToInt32(FMath::Clamp(Level.Get(), 0.f, 1.f) * Bars);
            for (int32 Bar = 0; Bar < Bars; ++Bar)
            {
                const FLinearColor Color = Bar >= Lit ? HouseMenu::Muted.CopyWithNewOpacity(.22f) : Bar >= 13 ? HouseMenu::Coral : Bar >= 10 ? HouseMenu::Gold : HouseMenu::Mint;
                FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(Step - 2.f, 12.f), FSlateLayoutTransform(FVector2f(Start + Bar * Step, Size.Y * .5f - 6.f))),
                    &Segment, ESlateDrawEffect::None, Color);
            }
            static const FSlateFontInfo Digits = Font(14, true);
            FSlateDrawElement::MakeText(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2f(50.f, 18.f), FSlateLayoutTransform(FVector2f(30.f, Size.Y * .5f - 10.f))),
                FString::Printf(TEXT("%.1f s"), Left * HouseClipTuning::MaxSeconds), Digits, ESlateDrawEffect::None, RingColor);
            return Layer + 1;
        }

    private:
        TAttribute<float> Seconds;
        TAttribute<float> Level;
        FSlateBrush Segment;
    };

    /**
     * The Tactical Slipper in the title: it bobs on its toe, and spins with a pop of stars when somebody clicks it.
     * Purely decorative, so the whole title around it is the click target.
     */
    class STitleSlipper : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(STitleSlipper) {} SLATE_END_ARGS()
        void Construct(const FArguments&) { SetCanTick(true); }
        void Pop()
        {
            PopAge = 0.f;
            ++Pops;
        }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(96.0, 62.0); }
        virtual void Tick(const FGeometry& Geometry, const double Time, const float Delta) override
        {
            SLeafWidget::Tick(Geometry, Time, Delta);
            Clock += Delta;
            PopAge += Delta;
            Invalidate(EInvalidateWidgetReason::Paint);
        }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            const FVector2f Middle = Geometry.GetLocalSize() * .5f;
            const float Excited = FMath::Exp(-3.2f * PopAge);
            // Two patient taps, then a rest.
            const float Beat = FMath::Fmod(Clock, 2.6f);
            const float Tap = Beat < .9f ? FMath::Abs(FMath::Sin(Beat / .9f * UE_TWO_PI)) : 0.f;
            const float Spin = PopAge < .7f ? UE_TWO_PI * (1.f - FMath::Pow(1.f - PopAge / .7f, 3.f)) : 0.f;
            const float Angle = FMath::DegreesToRadians(-30.f + 13.f * Tap + 4.f * FMath::Sin(Clock * 1.3f)) + Spin;
            const FVector2f Lift(0.f, 2.5f * FMath::Sin(Clock * 1.7f) - 5.f * Tap - 26.f * Excited * FMath::Abs(FMath::Sin(PopAge * 7.f)));
            const float Size = 1.f + .22f * Excited * FMath::Cos(PopAge * 17.f);
            const auto Map = [&](const FVector2f& Point, const FVector2f& Offset)
            {
                const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
                return Middle + Lift + Offset + FVector2f(Point.X * C - Point.Y * S, Point.X * S + Point.Y * C) * Size;
            };
            const float Alpha = Style.GetColorAndOpacityTint().A;
            const auto Shape = [&](const TArray<FVector2f>& Outline, const FLinearColor& Color, const FVector2f& Offset)
            {
                TArray<FVector2f> Points;
                for (const FVector2f& Point : Outline) { Points.Add(Map(Point, Offset)); }
                Fill(Elements, Layer++, Geometry, Points, Color.CopyWithNewOpacity(Color.A * Alpha));
            };
            // Seen from above, toe to the right: narrow heel, pinched waist, broad toes.
            const auto Sole = [](const float Inset)
            {
                TArray<FVector2f> Points;
                for (int32 Index = 0; Index < 40; ++Index)
                {
                    const float Around = UE_TWO_PI * Index / 40;
                    const float Along = FMath::Cos(Around);
                    const float Half = (18.5f + 2.5f * Along - 3.5f * FMath::Exp(-FMath::Square((Along + .12f) / .34f))) - Inset;
                    Points.Emplace(Along * (46.f - Inset), FMath::Sign(FMath::Sin(Around)) * FMath::Pow(FMath::Abs(FMath::Sin(Around)), .8f) * Half);
                }
                return Points;
            };
            // A fat strap across the toes, bulging past the sole on both sides.
            TArray<FVector2f> Strap;
            for (int32 Index = 0; Index <= 8; ++Index) { Strap.Emplace(11.f - 4.f * FMath::Sin(UE_PI * Index / 8.f), -21.f + 42.f * Index / 8.f); }
            for (int32 Index = 8; Index >= 0; --Index) { Strap.Emplace(30.f - 3.f * FMath::Sin(UE_PI * Index / 8.f), -23.f + 46.f * Index / 8.f); }
            Shape(Sole(-1.5f), HouseMenu::Ink.CopyWithNewOpacity(.8f), FVector2f(2, 5));
            Shape(Sole(0.f), HouseMenu::Gold, FVector2f::ZeroVector);
            Shape(Sole(4.5f), HouseMenu::Cream, FVector2f::ZeroVector);
            Shape(Strap, HouseMenu::Ink.CopyWithNewOpacity(.35f), FVector2f(-2, 3));
            Shape(Strap, HouseMenu::Coral, FVector2f::ZeroVector);
            if (PopAge < .8f)
            {
                const FLinearColor Colors[] = {HouseMenu::Gold, HouseMenu::Coral, HouseMenu::Mint, HouseMenu::Cream};
                const float Fly = 1.f - FMath::Pow(1.f - PopAge / .8f, 2.6f);
                for (int32 Star = 0; Star < 12; ++Star)
                {
                    const float Way = UE_TWO_PI * (Star + .35f * (Pops % 3)) / 12.f;
                    const FVector2f At = Middle + FVector2f(FMath::Cos(Way) * 92.f, FMath::Sin(Way) * 62.f) * Fly * ((Star % 2) ? 1.f : .68f) + FVector2f(0, 30.f * Fly * Fly);
                    const float Radius = ((Star % 3) ? 6.f : 9.f) * (1.f - PopAge / .8f);
                    TArray<FVector2f> Points;
                    for (int32 Tip = 0; Tip < 10; ++Tip)
                    {
                        const float Around = UE_TWO_PI * Tip / 10.f + PopAge * 6.f;
                        Points.Add(At + FVector2f(FMath::Cos(Around), FMath::Sin(Around)) * Radius * ((Tip % 2) ? .45f : 1.f));
                    }
                    Fill(Elements, Layer, Geometry, Points, Colors[Star % UE_ARRAY_COUNT(Colors)].CopyWithNewOpacity(Alpha));
                }
            }
            return Layer;
        }

    private:
        /** A filled shape, every corner visible from its middle. The outline is drawn again on top to smooth the edge. */
        static void Fill(FSlateWindowElementList& Elements, const int32 Layer, const FGeometry& Geometry, const TArray<FVector2f>& Points, const FLinearColor& Color)
        {
            const FPaintGeometry Paint = Geometry.ToPaintGeometry();
            const FSlateRenderTransform& ToScreen = Paint.GetAccumulatedRenderTransform();
            const FColor Tint = Color.ToFColor(true);
            FVector2f Center = FVector2f::ZeroVector;
            for (const FVector2f& Point : Points) { Center += Point / static_cast<float>(Points.Num()); }
            TArray<FSlateVertex> Vertices;
            TArray<SlateIndex> Indices;
            Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(ToScreen, Center, FVector2f(.5f, .5f), Tint));
            TArray<FVector2f> Edge;
            for (int32 Index = 0; Index < Points.Num(); ++Index)
            {
                Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(ToScreen, Points[Index], FVector2f(.5f, .5f), Tint));
                Indices.Append({SlateIndex(0), static_cast<SlateIndex>(Index + 1), static_cast<SlateIndex>((Index + 1) % Points.Num() + 1)});
                Edge.Add(Points[Index]);
            }
            Edge.Add(Points[0]);
            FSlateDrawElement::MakeCustomVerts(Elements, Layer, FCoreStyle::Get().GetBrush("WhiteBrush")->GetRenderingResource(), Vertices, Indices, nullptr, 0, 0);
            FSlateDrawElement::MakeLines(Elements, Layer, Paint, MoveTemp(Edge), ESlateDrawEffect::None, Color, true, 1.6f);
        }

        float Clock = 0.f;
        float PopAge = 100.f;
        int32 Pops = 0;
    };

    class SLobbyResultButton : public SButton
    {
    public:
        virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (Event.GetEffectingButton() == EKeys::LeftMouseButton && IsEnabled())
            {
                DoubleClick.ExecuteIfBound();
                return FReply::Handled();
            }
            return SButton::OnMouseButtonDoubleClick(Geometry, Event);
        }
        FSimpleDelegate DoubleClick;
    };
}

void SHouseLobbyWidget::Construct(const FArguments& Args)
{
    OwnerHUD = Args._OwnerHUD;
    Kit.HUD = OwnerHUD;
    Kit.Elapsed = TAttribute<float>::CreateLambda([this] { return IntroElapsed; });
    const TAttribute<bool> Usable = TAttribute<bool>::CreateLambda([this] { return Confirmation == EConfirmation::None; });

    SAssignNew(Rails, SWidgetSwitcher)
        + SWidgetSwitcher::Slot()[BuildTitle()]
        + SWidgetSwitcher::Slot()[BuildConnected()];
    // In the order of EHouseLobbyView. Title and Connected are the rail alone.
    SAssignNew(Panes, SWidgetSwitcher)
        + SWidgetSwitcher::Slot()[SNullWidget::NullWidget]
        + SWidgetSwitcher::Slot()[BuildBrowser()]
        + SWidgetSwitcher::Slot()[SNullWidget::NullWidget]
        + SWidgetSwitcher::Slot()
        [
            SAssignNew(Settings, SHouseSettingsPanel).OwnerHUD(OwnerHUD)
            .OnBack_Lambda([this] { SetView(GetBase()); })
            .OnGuide_Lambda([this] { OpenGuide(); })
        ]
        + SWidgetSwitcher::Slot()[BuildClips()]
        + SWidgetSwitcher::Slot()
        [
            SAssignNew(Guide, SHouseGuideDrawer).OwnerHUD(OwnerHUD)
            .OnBack_Lambda([this] { SetView(GuideFrom); })
            // Only where leaving this house disturbs nobody.
            .CanStartTutorial_Lambda([this]
            {
                const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
                return World && World->GetNetMode() == NM_Standalone && !IsBusy();
            })
            .OnTutorial_Lambda([this] { if (UHouseGameInstance* Service = Instance()) { Service->PlayTutorial(); } })
        ]
        + SWidgetSwitcher::Slot()[BuildMatch()]
        + SWidgetSwitcher::Slot()[BuildInvite()]
        + SWidgetSwitcher::Slot()[BuildRules()];

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()[SNew(HouseMenu::SCinematicScrim).Visibility(EVisibility::HitTestInvisible)]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer).Area(EHouseUiArea::Rail).IsEnabled(Usable)
            [SNew(HouseMenu::SMenuMotion).Elapsed(Kit.Elapsed)[Rails.ToSharedRef()]]
        ]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer).Area(EHouseUiArea::Pane).IsEnabled(Usable)
            .Visibility_Lambda([this] { return View == GetBase() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
            [SNew(HouseMenu::SMenuMotion).Elapsed_Lambda([this] { return PaneElapsed; })[Panes.ToSharedRef()]]
        ]
        + SOverlay::Slot()
        [
            // The stage takes the emote keys. Said once, then out of the way.
            SNew(SHouseSafeZoneContainer)
            .Visibility_Lambda([this]
            {
                return View == EHouseLobbyView::Connected && IntroElapsed < EmoteHintSeconds && !FHouseInputDevice::Get().IsGamepad() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })
            [
                SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(FHouseUIStyle::EdgeX, FHouseUIStyle::EdgeY))
                [
                    SNew(SBorder).BorderImage(FStyleDefaults::GetNoBrush()).Padding(0)
                    .ColorAndOpacity_Lambda([this] { return FLinearColor(1.f, 1.f, 1.f, FMath::Clamp((EmoteHintSeconds - IntroElapsed) / FHouseUIStyle::FadeOutSeconds, 0.f, 1.f)); })
                    [SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()
                    [SKeycapBadge::MakeHint({EHouseAction::Laugh, EHouseAction::Flop, EHouseAction::Dance, EHouseAction::Spin}, Text(TEXT("Emote")), Font(15), HouseMenu::Cream, 6.f)]
                    + SHorizontalBox::Slot().AutoWidth().Padding(18, 0, 0, 0)
                    [SKeycapBadge::MakeHint({EHouseAction::Fart}, Text(TEXT("Toot")), Font(15), HouseMenu::Cream, 6.f)]]
                ]
            ]
        ]
        + SOverlay::Slot()[BuildModal()]
    ];
}

void SHouseLobbyWidget::Show()
{
    SetVisibility(EVisibility::Visible);
    SetView(GetBase());
    IntroElapsed = 0.f;
    NextOnlineCheck = 0.0;
    NextListRefresh = 0.0;
    bNeedsFocus = true;
}

void SHouseLobbyWidget::Hide()
{
    Settings->Close();
    if (UHouseVoiceClips* Voice = Clips())
    {
        Voice->CancelRecording();
        Voice->StopPreview();
    }
    SetConfirmation(EConfirmation::None);
    SetVisibility(EVisibility::Collapsed);
}

EHouseLobbyView SHouseLobbyWidget::GetBase() const
{
    return IsTitle() ? EHouseLobbyView::Title : EHouseLobbyView::Connected;
}

TSharedPtr<SWidget> SHouseLobbyWidget::GetColumn() const
{
    return View == GetBase() ? Rails->GetActiveWidget() : Panes->GetActiveWidget();
}

void SHouseLobbyWidget::Tick(const FGeometry& Geometry, double Time, float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    if (!GetVisibility().IsVisible())
    {
        return;
    }
    const UHouseGameInstance* Game = Instance();
    IntroElapsed += Game && Game->IsBehindLogos() ? 0.f : FMath::Min(Delta, .06f);
    PaneElapsed += FMath::Min(Delta, .06f);
    // Settings and the guide are on both screens; everything else belongs to one of them.
    const bool bTitlePage = View == EHouseLobbyView::Title || View == EHouseLobbyView::Browser;
    const bool bAnywhere = View == EHouseLobbyView::Options || View == EHouseLobbyView::Guide;
    if (!bAnywhere && bTitlePage != IsTitle())
    {
        SetView(GetBase());
    }
    Rails->SetActiveWidgetIndex(IsTitle() ? 0 : 1);
    if (Time >= NextOnlineCheck)
    {
        UHouseGameInstance* Service = Instance();
        bOnlineServiceReady = Service && Service->IsOnlineServiceReady();
        NextOnlineCheck = Time + 1.5;
    }
    if (Time >= NextListRefresh)
    {
        RefreshLists();
        ReadNotice(Time);
        NextListRefresh = Time + .20;
    }
    // A controller has no pointer, so something is always selected for it, also after a level change took the focus away.
    if (bNeedsFocus || (FHouseInputDevice::Get().IsGamepad() && !HasFocusedDescendants()))
    {
        RestoreFocus();
    }
}

void SHouseLobbyWidget::ReadNotice(const double Time)
{
    const UHouseGameInstance* Service = Instance();
    const AHouseGameState* Game = State();
    const FString Status = Service ? Service->GetLobbyStatus() : FString();
    const FString Result = Game && !IsTitle() ? Game->Round.Result : FString();
    const bool bNewStatus = Status != SeenStatus;
    if (bNewStatus || Result != SeenResult)
    {
        Notice = FText::FromString(bNewStatus ? Status : HideNames(Result));
        NoticeUntil = Time + NoticeSeconds;
        SeenStatus = Status;
        SeenResult = Result;
    }
    else if (Time >= NoticeUntil && !IsBusy())
    {
        Notice = FText::GetEmpty();
    }
}

void SHouseLobbyWidget::RestoreFocus()
{
    const AHouseController* Player = Controller();
    ULocalPlayer* Local = Player ? Player->GetLocalPlayer() : nullptr;
    const TSharedPtr<FSlateUser> User = Local ? Local->GetSlateUser() : nullptr;
    if (!User)
    {
        return;
    }
    if (Confirmation == EConfirmation::None)
    {
        const TSharedPtr<SWidget> Previous = PreviousFocus.Pin();
        PreviousFocus.Reset();
        if (Previous && Previous->IsEnabled() && User->SetFocus(Previous.ToSharedRef(), EFocusCause::SetDirectly))
        {
            bNeedsFocus = false;
            return;
        }
    }
    TSharedPtr<SWidget> Target = Confirmation != EConfirmation::None ? ModalCancel : nullptr;
    if (!Target && View == EHouseLobbyView::Connected && !IsBusy())
    {
        // Enter starts the round or says ready, whatever else is above the button.
        Target = FirstFocusable(StartSlot);
    }
    if (!Target)
    {
        Target = FirstFocusable(GetColumn());
    }
    bNeedsFocus = !User->SetFocus(Target ? Target.ToSharedRef() : AsShared(), EFocusCause::Navigation);
}

FReply SHouseLobbyWidget::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (TakeKey(Key, Event.IsRepeat()))
    {
        return FReply::Handled();
    }
    if (AHouseController* Player = Controller(); Player && !Event.IsRepeat() && Player->AnswerVote(Key))
    {
        return FReply::Handled();
    }
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        Back();
        return FReply::Handled();
    }
    if (IsEditingCode() && !Key.IsGamepadKey())
    {
        return FReply::Unhandled();
    }
    const FIntPoint Arrow = HouseMenu::ReadDirection(Key);
    if (Confirmation != EConfirmation::None)
    {
        return Arrow != FIntPoint::ZeroValue && HouseMenu::NavigateFocus(ModalContent, Arrow, Event.GetUserIndex()) ? FReply::Handled() : FReply::Unhandled();
    }
    if (Event.IsRepeat() && Arrow == FIntPoint::ZeroValue)
    {
        return FReply::Unhandled();
    }
    if (View == EHouseLobbyView::Title && !IsBusy() && bOnlineServiceReady && (Key == EKeys::F1 || Key == EKeys::F2))
    {
        Kit.Click(false);
        if (Key == EKeys::F2) { OpenBrowser(); }
        else if (AHouseController* Player = Controller()) { Player->LobbyHost(); }
        return FReply::Handled();
    }
    if (View == EHouseLobbyView::Connected && Key == EKeys::I && IsSteamHost() && !IsBusy())
    {
        Kit.Click(false);
        if (AHouseController* Player = Controller()) { Player->LobbyInvite(); }
        return FReply::Handled();
    }
    if (View == EHouseLobbyView::Connected && Key == EKeys::F4 && CanLeave() && !IsBusy())
    {
        SetConfirmation(EConfirmation::Leave);
        return FReply::Handled();
    }
    // Whatever moves about in the menu or presses its buttons does only that in here.
    if (View == EHouseLobbyView::Connected && !Key.IsGamepadKey() && Arrow == FIntPoint::ZeroValue && Key != EKeys::Enter && Key != EKeys::SpaceBar && Key != EKeys::Tab)
    {
        // The fart key of a round toots here as well.
        if (const EHouseEmote Emote = FHouseBindings::Get().Matches(EHouseAction::Fart, Key) ? EHouseEmote::Toot : AHouseController::EmoteForKey(Key); Emote != EHouseEmote::None)
        {
            if (AHouseController* Player = Controller()) { Player->RequestEmote(Emote); }
            return FReply::Handled();
        }
    }
    const bool bInRail = Rails->HasUserFocusedDescendants(Event.GetUserIndex());
    if (View == EHouseLobbyView::Browser && !IsBusy() && !bInRail)
    {
        if (Key == EKeys::J)
        {
            JoinSelected();
            return FReply::Handled();
        }
        const AHouseController* Player = Controller();
        const bool bRowsFocused = LobbyList && LobbyList->HasFocusedDescendants();
        if (bRowsFocused && (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom))
        {
            JoinSelected();
            return FReply::Handled();
        }
        if (bRowsFocused && Player && Arrow.Y && BrowserRows.IsValidIndex(Player->SelectedLobby + Arrow.Y))
        {
            SelectLobby(Player->SelectedLobby + Arrow.Y, true);
            return FReply::Handled();
        }
    }
    // Left and right turn the guide's cards, and change a slider or a stepped value.
    const bool bTurns = View == EHouseLobbyView::Guide && !bInRail;
    const bool bMoves = Arrow.Y != 0 || (Arrow.X != 0 && !bTurns && !HouseMenu::IsOnStepper(Event.GetUserIndex()));
    if (bMoves && HouseMenu::NavigateColumns(Rails->GetActiveWidget(), View == GetBase() ? nullptr : Panes->GetActiveWidget(), RailEntry.Pin(), Arrow, Event.GetUserIndex()))
    {
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
}

bool SHouseLobbyWidget::TakeKey(const FKey& Key, const bool bRepeat)
{
    return View == EHouseLobbyView::Options && Confirmation == EConfirmation::None && Settings->TakeKey(Key, bRepeat);
}

FReply SHouseLobbyWidget::OnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
    return TakeKey(Event.GetEffectingButton(), false) ? FReply::Handled() : FReply::Unhandled();
}

FReply SHouseLobbyWidget::OnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
    if (!HasFocusedDescendants())
    {
        bNeedsFocus = true;
    }
    return FReply::Handled();
}

void SHouseLobbyWidget::SetView(EHouseLobbyView Next)
{
    if (Next == View)
    {
        return;
    }
    if (View == EHouseLobbyView::Options)
    {
        Settings->Close();
    }
    if (View == EHouseLobbyView::Clips)
    {
        // The microphone is only ever open while this pane is.
        if (UHouseVoiceClips* Voice = Clips())
        {
            Voice->CancelRecording();
            Voice->StopPreview();
        }
    }
    if (Next == EHouseLobbyView::Options)
    {
        Settings->Open();
    }
    SetConfirmation(EConfirmation::None);
    if (Rails->HasFocusedDescendants())
    {
        RailEntry = FSlateApplication::Get().GetKeyboardFocusedWidget();
    }
    View = Next;
    Panes->SetActiveWidgetIndex(static_cast<int32>(View));
    // Closing a pane leads back to the entry that opened it.
    PreviousFocus = View == GetBase() ? RailEntry : nullptr;
    PaneElapsed = 0.f;
    bNeedsFocus = true;
    RefreshLists();
}

void SHouseLobbyWidget::SetConfirmation(EConfirmation Next)
{
    if (Next != Confirmation)
    {
        if (Next != EConfirmation::None && FSlateApplication::IsInitialized())
        {
            PreviousFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
        }
        Confirmation = Next;
        bNeedsFocus = true;
    }
}

void SHouseLobbyWidget::Back()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    UHouseGameInstance* Service = Instance();
    if (Service && Service->IsJoining())
    {
        Service->CancelJoin();
    }
    else if (Confirmation != EConfirmation::None)
    {
        SetConfirmation(EConfirmation::None);
    }
    else if (View == EHouseLobbyView::Guide)
    {
        SetView(GuideFrom);
    }
    else if (View != EHouseLobbyView::Title && View != EHouseLobbyView::Connected)
    {
        SetView(GetBase());
    }
    else if (View == EHouseLobbyView::Connected && CanLeave() && !IsBusy())
    {
        SetConfirmation(EConfirmation::Leave);
    }
    else if (View == EHouseLobbyView::Title && !IsBusy())
    {
        SetConfirmation(EConfirmation::Quit);
    }
}

void SHouseLobbyWidget::OpenBrowser()
{
    SetView(EHouseLobbyView::Browser);
    if (AHouseController* Player = Controller()) { Player->LobbyFind(); }
}

void SHouseLobbyWidget::OpenGuide(const int32 Card)
{
    if (View != EHouseLobbyView::Guide)
    {
        GuideFrom = View;
    }
    Guide->Show(Card);
    SetView(EHouseLobbyView::Guide);
}

TSharedPtr<SWidget> SHouseLobbyWidget::FirstFocusable(const TSharedPtr<SWidget>& Root) const
{
    TArray<TSharedPtr<SWidget>> Items;
    // The code box is for typing into, not a stop on the way down the menu.
    HouseMenu::CollectFocusable(Root, Items, JoinCodeInput);
    return Items.IsEmpty() ? nullptr : Items[0];
}

AHouseController* SHouseLobbyWidget::Controller() const
{
    return OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->PlayerOwner) : nullptr;
}

const AHouseGameState* SHouseLobbyWidget::State() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World ? World->GetGameState<AHouseGameState>() : nullptr;
}

const AHousePlayerState* SHouseLobbyWidget::LocalState() const
{
    const AHouseController* Player = Controller();
    return Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
}

UHouseVoiceClips* SHouseLobbyWidget::Clips() const
{
    return OwnerHUD.IsValid() ? UHouseVoiceClips::Get(OwnerHUD->GetWorld()) : nullptr;
}

UHouseGameInstance* SHouseLobbyWidget::Instance() const
{
    const AHouseController* Player = Controller();
    return Player ? Player->GetGameInstance<UHouseGameInstance>() : nullptr;
}

bool SHouseLobbyWidget::IsTitle() const
{
    return OwnerHUD.IsValid() && OwnerHUD->IsTitleScreen();
}

bool SHouseLobbyWidget::IsHost() const
{
    const AHouseController* Player = Controller();
    return Player && Player->HasAuthority();
}

bool SHouseLobbyWidget::IsSteamHost() const
{
    const UHouseGameInstance* Service = Instance();
    return !IsTitle() && IsHost() && CanLeave() && bOnlineServiceReady && Service && !Service->IsLanPlay();
}

bool SHouseLobbyWidget::CanLeave() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World && !World->IsPlayInEditor() && !IsTitle();
}

bool SHouseLobbyWidget::IsBusy() const
{
    const UHouseGameInstance* Service = Instance();
    return Service && Service->IsLobbyBusy();
}

bool SHouseLobbyWidget::IsEditingCode() const
{
    return JoinCodeInput && (JoinCodeInput->HasAnyUserFocus().IsSet() || JoinCodeInput->HasFocusedDescendants());
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildTitle()
{
    const TSharedRef<STitleSlipper> Slipper = SNew(STitleSlipper);
    const auto Tilt = [](const TSharedRef<SWidget>& Content, const float Degrees)
    {
        Content->SetRenderTransformPivot(FVector2D(0.0, 1.0));
        Content->SetRenderTransform(FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(Degrees))));
        return Content;
    };
    FSlateFontInfo Hero = FHouseUIStyle::Logo(56, 12);
    Hero.OutlineSettings = FFontOutlineSettings(2, HouseMenu::Ink);
    // Kept out of keyboard and gamepad navigation, which is for the real actions.
    SAssignNew(TitleLockup, SButton)
        .ButtonStyle(&Styles.TitleStyle).IsFocusable(false).HAlign(HAlign_Left)
        .OnClicked_Lambda([this, Slipper]
        {
            Slipper->Pop();
            if (OwnerHUD.IsValid()) { OwnerHUD->PokeTitle(); }
            return FReply::Handled();
        })
        [
            SNew(SVerticalBox)
            // Room on top for the tag's raised corner and the bouncing slipper.
            + SVerticalBox::Slot().AutoHeight().Padding(4, 20, 0, 0)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(0, 0, 0, 6)
                [
                    Tilt(SNew(SBorder).BorderImage(&Styles.TagBrush).Padding(FMargin(13, 0, 8, 3))
                    [
                        SNew(STextBlock).Text(Text(TEXT("MOM'S"))).Font(FHouseUIStyle::Logo(30, 170)).ColorAndOpacity(HouseMenu::Cream)
                        .ShadowOffset(FVector2D(0, 2)).ShadowColorAndOpacity(HouseMenu::Ink.CopyWithNewOpacity(.55f))
                    ], -5.f)
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(18, 0, 0, 5)[Slipper]
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                Tilt(SNew(STextBlock).Text(Text(TEXT("COMING HOME"))).Font(Hero).ColorAndOpacity(HouseMenu::Cream)
                    .ShadowOffset(FVector2D(3, 5)).ShadowColorAndOpacity(FLinearColor(.55f, .07f, .06f, .95f)), -1.6f)
            ]
        ];
    const auto CanPlay = TAttribute<bool>::CreateLambda([this] { return bOnlineServiceReady && !IsBusy(); });
    return SNew(SBox).VAlign(VAlign_Center)
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 26)[TitleLockup.ToSharedRef()]
        + SVerticalBox::Slot().AutoHeight()
        [Kit.RailAction(TAttribute<FText>::CreateLambda([this]
        {
            const UHouseGameInstance* Service = Instance();
            return Text(Service && Service->IsHosting() ? TEXT("OPENING…") : TEXT("HOST HOUSE"));
        }), [this] { if (AHouseController* Player = Controller()) { Player->LobbyHost(); } }, 0, CanPlay)]
        + SVerticalBox::Slot().AutoHeight()[Kit.RailAction(Text(TEXT("JOIN HOUSE")), [this] { OpenBrowser(); }, 1, CanPlay)]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SOverlay)
            + SOverlay::Slot()[Kit.RailAction(Text(TEXT("HOW TO PLAY")), [this] { OpenGuide(); GuideFrom = GetBase(); }, 2)]
            // The tutorial is in there, and this player has not seen it yet.
            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)
            [
                SNew(SImage).Image(&Styles.DotBrush).DesiredSizeOverride(FVector2D(9, 9))
                .Visibility_Lambda([] { return FHouseSocialSettings::Get().bTutorialCompleted ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
                .ColorAndOpacity_Lambda([this] { return FSlateColor(HouseMenu::Gold.CopyWithNewOpacity(.7f + .3f * FMath::Sin(IntroElapsed * 3.f))); })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()[Kit.RailAction(Text(TEXT("SETTINGS")), [this] { SetView(EHouseLobbyView::Options); }, 3)]
        + SVerticalBox::Slot().AutoHeight()[Kit.RailAction(Text(TEXT("QUIT")), [this] { SetConfirmation(EConfirmation::Quit); }, 4)]
        + SVerticalBox::Slot().AutoHeight().Padding(16, 16, 0, 0)[BuildNotice()]
    ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildNotice()
{
    // Online play being off on this PC stays put, so that a greyed out HOST HOUSE explains itself.
    const auto Banner = [this]
    {
        const UHouseGameInstance* Service = Instance();
        return Service && IsTitle() ? Service->GetSteamBanner() : FString();
    };
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Font(Font(16)).AutoWrapText(true).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(HouseMenu::Ink)
            .ColorAndOpacity_Lambda([this] { return FSlateColor(Notice.IsEmpty() ? HouseMenu::Coral : HouseMenu::Gold); })
            .Text_Lambda([this, Banner] { return Notice.IsEmpty() ? FText::FromString(Banner()) : Notice; })
            .Visibility_Lambda([this, Banner] { return Notice.IsEmpty() && Banner().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
        ]
        // A join that hangs on an unreachable host is never a dead end: Esc or this button gives it up.
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
        [
            SNew(SBox).Padding(FMargin(0, 10, 0, 0))
            .Visibility_Lambda([this]
            {
                const UHouseGameInstance* Service = Instance();
                return Service && Service->IsJoining() ? EVisibility::Visible : EVisibility::Collapsed;
            })
            [Kit.Button(Text(TEXT("CANCEL JOIN")), [this] { if (UHouseGameInstance* Service = Instance()) { Service->CancelJoin(); } }, true, true)]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildBrowser()
{
    const auto NotBusy = TAttribute<bool>::CreateLambda([this] { return !IsBusy(); });
    return Kit.Page(Kit.Heading(Text(TEXT("JOIN HOUSE"))),
        SNew(SBox).MinDesiredHeight(210.f)[SAssignNew(LobbyList, SVerticalBox)],
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, FHouseUIStyle::Gap, 0)
            [
                SAssignNew(JoinCodeInput, SEditableTextBox)
                .Style(&Styles.CodeStyle).HintText(Text(TEXT("Paste a join code"))).SelectAllTextWhenFocused(false)
                .IsPassword_Lambda([] { return FHouseSocialSettings::Get().bStreamerMode; })
                .ClearKeyboardFocusOnCommit(false).IsEnabled(NotBusy)
                .OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Method)
                {
                    if (Method == ETextCommit::OnEnter)
                    {
                        Kit.Click(false);
                        JoinCode();
                    }
                })
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [Kit.Button(Text(TEXT("Use code")), [this] { JoinCode(); },
                TAttribute<bool>::CreateLambda([this] { return !IsBusy() && JoinCodeInput && !JoinCodeInput->GetText().IsEmpty(); }))]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, FHouseUIStyle::Gap, 0)
            [Kit.Button(Text(TEXT("Back")), [this] { SetView(EHouseLobbyView::Title); }, true, true)]
            + SHorizontalBox::Slot().AutoWidth()
            [Kit.Button(Text(TEXT("Refresh")), [this] { if (AHouseController* Player = Controller()) { Player->LobbyFind(); } }, NotBusy, true)]
            + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)
            [Kit.Button(Text(TEXT("Join")), [this] { JoinSelected(); },
                TAttribute<bool>::CreateLambda([this] { return !IsBusy() && !BrowserRows.IsEmpty(); }), false, &Styles.StartStyle)]
        ], &LobbyScroll);
}

FText SHouseLobbyWidget::GetShownJoinCode() const
{
    const UHouseGameInstance* Service = Instance();
    return Service ? FText::FromString(FHouseSocialSettings::Get().DisplayCode(Service->GetHostedLobbyCode())) : FText::GetEmpty();
}

void SHouseLobbyWidget::CopyJoinCode()
{
    if (const UHouseGameInstance* Service = Instance(); Service && !Service->GetHostedLobbyCode().IsEmpty())
    {
        FPlatformApplicationMisc::ClipboardCopy(*Service->GetHostedLobbyCode());
        CopiedUntil = FPlatformTime::Seconds() + 2.5;
    }
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildConnected()
{
    const auto NotBusy = TAttribute<bool>::CreateLambda([this] { return !IsBusy(); });
    const TSharedRef<SHorizontalBox> Pills = SNew(SHorizontalBox);
    const auto Pill = [this, &Pills](const TCHAR* Caption, TFunction<void()> Open, TFunction<bool()> When = nullptr, TAttribute<bool> Enabled = true)
    {
        Pills->AddSlot().AutoWidth()
        [
            SNew(SBox).Padding(FMargin(0, 0, FHouseUIStyle::Gap, 0))
            .Visibility_Lambda([When = MoveTemp(When)] { return !When || When() ? EVisibility::Visible : EVisibility::Collapsed; })
            [Kit.Button(Text(Caption), MoveTemp(Open), MoveTemp(Enabled), true, &Styles.SmallStyle)]
        ];
    };
    // A second click on a pill closes its pane again.
    const auto Turn = [this](const EHouseLobbyView Pane) { return [this, Pane] { SetView(View == Pane ? GetBase() : Pane); }; };
    Pill(TEXT("Voice"), Turn(EHouseLobbyView::Clips), nullptr, NotBusy);
    Pill(TEXT("Invite"), Turn(EHouseLobbyView::Invite), [this] { return IsSteamHost(); });
    Pill(TEXT("Settings"), Turn(EHouseLobbyView::Options));
    Pill(TEXT("Leave"), [this] { SetConfirmation(EConfirmation::Leave); }, [this] { return CanLeave(); }, NotBusy);

    const TSharedRef<SButton> Mode = Kit.Button(FText::GetEmpty(), Turn(EHouseLobbyView::Match), true, true);
    Mode->SetContent(SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
        [Label(TAttribute<FText>::CreateLambda([this] { const AHouseGameState* Game = State(); return Text(HouseMatch::GetInfo(Game ? Game->MatchMode : EHouseMatchMode::Classic).Title); }), 19, HouseMenu::Gold, true)]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Text(TEXT("›")), 19, HouseMenu::Gold, true)]);
    Mode->SetHAlign(HAlign_Fill);
    Mode->SetToolTipText(Text(TEXT("Match and bots")));

    const TSharedRef<SButton> Rules = Kit.Button(FText::GetEmpty(), Turn(EHouseLobbyView::Rules), true, true, &Styles.SmallStyle);
    const TSharedRef<STextBlock> RulesName = Label(TAttribute<FText>::CreateLambda([this] { return FText::FromString(GetRules().DescribeButton()); }), FHouseUIStyle::ButtonSize, HouseMenu::Cream, true);
    RulesName->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([this] { return FSlateColor(GetRules().IsStandard() ? HouseMenu::Cream : HouseMenu::Gold); }));
    Rules->SetContent(RulesName);

    return Kit.Page(
        SNew(SOverlay)
        + SOverlay::Slot()[Kit.Heading(Text(TEXT("THE HOUSE")))]
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 12, 0, 0)
        [
            Label(TAttribute<FText>::CreateLambda([this]
            {
                const AHouseGameState* Game = State();
                const int32 Mom = Game ? Game->Round.MomWins : 0, Kids = Game ? Game->Round.KidsWins : 0;
                return Mom + Kids > 0 ? FText::FromString(FString::Printf(TEXT("Mom %d – %d Kids"), Mom, Kids))
                    : FText::FromString(FString::Printf(TEXT("%d/%d"), Game ? Game->PlayerArray.Num() : 0, HouseBots::FullHouse));
            }), FHouseUIStyle::LabelSize, HouseMenu::Muted)
        ],
        SAssignNew(Roster, SHouseRosterList).OwnerHUD(OwnerHUD).Lobby(true).OnAsk_Lambda([this](const HouseRoster::FQuestion& Question)
        {
            RosterQuestion = Question;
            SetConfirmation(EConfirmation::Roster);
        }),
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Mode]
        + SVerticalBox::Slot().AutoHeight().Padding(0, FHouseUIStyle::Gap, 0, 0)[Rules]
        + SVerticalBox::Slot().AutoHeight().Padding(0, FHouseUIStyle::Gap, 0, 0)[Pills]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[BuildNotice()]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
        [
            SAssignNew(StartSlot, SBox).MinDesiredHeight(54.f)
            [
                Kit.Button(TAttribute<FText>::CreateLambda([this]
                {
                    const AHousePlayerState* Me = LocalState();
                    return Text(IsHost() ? TEXT("START MATCH") : Me && Me->bReady ? TEXT("WAITING FOR HOST") : TEXT("READY"));
                }), [this]
                {
                    AHouseController* Player = Controller();
                    const AHousePlayerState* Me = LocalState();
                    if (Player && IsHost())
                    {
                        // Whatever stops the round is worth saying again.
                        SeenResult.Reset();
                        Player->LobbyStartRound();
                    }
                    else if (Player && Me)
                    {
                        Player->LobbySetReady(!Me->bReady);
                    }
                }, NotBusy, false, &Styles.StartStyle)
            ]
        ]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildMatch()
{
    // Everyone reads the rules; only the host changes them.
    const auto Host = TAttribute<bool>::CreateLambda([this] { return IsHost() && !IsBusy(); });
    const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
    const auto Row = [this, &Rows, &Host](const TCHAR* Name, TFunction<FText(const AHouseGameState&)> Value, TFunction<void(AHouseController&, int32)> Change)
    {
        Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 10)
        [
            Kit.Setting(Name, TAttribute<FText>::CreateLambda([this, Value = MoveTemp(Value)] { const AHouseGameState* Game = State(); return Game ? Value(*Game) : FText::GetEmpty(); }),
                [this, Change = MoveTemp(Change)](const int32 Step) { if (AHouseController* Player = Controller()) { Change(*Player, Step); } }, nullptr, Host)
        ];
    };
    const auto OnOff = [](const bool bOn) { return Text(bOn ? TEXT("ON") : TEXT("OFF")); };
    Row(TEXT("Mode"), [](const AHouseGameState& Game) { return Text(HouseMatch::GetInfo(Game.MatchMode).Title); },
        [](AHouseController& Player, const int32 Step) { Player.LobbyChangeMatchMode(Step); });
    Row(TEXT("Mom"), [](const AHouseGameState& Game) { return Text(HouseBots::GetRolesName(Game.Roles)); },
        [](AHouseController& Player, const int32 Step) { Player.LobbyChangeRoles(Step); });
    Row(TEXT("Bots"), [](const AHouseGameState& Game) { return FText::AsNumber(Game.PlayerArray.Num() - HouseBots::CountHumans(Game.GetWorld())); },
        [](AHouseController& Player, const int32 Step)
        {
            if (Step > 0) { Player.LobbyAddBot(); }
            else { Player.LobbyRemoveBot(); }
        });
    Row(TEXT("Bot skill"), [](const AHouseGameState& Game) { return Text(HouseBots::GetSkillName(Game.BotSkill)); },
        [](AHouseController& Player, int32) { Player.LobbyCycleBotSkill(); });
    Row(TEXT("Chaos events"), [OnOff](const AHouseGameState& Game) { return OnOff(Game.GetChaos()->AreEventsEnabled()); },
        [](AHouseController& Player, int32) { Player.LobbyToggleChaosEvents(); });
    Row(TEXT("Intro"), [](const AHouseGameState& Game) { return Text(Game.Intro == EHouseIntro::On ? TEXT("ON") : Game.Intro == EHouseIntro::Fast ? TEXT("FAST") : TEXT("OFF")); },
        [](AHouseController& Player, int32) { Player.LobbyCycleIntro(); });
    Row(TEXT("Baby voices"), [OnOff](const AHouseGameState& Game) { return OnOff(Game.bBabyVoicePitch); },
        [](AHouseController& Player, int32) { Player.LobbyToggleBabyVoice(); });
    return Kit.Page(Kit.Heading(Text(TEXT("MATCH"))),
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
        [Label(TAttribute<FText>::CreateLambda([this] { const AHouseGameState* Game = State(); return Text(HouseMatch::GetInfo(Game ? Game->MatchMode : EHouseMatchMode::Classic).Objective); }))]
        + SVerticalBox::Slot().AutoHeight()[Rows], BuildBack());
}

const FHouseRulesConfig& SHouseLobbyWidget::GetRules() const { return HouseRules::Get(OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr); }

TSharedRef<SWidget> SHouseLobbyWidget::BuildRules()
{
    // The host changes them, and everyone else watches it happen.
    const auto Host = TAttribute<bool>::CreateLambda([this] { return IsHost() && !IsBusy(); });
    const auto HostOnly = TAttribute<EVisibility>::CreateLambda([this] { return IsHost() ? EVisibility::Visible : EVisibility::Collapsed; });
    const auto Apply = [this](const EHouseRulesPreset Preset)
    {
        return [this, Preset] { if (AHouseController* Player = Controller()) { Player->LobbyApplyHouseRules(FHouseRulesConfig::GetPreset(Preset)); } };
    };
    // The usual rules across the top, and the four parties under them two by two.
    const FMargin PresetGap(0, 0, FHouseUIStyle::Gap, FHouseUIStyle::Gap);
    const TSharedRef<SUniformGridPanel> Parties = SNew(SUniformGridPanel).SlotPadding(PresetGap);
    const TSharedRef<SVerticalBox> Presets = SNew(SVerticalBox);
    for (int32 Index = 0; Index < HouseRulesTuning::PresetCount; ++Index)
    {
        const EHouseRulesPreset Preset = static_cast<EHouseRulesPreset>(Index);
        const TSharedRef<SButton> Pick = Kit.Button(FText::GetEmpty(), Apply(Preset), Host, true, &HouseMenu::FStyles::Get().SmallStyle);
        const TSharedRef<STextBlock> Name = Label(Text(FHouseRulesConfig::GetPresetName(Preset)), FHouseUIStyle::SmallestText, HouseMenu::Cream, true);
        Name->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([this, Preset] { return FSlateColor(GetRules().FindPreset() == Preset ? HouseMenu::Gold : HouseMenu::Cream); }));
        Pick->SetContent(Name);
        if (Preset == EHouseRulesPreset::Standard)
        {
            Presets->AddSlot().AutoHeight().Padding(PresetGap)[Pick];
            continue;
        }
        Pick->SetToolTipText(FText::FromString(FHouseRulesConfig::GetPreset(Preset).DescribeChanges()));
        Parties->AddSlot((Index - 1) % 2, (Index - 1) / 2)[Pick];
    }
    Presets->AddSlot().AutoHeight()[Parties];

    const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
    for (int32 Index = 0; Index < HouseRulesTuning::RuleCount; ++Index)
    {
        const EHouseRule Rule = static_cast<EHouseRule>(Index);
        Rows->AddSlot().AutoHeight().Padding(0, 0, 0, FHouseUIStyle::Gap)
        [
            Kit.Setting(FHouseRulesConfig::GetRuleName(Rule), TAttribute<FText>::CreateLambda([this, Rule] { return FText::FromString(GetRules().DescribeValue(Rule)); }),
                [this, Rule](const int32 Step) { if (AHouseController* Player = Controller()) { Player->LobbyChangeHouseRule(Rule, Step); } }, nullptr, Host,
                TAttribute<FSlateColor>::CreateLambda([this, Rule] { return FSlateColor(GetRules().IsChanged(Rule) ? HouseMenu::Gold : HouseMenu::Cream); }))
        ];
    }

    const auto CanReset = TAttribute<bool>::CreateLambda([this] { return IsHost() && !IsBusy() && !GetRules().IsStandard(); });
    return Kit.Page(Kit.Heading(Text(TEXT("HOUSE RULES"))),
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, FHouseUIStyle::Gap)[SNew(SBox).Visibility(HostOnly)[Presets]]
        + SVerticalBox::Slot().AutoHeight()[Rows],
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f)[BuildBack()]
        + SHorizontalBox::Slot().AutoWidth()
        [SNew(SBox).Visibility(HostOnly)[Kit.Button(Text(TEXT("RESET TO STANDARD")), Apply(EHouseRulesPreset::Standard), CanReset)]]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildInvite()
{
    const auto HasCode = TAttribute<bool>::CreateLambda([this] { const UHouseGameInstance* Service = Instance(); return Service && !Service->GetHostedLobbyCode().IsEmpty(); });
    const auto NotBusy = TAttribute<bool>::CreateLambda([this] { return !IsBusy(); });
    const TSharedRef<SButton> Eye = Kit.Button(FText::GetEmpty(), [] { FHouseSocialSettings::Get().Flip(&FHouseSocialSettings::bStreamerMode); });
    Eye->SetContent(SNew(SStreamerEye));
    Eye->SetToolTipText(TAttribute<FText>::CreateLambda([] { return Text(FHouseSocialSettings::Get().bStreamerMode ? TEXT("Show the code") : TEXT("Hide the code")); }));
    return Kit.Page(Kit.Heading(Text(TEXT("INVITE"))),
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [Label(TAttribute<FText>::CreateSP(this, &SHouseLobbyWidget::GetShownJoinCode), 20, HouseMenu::Gold, true)]
            + SHorizontalBox::Slot().AutoWidth().Padding(FHouseUIStyle::Gap, 0, 0, 0)[Eye]
            + SHorizontalBox::Slot().AutoWidth().Padding(FHouseUIStyle::Gap, 0, 0, 0)
            [Kit.Toggle(TEXT("Copy code"), TEXT("Copied!"), [this] { return FPlatformTime::Seconds() < CopiedUntil; }, [this] { CopyJoinCode(); }, HasCode)]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            Kit.Setting(TEXT("Lobby"), TAttribute<FText>::CreateLambda([this]
            {
                const UHouseGameInstance* Service = Instance();
                return Text(Service && Service->IsHostedLobbyPublic() ? TEXT("PUBLIC") : TEXT("PRIVATE"));
            }), [this](int32) { if (UHouseGameInstance* Service = Instance()) { Service->ToggleLobbyVisibility(); } }, nullptr, NotBusy)
        ],
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)[BuildBack()]
        + SHorizontalBox::Slot().AutoWidth()
        [Kit.Button(Text(TEXT("Invite friends")), [this] { if (AHouseController* Player = Controller()) { Player->LobbyInvite(); } }, NotBusy, false, &Styles.StartStyle)]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildBack()
{
    return SNew(SBox).HAlign(HAlign_Left)[Kit.Button(Text(TEXT("Back")), [this] { SetView(GetBase()); }, true, true)];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildClips()
{
    const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
    const auto Side = [&Rows](const TCHAR* Name, const FLinearColor& Color)
    {
        Rows->AddSlot().AutoHeight().Padding(0, Rows->NumSlots() ? 9 : 0, 0, 5)[Label(Text(Name), FHouseUIStyle::SmallestText, Color, true)];
    };
    const auto Add = [this, &Rows](const EHouseVoiceEvent Slot, const TCHAR* Name) { Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[BuildClipRow(Slot, Name)]; };
    Side(TEXT("AS MOM"), HouseMenu::Gold);
    Add(EHouseVoiceEvent::Mom_Arrives, TEXT("Mom is home"));
    Add(EHouseVoiceEvent::Mom_CatchKid, TEXT("Kid caught"));
    Add(EHouseVoiceEvent::Mom_SlipperBonk, TEXT("Slipper bonk"));
    Add(EHouseVoiceEvent::Mom_LegoStep, TEXT("Lego or stink"));
    Side(TEXT("AS A KID"), HouseMenu::Mint);
    Add(EHouseVoiceEvent::Kid_PickedUp, TEXT("Picked up"));
    Add(EHouseVoiceEvent::Kid_Cry, TEXT("Crying"));
    Add(EHouseVoiceEvent::Kid_Fart, TEXT("Fart"));
    Add(EHouseVoiceEvent::Kid_Jailbreak, TEXT("Jailbreak"));
    return Kit.Page(
        SNew(SOverlay)
        + SOverlay::Slot()[Kit.Heading(Text(TEXT("VOICE CLIPS")))]
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 12, 0, 0)
        [
            Label(TAttribute<FText>::CreateLambda([this]
            {
                const UHouseVoiceClips* Voice = Clips();
                return Voice && !Voice->GetNotice().IsEmpty() ? Voice->GetNotice() : Text(Voice && Voice->IsSending() ? TEXT("Sending…") : TEXT("5 s max · never saved"));
            }), FHouseUIStyle::SmallestText, HouseMenu::Muted)
        ],
        Rows,
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)[BuildBack()]
        + SHorizontalBox::Slot().AutoWidth()
        [
            Kit.Button(Text(TEXT("Clear all")), [this] { if (UHouseVoiceClips* Voice = Clips()) { Voice->ClearAllMine(); } },
                TAttribute<bool>::CreateLambda([this] { const UHouseVoiceClips* Voice = Clips(); return Voice && Voice->CountMine() > 0; }))
        ]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildClipRow(const EHouseVoiceEvent Slot, const TCHAR* Name)
{
    const auto IsRecording = [this, Slot] { const UHouseVoiceClips* Voice = Clips(); return Voice && Voice->GetRecordingSlot() == Slot; };
    const auto HasClip = [this, Slot] { const UHouseVoiceClips* Voice = Clips(); return Voice && Voice->FindMine(Slot); };
    // Every row has the same three, so the columns line up by themselves.
    const auto Small = [](const TSharedRef<SButton>& Button) { return SNew(SBox).MinDesiredWidth(100.f).Padding(FMargin(5, 0, 0, 0))[Button]; };
    return SNew(SBorder).BorderImage(&Styles.RowBrush).Padding(FMargin(12, 5, 6, 5))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                SNew(SOverlay)
                + SOverlay::Slot().VAlign(VAlign_Center)
                [
                    SNew(SHorizontalBox).Visibility_Lambda([IsRecording] { return IsRecording() ? EVisibility::Hidden : EVisibility::HitTestInvisible; })
                    + SHorizontalBox::Slot().FillWidth(1.f)[Label(Text(Name))]
                    + SHorizontalBox::Slot().AutoWidth().Padding(FHouseUIStyle::Gap, 0, 3, 0)
                    [Label(TAttribute<FText>::CreateLambda([this, Slot]
                    {
                        const UHouseVoiceClips* Voice = Clips();
                        const FHouseVoiceClip* Clip = Voice ? Voice->FindMine(Slot) : nullptr;
                        return Clip ? FText::FromString(FString::Printf(TEXT("%.1f s"), Clip->Samples->GetSeconds())) : FText::GetEmpty();
                    }), FHouseUIStyle::LabelSize, HouseMenu::Gold, true)]
                ]
                + SOverlay::Slot().VAlign(VAlign_Center)
                [
                    SNew(SClipMeter)
                    .Visibility_Lambda([IsRecording] { return IsRecording() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
                    .Seconds_Lambda([this] { const UHouseVoiceClips* Voice = Clips(); return Voice ? Voice->GetRecordedSeconds() : 0.f; })
                    .Level_Lambda([this] { const UHouseVoiceClips* Voice = Clips(); return Voice ? Voice->GetMicLevel() : 0.f; })
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                Small(Kit.Toggle(TEXT("REC"), TEXT("STOP"), IsRecording, [this, Slot, IsRecording]
                {
                    if (UHouseVoiceClips* Voice = Clips())
                    {
                        if (IsRecording()) { Voice->StopRecording(); }
                        else { Voice->StartRecording(Slot); }
                    }
                }, TAttribute<bool>::CreateLambda([this, IsRecording]
                {
                    // Another line's button must not throw away the one being recorded.
                    const UHouseVoiceClips* Voice = Clips();
                    return Voice && (!Voice->IsRecording() || IsRecording());
                }), false, &Styles.RecordStyle))
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                Small(Kit.Toggle(TEXT("PLAY"), TEXT("STOP"), [this, Slot] { const UHouseVoiceClips* Voice = Clips(); return Voice && Voice->IsPreviewing(Slot); },
                    [this, Slot] { if (UHouseVoiceClips* Voice = Clips()) { Voice->Preview(Slot); } },
                    TAttribute<bool>::CreateLambda([this] { const UHouseVoiceClips* Voice = Clips(); return Voice && !Voice->IsRecording(); }), false, &Styles.SmallStyle))
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                Small(Kit.Button(Text(TEXT("CLEAR")), [this, Slot] { if (UHouseVoiceClips* Voice = Clips()) { Voice->ClearMine(Slot); } },
                    TAttribute<bool>::CreateLambda(HasClip), false, &Styles.SmallStyle))
            ]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildModal()
{
    return SAssignNew(ModalContent, SBox)
    [
        Kit.Modal(TAttribute<FText>::CreateLambda([this]
        {
            return Confirmation == EConfirmation::Roster ? RosterQuestion.GetQuestion()
                : Text(Confirmation == EConfirmation::Leave ? TEXT("Leave this house?") : TEXT("Quit to desktop?"));
        }), TAttribute<FText>::CreateLambda([this]
        {
            return Confirmation == EConfirmation::Roster ? RosterQuestion.GetConfirm()
                : Text(Confirmation == EConfirmation::Leave ? TEXT("Leave") : TEXT("Quit"));
        }), TAttribute<bool>::CreateLambda([this] { return Confirmation != EConfirmation::None; }),
        [this] { SetConfirmation(EConfirmation::None); }, [this]
        {
            const EConfirmation Choice = Confirmation;
            SetConfirmation(EConfirmation::None);
            if (AHouseController* Player = Controller())
            {
                if (Choice == EConfirmation::Leave) { Player->LobbyLeave(); }
                else if (Choice == EConfirmation::Quit) { Player->LobbyQuit(); }
                else if (Choice == EConfirmation::Roster) { RosterQuestion.Run(*Player); }
            }
        }, ModalCancel)
    ];
}

void SHouseLobbyWidget::RefreshLists()
{
    if (View == EHouseLobbyView::Browser)
    {
        RebuildBrowser();
    }
    if (!IsTitle())
    {
        bNeedsFocus |= Roster->Refresh();
    }
}

void SHouseLobbyWidget::RebuildBrowser()
{
    UHouseGameInstance* Service = Instance();
    const TArray<FHouseLobbyInfo> Info = Service ? Service->GetLobbyInfos() : TArray<FHouseLobbyInfo>{};
    AHouseController* Player = Controller();
    if (Player)
    {
        Player->SelectedLobby = FMath::Clamp(Player->SelectedLobby, 0, FMath::Max(0, Info.Num() - 1));
    }
    const FHouseSocialSettings& Social = FHouseSocialSettings::Get();
    FString Key = FString::FromInt(Info.Num());
    for (int32 Index = 0; Index < Info.Num(); ++Index)
    {
        const FHouseLobbyInfo& House = Info[Index];
        Key += FString::Printf(TEXT("|%s:%d:%d:%d:%d"), *Social.DisplayLobbyName(House.HostName, House.bFriendLobby, Index), House.bFriendLobby, House.OpenSlots, House.MaxSlots, House.PingMs);
    }
    if (!LobbyList)
    {
        return;
    }
    if (Key == LobbyListKey)
    {
        if (Player && BrowserRows.IsValidIndex(Player->SelectedLobby))
        {
            for (int32 Row = 0; Row < BrowserRows.Num(); ++Row)
            {
                BrowserRows[Row]->SetButtonStyle(Row == Player->SelectedLobby ? &Styles.RowSelectedStyle : &Styles.ActionStyle);
            }
        }
        return;
    }
    LobbyListKey = MoveTemp(Key);
    const bool bHadRowFocus = LobbyList->HasFocusedDescendants();
    LobbyList->ClearChildren();
    BrowserRows.Reset();
    if (Info.IsEmpty())
    {
        LobbyList->AddSlot().AutoHeight().Padding(6, 20)
        [Label(TAttribute<FText>::CreateLambda([this]
        {
            const UHouseGameInstance* Finder = Instance();
            return Text(Finder && Finder->IsSearching() ? TEXT("Looking for houses…") : TEXT("No open houses."));
        }), FHouseUIStyle::LabelSize, HouseMenu::Muted)];
        bNeedsFocus |= bHadRowFocus;
        return;
    }
    for (int32 Index = 0; Index < Info.Num(); ++Index)
    {
        const FHouseLobbyInfo& House = Info[Index];
        const int32 Occupied = FMath::Max(1, House.MaxSlots - House.OpenSlots);
        const FText Count = FText::FromString(FString::Printf(TEXT("%d/%d"), Occupied, FMath::Max(Occupied, House.MaxSlots)));
        const FText Ping = House.PingMs > 0 && House.PingMs < 9999
            ? FText::FromString(FString::Printf(TEXT("%d ms"), House.PingMs)) : Text(TEXT("—"));
        TSharedRef<SLobbyResultButton> Row = SNew(SLobbyResultButton)
            .ButtonStyle(Player && Player->SelectedLobby == Index ? &Styles.RowSelectedStyle : &Styles.ActionStyle)
            .IsEnabled_Lambda([this] { return !IsBusy(); })
            .OnHovered_Lambda([this] { Kit.Hover(); })
            .OnClicked_Lambda([this, Index]
            {
                Kit.Click(false);
                SelectLobby(Index, true);
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [Label(FText::FromString(Social.DisplayLobbyName(House.HostName, House.bFriendLobby, Index)), FHouseUIStyle::LabelSize, HouseMenu::Cream, true)]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FHouseUIStyle::Gap, 0, 0, 0)
                [Label(Text(House.bFriendLobby ? TEXT("FRIEND") : TEXT("")), FHouseUIStyle::SmallestText, HouseMenu::Mint, true)]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[SNew(SBox).WidthOverride(48)[Label(Count)]]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)[SNew(SBox).WidthOverride(76)[Label(Ping, FHouseUIStyle::SmallestText, HouseMenu::Muted)]]
            ];
        Row->SetOnFocusReceived(FSimpleDelegate::CreateLambda([this, Index]
        {
            Kit.Hover();
            SelectLobby(Index, false);
        }));
        Row->DoubleClick = FSimpleDelegate::CreateLambda([this, Index] { SelectLobby(Index, false); JoinSelected(); });
        BrowserRows.Add(Row);
        LobbyList->AddSlot().AutoHeight().Padding(0, 0, 3, 5)[Row];
    }
    if (bHadRowFocus && Player && BrowserRows.IsValidIndex(Player->SelectedLobby))
    {
        PreviousFocus = BrowserRows[Player->SelectedLobby];
        bNeedsFocus = true;
    }
}

void SHouseLobbyWidget::SelectLobby(int32 Index, bool bFocus)
{
    AHouseController* Player = Controller();
    if (!Player || !BrowserRows.IsValidIndex(Index))
    {
        return;
    }
    Player->LobbySelect(Index);
    for (int32 Row = 0; Row < BrowserRows.Num(); ++Row)
    {
        BrowserRows[Row]->SetButtonStyle(Row == Player->SelectedLobby ? &Styles.RowSelectedStyle : &Styles.ActionStyle);
    }
    if (bFocus)
    {
        if (ULocalPlayer* Local = Player->GetLocalPlayer())
        {
            if (const TSharedPtr<FSlateUser> User = Local->GetSlateUser())
            {
                User->SetFocus(BrowserRows[Index].ToSharedRef(), EFocusCause::Navigation);
            }
        }
    }
    LobbyScroll->ScrollDescendantIntoView(BrowserRows[Index]);
}

void SHouseLobbyWidget::JoinSelected()
{
    if (AHouseController* Player = Controller(); Player && !IsBusy() && BrowserRows.IsValidIndex(Player->SelectedLobby))
    {
        SeenStatus.Reset();
        Player->LobbyJoin(Player->SelectedLobby);
    }
}

void SHouseLobbyWidget::JoinCode()
{
    if (UHouseGameInstance* Service = Instance(); Service && !IsBusy() && JoinCodeInput && !JoinCodeInput->GetText().IsEmpty())
    {
        SeenStatus.Reset();
        Service->JoinLobbyWithCode(JoinCodeInput->GetText().ToString());
    }
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseLobbySlateTest, "MomsSlipper.Lobby.SlateNavigation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseLobbySlateTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("Slate is initialized"), FSlateApplication::IsInitialized()))
    {
        return false;
    }
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Standalone UI test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AHouseController* Player = World->SpawnActor<AHouseController>();
    AHouseHUD* HUD = World->SpawnActor<AHouseHUD>();
    if (!TestNotNull(TEXT("HUD"), HUD) || !TestNotNull(TEXT("Controller"), Player))
    {
        return false;
    }
    HUD->PlayerOwner = Player;

    FSlateApplication& App = FSlateApplication::Get();
    TSharedRef<SHouseLobbyWidget> Widget = SNew(SHouseLobbyWidget).OwnerHUD(HUD);
    TSharedRef<SWindow> Window = SNew(SWindow)
        .Title(Text(TEXT("Lobby input automation"))).ClientSize(FVector2f(1280.f, 720.f))[Widget];
    App.AddWindow(Window);
    ON_SCOPE_EXIT { Window->RequestDestroyWindow(); };
    Widget->bOnlineServiceReady = true;
    Widget->NextOnlineCheck = TNumericLimits<double>::Max();
    Widget->IntroElapsed = 1.f;
    App.Tick();

    auto Key = [&App](const FKey& Value)
    {
        const FKeyEvent Event(Value, FModifierKeysState(), 0, false, 0, 0);
        App.ProcessKeyDownEvent(Event);
        App.ProcessKeyUpEvent(Event);
    };
    const TSharedPtr<SWidget> First = Widget->FirstFocusable(Widget->GetColumn());
    if (!TestTrue(TEXT("Title rail receives keyboard focus"), First && App.SetKeyboardFocus(First)))
    {
        return false;
    }
    Key(EKeys::Down);
    const TSharedPtr<SWidget> Second = App.GetKeyboardFocusedWidget();
    TestTrue(TEXT("Down moves focus to a different menu item"), Second && Second != First);
    Key(EKeys::Up);
    TestTrue(TEXT("Up returns to the first title action"), App.GetKeyboardFocusedWidget() == First);
    Key(EKeys::Down);
    Key(EKeys::Enter);
    TestEqual(TEXT("Enter activates the highlighted JOIN HOUSE"), Widget->GetView(), EHouseLobbyView::Browser);
    App.Tick();
    if (!TestTrue(TEXT("The join-code box receives text focus"), App.SetKeyboardFocus(Widget->JoinCodeInput)))
    {
        return false;
    }
    for (const TCHAR Character : FString(TEXT("jif")))
    {
        Key(Character == TEXT('j') ? EKeys::J : Character == TEXT('i') ? EKeys::I : EKeys::F);
        App.ProcessKeyCharEvent(FCharacterEvent(Character, FModifierKeysState(), 0, false));
    }
    TestEqual(TEXT("J, I and F are entered as text"), Widget->JoinCodeInput->GetText().ToString(), FString(TEXT("jif")));
    Key(EKeys::BackSpace);
    App.ProcessKeyCharEvent(FCharacterEvent(TCHAR(8), FModifierKeysState(), 0, false));
    Key(EKeys::Enter);
    TestEqual(TEXT("Backspace edits the code and Enter stays in the browser"), Widget->JoinCodeInput->GetText().ToString(),
        FString(TEXT("ji")));
    TestEqual(TEXT("Text submission does not activate the title or Start Round"), Widget->GetView(), EHouseLobbyView::Browser);
    Key(EKeys::Escape);
    TestEqual(TEXT("Escape returns from browser to title"), Widget->GetView(), EHouseLobbyView::Title);
    Widget->IntroElapsed = 1.f;
    App.Tick();

    // Mouse interaction uses the same coordinates and hit-test grid as a real click.
    TArray<TSharedPtr<SWidget>> Focusable;
    TFunction<void(TSharedPtr<SWidget>)> Gather = [&](TSharedPtr<SWidget> Root)
    {
        if (!Root || !Root->GetVisibility().IsVisible() || !Root->IsEnabled()) { return; }
        if (Root->SupportsKeyboardFocus()) { Focusable.Add(Root); return; }
        FChildren* Children = Root->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index) { Gather(Children->GetChildAt(Index)); }
    };
    Gather(Widget->GetColumn());
    constexpr int32 OptionsTarget = 3;
    if (TestTrue(TEXT("The title has five independent targets"), Focusable.Num() == 5))
    {
        FWidgetPath Path;
        if (TestTrue(TEXT("SETTINGS has an arranged Slate hit target"), App.GeneratePathToWidgetUnchecked(Focusable[OptionsTarget].ToSharedRef(), Path)))
        {
            const FGeometry& Geometry = Path.Widgets.Last().Geometry;
            const FVector2D Point = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
            const TSet<FKey> Held{EKeys::LeftMouseButton};
            // Null RHI does not paint a desktop hit-test grid or provide native pointer capture.
            SButton& Options = static_cast<SButton&>(*Focusable[OptionsTarget]);
            Options.SetClickMethod(EButtonClickMethod::MouseUp);
            const FPointerEvent Down(0, Point, Point, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
            const FPointerEvent Up(0, Point, Point, {}, EKeys::LeftMouseButton, 0, FModifierKeysState());
            Options.OnMouseEnter(Geometry, Down);
            Options.OnMouseButtonDown(Geometry, Down);
            Options.OnMouseButtonUp(Geometry, Up);
            Options.SetClickMethod(EButtonClickMethod::DownAndUp);
            TestEqual(TEXT("A mouse click on SETTINGS opens its pane"), Widget->GetView(), EHouseLobbyView::Options);
        }
    }
    // The cards turn both ways, and lead back to wherever they were opened.
    for (const EHouseLobbyView From : {EHouseLobbyView::Options, EHouseLobbyView::Title})
    {
        Widget->SetView(From);
        Widget->OpenGuide();
        App.Tick();
        App.SetKeyboardFocus(Widget->FirstFocusable(Widget->GetColumn()));
        TestEqual(TEXT("How to play opens on its first card"), Widget->Guide->GetShown(), 0);
        Key(EKeys::Left);
        TestEqual(TEXT("Left of the first card is the last one"), Widget->Guide->GetShown(), SHouseGuideCards::CardCount - 1);
        Key(EKeys::Right);
        Key(EKeys::Right);
        TestEqual(TEXT("Right turns to the next card"), Widget->Guide->GetShown(), 1);
        Key(EKeys::Escape);
        TestEqual(TEXT("Escape closes the cards where they were opened"), Widget->GetView(), From);
    }
    // The title is a button of its own, but not a stop for the arrow keys.
    Widget->SetView(EHouseLobbyView::Title);
    TestFalse(TEXT("The title stays out of keyboard navigation"), Widget->TitleLockup->SupportsKeyboardFocus());
    Widget->TitleLockup->SetClickMethod(EButtonClickMethod::MouseDown);
    Widget->TitleLockup->OnMouseButtonDown(Widget->TitleLockup->GetCachedGeometry(), FPointerEvent(0, FVector2D::ZeroVector, FVector2D::ZeroVector,
        {EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0, FModifierKeysState()));
    TestTrue(TEXT("Clicking the title plays a joke"), HUD->GetLastTitlePoke() != INDEX_NONE);
    TestEqual(TEXT("Poking it opens nothing"), Widget->GetView(), EHouseLobbyView::Title);

    // The microphone never outlives the drawer it belongs to.
    UHouseVoiceClips* Voice = UHouseVoiceClips::Get(World);
    for (const bool bEscape : {true, false})
    {
        Widget->SetView(EHouseLobbyView::Clips);
        Voice->StartTestRecording(EHouseVoiceEvent::Kid_Cry);
        App.SetKeyboardFocus(Widget->FirstFocusable(Widget->GetColumn()));
        for (const FKey& Shortcut : {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::X, EKeys::I, EKeys::J, EKeys::V, EKeys::F1, EKeys::F2, EKeys::F4})
        {
            Key(Shortcut);
        }
        TestTrue(TEXT("The lobby's shortcuts leave the clips drawer and the recording alone"), Widget->GetView() == EHouseLobbyView::Clips &&
            Voice->GetRecordingSlot() == EHouseVoiceEvent::Kid_Cry && Widget->Confirmation == SHouseLobbyWidget::EConfirmation::None);
        if (bEscape)
        {
            Widget->Back();
            TestEqual(TEXT("Without a lobby Escape leads to the title"), Widget->GetView(), EHouseLobbyView::Title);
        }
        else
        {
            Widget->Hide();
        }
        TestFalse(TEXT("Closing the drawer closes the microphone"), Voice->IsRecording());
    }
    Widget->Show();
    Widget->SetView(EHouseLobbyView::Title);

    // Streamer Mode: saved at once, hides the code, and still copies the real one.
    UHouseGameInstance* Service = NewObject<UHouseGameInstance>(GEngine);
    Service->HostedLobbyCode = TEXT("MCH-REAL-CODE");
    World->SetGameInstance(Service);
    const FHouseSocialSettings PriorSocial = FHouseSocialSettings::Get();
    FString PriorClipboard;
    FPlatformApplicationMisc::ClipboardPaste(PriorClipboard);
    ON_SCOPE_EXIT
    {
        FHouseSocialSettings::Get() = PriorSocial;
        PriorSocial.Save();
        FPlatformApplicationMisc::ClipboardCopy(*PriorClipboard);
        World->SetGameInstance(nullptr);
    };
    FHouseSocialSettings::Get().bStreamerMode = false;
    TestEqual(TEXT("The lobby shows the code with Streamer Mode off"), Widget->GetShownJoinCode().ToString(), Service->HostedLobbyCode);
    FHouseSocialSettings::Get().Flip(&FHouseSocialSettings::bStreamerMode);
    bool bSaved = false;
    GConfig->GetBool(TEXT("/Script/MomsSlipper.SocialSettings"), TEXT("bStreamerMode"), bSaved, GGameUserSettingsIni);
    TestTrue(TEXT("Streamer Mode is written to GameUserSettings"), bSaved);
    FHouseSocialSettings::Get().bHideLobbyNames = true;
    TestEqual(TEXT("Hide names keeps the new Mom's name out of the host's line"), HideNames(FString(TEXT("Mom left. Maxine")) + HouseMatch::IsNowMom), FString(TEXT("There is a new Mom!")));
    TestEqual(TEXT("and leaves every other line alone"), HideNames(TEXT("The host called everybody back.")), FString(TEXT("The host called everybody back.")));
    TestEqual(TEXT("Streamer Mode hides the code in the lobby"), Widget->GetShownJoinCode().ToString(), FString(TEXT("••••••")));
    Widget->SetView(EHouseLobbyView::Browser);
    Widget->JoinCodeInput->SlatePrepass(1.f); // Bound attributes refresh with layout, which null RHI skips.
    TestTrue(TEXT("Streamer Mode hides a code being typed"), Widget->JoinCodeInput->IsPassword());
    Widget->CopyJoinCode();
    FString Copied;
    FPlatformApplicationMisc::ClipboardPaste(Copied);
    TestEqual(TEXT("Copy join code still copies the real code"), Copied, Service->HostedLobbyCode);

    Widget->SetView(EHouseLobbyView::Options);
    Widget->OwnerHUD.Reset(); // A connected lobby uses the same Options drawer and returns to its roster.
    App.Tick();
    App.SetKeyboardFocus(Widget->Settings->GetTabs()[0]);
    Key(EKeys::Gamepad_FaceButton_Right);
    TestEqual(TEXT("Gamepad B returns from connected Options to the roster"), Widget->GetView(), EHouseLobbyView::Connected);
    Widget->SetView(EHouseLobbyView::Clips);
    Widget->Back();
    TestEqual(TEXT("Escape returns from the clips to the roster"), Widget->GetView(), EHouseLobbyView::Connected);
    Widget->SetConfirmation(SHouseLobbyWidget::EConfirmation::Leave);
    App.Tick();
    App.SetKeyboardFocus(Widget->ModalCancel);
    Key(EKeys::Escape);
    TestEqual(TEXT("Escape dismisses the connected leave confirmation"), Widget->Confirmation, SHouseLobbyWidget::EConfirmation::None);
    return true;
}
#endif
