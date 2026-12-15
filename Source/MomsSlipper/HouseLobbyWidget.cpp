#include "HouseLobbyWidget.h"
#include "AudioDevice.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HouseAudioSettings.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseKeycapWidget.h"
#include "HousePlayerState.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElementTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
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
    const FLinearColor LobbyCream(.96f, .90f, .78f);
    const FLinearColor LobbyGold(.91f, .61f, .28f);
    const FLinearColor LobbyMuted(.63f, .62f, .56f);
    const FLinearColor LobbyMint(.48f, .77f, .66f);
    const FLinearColor LobbyInk(.017f, .022f, .026f);
    const FLinearColor LobbyLine(.48f, .38f, .24f, .52f);
    constexpr float FrameRates[] = {0.f, 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f};
    constexpr float ResolutionScales[] = {50.f, 60.f, 70.f, 75.f, 80.f, 85.f, 90.f, 100.f};
    constexpr float PresetResolutionScales[] = {70.f, 80.f, 90.f, 100.f, 100.f};

    FText Text(const TCHAR* Value) { return FText::FromString(Value); }
    FSlateFontInfo Font(int32 Size, bool bStrong = false, bool bDisplay = false, int32 Tracking = 0)
    {
        static const TSharedRef<FCompositeFont> Family = []
        {
            const TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
            const FString Folder = FPaths::ProjectContentDir() / TEXT("Slate/Fonts");
            Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Regular")), Folder / TEXT("Barlow-Regular.ttf"),
                EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Semibold")), Folder / TEXT("Barlow-SemiBold.ttf"),
                EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Display")), Folder / TEXT("BarlowCondensed-ExtraBold.ttf"),
                EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            return Composite;
        }();
        FSlateFontInfo Result(Family, Size, bDisplay ? FName(TEXT("Display"))
            : bStrong ? FName(TEXT("Semibold")) : FName(TEXT("Regular")));
        Result.LetterSpacing = Tracking;
        return Result;
    }

    TSharedRef<STextBlock> Label(TAttribute<FText> Value, int32 Size = 16, FLinearColor Color = LobbyCream,
        bool bStrong = false)
    {
        return SNew(STextBlock).Text(MoveTemp(Value)).Font(Font(Size, bStrong)).ColorAndOpacity(Color);
    }

    FSlateFontInfo HeroFont()
    {
        FSlateFontInfo Face = Font(75, true, true, 12);
        Face.OutlineSettings.OutlineSize = 1;
        Face.OutlineSettings.OutlineColor = LobbyGold.CopyWithNewOpacity(.48f);
        return Face;
    }

    FSlateRoundedBoxBrush Box(FLinearColor Fill, FLinearColor Outline = FLinearColor::Transparent)
    {
        return FSlateRoundedBoxBrush(Fill, 2.f, Outline, 1.f);
    }

    int32 WrapIndex(int32 Index, int32 Delta, int32 Count)
    {
        return (FMath::Max(0, Index) + Delta + Count) % Count;
    }

    const TCHAR* ModeName(EWindowMode::Type Mode)
    {
        switch (Mode)
        {
        case EWindowMode::Fullscreen: return TEXT("Exclusive fullscreen");
        case EWindowMode::WindowedFullscreen: return TEXT("Borderless fullscreen");
        default: return TEXT("Windowed");
        }
    }

    class SCinematicScrim : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SCinematicScrim) {} SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const FVector2f Size = Geometry.GetLocalSize();
            TArray<FSlateGradientStop> Across;
            Across.Emplace(FVector2f(0, 0), LobbyInk.CopyWithNewOpacity(.94f));
            Across.Emplace(FVector2f(Size.X * .17f, 0), LobbyInk.CopyWithNewOpacity(.82f));
            Across.Emplace(FVector2f(Size.X * .35f, 0), LobbyInk.CopyWithNewOpacity(.46f));
            Across.Emplace(FVector2f(Size.X * .54f, 0), LobbyInk.CopyWithNewOpacity(0.f));
            Across.Emplace(FVector2f(Size.X, 0), LobbyInk.CopyWithNewOpacity(0.f));
            FSlateDrawElement::MakeGradient(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Across), Orient_Vertical);
            TArray<FSlateGradientStop> Edges;
            Edges.Emplace(FVector2f(0, 0), FLinearColor(0, 0, 0, .31f));
            Edges.Emplace(FVector2f(0, Size.Y * .1f), FLinearColor::Transparent);
            Edges.Emplace(FVector2f(0, Size.Y * .87f), FLinearColor::Transparent);
            Edges.Emplace(FVector2f(0, Size.Y), FLinearColor(0, 0, 0, .64f));
            FSlateDrawElement::MakeGradient(Elements, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Edges), Orient_Horizontal);
            return Layer + 1;
        }
    };

    class SRailHighlight : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SRailHighlight) {} SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        float Amount = 0.f;
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            if (Amount <= .001f)
            {
                return Layer;
            }
            const FVector2f Size = Geometry.GetLocalSize();
            TArray<FSlateGradientStop> Stops;
            Stops.Emplace(FVector2f(0, 0), LobbyGold.CopyWithNewOpacity(.26f * Amount));
            Stops.Emplace(FVector2f(Size.X * (.34f + Amount * .32f), 0), LobbyGold.CopyWithNewOpacity(.08f * Amount));
            Stops.Emplace(FVector2f(Size.X, 0), LobbyGold.CopyWithNewOpacity(0.f));
            FSlateDrawElement::MakeGradient(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Stops), Orient_Vertical);
            const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
            FSlateDrawElement::MakeBox(Elements, Layer + 1,
                Geometry.ToPaintGeometry(FVector2f(2.5f, Size.Y - 12.f), FSlateLayoutTransform(FVector2f(0, 6))),
                White, ESlateDrawEffect::None, LobbyGold.CopyWithNewOpacity(Amount));
            return Layer + 1;
        }
    };

    class SMenuMotion : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMenuMotion) {}
            SLATE_ATTRIBUTE(float, Elapsed)
            SLATE_ARGUMENT(float, Delay)
            SLATE_ARGUMENT(TSharedPtr<SButton>, Button)
            SLATE_ARGUMENT(TSharedPtr<SRailHighlight>, Highlight)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Elapsed = Args._Elapsed;
            Delay = Args._Delay;
            Button = Args._Button;
            Highlight = Args._Highlight;
            ChildSlot[Args._Content.Widget];
        }

        virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override
        {
            SCompoundWidget::Tick(Geometry, Time, Delta);
            const float Progress = FMath::Clamp((Elapsed.Get(1.f) - Delay) / .36f, 0.f, 1.f);
            const float Residual = FMath::Pow(1.f - Progress, 3.f);
            const bool bEmphasis = Button && Button->IsEnabled() &&
                (Button->IsHovered() || Button->HasAnyUserFocus().IsSet());
            Emphasis = FMath::FInterpTo(Emphasis, bEmphasis ? 1.f : 0.f, Delta, 14.f);
            if (Highlight)
            {
                Highlight->Amount = Emphasis;
                Highlight->Invalidate(EInvalidateWidgetReason::Paint);
            }
            SetRenderOpacity(1.f - Residual);
            SetRenderTransform(FSlateRenderTransform(FVector2f(-16.f * Residual + 8.f * Emphasis, 9.f * Residual)));
        }
    private:
        TAttribute<float> Elapsed;
        float Delay = 0.f;
        float Emphasis = 0.f;
        TSharedPtr<SButton> Button;
        TSharedPtr<SRailHighlight> Highlight;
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

