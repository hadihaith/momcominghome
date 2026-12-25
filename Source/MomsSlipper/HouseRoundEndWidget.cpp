#include "HouseRoundEndWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HouseBindings.h"
#include "HouseController.h"
#include "HouseCutscene.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHudPaint.h"
#include "HouseKeycapWidget.h"
#include "HouseKidColors.h"
#include "HouseLetterbox.h"
#include "HouseMatchRules.h"
#include "HousePlayerState.h"
#include "HousePolaroidWidget.h"
#include "HouseSocialSettings.h"
#include "HouseVictoryCutsceneDirector.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace HouseRoundEnd
{
    using HouseMenu::Text;
    constexpr int32 WinnerSize = 64;
    constexpr float ClimaxFadeSeconds = 0.35f;

    EHouseIcon GetIcon(const EHouseAwardId Award)
    {
        switch (Award)
        {
        case EHouseAwardId::SlipperSniper: return EHouseIcon::Slipper;
        case EHouseAwardId::MasterJailbreaker: return EHouseIcon::Key;
        case EHouseAwardId::GhostOfLivingRoom: return EHouseIcon::Eye;
        case EHouseAwardId::AgentOfChaos: return EHouseIcon::Pillow;
        case EHouseAwardId::IronNostrils: return EHouseIcon::Feather;
        case EHouseAwardId::SpeedySweeper: return EHouseIcon::Bolt;
        case EHouseAwardId::LastKidStanding: return EHouseIcon::Kid;
        case EHouseAwardId::CookieMonster: return EHouseIcon::CookieBitten;
        case EHouseAwardId::BottomlessTummy: return EHouseIcon::Cookie;
        case EHouseAwardId::OriginalMom: return EHouseIcon::House;
        case EHouseAwardId::TopTattletale: return EHouseIcon::Megaphone;
        case EHouseAwardId::MasterOfDisguise: return EHouseIcon::Mask;
        case EHouseAwardId::AnkleBiter: return EHouseIcon::Bars;
        default: return EHouseIcon::Star;
        }
    }

    FString Count(const int32 Number, const TCHAR* One, const TCHAR* Many) { return FString::Printf(TEXT("%d %s"), Number, Number == 1 ? One : Many); }

    /** The two things worth telling about somebody's round. */
    FString Describe(const FHousePlayerSummary& Row)
    {
        TArray<FString> Parts;
        if (Row.SlipperBonks > 0 || Row.Role == EHouseRole::Seeker) { Parts.Add(Count(Row.SlipperBonks, TEXT("bonk"), TEXT("bonks"))); }
        if (Row.CookiesStolen > 0) { Parts.Add(Count(Row.CookiesStolen, TEXT("jar"), TEXT("jars"))); }
        if (Row.SnacksEaten > 0) { Parts.Add(Count(Row.SnacksEaten, TEXT("snack"), TEXT("snacks"))); }
        if (Row.KidsRescued > 0) { Parts.Add(Count(Row.KidsRescued, TEXT("rescue"), TEXT("rescues"))); }
        if (Row.Role == EHouseRole::Hider && Parts.Num() < 2 && Row.SecondsHidden > 0) { Parts.Add(FString::Printf(TEXT("hid %ds"), Row.SecondsHidden)); }
        if (Row.Role == EHouseRole::Hider && Parts.Num() < 2 && Row.PropsYeeted > 0) { Parts.Add(Count(Row.PropsYeeted, TEXT("yeet"), TEXT("yeets"))); }
        if (Row.Role == EHouseRole::Hider && Parts.IsEmpty()) { Parts.Add(FString::Printf(TEXT("%d:%02d"), Row.SecondsSurvived / 60, Row.SecondsSurvived % 60)); }
        Parts.SetNum(FMath::Min(Parts.Num(), 2));
        return FString::Join(Parts, TEXT(" · "));
    }
}