void SHouseLobbyWidget::InitStyles()
{
    DrawerBrush = Box(LobbyInk.CopyWithNewOpacity(.85f), LobbyLine);
    RuleBrush = FSlateColorBrush(LobbyLine);
    ActionStyle = FButtonStyle()
        .SetNormal(Box(FLinearColor(.08f, .09f, .10f, .74f), LobbyLine))
        .SetHovered(Box(LobbyGold.CopyWithNewOpacity(.15f), LobbyGold))
        .SetPressed(Box(LobbyGold.CopyWithNewOpacity(.24f), LobbyGold))
        .SetDisabled(Box(LobbyInk.CopyWithNewOpacity(.64f)))
        .SetNormalPadding(FMargin(13, 8)).SetPressedPadding(FMargin(13, 8));
    RailStyle = FButtonStyle()
        .SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
        .SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(15, 10)).SetPressedPadding(FMargin(15, 10));
    TabInactiveButtonStyle = RailStyle;
    TabActiveButtonStyle = RailStyle;
    TabActiveButtonStyle.SetNormal(Box(LobbyGold.CopyWithNewOpacity(.12f)));
    RowSelectedStyle = ActionStyle;
    RowSelectedStyle.SetNormal(Box(LobbyGold.CopyWithNewOpacity(.14f), LobbyGold.CopyWithNewOpacity(.7f)));
    CodeStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
    CodeStyle.SetBackgroundImageNormal(Box(FLinearColor(.012f, .017f, .022f), LobbyLine))
        .SetBackgroundImageHovered(Box(LobbyInk, LobbyMuted)).SetBackgroundImageFocused(Box(LobbyInk, LobbyGold))
        .SetBackgroundImageReadOnly(Box(LobbyInk, LobbyLine)).SetForegroundColor(LobbyCream).SetFocusedForegroundColor(LobbyCream)
        .SetTextStyle(FTextBlockStyle().SetFont(Font(17, true)).SetColorAndOpacity(LobbyCream))
        .SetPadding(FMargin(12, 9));
    VolumeStyle = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
    VolumeStyle.SetNormalBarImage(Box(LobbyMuted.CopyWithNewOpacity(.5f)))
        .SetHoveredBarImage(Box(LobbyGold.CopyWithNewOpacity(.5f)))
        .SetNormalThumbImage(FSlateRoundedBoxBrush(LobbyGold, 2.f, FVector2f(12.f, 18.f)))
        .SetHoveredThumbImage(FSlateRoundedBoxBrush(LobbyCream, 2.f, FVector2f(12.f, 18.f)));
}

void SHouseLobbyWidget::Construct(const FArguments& Args)
{
    OwnerHUD = Args._OwnerHUD;
    InitStyles();
    LoadSettings();
    if (GConfig)
    {
        GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
    }

    SAssignNew(Views, SWidgetSwitcher)
        + SWidgetSwitcher::Slot()[BuildTitle()]
        + SWidgetSwitcher::Slot()[BuildBrowser()]
        + SWidgetSwitcher::Slot()[BuildConnected()]
        + SWidgetSwitcher::Slot()[BuildOptions()];

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()[SNew(SCinematicScrim).Visibility(EVisibility::HitTestInvisible)]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(FMargin(52, 30, 0, 66))
        [
            SNew(SBox)
            .WidthOverride_Lambda([this] { return FOptionalSize(RailWidth); })
            .IsEnabled_Lambda([this] { return Confirmation == EConfirmation::None; })
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                .HAlign(HAlign_Left).VAlign(VAlign_Center).Clipping(EWidgetClipping::ClipToBounds)
                [
                    SNew(SMenuMotion).Elapsed_Lambda([this] { return IntroElapsed; }).Delay(0.f)
                    [
                        SNew(SBox).WidthOverride_Lambda([this] { return FOptionalSize(View == EHouseLobbyView::Title ? 494.f : 586.f); })
                        [Views.ToSharedRef()]
                    ]
                ]
            ]
        ]
        + SOverlay::Slot().VAlign(VAlign_Bottom).Padding(FMargin(52, 0, 36, 20))
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 9)
            [SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&RuleBrush)]]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f)
                [SNew(STextBlock).Text(this, &SHouseLobbyWidget::GetNetworkLabel).Font(Font(13, true, false, 95)).ColorAndOpacity(LobbyCream)]
                + SHorizontalBox::Slot().AutoWidth()
                [SNew(STextBlock).Text(this, &SHouseLobbyWidget::GetLegend).Font(Font(13, true)).ColorAndOpacity(LobbyCream)]
            ]
        ]
        + SOverlay::Slot()[BuildModal()]
    ];
}

void SHouseLobbyWidget::Show()
{
    SetVisibility(EVisibility::Visible);
    SetView(IsTitle() ? EHouseLobbyView::Title : EHouseLobbyView::Connected);
    IntroElapsed = 0.f;
    NextOnlineCheck = 0.0;
    NextListRefresh = 0.0;
    bNeedsFocus = true;
}

void SHouseLobbyWidget::Hide()
{
    SaveAudio();
    SetConfirmation(EConfirmation::None);
    SetVisibility(EVisibility::Collapsed);
}

void SHouseLobbyWidget::Tick(const FGeometry& Geometry, double Time, float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    if (!GetVisibility().IsVisible())
    {
        return;
    }
    const FVector2f Size = Geometry.GetLocalSize();
    // Limit the rail by both axes so a 21:9 viewport still gives the room most of its width.
    RailWidth = FMath::Clamp(FMath::Min(Size.X * .377f - 52.f, Size.Y * .70f), 210.f, 770.f);
    IntroElapsed += FMath::Min(Delta, .06f);
    const bool bTitle = IsTitle();
    if ((View == EHouseLobbyView::Connected && bTitle) ||
        ((View == EHouseLobbyView::Title || View == EHouseLobbyView::Browser) && !bTitle))
    {
        SetView(bTitle ? EHouseLobbyView::Title : EHouseLobbyView::Connected);
    }
    if (Time >= NextOnlineCheck)
    {
        UHouseGameInstance* Service = Instance();
        bOnlineServiceReady = Service && Service->IsOnlineServiceReady();
        NextOnlineCheck = Time + 1.5;
    }
    if (Time >= NextListRefresh)
    {
        RefreshLists();
        NextListRefresh = Time + .20;
    }
    if (bNeedsFocus)
    {
        RestoreFocus();
    }
}

TSharedPtr<SWidget> SHouseLobbyWidget::FirstFocusable(const TSharedPtr<SWidget>& Root) const
{
    if (!Root || !Root->GetVisibility().IsVisible() || !Root->IsEnabled())
    {
        return nullptr;
    }
    if (Root->SupportsKeyboardFocus() && Root != JoinCodeInput)
    {
        return Root;
    }
    // Only the visible tab or view participates. A switcher still owns its inactive children.
    if (Root == Views)
    {
        return FirstFocusable(Views->GetActiveWidget());
    }
    if (Root == OptionPages)
    {
        return FirstFocusable(OptionPages->GetActiveWidget());
    }
    FChildren* Children = Root->GetChildren();
    for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
    {
        if (TSharedPtr<SWidget> Child = FirstFocusable(Children->GetChildAt(Index)))
        {
            return Child;
        }
    }
    return nullptr;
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
    TSharedPtr<SWidget> Target = Confirmation != EConfirmation::None ? ModalCancel : FirstFocusable(Views->GetActiveWidget());
    if (Confirmation == EConfirmation::None && PreviousFocus.IsValid())
    {
        const TSharedPtr<SWidget> Previous = PreviousFocus.Pin();
        if (Previous->IsEnabled() && User->SetFocus(Previous.ToSharedRef(), EFocusCause::SetDirectly))
        {
            PreviousFocus.Reset();
            bNeedsFocus = false;
            return;
        }
        PreviousFocus.Reset();
    }
    bNeedsFocus = !User->SetFocus(Target ? Target.ToSharedRef() : AsShared(), EFocusCause::Navigation);
}

FReply SHouseLobbyWidget::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    bGamepad = Key.IsGamepadKey();
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        Back();
        return FReply::Handled();
    }
    if (IsEditingCode())
    {
        return FReply::Unhandled();
    }
    const int32 Direction = Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down ? 1
        : Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up ? -1 : 0;
    if (Confirmation != EConfirmation::None)
    {
        return Direction && NavigateFocus(Direction, Event.GetUserIndex()) ? FReply::Handled() : FReply::Unhandled();
    }
    if (Event.IsRepeat() && !Direction)
    {
        return FReply::Unhandled();
    }
    if (View == EHouseLobbyView::Title && !IsBusy())
    {
        if (Key == EKeys::F1 && bOnlineServiceReady)
        {
            if (AHouseController* Player = Controller())
            {
                if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
                Player->LobbyHost();
            }
            return FReply::Handled();
        }
        if (Key == EKeys::F2 && bOnlineServiceReady)
        {
            if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
            OpenBrowser();
            return FReply::Handled();
        }
    }
    if (View == EHouseLobbyView::Connected && Key == EKeys::I && IsSteamHost() && !IsBusy())
    {
        if (AHouseController* Player = Controller())
        {
            if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
            Player->LobbyInvite();
        }
        return FReply::Handled();
    }
    if (View == EHouseLobbyView::Connected && Key == EKeys::F4 && CanLeave() && !IsBusy())
    {
        SetConfirmation(EConfirmation::Leave);
        return FReply::Handled();
    }
    if (View == EHouseLobbyView::Browser && !IsBusy())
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
        if (bRowsFocused && Player && Direction && BrowserRows.IsValidIndex(Player->SelectedLobby + Direction))
        {
            SelectLobby(Player->SelectedLobby + Direction, true);
            return FReply::Handled();
        }
    }
    if (Direction && NavigateFocus(Direction, Event.GetUserIndex()))
    {
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
}

bool SHouseLobbyWidget::NavigateFocus(int32 Step, uint32 UserIndex)
{
    TArray<TSharedPtr<SWidget>> Items;
    TFunction<void(const TSharedPtr<SWidget>&)> Collect = [&](const TSharedPtr<SWidget>& Node)
    {
        if (!Node || !Node->GetVisibility().IsVisible() || !Node->IsEnabled()) { return; }
        if (Node == OptionPages)
        {
            Collect(OptionPages->GetActiveWidget());
            return;
        }
        if (Node->SupportsKeyboardFocus())
        {
            Items.Add(Node);
            return;
        }
        FChildren* Children = Node->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
        {
            Collect(Children->GetChildAt(Index));
        }
    };
    Collect(Confirmation == EConfirmation::None ? Views->GetActiveWidget() : ModalContent);
    if (Items.IsEmpty()) { return false; }
    FSlateApplication& Slate = FSlateApplication::Get();
    const int32 Current = Items.IndexOfByKey(Slate.GetUserFocusedWidget(UserIndex));
    const int32 Next = Current == INDEX_NONE ? 0 : WrapIndex(Current, Step, Items.Num());
    return Slate.SetUserFocus(UserIndex, Items[Next], EFocusCause::Navigation);
}

FReply SHouseLobbyWidget::OnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
    bGamepad = false;
    if (!HasFocusedDescendants())
    {
        bNeedsFocus = true;
    }
    return FReply::Handled();
}

void SHouseLobbyWidget::SetView(EHouseLobbyView Next)
{
    if (Next != View)
    {
        if (View == EHouseLobbyView::Options)
        {
            SaveAudio();
        }
        if (Next == EHouseLobbyView::Options)
        {
            LoadSettings();
            ReadResolutions();
        }
        SetConfirmation(EConfirmation::None);
        PreviousFocus.Reset();
        View = Next;
        Views->SetActiveWidgetIndex(static_cast<int32>(View));
        IntroElapsed = 0.f;
        bNeedsFocus = true;
        RefreshLists();
    }
}

void SHouseLobbyWidget::SetTab(EOptionsTab Next)
{
    if (Next != Tab)
    {
        SaveAudio();
        Tab = Next;
        OptionPages->SetActiveWidgetIndex(static_cast<int32>(Tab));
        for (int32 Index = 0; Index < Tabs.Num(); ++Index)
        {
            Tabs[Index]->SetButtonStyle(Index == static_cast<int32>(Tab) ? &TabActiveButtonStyle : &TabInactiveButtonStyle);
        }
    }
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
    if (Confirmation != EConfirmation::None)
    {
        SetConfirmation(EConfirmation::None);
    }
    else if (View == EHouseLobbyView::Options || View == EHouseLobbyView::Browser)
    {
        SetView(IsTitle() ? EHouseLobbyView::Title : EHouseLobbyView::Connected);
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

UHouseGameInstance* SHouseLobbyWidget::Instance() const
{
    const AHouseController* Player = Controller();
    return Player ? Player->GetGameInstance<UHouseGameInstance>() : nullptr;
}

bool SHouseLobbyWidget::IsTitle() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World && World->GetNetMode() == NM_Standalone && !World->IsPlayInEditor();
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

FText SHouseLobbyWidget::GetNetworkLabel() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    const UHouseGameInstance* Service = Instance();
    const TCHAR* Network = World && World->IsPlayInEditor() ? TEXT("EDITOR")
        : !bOnlineServiceReady ? TEXT("OFFLINE")
        : Service && Service->IsLanPlay() ? TEXT("LAN") : TEXT("STEAM");
    return FText::FromString(Version.IsEmpty() ? FString(Network) : FString::Printf(TEXT("%s   /   v%s"), Network, *Version));
}

FText SHouseLobbyWidget::GetLegend() const
{
    if (bGamepad)
    {
        return Text(TEXT("[A] Select     [B] Back"));
    }
    if (Confirmation != EConfirmation::None)
    {
        return Text(TEXT("[Enter] Select     [Esc] Cancel"));
    }
    if (View == EHouseLobbyView::Title)
    {
        return Text(TEXT("[Enter] Select     [Esc] Quit     [F1] Host     [F2] Browse"));
    }
    if (View == EHouseLobbyView::Browser)
    {
        return Text(TEXT("[Enter] Select / join     [Esc] Back     [J] Join selected"));
    }
    if (View == EHouseLobbyView::Connected)
    {
        return IsSteamHost() ? Text(TEXT("[Enter] Select     [I] Invite     [F4] Leave"))
            : Text(TEXT("[Enter] Select     [Esc] Back"));
    }
    return Text(TEXT("[Enter] Select     [Esc] Back"));
}

FText SHouseLobbyWidget::GetStatus() const
{
    const UHouseGameInstance* Service = Instance();
    return Service ? FText::FromString(Service->GetLobbyStatus()) : FText::GetEmpty();
}

TSharedRef<SButton> SHouseLobbyWidget::Button(TAttribute<FText> Caption, TFunction<void()> Action,
    TAttribute<bool> Enabled, bool bTabSound, const FButtonStyle* Style)
{
    TSharedRef<SButton> Result = SNew(SButton)
        .ButtonStyle(Style ? Style : &ActionStyle)
        .IsEnabled(MoveTemp(Enabled))
        .HAlign(HAlign_Center)
        .OnHovered_Lambda([this] { bGamepad = false; if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } })
        .OnClicked_Lambda([this, Action = MoveTemp(Action), bTabSound]
        {
            if (OwnerHUD.IsValid())
            {
                if (bTabSound) { OwnerHUD->PlayUiTab(); }
                else { OwnerHUD->PlayUiClick(); }
            }
            Action();
            return FReply::Handled();
        })
        [Label(MoveTemp(Caption), 17, LobbyCream, true)];
    Result->SetOnFocusReceived(FSimpleDelegate::CreateLambda([this] { if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } }));
    return Result;
}