void SHouseRoundEndWidget::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    Kit.HUD = OwnerHUD;
    SetVisibility(EVisibility::Collapsed);
    const auto Ready = [this] { return IsResultReady() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; };
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()[BuildFlash()]
        + SOverlay::Slot()[SNew(SHouseSafeZoneContainer)[BuildClimax()]]
        + SOverlay::Slot()[SAssignNew(Letterbox, SHouseLetterbox)]
        + SOverlay::Slot()
        [
            SNew(HouseMenu::SMenuMotion).Elapsed_Lambda([this] { return GetResultAge(); }).Visibility_Lambda([this] { return IsResultReady() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            [SNew(HouseMenu::SCinematicScrim)]
        ]
        + SOverlay::Slot()
        [SNew(SHouseSafeZoneContainer).Area(EHouseUiArea::Rail).Visibility_Lambda(Ready)[SAssignNew(Rail, SBox).VAlign(VAlign_Center)[BuildResult()]]]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer)
            .Visibility_Lambda([this] { return !bStats && IsResultReady() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
            [
                // Everything to the right of the menu.
                SNew(SBox).Padding(FMargin(FHouseUIStyle::EdgeX + FHouseUiFrame::RailWidth + FHouseUiFrame::PaneGap, FHouseUIStyle::EdgeY, FHouseUIStyle::EdgeX, FHouseUIStyle::EdgeY))
                [
                    SAssignNew(Polaroids, SHousePolaroidWall).OwnerHUD(OwnerHUD).Elapsed_Lambda([this] { return GetResultAge(); })
                    .NameOf([this](const FHousePlayerSummary& Row) { return GetName(Row); })
                ]
            ]
        ]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer).Area(EHouseUiArea::Pane)
            .Visibility_Lambda([this] { return bStats && IsResultReady() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
            [SNew(HouseMenu::SMenuMotion).Elapsed_Lambda([this] { return StatsAge; })[SAssignNew(Stats, SBox).VAlign(VAlign_Center)[BuildStats()]]]
        ]
    ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildFlash()
{
    return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .Visibility_Lambda([this] { return GetElapsedReal() < HouseRoundEndTiming::ClimaxTotalSeconds ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        .BorderBackgroundColor_Lambda([this]
        {
            const float Alpha = FMath::Clamp(1.f - static_cast<float>(GetElapsedReal() / HouseRoundEndTiming::ClimaxTotalSeconds), 0.f, 1.f);
            return FSlateColor((DidMomWin() ? HouseMenu::Coral : HouseMenu::Gold).CopyWithNewOpacity(.42f * Alpha));
        });
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildClimax()
{
    using namespace HouseRoundEnd;
    return SAssignNew(Climax, SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).RenderTransformPivot(FVector2D(0.5, 0.5))
        .Visibility_Lambda([this] { return GetElapsedReal() < HouseRoundEndTiming::ClimaxTotalSeconds + ClimaxFadeSeconds ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        .RenderTransform_Lambda([this] { return FSlateRenderTransform(FMath::Lerp(.84f, 1.04f, FHouseUIStyle::EaseOut(static_cast<float>(GetElapsedReal() / .35)))); })
        [
            SNew(SBorder).BorderImage(FHouseUIStyle::GetGlass()).Padding(FMargin(44, 18))
            [
                SNew(STextBlock).Font(FHouseUIStyle::Display(WinnerSize))
                .ColorAndOpacity_Lambda([this] { return FSlateColor(DidMomWin() ? HouseMenu::Coral : HouseMenu::Gold); })
                .Text_Lambda([this] { return State() ? FText::FromString(State()->Round.ClimaxBanner) : FText(); })
            ]
        ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildResult()
{
    using namespace HouseRoundEnd;
    const HouseMenu::FStyles& Styles = HouseMenu::FStyles::Get();
    PlayAgain = Kit.Button(Text(TEXT("PLAY AGAIN")), [this] { if (AHouseController* Player = Controller()) { Player->ResultsPlayAgain(); } },
        TAttribute<bool>::CreateLambda([this] { return CanPlayAgain(); }), false, &Styles.StartStyle);
    PlayAgain->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return IsHost() ? EVisibility::Visible : EVisibility::Collapsed; }));
    Lobby = Kit.Toggle(TEXT("LEAVE"), TEXT("LOBBY"), [this] { return IsHost(); }, [this] { GoToLobby(); },
        TAttribute<bool>::CreateLambda([this] { return IsHost() || CanLeave(); }));
    StatsButton = Kit.Button(Text(TEXT("Match Stats")), [this] { ShowStats(!bStats); }, true, true, &Styles.SmallStyle);
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
        [
            SNew(HouseMenu::SMenuMotion).Elapsed_Lambda([this] { return GetResultAge(); })
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFitX).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
                [
                    SNew(STextBlock).Font(FHouseUIStyle::Display(WinnerSize)).ShadowOffset(FVector2D(1, 4)).ShadowColorAndOpacity(HouseMenu::Ink)
                    .ColorAndOpacity_Lambda([this] { return FSlateColor(DidMomWin() ? HouseMenu::Coral : HouseMenu::Gold); })
                    .Text_Lambda([this] { return Text(DidMomWin() ? TEXT("MOM WINS!") : TEXT("KIDS WIN!")); })
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()[SAssignNew(Awards, SVerticalBox)]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.3f).Padding(0, 0, FHouseUIStyle::Gap, 0)
            [
                SNew(SOverlay)
                + SOverlay::Slot()[PlayAgain.ToSharedRef()]
                + SOverlay::Slot().VAlign(VAlign_Center)
                [
                    SNew(STextBlock).Text(Text(TEXT("Waiting for host"))).Font(FHouseUIStyle::Action()).ColorAndOpacity(HouseMenu::Gold)
                    .Visibility_Lambda([this] { return IsHost() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f)[Lobby.ToSharedRef()]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, FHouseUIStyle::Gap, 0)[SNew(SKeycapBadge).Action(EHouseAction::Peek).Compact(true)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[StatsButton.ToSharedRef()]
            + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)
            [
                SNew(STextBlock).Font(FHouseUIStyle::Meta()).ColorAndOpacity(HouseMenu::Muted).MinDesiredWidth(96.f).Justification(ETextJustify::Right)
                .Text_Lambda([this]
                {
                    const AHouseGameState* Game = State();
                    return FText::FromString(!Game ? FString() : Game->Round.bAutoReturnPaused ? FString(TEXT("Paused")) : FString::Printf(TEXT("Lobby in %ds"), Game->GetSecondsLeft()));
                })
            ]
        ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildStats()
{
    using namespace HouseRoundEnd;
    const auto Option = [this](const TCHAR* Name, TFunction<bool(const FHouseRound&)> IsOn, TFunction<void(AHouseController&)> Toggle)
    {
        const TSharedRef<SButton> Button = Kit.Toggle(FString::Printf(TEXT("%s: off"), Name), FString::Printf(TEXT("%s: on"), Name), [this, IsOn = MoveTemp(IsOn)]
        {
            const AHouseGameState* Game = State();
            return Game && IsOn(Game->Round);
        }, [this, Toggle = MoveTemp(Toggle)] { if (AHouseController* Player = Controller()) { Toggle(*Player); } }, true, true);
        Button->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return IsHost() ? EVisibility::Visible : EVisibility::Collapsed; }));
        return Button;
    };
    const TSharedRef<SWidget> Header = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Kit.Heading(Text(TEXT("MATCH STATS")))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                HouseMenu::Label(TAttribute<FText>::CreateLambda([this]
                {
                    const AHouseGameState* Game = State();
                    const int32 Seconds = Game ? Game->Round.RoundDurationSeconds : 0;
                    return !Game ? FText() : FText::FromString(FString::Printf(TEXT("%s · Round %d · %d:%02d"), HouseMatch::GetInfo(Game->MatchMode).Title,
                        FMath::Max(1, Game->Round.RoundNumber), Seconds / 60, Seconds % 60));
                }), FHouseUIStyle::LabelSize, HouseMenu::Muted)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(STextBlock).Font(FHouseUIStyle::Display(22)).ColorAndOpacity(HouseMenu::Gold)
                .Text_Lambda([this]
                {
                    const AHouseGameState* Game = State();
                    return !Game ? FText() : FText::FromString(FString::Printf(TEXT("MOM %d – %d KIDS"), Game->Round.MomWins, Game->Round.KidsWins));
                })
            ]
        ];
    return Kit.Page(Header, SAssignNew(Rows, SVerticalBox),
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)[Kit.Button(Text(TEXT("Back")), [this] { ShowStats(false); }, true, true)]
        + SHorizontalBox::Slot().AutoWidth()
        [Option(TEXT("Rotate Mom"), [](const FHouseRound& Round) -> bool { return Round.bAutoRotateMom; }, [](AHouseController& Player) { Player.ResultsToggleAutoRotateMom(); })]
        + SHorizontalBox::Slot().AutoWidth().Padding(FHouseUIStyle::Gap, 0, 0, 0)
        [Option(TEXT("Auto lobby"), [](const FHouseRound& Round) -> bool { return !Round.bAutoReturnPaused; }, [](AHouseController& Player) { Player.ResultsToggleAutoReturn(); })]);
}

FString SHouseRoundEndWidget::GetName(const FHousePlayerSummary& Row) const
{
    const FHouseSocialSettings& Social = FHouseSocialSettings::Get();
    const APlayerState* Me = Controller() ? Controller()->PlayerState : nullptr;
    const bool bMe = Me && Me->GetPlayerId() == Row.PlayerId;
    return Social.HidesLobbyNames() && !bMe && Row.Role == EHouseRole::Seeker && !Row.bTattletale ? FString(TEXT("Mom")) : Social.DisplayPlayerName(Row.PlayerName, Row.ColorIndex, bMe);
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildAward(const FHouseAward& Award, const int32 Index) const
{
    using namespace HouseRoundEnd;
    const FHousePlayerSummary* Winner = State()->Round.RosterSummary.FindByPredicate([&Award](const FHousePlayerSummary& Row) { return Row.PlayerName == Award.WinnerName; });
    const FLinearColor Accent = Award.bMomAward ? HouseMenu::Coral : HouseMenu::Gold;
    return SNew(HouseMenu::SMenuMotion).Elapsed_Lambda([this] { return GetResultAge(); })
        .Delay(HouseRoundEndTiming::AwardBaseDelaySeconds + Index * HouseRoundEndTiming::AwardStaggerSeconds)
        [
            SNew(SBorder).BorderImage(&HouseMenu::FStyles::Get().RowBrush).Padding(FMargin(14, 9))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
                [SNew(SImage).Image(HouseHud::GetIcon(HouseRoundEnd::GetIcon(Award.Id))).DesiredSizeOverride(FVector2D(30, 30)).ColorAndOpacity(Accent)]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[HouseMenu::Label(FText::FromString(Award.Title), FHouseUIStyle::SmallestText, Accent, true)]
                    + SVerticalBox::Slot().AutoHeight()[HouseMenu::Label(FText::FromString(Winner ? GetName(*Winner) : Award.WinnerName), 20, HouseMenu::Cream, true)]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildRow(const FHousePlayerSummary& Row) const
{
    using namespace HouseRoundEnd;
    const bool bMom = Row.Role == EHouseRole::Seeker;
    const bool bKid = Row.Role == EHouseRole::Hider;
    const TCHAR* Fate = Row.bTattletale ? TEXT("Tattletale") : bMom ? TEXT("Mom") : !bKid ? TEXT("Watched") : Row.bDetained ? TEXT("Caught") : TEXT("Escaped");
    const FLinearColor Accent = Row.bTattletale || bMom ? HouseMenu::Coral : bKid && !Row.bDetained ? HouseMenu::Mint : HouseMenu::Muted;
    return SNew(SBorder).BorderImage(&HouseMenu::FStyles::Get().RowBrush).Padding(FMargin(12, 7))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 11, 0)
            [
                SNew(SBox).WidthOverride(14.f).HeightOverride(14.f)
                [SNew(SImage).Image(&HouseMenu::FStyles::Get().DotBrush).ColorAndOpacity(HouseHud::PlayerColor(bMom && !Row.bTattletale, Row.ColorIndex))]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[HouseMenu::Label(FText::FromString(GetName(Row)), FHouseUIStyle::LabelSize, HouseMenu::Cream, true)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0)
            [SNew(SBox).WidthOverride(84.f)[HouseMenu::Label(Text(Fate), FHouseUIStyle::SmallestText, Accent)]]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(170.f)[HouseMenu::Label(FText::FromString(Describe(Row)), FHouseUIStyle::SmallestText, HouseMenu::Muted)]]
        ];
}

void SHouseRoundEndWidget::WriteAwards(const AHouseGameState& Game)
{
    const int32 Count = FMath::Min(Game.Round.Awards.Num(), MaxAwards);
    FString Key;
    for (int32 Index = 0; Index < Count; ++Index) { Key += FString::Printf(TEXT("|%s:%s"), *Game.Round.Awards[Index].Title, *Game.Round.Awards[Index].WinnerName); }
    if (Key == WrittenAwards)
    {
        return;
    }
    WrittenAwards = MoveTemp(Key);
    Awards->ClearChildren();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Awards->AddSlot().AutoHeight().Padding(0, 0, 0, FHouseUIStyle::Gap)[BuildAward(Game.Round.Awards[Index], Index)];
    }
}

void SHouseRoundEndWidget::WriteStats(const AHouseGameState& Game)
{
    FString Key;
    for (const FHousePlayerSummary& Row : Game.Round.RosterSummary)
    {
        Key += FString::Printf(TEXT("|%d:%s:%d:%d:%d:%s"), Row.PlayerId, *Row.PlayerName, Row.ColorIndex, static_cast<int32>(Row.Role), Row.bDetained ? 1 : 0, *HouseRoundEnd::Describe(Row));
    }
    if (Key == WrittenRows)
    {
        return;
    }
    WrittenRows = MoveTemp(Key);
    Rows->ClearChildren();
    for (const FHousePlayerSummary& Row : Game.Round.RosterSummary)
    {
        Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[BuildRow(Row)];
    }
}

void SHouseRoundEndWidget::Show()
{
    bVisible = true;
    SetVisibility(EVisibility::Visible);
    FallbackShownAt = FPlatformTime::Seconds();
    ResultAt = -1.0;
    Letterbox->Reset();
    ChimesPlayed = 0;
    bStats = false;
    WrittenAwards.Reset();
    WrittenRows.Reset();
    Awards->ClearChildren();
    Rows->ClearChildren();
    bNeedsFocus = true;
}

void SHouseRoundEndWidget::Hide()
{
    bVisible = false;
    SetVisibility(EVisibility::Collapsed);
    bNeedsFocus = false;
}

void SHouseRoundEndWidget::ShowStats(const bool bShow)
{
    if (bStats == bShow)
    {
        return;
    }
    bStats = bShow;
    StatsAge = 0.f;
    // The pane goes away with whatever in it had the focus.
    bNeedsFocus |= !bShow && !Rail->HasFocusedDescendants();
}

void SHouseRoundEndWidget::GoToLobby()
{
    if (AHouseController* Player = Controller())
    {
        if (IsHost()) { Player->ReturnPartyToLobby(); }
        else { Player->LobbyLeave(); }
    }
}

void SHouseRoundEndWidget::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
    SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
    if (!bVisible)
    {
        return;
    }
    const double Elapsed = GetElapsedReal();
    const AHouseGameState* Game = State();
    Letterbox->Update(OwnerHUD.IsValid() ? UHouseVictoryCutsceneDirector::Get(OwnerHUD->GetWorld()) : nullptr, Game, DeltaTime);
    if (ResultAt < 0.0 && IsResultReady())
    {
        ResultAt = Elapsed;
    }
    StatsAge += FMath::Min(DeltaTime, .06f);
    const float In = FMath::Clamp(static_cast<float>(Elapsed / .14), 0.f, 1.f);
    const float Out = FMath::Clamp(static_cast<float>((Elapsed - HouseRoundEndTiming::ClimaxTotalSeconds) / HouseRoundEnd::ClimaxFadeSeconds), 0.f, 1.f);
    Climax->SetRenderOpacity(In * (1.f - Out));
    if (Game)
    {
        WriteAwards(*Game);
        WriteStats(*Game);
        Polaroids->Refresh();
        if (OwnerHUD.IsValid() && ChimesPlayed < Awards->NumSlots() &&
            GetResultAge() >= HouseRoundEndTiming::AwardBaseDelaySeconds + ChimesPlayed * HouseRoundEndTiming::AwardStaggerSeconds)
        {
            OwnerHUD->PlayAwardRevealChime(ChimesPlayed++);
        }
    }
    if (bNeedsFocus && IsResultReady() && FSlateApplication::IsInitialized())
    {
        const ULocalPlayer* Local = Controller() ? Controller()->GetLocalPlayer() : nullptr;
        const TSharedPtr<SButton>& Target = CanPlayAgain() ? PlayAgain : Lobby->IsEnabled() ? Lobby : StatsButton;
        bNeedsFocus = !Local || !FSlateApplication::Get().SetUserFocus(Local->GetControllerId(), Target, EFocusCause::SetDirectly);
    }
}

FReply SHouseRoundEndWidget::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (!bVisible || !IsResultReady())
    {
        return FReply::Unhandled();
    }
    const FKey Key = Event.GetKey();
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        Kit.Click(bStats);
        if (bStats) { ShowStats(false); }
        else if (IsHost() || CanLeave()) { GoToLobby(); }
        return FReply::Handled();
    }
    if (FHouseBindings::Get().Matches(EHouseAction::Peek, Key))
    {
        if (!Event.IsRepeat())
        {
            Kit.Click(true);
            ShowStats(!bStats);
        }
        return FReply::Handled();
    }
    // Enter means Play Again unless the focus has moved on to another button.
    if ((Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) && CanPlayAgain() && !HasFocusedDescendants())
    {
        Kit.Click(false);
        Controller()->ResultsPlayAgain();
        return FReply::Handled();
    }
    if ((Key == EKeys::F || Key == EKeys::Gamepad_FaceButton_Top) && !bStats && Polaroids->SaveCurrent())
    {
        return FReply::Handled();
    }
    if (const FIntPoint Arrow = HouseMenu::ReadDirection(Key); Arrow != FIntPoint::ZeroValue)
    {
        return Navigate(Arrow, Event.GetUserIndex()) ? FReply::Handled() : FReply::Unhandled();
    }
    if (const EHouseEmote Emote = Key == EKeys::SpaceBar ? EHouseEmote::None : AHouseController::EmoteForKey(Key); Emote != EHouseEmote::None)
    {
        if (AHouseController* Player = Controller(); Player && !Event.IsRepeat())
        {
            Player->RequestEmote(Emote);
        }
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

bool SHouseRoundEndWidget::Navigate(const FIntPoint& Direction, const uint32 UserIndex) const
{
    if (bStats)
    {
        return HouseMenu::NavigateColumns(Rail, Stats, StatsButton, Direction, UserIndex);
    }
    return HouseMenu::NavigateColumns(Rail, IsResultReady() && Polaroids->Num() > 0 ? TSharedPtr<SWidget>(Polaroids) : nullptr, CanPlayAgain() ? PlayAgain : Lobby, Direction, UserIndex);
}

AHouseController* SHouseRoundEndWidget::Controller() const
{
    return OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->GetOwningPlayerController()) : nullptr;
}

const AHouseGameState* SHouseRoundEndWidget::State() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World ? World->GetGameState<AHouseGameState>() : nullptr;
}