TSharedRef<SWidget> SHouseLobbyWidget::RailAction(TAttribute<FText> Caption, TFunction<void()> Action,
    int32 Order, TAttribute<bool> Enabled)
{
    TSharedRef<STextBlock> Title = SNew(STextBlock).Text(MoveTemp(Caption))
        .Font(Font(34, true, true, 90)).ShadowOffset(FVector2D(0, 2)).ShadowColorAndOpacity(LobbyInk);
    TSharedRef<SButton> Link = SNew(SButton)
        .ButtonStyle(&RailStyle).HAlign(HAlign_Left).IsEnabled(MoveTemp(Enabled))
        .OnHovered_Lambda([this] { bGamepad = false; if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } })
        .OnClicked_Lambda([this, Action = MoveTemp(Action)]
        {
            if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
            Action();
            return FReply::Handled();
        })
        [Title];
    Link->SetOnFocusReceived(FSimpleDelegate::CreateLambda([this] { if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } }));
    Title->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([Weak = Link.ToWeakPtr(), Order]
    {
        if (const TSharedPtr<SButton> Button = Weak.Pin())
        {
            if (Button->IsHovered() || Button->HasAnyUserFocus().IsSet()) { return FSlateColor(LobbyGold); }
        }
        return FSlateColor(Order == 0 ? LobbyCream : LobbyCream.CopyWithNewOpacity(.85f));
    }));
    TSharedRef<SRailHighlight> Highlight = SNew(SRailHighlight).Visibility(EVisibility::HitTestInvisible);
    return SNew(SMenuMotion)
        .Elapsed_Lambda([this] { return IntroElapsed; })
        .Delay(.07f + .045f * Order).Button(Link).Highlight(Highlight)
        [
            SNew(SOverlay)
            + SOverlay::Slot()[Highlight]
            + SOverlay::Slot()[Link]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::Heading(const TCHAR* Caption)
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Text(Text(Caption)).Font(Font(42, true, true, 85)).ColorAndOpacity(LobbyCream)
            .ShadowOffset(FVector2D(0, 2)).ShadowColorAndOpacity(LobbyInk)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 7, 0, 17)
        [SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&RuleBrush)]];
}

TSharedRef<SWidget> SHouseLobbyWidget::Drawer(TSharedRef<SWidget> Content)
{
    // The blur is limited to the drawer's own rectangle.
    return SNew(SBackgroundBlur).BlurStrength(6.f).BlurRadius(10)
        [SNew(SBorder).BorderImage(&DrawerBrush).Padding(FMargin(25, 23))[Content]];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildTitle()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 1)
        [
            SNew(STextBlock).Text(Text(TEXT("MOM'S"))).Font(Font(29, true, true, 780)).ColorAndOpacity(LobbyGold)
            .ShadowOffset(FVector2D(0, 2)).ShadowColorAndOpacity(LobbyInk)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Text(Text(TEXT("COMING HOME"))).Font(HeroFont()).ColorAndOpacity(LobbyCream)
            .ShadowOffset(FVector2D(1, 4)).ShadowColorAndOpacity(LobbyInk)
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(1, 9, 0, 11)
        [SNew(SBox).WidthOverride(328).HeightOverride(1)[SNew(SImage).Image(&RuleBrush)]]
        + SVerticalBox::Slot().AutoHeight().Padding(1, 0, 0, 32)
        [
            SNew(STextBlock).Font(Font(18)).ColorAndOpacity(LobbyMuted).Text_Lambda([this]
            {
                static const TCHAR* Lines[] = {TEXT("Nobody thawed the chicken."), TEXT("The garage door just opened."),
                    TEXT("You have time for one good hiding spot.")};
                return Text(Lines[(static_cast<int32>(IntroElapsed / 7.f) % UE_ARRAY_COUNT(Lines))]);
            })
        ]
        + SVerticalBox::Slot().AutoHeight()
        [RailAction(TAttribute<FText>::CreateLambda([this]
        {
            const UHouseGameInstance* Service = Instance();
            return Text(Service && Service->IsHosting() ? TEXT("OPENING HOUSE…") : TEXT("HOST LOBBY"));
        }), [this] { if (AHouseController* Player = Controller()) { Player->LobbyHost(); } }, 0,
            TAttribute<bool>::CreateLambda([this] { return bOnlineServiceReady && !IsBusy(); }))]
        + SVerticalBox::Slot().AutoHeight()
        [RailAction(Text(TEXT("JOIN LOBBY")), [this] { OpenBrowser(); }, 1,
            TAttribute<bool>::CreateLambda([this] { return bOnlineServiceReady && !IsBusy(); }))]
        + SVerticalBox::Slot().AutoHeight()
        [RailAction(Text(TEXT("OPTIONS")), [this] { SetView(EHouseLobbyView::Options); }, 2)]
        + SVerticalBox::Slot().AutoHeight()
        [RailAction(Text(TEXT("QUIT TO DESKTOP")), [this] { SetConfirmation(EConfirmation::Quit); }, 3)]
        + SVerticalBox::Slot().AutoHeight().Padding(2, 15, 0, 0)
        [SNew(STextBlock).Text(this, &SHouseLobbyWidget::GetStatus).Font(Font(15)).ColorAndOpacity(LobbyMuted).AutoWrapText(true)];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildBrowser()
{
    const auto NotBusy = TAttribute<bool>::CreateLambda([this] { return !IsBusy(); });
    return Drawer(SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Heading(TEXT("JOIN LOBBY"))]
        + SVerticalBox::Slot().AutoHeight().Padding(4, 0, 3, 7)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f)[Label(Text(TEXT("HOUSE NAME")), 14, LobbyMuted, true)]
            + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(77)[Label(Text(TEXT("FRIEND")), 14, LobbyMuted, true)]]
            + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(81)[Label(Text(TEXT("PLAYERS")), 14, LobbyMuted, true)]]
            + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(63)[Label(Text(TEXT("PING")), 14, LobbyMuted, true)]]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).HeightOverride(205)
            [
                SAssignNew(LobbyScroll, SScrollBox)
                + SScrollBox::Slot()[SAssignNew(LobbyList, SVerticalBox)]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)
            [
                SAssignNew(JoinCodeInput, SEditableTextBox)
                .Style(&CodeStyle).HintText(Text(TEXT("Paste a join code"))).SelectAllTextWhenFocused(false)
                .ClearKeyboardFocusOnCommit(false).IsEnabled(NotBusy)
                .OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Method)
                {
                    if (Method == ETextCommit::OnEnter)
                    {
                        if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
                        JoinCode();
                    }
                })
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [Button(Text(TEXT("Join by code")), [this] { JoinCode(); },
                TAttribute<bool>::CreateLambda([this] { return !IsBusy() && JoinCodeInput && !JoinCodeInput->GetText().IsEmpty(); }))]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 15)
        [
            SNew(STextBlock).Font(Font(15)).ColorAndOpacity(LobbyMuted).AutoWrapText(true).Text_Lambda([this]
            {
                const UHouseGameInstance* Service = Instance();
                if (Service && Service->IsSearching()) { return Text(TEXT("Looking for open houses…")); }
                if (Service && Service->IsJoining()) { return Text(TEXT("Connecting to house…")); }
                return GetStatus();
            })
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [Button(Text(TEXT("Back")), [this] { SetView(EHouseLobbyView::Title); }, true, true)]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [Button(Text(TEXT("Refresh")), [this] { if (AHouseController* Player = Controller()) { Player->LobbyFind(); } }, NotBusy, true)]
            + SHorizontalBox::Slot().FillWidth(1.f)
            [Button(Text(TEXT("Join selected house")), [this] { JoinSelected(); },
                TAttribute<bool>::CreateLambda([this] { return !IsBusy() && !BrowserRows.IsEmpty(); }))]
        ]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildOptions()
{
    const TCHAR* Names[] = {TEXT("Sound"), TEXT("Video"), TEXT("Controls")};
    const TSharedRef<SHorizontalBox> TabBar = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        const EOptionsTab Page = static_cast<EOptionsTab>(Index);
        TSharedRef<SButton> TabButton = Button(Text(Names[Index]), [this, Page] { SetTab(Page); }, true, true,
            Index == 0 ? &TabActiveButtonStyle : &TabInactiveButtonStyle);
        Tabs.Add(TabButton);
        TabBar->AddSlot().FillWidth(1.f).Padding(0, 0, 6, 0)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[TabButton]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBox).HeightOverride(2)
                [SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .ColorAndOpacity_Lambda([this, Page] { return Tab == Page ? LobbyGold : LobbyLine; })]
            ]
        ];
    }
    return Drawer(SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Heading(TEXT("OPTIONS"))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 15)[TabBar]
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(OptionPages, SWidgetSwitcher)
            + SWidgetSwitcher::Slot()[BuildSound()]
            + SWidgetSwitcher::Slot()[BuildVideo()]
            + SWidgetSwitcher::Slot()[BuildControls()]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 16, 0, 0)
        [Button(Text(TEXT("Back")), [this] { SetView(IsTitle() ? EHouseLobbyView::Title : EHouseLobbyView::Connected); }, true, true)]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildSound()
{
    // One row per channel: name and level, a slider that previews live, and its own mute toggle.
    // The ini is written once a drag ends (mouse or controller capture), never on every tick.
    auto Channel = [this](const TCHAR* Name, float FHouseVolumeSettings::*Level, bool FHouseVolumeSettings::*Muted,
        const TCHAR* Hint)
    {
        const TSharedRef<SButton> MuteButton = Button(TAttribute<FText>::CreateLambda([this, Muted]
            {
                return Text(Volumes.*Muted ? TEXT("Unmute") : TEXT("Mute"));
            }),
            [this, Muted] { Volumes.*Muted = !(Volumes.*Muted); bAudioDirty = true; PreviewAudio(); SaveAudio(); });
        MuteButton->SetToolTipText(FText::FromString(FString::Printf(TEXT("Mute or unmute %s"), Name)));
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(Text(Name), 18)]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [Label(TAttribute<FText>::CreateLambda([this, Level, Muted]
                    {
                        return Volumes.*Muted ? Text(TEXT("Muted")) : FText::AsPercent(Volumes.*Level);
                    }), 18, LobbyGold, true)]
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0, 0, 12, 0)
                [
                    SNew(SSlider).Style(&VolumeStyle).StepSize(.025f)
                    .Value_Lambda([this, Level] { return Volumes.*Level; })
                    .OnValueChanged_Lambda([this, Level](float Value)
                    {
                        Volumes.*Level = Value;
                        bAudioDirty = true;
                        PreviewAudio();
                    })
                    .OnMouseCaptureEnd(this, &SHouseLobbyWidget::SaveAudio)
                    .OnControllerCaptureEnd(this, &SHouseLobbyWidget::SaveAudio)
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MuteButton]
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)[Label(Text(Hint), 13, LobbyMuted)];
    };
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [Channel(TEXT("Master"), &FHouseVolumeSettings::Master, &FHouseVolumeSettings::bMasterMuted, TEXT("Everything you hear."))]
        + SVerticalBox::Slot().AutoHeight()
        [Channel(TEXT("Music"), &FHouseVolumeSettings::Music, &FHouseVolumeSettings::bMusicMuted,
            TEXT("Home screen theme and round-end music."))]
        + SVerticalBox::Slot().AutoHeight()
        [Channel(TEXT("Sound effects"), &FHouseVolumeSettings::Sfx, &FHouseVolumeSettings::bSfxMuted,
            TEXT("Footsteps, slipper, farts, crying, doors, chimes and menu clicks."))];
}

TSharedRef<SWidget> SHouseLobbyWidget::Setting(const TCHAR* Name, TAttribute<FText> Value, TFunction<void(int32)> Change)
{
    const TSharedRef<SButton> Previous = Button(Text(TEXT("‹")), [Change] { Change(-1); }, true, true);
    const TSharedRef<SButton> Next = Button(Text(TEXT("›")), [Change] { Change(1); }, true, true);
    Previous->SetToolTipText(FText::FromString(FString(TEXT("Previous ")) + Name));
    Next->SetToolTipText(FText::FromString(FString(TEXT("Next ")) + Name));
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(.38f).VAlign(VAlign_Center)[Label(Text(Name), 17)]
        + SHorizontalBox::Slot().AutoWidth()[Previous]
        + SHorizontalBox::Slot().FillWidth(.62f).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [Label(MoveTemp(Value), 17, LobbyGold, true)]
        + SHorizontalBox::Slot().AutoWidth()[Next];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildVideo()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Setting(TEXT("Display mode"), TAttribute<FText>::CreateLambda([this] { return Text(ModeName(PendingMode)); }),
            [this](int32 Step) { PendingMode = static_cast<EWindowMode::Type>(WrapIndex(PendingMode, Step, 3)); })]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Setting(TEXT("Resolution"), TAttribute<FText>::CreateLambda([this]
        {
            return FText::FromString(FString::Printf(TEXT("%d × %d"), PendingResolution.X, PendingResolution.Y));
        }), [this](int32 Step)
        {
            if (!Resolutions.IsEmpty()) { PendingResolution = Resolutions[WrapIndex(Resolutions.IndexOfByKey(PendingResolution), Step, Resolutions.Num())]; }
        })]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Setting(TEXT("Quality"), TAttribute<FText>::CreateLambda([this]
        {
            static const TCHAR* Quality[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")};
            return Text(PendingQuality >= 0 && PendingQuality < UE_ARRAY_COUNT(Quality) ? Quality[PendingQuality] : TEXT("Custom"));
        }), [this](int32 Step)
        {
            PendingQuality = WrapIndex(PendingQuality, Step, 5);
            if (PendingQuality >= 0 && PendingQuality < UE_ARRAY_COUNT(PresetResolutionScales))
            {
                PendingResolutionScale = PresetResolutionScales[PendingQuality];
            }
        })]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Setting(TEXT("Resolution scale"), TAttribute<FText>::CreateLambda([this]
        {
            const TCHAR* Mode = PendingQuality == 0 ? TEXT("Spatial") : TEXT("TSR");
            return FText::FromString(FString::Printf(TEXT("%d%% (%s)"), FMath::RoundToInt(PendingResolutionScale), Mode));
        }), [this](int32 Step)
        {
            int32 Current = UE_ARRAY_COUNT(ResolutionScales) - 1;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(ResolutionScales); ++Index)
            {
                if (FMath::Abs(ResolutionScales[Index] - PendingResolutionScale) <= 2.5f)
                {
                    Current = Index;
                    break;
                }
            }
            PendingResolutionScale = ResolutionScales[WrapIndex(Current, Step, UE_ARRAY_COUNT(ResolutionScales))];
        })]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Setting(TEXT("V-Sync"), TAttribute<FText>::CreateLambda([this] { return Text(bPendingVSync ? TEXT("On") : TEXT("Off")); }),
            [this](int32) { bPendingVSync = !bPendingVSync; })]
        + SVerticalBox::Slot().AutoHeight()
        [Setting(TEXT("Frame limit"), TAttribute<FText>::CreateLambda([this]
        {
            return PendingFrameRate <= 0 ? Text(TEXT("Unlimited"))
                : FText::FromString(FString::Printf(TEXT("%d FPS"), FMath::RoundToInt(PendingFrameRate)));
        }), [this](int32 Step)
        {
            int32 Current = INDEX_NONE;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(FrameRates); ++Index)
            {
                if (FMath::IsNearlyEqual(FrameRates[Index], PendingFrameRate)) { Current = Index; break; }
            }
            PendingFrameRate = FrameRates[WrapIndex(Current, Step, UE_ARRAY_COUNT(FrameRates))];
        })]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 15, 0, 0)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [Label(TAttribute<FText>::CreateLambda([this]
            {
                return Text(IsVideoDirty() ? TEXT("Unapplied changes") : TEXT("Settings up to date"));
            }), 15, LobbyMuted)]
            + SHorizontalBox::Slot().AutoWidth()
            [Button(Text(TEXT("Apply video")), [this] { ApplyVideo(); }, TAttribute<bool>::CreateLambda([this] { return IsVideoDirty(); }))]
        ];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildControls()
{
    struct FBinding
    {
        const TCHAR* Keys[4];
        EHouseMouseButton MouseButton;
        const TCHAR* Action;
    };
    const FBinding Bindings[] = {
        {{TEXT("W"), TEXT("A"), TEXT("S"), TEXT("D")}, EHouseMouseButton::None, TEXT("Move")},
        {{TEXT("MOUSE"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Look")},
        {{TEXT("SPACE"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Jump / mantle")},
        {{TEXT("CTRL"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Crouch")},
        {{TEXT("C"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Dodge roll")},
        {{TEXT("R"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Faint / play dead")},
        {{TEXT("E"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Hide, carry, deposit, lock or check spot")},
        {{TEXT("1"), TEXT("2"), TEXT("3"), nullptr}, EHouseMouseButton::None, TEXT("Moon / Star / Cloud")},
        {{TEXT("Q"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("YEET a prop")},
        {{TEXT("F"), TEXT("G"), TEXT("H"), nullptr}, EHouseMouseButton::None, TEXT("Suppress a sneeze")},
        {{TEXT("X"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Fart (works while carried or hidden)")},
        {{nullptr, nullptr, nullptr, nullptr}, EHouseMouseButton::Left, TEXT("Kid: cry for help while carried")},
        {{nullptr, nullptr, nullptr, nullptr}, EHouseMouseButton::Left, TEXT("Mom: throw tactical slipper")},
        {{nullptr, nullptr, nullptr, nullptr}, EHouseMouseButton::Right, TEXT("Hold to charge the slipper")},
        {{TEXT("V"), nullptr, nullptr, nullptr}, EHouseMouseButton::None, TEXT("Proximity voice")}
    };
    const TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
    const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bindings); ++Index)
    {
        const FBinding& Entry = Bindings[Index];
        const TSharedRef<SHorizontalBox> KeysRow = SNew(SHorizontalBox);
        if (Entry.MouseButton != EHouseMouseButton::None)
        {
            KeysRow->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SKeycapBadge).MouseButton(Entry.MouseButton).Style(EHouseKeycapStyle::Highlight).Compact(true)];
        }
        else
        {
            for (const TCHAR* KeyText : Entry.Keys)
            {
                if (!KeyText) { break; }
                KeysRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
                [SNew(SKeycapBadge).KeyLabel(Text(KeyText)).Compact(true)];
            }
        }
        (Index < (UE_ARRAY_COUNT(Bindings) + 1) / 2 ? Left : Right)->AddSlot().AutoHeight().Padding(0, 0, 0, 9)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)[KeysRow]
            + SVerticalBox::Slot().AutoHeight()[Label(Text(Entry.Action), 15)]
        ];
    }
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(.44f).Padding(0, 0, 12, 0)[Left]
        + SHorizontalBox::Slot().FillWidth(.56f)[Right];
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildConnected()
{
    auto SteamHostOnly = TAttribute<EVisibility>::CreateLambda([this]
    {
        return IsSteamHost() ? EVisibility::Visible : EVisibility::Collapsed;
    });
    const auto NotBusy = TAttribute<bool>::CreateLambda([this] { return !IsBusy(); });
    return Drawer(SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Heading(TEXT("THE HOUSE"))]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Font(Font(33, true, true, 50)).ColorAndOpacity(LobbyGold).Text_Lambda([this]
            {
                const AHouseGameState* Game = State();
                return FText::FromString(FString::Printf(TEXT("MOM  %02d    /    %02d  KIDS"),
                    Game ? Game->Round.MomWins : 0, Game ? Game->Round.KidsWins : 0));
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 14)
        [
            SNew(STextBlock).Font(Font(15)).ColorAndOpacity(LobbyMuted).Text_Lambda([this]
            {
                const AHouseGameState* Game = State();
                return FText::FromString(FString::Printf(TEXT("Round %d    •    %d in the house"),
                    Game ? Game->Round.RoundNumber + 1 : 1, Game ? Game->PlayerArray.Num() : 0));
            })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
        [SNew(STextBlock).Text(Text(TEXT("HOUSE ROSTER"))).Font(Font(14, true, false, 115)).ColorAndOpacity(LobbyMuted)]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).MaxDesiredHeight(193)
            [
                SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Roster, SVerticalBox)]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 3)
        [
            SNew(SBorder).Visibility(SteamHostOnly).BorderImage(&DrawerBrush).Padding(FMargin(11, 8))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
                    [
                        SNew(STextBlock).Font(Font(14, true, false, 90)).ColorAndOpacity(LobbyGold).Text_Lambda([this]
                        {
                            const UHouseGameInstance* Service = Instance();
                            return Service ? Text(Service->IsHostedLobbyPublic() ? TEXT("PUBLIC") : TEXT("PRIVATE")) : FText::GetEmpty();
                        })
                    ]
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                    [
                        SNew(STextBlock).Font(Font(14, true)).ColorAndOpacity(LobbyCream)
                        .OverflowPolicy(ETextOverflowPolicy::Ellipsis).Clipping(EWidgetClipping::ClipToBounds)
                        .Text_Lambda([this]
                        {
                            const UHouseGameInstance* Service = Instance();
                            return Service ? FText::FromString(Service->GetHostedLobbyCode()) : FText::GetEmpty();
                        })
                        .Visibility_Lambda([this]
                        {
                            const UHouseGameInstance* Service = Instance();
                            return Service && !Service->GetHostedLobbyCode().IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                    ]
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)
                    [Button(TAttribute<FText>::CreateLambda([this]
                    {
                        const UHouseGameInstance* Service = Instance();
                        return Text(Service && Service->IsHostedLobbyPublic() ? TEXT("Make private") : TEXT("Make public"));
                    }), [this] { if (UHouseGameInstance* Service = Instance()) { Service->ToggleLobbyVisibility(); } }, NotBusy)]
                    + SHorizontalBox::Slot().FillWidth(1.f)
                    [Button(TAttribute<FText>::CreateLambda([this]
                    {
                        return Text(FPlatformTime::Seconds() < CopiedUntil ? TEXT("Code copied") : TEXT("Copy join code"));
                    }), [this]
                    {
                        if (const UHouseGameInstance* Service = Instance(); Service && !Service->GetHostedLobbyCode().IsEmpty())
                        {
                            FPlatformApplicationMisc::ClipboardCopy(*Service->GetHostedLobbyCode());
                            CopiedUntil = FPlatformTime::Seconds() + 2.5;
                        }
                    }, TAttribute<bool>::CreateLambda([this]
                    {
                        const UHouseGameInstance* Service = Instance();
                        return Service && !Service->GetHostedLobbyCode().IsEmpty();
                    }))]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 7, 0, 2)
        [
            SNew(STextBlock).Font(Font(15, true)).ColorAndOpacity(LobbyGold).AutoWrapText(true)
            .Text_Lambda([this]
            {
                const AHouseGameState* Game = State();
                return Game ? FText::FromString(Game->Round.Result) : FText::GetEmpty();
            })
            .Visibility_Lambda([this] { return State() && !State()->Round.Result.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 10)
        [
            SNew(STextBlock).Font(Font(15)).ColorAndOpacity(LobbyMuted).AutoWrapText(true)
            .Text(this, &SHouseLobbyWidget::GetStatus)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 9)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)
            [
                Button(TAttribute<FText>::CreateLambda([this]
                {
                    return IsHost() ? Text(TEXT("Start round")) : Text(TEXT("Waiting for host"));
                }), [this] { if (AHouseController* Player = Controller()) { Player->LobbyStartRound(); } },
                    TAttribute<bool>::CreateLambda([this] { return IsHost() && !IsBusy(); }))
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
            [
                SNew(SBox).Visibility(SteamHostOnly)
                [Button(Text(TEXT("Invite friends")), [this] { if (AHouseController* Player = Controller()) { Player->LobbyInvite(); } }, NotBusy)]
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [Button(Text(TEXT("Options")), [this] { SetView(EHouseLobbyView::Options); })]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
        [
            SNew(SBox).Visibility_Lambda([this] { return CanLeave() ? EVisibility::Visible : EVisibility::Collapsed; })
            [Button(Text(TEXT("Leave lobby")), [this] { SetConfirmation(EConfirmation::Leave); }, NotBusy, true)]
        ]);
}

TSharedRef<SWidget> SHouseLobbyWidget::BuildModal()
{
    return SAssignNew(ModalContent, SBorder)
        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0, 0, 0, .40f))
        .Padding(FMargin(52, 28)).HAlign(HAlign_Left).VAlign(VAlign_Center)
        .Visibility_Lambda([this] { return Confirmation == EConfirmation::None ? EVisibility::Collapsed : EVisibility::Visible; })
        [
            SNew(SBox).WidthOverride_Lambda([this] { return FOptionalSize(RailWidth); })
            [
                Drawer(SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [Label(TAttribute<FText>::CreateLambda([this]
                    {
                        return Text(Confirmation == EConfirmation::Leave ? TEXT("Leave this lobby?") : TEXT("Quit to desktop?"));
                    }), 27, LobbyCream, true)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 0)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)
                        [(ModalCancel = Button(Text(TEXT("Cancel")), [this] { SetConfirmation(EConfirmation::None); }, true, true)).ToSharedRef()]
                        + SHorizontalBox::Slot().FillWidth(1.f)
                        [Button(TAttribute<FText>::CreateLambda([this]
                        {
                            return Text(Confirmation == EConfirmation::Leave ? TEXT("Leave lobby") : TEXT("Quit"));
                        }), [this]
                        {
                            const EConfirmation Choice = Confirmation;
                            SetConfirmation(EConfirmation::None);
                            if (AHouseController* Player = Controller())
                            {
                                if (Choice == EConfirmation::Leave) { Player->LobbyLeave(); }
                                else if (Choice == EConfirmation::Quit) { Player->LobbyQuit(); }
                            }
                        })]
                    ])
            ]
        ];
}

void SHouseLobbyWidget::RefreshLists()
{
    if (View == EHouseLobbyView::Browser)
    {
        RebuildBrowser();
    }
    else if (View == EHouseLobbyView::Connected)
    {
        RebuildRoster();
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
    FString Key = FString::FromInt(Info.Num());
    for (const FHouseLobbyInfo& House : Info)
    {
        Key += FString::Printf(TEXT("|%s:%d:%d:%d:%d"), *House.HostName, House.bFriendLobby, House.OpenSlots, House.MaxSlots, House.PingMs);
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
                BrowserRows[Row]->SetButtonStyle(Row == Player->SelectedLobby ? &RowSelectedStyle : &ActionStyle);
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
        [Label(Text(TEXT("No open houses found. You can still join by code.")), 16, LobbyMuted)];
        bNeedsFocus |= bHadRowFocus;
        return;
    }
    for (int32 Index = 0; Index < Info.Num(); ++Index)
    {
        const FHouseLobbyInfo& House = Info[Index];
        const int32 Occupied = FMath::Max(1, House.MaxSlots - House.OpenSlots);
        const FText Count = FText::FromString(FString::Printf(TEXT("%d / %d"), Occupied, FMath::Max(Occupied, House.MaxSlots)));
        const FText Ping = House.PingMs > 0 && House.PingMs < 9999
            ? FText::FromString(FString::Printf(TEXT("%d ms"), House.PingMs)) : Text(TEXT("—"));
        TSharedRef<SLobbyResultButton> Row = SNew(SLobbyResultButton)
            .ButtonStyle(Player && Player->SelectedLobby == Index ? &RowSelectedStyle : &ActionStyle)
            .IsEnabled_Lambda([this] { return !IsBusy(); })
            .OnHovered_Lambda([this] { bGamepad = false; if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } })
            .OnClicked_Lambda([this, Index]
            {
                if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
                SelectLobby(Index, true);
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [SNew(STextBlock).Font(Font(16, true)).ColorAndOpacity(LobbyCream).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .Text(FText::FromString(House.HostName.IsEmpty() ? TEXT("Unnamed house") : House.HostName))]
                + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(77)
                    [Label(Text(House.bFriendLobby ? TEXT("FRIEND") : TEXT("—")), 14, House.bFriendLobby ? LobbyMint : LobbyMuted, true)]]
                + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(81)[Label(Count, 15)]]
                + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(43)[Label(Ping, 14, LobbyMuted)]]
            ];
        Row->SetOnFocusReceived(FSimpleDelegate::CreateLambda([this, Index]
        {
            if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); }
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
        BrowserRows[Row]->SetButtonStyle(Row == Player->SelectedLobby ? &RowSelectedStyle : &ActionStyle);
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
        Player->LobbyJoin(Player->SelectedLobby);
    }
}

void SHouseLobbyWidget::JoinCode()
{
    if (UHouseGameInstance* Service = Instance(); Service && !IsBusy() && JoinCodeInput && !JoinCodeInput->GetText().IsEmpty())
    {
        Service->JoinLobbyWithCode(JoinCodeInput->GetText().ToString());
    }
}

void SHouseLobbyWidget::RebuildRoster()
{
    const AHouseGameState* Game = State();
    const AHousePlayerState* Me = LocalState();
    if (!Roster || !Game)
    {
        return;
    }
    const bool bMom = Me && Me->HouseRole == EHouseRole::Seeker;
    const bool bCanAssign = (IsHost() || bMom) && Game->PlayerArray.Num() >= 2;
    FString Key = FString::Printf(TEXT("%d:%d"), bCanAssign, Me ? Me->GetPlayerId() : -1);
    for (const APlayerState* Player : Game->PlayerArray)
    {
        if (const AHousePlayerState* HousePlayer = Cast<AHousePlayerState>(Player))
        {
            Key += FString::Printf(TEXT("|%d:%d:%s"), HousePlayer->GetPlayerId(), static_cast<int32>(HousePlayer->HouseRole),
                *HousePlayer->GetPlayerName());
        }
    }
    if (Key == RosterKey)
    {
        return;
    }
    RosterKey = MoveTemp(Key);
    bNeedsFocus |= Roster->HasFocusedDescendants();
    Roster->ClearChildren();
    for (const APlayerState* Player : Game->PlayerArray)
    {
        const AHousePlayerState* Member = Cast<AHousePlayerState>(Player);
        if (!Member) { continue; }
        const bool bMemberMom = Member->HouseRole == EHouseRole::Seeker;
        const bool bWaiting = Member->HouseRole == EHouseRole::Waiting;
        const bool bYou = Member == Me;
        const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SBox).WidthOverride(68)
                [Label(Text(bMemberMom ? TEXT("MOM") : bWaiting ? TEXT("WAITING") : TEXT("KID")),
                    14, bMemberMom ? LobbyGold : bWaiting ? LobbyMuted : LobbyMint, true)]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(4, 0)
            [
                SNew(STextBlock).Font(Font(17, bYou)).ColorAndOpacity(LobbyCream).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                .Text(FText::FromString(Member->GetPlayerName() + (bYou ? TEXT("  ·  You") : TEXT(""))))
            ];
        if (bCanAssign && !bMemberMom)
        {
            Row->AddSlot().AutoWidth()
            [
                Button(Text(bYou ? TEXT("Be Mom") : bMom ? TEXT("Give Mom") : TEXT("Make Mom")),
                    [this, Id = Member->GetPlayerId()] { if (AHouseController* Local = Controller()) { Local->LobbyAssignMom(Id); } })
            ];
        }
        Roster->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
        [SNew(SBorder).BorderImage(&DrawerBrush).Padding(FMargin(9, 5))[Row]];
    }
}

void SHouseLobbyWidget::LoadSettings()
{
    Volumes = FHouseVolumeSettings::Load();
    PreviewAudio();
    if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        PendingResolution = Settings->GetScreenResolution();
        PendingMode = Settings->GetFullscreenMode();
        PendingQuality = Settings->GetOverallScalabilityLevel();
        bPendingVSync = Settings->IsVSyncEnabled();
        PendingFrameRate = Settings->GetFrameRateLimit();
        float CurrentScale = 100.f;
        float MinScale = 50.f;
        float MaxScale = 100.f;
        Settings->GetResolutionScaleInformationEx(CurrentScale, CurrentScale, MinScale, MaxScale);
        PendingResolutionScale = FMath::Clamp(CurrentScale, 50.f, 100.f);
    }
}

void SHouseLobbyWidget::PreviewAudio()
{
    Volumes.Apply(OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr);
}

void SHouseLobbyWidget::SaveAudio()
{
    if (bAudioDirty)
    {
        Volumes.Save();
        bAudioDirty = false;
    }
}

void SHouseLobbyWidget::ReadResolutions()
{
    Resolutions.Reset();
    FScreenResolutionArray Available;
    if (GDynamicRHI && GDynamicRHI->RHIGetAvailableResolutions(Available, true))
    {
        for (const FScreenResolutionRHI& Mode : Available)
        {
            if (Mode.Width >= 1024 && Mode.Height >= 600)
            {
                Resolutions.AddUnique(FIntPoint(Mode.Width, Mode.Height));
            }
        }
    }
    if (Resolutions.IsEmpty())
    {
        Resolutions = { {1280, 720}, {1600, 900}, {1920, 1080}, {1920, 1200}, {2560, 1440} };
    }
    if (PendingResolution.X > 0 && PendingResolution.Y > 0)
    {
        Resolutions.AddUnique(PendingResolution);
    }
    else
    {
        PendingResolution = Resolutions[0];
    }
    Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B)
    {
        return A.X == B.X ? A.Y < B.Y : A.X < B.X;
    });
}

bool SHouseLobbyWidget::IsVideoDirty() const
{
    const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
    if (!Settings)
    {
        return false;
    }
    float CurrentScale = 100.f;
    float MinScale = 50.f;
    float MaxScale = 100.f;
    Settings->GetResolutionScaleInformationEx(CurrentScale, CurrentScale, MinScale, MaxScale);
    return PendingResolution != Settings->GetScreenResolution() || PendingMode != Settings->GetFullscreenMode() ||
        PendingQuality != Settings->GetOverallScalabilityLevel() || bPendingVSync != Settings->IsVSyncEnabled() ||
        !FMath::IsNearlyEqual(PendingFrameRate, Settings->GetFrameRateLimit()) ||
        !FMath::IsNearlyEqual(PendingResolutionScale, CurrentScale, 0.5f);
}

void SHouseLobbyWidget::ApplyVideo()
{
    if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        Settings->SetScreenResolution(PendingResolution);
        Settings->SetFullscreenMode(PendingMode);
        if (PendingQuality != INDEX_NONE) { Settings->SetOverallScalabilityLevel(PendingQuality); }
        Settings->SetResolutionScaleValueEx(PendingResolutionScale);
        Settings->SetVSyncEnabled(bPendingVSync);
        Settings->SetFrameRateLimit(PendingFrameRate);
        Settings->ApplySettings(false);
        Settings->ConfirmVideoMode();
        Settings->SaveSettings();
        LoadSettings();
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
    const TSharedPtr<SWidget> First = Widget->FirstFocusable(Widget->Views->GetActiveWidget());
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
    TestEqual(TEXT("Enter activates the highlighted Join Lobby action"), Widget->GetView(), EHouseLobbyView::Browser);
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
    Gather(Widget->Views->GetActiveWidget());
    if (TestTrue(TEXT("The title has four independent targets"), Focusable.Num() == 4))
    {
        FWidgetPath Path;
        if (TestTrue(TEXT("Options has an arranged Slate hit target"), App.GeneratePathToWidgetUnchecked(Focusable[2].ToSharedRef(), Path)))
        {
            const FGeometry& Geometry = Path.Widgets.Last().Geometry;
            const FVector2D Point = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
            const TSet<FKey> Held{EKeys::LeftMouseButton};
            // Null RHI does not paint a desktop hit-test grid or provide native pointer capture.
            SButton& Options = static_cast<SButton&>(*Focusable[2]);
            Options.SetClickMethod(EButtonClickMethod::MouseUp);
            const FPointerEvent Down(0, Point, Point, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
            const FPointerEvent Up(0, Point, Point, {}, EKeys::LeftMouseButton, 0, FModifierKeysState());
            Options.OnMouseEnter(Geometry, Down);
            Options.OnMouseButtonDown(Geometry, Down);
            Options.OnMouseButtonUp(Geometry, Up);
            Options.SetClickMethod(EButtonClickMethod::DownAndUp);
            TestEqual(TEXT("A mouse click on Options opens its drawer"), Widget->GetView(), EHouseLobbyView::Options);
        }
    }
    Widget->SetView(EHouseLobbyView::Options);
    Widget->OwnerHUD.Reset(); // A connected lobby uses the same Options drawer and returns to its roster.
    App.Tick();
    App.SetKeyboardFocus(Widget->Tabs[0]);
    Key(EKeys::Gamepad_FaceButton_Right);
    TestEqual(TEXT("Gamepad B returns from connected Options to the roster"), Widget->GetView(), EHouseLobbyView::Connected);
    Widget->SetConfirmation(SHouseLobbyWidget::EConfirmation::Leave);
    App.Tick();
    App.SetKeyboardFocus(Widget->ModalCancel);
    Key(EKeys::Escape);
    TestEqual(TEXT("Escape dismisses the connected leave confirmation"), Widget->Confirmation, SHouseLobbyWidget::EConfirmation::None);
    return true;
}
#endif