bool SHouseRoundEndWidget::DidMomWin() const { return State() && State()->Round.bMomWon; }
bool SHouseRoundEndWidget::IsHost() const { return OwnerHUD.IsValid() && OwnerHUD->GetNetMode() != NM_Client; }
bool SHouseRoundEndWidget::CanPlayAgain() const { return IsHost() && State() && State()->PlayerArray.Num() >= 2; }
bool SHouseRoundEndWidget::CanLeave() const { return OwnerHUD.IsValid() && !OwnerHUD->GetWorld()->IsPlayInEditor(); }

bool SHouseRoundEndWidget::IsResultReady() const
{
    // On its own, as in a test, it goes by the clock.
    return ResultAt >= 0.0 || (OwnerHUD.IsValid() ? OwnerHUD->AreResultsReady() : GetElapsedReal() >= HouseRoundEndTiming::ClimaxTotalSeconds + HouseVictory::Settle);
}

double SHouseRoundEndWidget::GetElapsedReal() const
{
    const double Elapsed = OwnerHUD.IsValid() ? OwnerHUD->GetResultsElapsedReal() : -1.0;
    return Elapsed >= 0.0 ? Elapsed : FPlatformTime::Seconds() - FallbackShownAt;
}

float SHouseRoundEndWidget::GetResultAge() const { return ResultAt < 0.0 ? 0.f : static_cast<float>(GetElapsedReal() - ResultAt); }
