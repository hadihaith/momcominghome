#include "HousePauseMenu.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseGuideWidget.h"
#include "HouseHUD.h"
#include "HouseMatchRules.h"
#include "HouseRulesConfig.h"
#include "HouseSettingsPanel.h"
#include "HouseTutorial.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace HousePause
{
    using HouseMenu::Text;

    FText Clock(const float Seconds)
    {
        const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
        return FText::FromString(FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60));
    }

    TAttribute<EVisibility> Shown(TFunction<bool()> When)
    {
        return TAttribute<EVisibility>::CreateLambda([When = MoveTemp(When)] { return When() ? EVisibility::Visible : EVisibility::Collapsed; });
    }

    /** The keys that open the console or take a screenshot still work over the menu. */
    bool PassesThrough(const FKey& Key)
    {
        return Key == EKeys::Tilde || Key == EKeys::F1 || Key == EKeys::F2 || Key == EKeys::F3 || Key == EKeys::F4 ||
            Key == EKeys::F5 || Key == EKeys::F6 || Key == EKeys::F7 || Key == EKeys::F8 || Key == EKeys::F9 ||
            Key == EKeys::F10 || Key == EKeys::F11 || Key == EKeys::F12;
    }
}

void SHousePauseMenuWidget::Construct(const FArguments& Args)
{
    using namespace HousePause;
    OwnerHUD = Args._OwnerHUD;
    Kit.HUD = OwnerHUD;
    Kit.Elapsed = TAttribute<float>::CreateLambda([this] { return RailElapsed; });
    const TAttribute<bool> Usable = TAttribute<bool>::CreateLambda([this] { return !IsAsking(); });

    SAssignNew(Panes, SWidgetSwitcher)
        + SWidgetSwitcher::Slot()[SNullWidget::NullWidget]
        + SWidgetSwitcher::Slot()[SAssignNew(Settings, SHouseSettingsPanel).OwnerHUD(OwnerHUD).OnBack_Lambda([this] { SetView(EView::Root); })]
        + SWidgetSwitcher::Slot()[SAssignNew(Guide, SHouseGuideDrawer).OwnerHUD(OwnerHUD).OnBack_Lambda([this] { SetView(EView::Root); })]
        + SWidgetSwitcher::Slot()[BuildRoster()]
        + SWidgetSwitcher::Slot()[BuildLeave()];

    ChildSlot
    [
        SNew(SOverlay)
        // A match goes on underneath: the house stays readable through the glass.
        + SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength(12.f).Visibility(EVisibility::HitTestInvisible)]
        + SOverlay::Slot()[SNew(HouseMenu::SCinematicScrim).Visibility(EVisibility::HitTestInvisible)]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer).Area(EHouseUiArea::Rail).IsEnabled(Usable)
            [SNew(HouseMenu::SMenuMotion).Elapsed(Kit.Elapsed)[SAssignNew(Rail, SBox)[BuildRail()]]]
        ]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer).Area(EHouseUiArea::Pane).IsEnabled(Usable)
            .Visibility_Lambda([this] { return View == EView::Root ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
            [SNew(HouseMenu::SMenuMotion).Elapsed_Lambda([this] { return PaneElapsed; })[Panes.ToSharedRef()]]
        ]
        + SOverlay::Slot()
        [
            SAssignNew(ModalContent, SBox)
            [
                Kit.Modal(TAttribute<FText>::CreateLambda([this] { return Question.GetQuestion(); }), TAttribute<FText>::CreateLambda([this] { return Question.GetConfirm(); }),
                    TAttribute<bool>::CreateLambda([this] { return IsAsking(); }), [this] { Ask({}); }, [this]
                    {
                        const HouseRoster::FQuestion Answered = Question;
                        Ask({});
                        if (AHouseController* Player = Controller()) { Answered.Run(*Player); }
                    }, ModalCancel)
            ]
        ]
    ];
}

TSharedRef<SWidget> SHousePauseMenuWidget::BuildRail()
{
    using namespace HousePause;
    const HouseMenu::FStyles& Styles = HouseMenu::FStyles::Get();
    const auto Rules = [this]() -> const FHouseRulesConfig& { return HouseRules::Get(OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr); };
    const TSharedRef<SVerticalBox> Entries = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [Kit.Heading(TAttribute<FText>::CreateLambda([this] { return Text(Tutorial() ? TEXT("TUTORIAL") : HouseMatch::GetInfo(HudView.Mode).Title); }))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
        [
            // The round goes on, and so does its clock.
            SNew(SHorizontalBox).Visibility_Lambda([this] { return Tutorial() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SBorder).BorderImage(&Styles.TagBrush).Padding(FMargin(11, 3, 11, 4))
                .BorderBackgroundColor_Lambda([this] { return FSlateColor(FMath::Lerp(HouseMenu::Coral, FHouseUIStyle::Amber, .5f + .5f * FMath::Sin(RailElapsed * 4.2f))); })
                [SNew(STextBlock).Text(Text(TEXT("MATCH LIVE"))).Font(FHouseUIStyle::Action(15)).ColorAndOpacity(HouseMenu::Cream)]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)
            [
                SNew(STextBlock).Font(FHouseUIStyle::Display(22)).MinDesiredWidth(58.f)
                .Text_Lambda([this] { return Clock(HudView.SecondsLeft); })
                .ColorAndOpacity_Lambda([this]
                {
                    return FSlateColor(HudView.Mood == EHouseClockMood::Critical ? HouseMenu::Coral
                        : HudView.Mood == EHouseClockMood::Warning ? HouseMenu::Gold : HouseMenu::Cream);
                })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            // Nothing at all under the usual rules.
            SNew(SBox).Padding(FMargin(0, 0, 0, 12)).Visibility_Lambda([Rules] { return Rules().IsStandard() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
            [HouseMenu::Label(TAttribute<FText>::CreateLambda([Rules] { return FText::FromString(Rules().DescribeTag()); }), FHouseUIStyle::SmallestText, HouseMenu::Gold)]
        ];
    int32 Order = 0;
    const auto Entry = [this, &Entries, &Order](const TCHAR* Caption, TFunction<void()> Action, TAttribute<EVisibility> Visibility = EVisibility::Visible)
    {
        Entries->AddSlot().AutoHeight()[SNew(SBox).Visibility(MoveTemp(Visibility))[Kit.RailAction(Text(Caption), MoveTemp(Action), Order++)]];
    };
    const auto InMatch = Shown([this] { return !Tutorial(); });
    const auto InTutorial = Shown([this] { return Tutorial() != nullptr; });
    Entry(TEXT("RESUME"), [this] { if (OwnerHUD.IsValid()) { OwnerHUD->ClosePause(); } });
    Entry(TEXT("SETTINGS"), [this] { SetView(EView::Settings); });
    Entry(TEXT("ROSTER"), [this] { SetView(EView::Roster); }, InMatch);
    Entry(TEXT("HOW TO PLAY"), [this] { Guide->Show(0); SetView(EView::Guide); });
    Entry(TEXT("LEAVE"), [this] { SetView(EView::Leave); }, InMatch);
    Entry(TEXT("RESTART"), [this]
    {
        UHouseTutorialDirector* Director = Tutorial();
        Finish([Director](AHouseController&) { if (Director) { Director->Restart(); } });
    }, InTutorial);
    Entry(TEXT("EXIT TUTORIAL"), [this]
    {
        UHouseTutorialDirector* Director = Tutorial();
        Finish([Director](AHouseController&) { if (Director) { Director->Exit(); } });
    }, InTutorial);
    return Entries;
}

TSharedRef<SWidget> SHousePauseMenuWidget::BuildRoster()
{
    using namespace HousePause;
    return Kit.Page(Kit.Heading(Text(TEXT("ROSTER"))), SAssignNew(Roster, SHouseRosterList).OwnerHUD(OwnerHUD).OnAsk(this, &SHousePauseMenuWidget::Ask),
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)[Kit.Button(Text(TEXT("Back")), [this] { SetView(EView::Root); }, true, true)]
        + SHorizontalBox::Slot().AutoWidth()
        [
            // Streamer Mode never shows the code; this still copies the real one.
            SNew(SBox).Visibility(Shown([this] { return !GetJoinCode().IsEmpty(); }))
            [Kit.Toggle(TEXT("Copy code"), TEXT("Copied!"), [this] { return FPlatformTime::Seconds() < CopiedUntil; }, [this]
            {
                FPlatformApplicationMisc::ClipboardCopy(*GetJoinCode());
                CopiedUntil = FPlatformTime::Seconds() + 2.5;
            })]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(FHouseUIStyle::Gap, 0, 0, 0)
        [
            SNew(SBox).Visibility(Shown([this] { return bCanInvite; }))
            [Kit.Button(Text(TEXT("Invite")), [this] { if (AHouseController* Player = Controller()) { Player->LobbyInvite(); } }, true, false, &HouseMenu::FStyles::Get().StartStyle)]
        ]);
}

TSharedRef<SWidget> SHousePauseMenuWidget::BuildLeave()
{
    using namespace HousePause;
    const TSharedRef<SVerticalBox> Ways = SNew(SVerticalBox);
    const auto Way = [this, &Ways](TAttribute<FText> Caption, TFunction<void()> Action, TAttribute<EVisibility> Visibility = EVisibility::Visible)
    {
        Ways->AddSlot().AutoHeight()[SNew(SBox).Visibility(MoveTemp(Visibility)).Padding(FMargin(0, 0, 0, FHouseUIStyle::Gap))[Kit.Button(MoveTemp(Caption), MoveTemp(Action))]];
    };
    // The Steam lobby stays open: everybody lands back in the same house.
    Way(Text(TEXT("Everyone to lobby")), [this] { Finish([](AHouseController& Player) { Player.ReturnPartyToLobby(); }); }, Shown([this] { return IsHost(); }));
    // Leaving wipes every recorded clip from memory on the way out.
    Way(TAttribute<FText>::CreateLambda([this] { return Text(IsHost() ? TEXT("Close the house") : TEXT("Leave match")); }),
        [this] { Finish([](AHouseController& Player) { Player.LobbyLeave(); }); }, Shown([this] { return CanLeave(); }));
    Way(Text(TEXT("Quit to desktop")), [this] { Finish([](AHouseController& Player) { Player.LobbyQuit(); }); });
    const TSharedRef<SButton> Back = Kit.Button(Text(TEXT("Stay")), [this] { SetView(EView::Root); }, true, true, &HouseMenu::FStyles::Get().StartStyle);
    Stay = Back;
    return Kit.Page(Kit.Heading(Text(TEXT("LEAVE?"))), Ways, Back);
}

void SHousePauseMenuWidget::Open()
{
    Question = {};
    PreviousFocus.Reset();
    View = EView::Root;
    Panes->SetActiveWidgetIndex(0);
    RailElapsed = 0.f;
    NextViewUpdate = 0.0;
    bNeedsFocus = true;
    if (const AHouseController* Player = Controller())
    {
        HudView.Update(*Player);
    }
}

void SHousePauseMenuWidget::Close()
{
    if (View == EView::Settings)
    {
        Settings->Close();
    }
    Question = {};
}

bool SHousePauseMenuWidget::Back()
{
    if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
    if (IsAsking())
    {
        Ask({});
        return true;
    }
    if (View != EView::Root)
    {
        SetView(EView::Root);
        return true;
    }
    return false;
}

void SHousePauseMenuWidget::SetView(const EView Next)
{
    if (Next == View)
    {
        return;
    }
    if (View == EView::Settings)
    {
        Settings->Close();
    }
    if (Next == EView::Settings)
    {
        Settings->Open();
    }
    if (Next == EView::Roster)
    {
        Roster->Refresh();
    }
    if (Rail->HasFocusedDescendants())
    {
        // Closing the pane leads back to the entry that opened it.
        PreviousFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
    }
    Question = {};
    View = Next;
    Panes->SetActiveWidgetIndex(static_cast<int32>(View));
    PaneElapsed = 0.f;
    bNeedsFocus = true;
}

void SHousePauseMenuWidget::Ask(const HouseRoster::FQuestion& Next)
{
    Question = Next;
    bNeedsFocus = true;
}

void SHousePauseMenuWidget::Finish(const TFunctionRef<void(AHouseController&)> Action)
{
    AHouseController* Player = Controller();
    if (AHouseHUD* Owner = OwnerHUD.Get(); Owner && Player)
    {
        Owner->ClosePause();
        Action(*Player);
    }
}

void SHousePauseMenuWidget::RestoreFocus()
{
    const AHouseController* Player = Controller();
    ULocalPlayer* Local = Player ? Player->GetLocalPlayer() : nullptr;
    const TSharedPtr<FSlateUser> User = Local ? Local->GetSlateUser() : nullptr;
    if (!User)
    {
        return;
    }
    TSharedPtr<SWidget> Target = IsAsking() ? StaticCastSharedPtr<SWidget>(ModalCancel) : View == EView::Leave ? Stay : View == EView::Root ? PreviousFocus.Pin() : nullptr;
    if (!Target)
    {
        TArray<TSharedPtr<SWidget>> Items;
        HouseMenu::CollectFocusable(View == EView::Root ? Rail : Panes->GetActiveWidget(), Items);
        Target = Items.IsEmpty() ? nullptr : Items[0];
    }
    bNeedsFocus = !User->SetFocus(Target ? Target.ToSharedRef() : AsShared(), EFocusCause::Navigation);
}

void SHousePauseMenuWidget::Tick(const FGeometry& Geometry, const double Time, const float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    if (!GetVisibility().IsVisible())
    {
        return;
    }
    RailElapsed += FMath::Min(Delta, .06f);
    PaneElapsed += FMath::Min(Delta, .06f);
    if (Time >= NextViewUpdate)
    {
        NextViewUpdate = Time + .25;
        if (const AHouseController* Player = Controller())
        {
            HudView.Update(*Player);
        }
        UHouseGameInstance* Service = OwnerHUD.IsValid() ? OwnerHUD->GetGameInstance<UHouseGameInstance>() : nullptr;
        bCanInvite = CanLeave() && Service && !Service->IsLanPlay() && Service->IsOnlineServiceReady();
        bNeedsFocus |= View == EView::Roster && Roster->Refresh();
    }
    if (bNeedsFocus)
    {
        RestoreFocus();
    }
}

FReply SHousePauseMenuWidget::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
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
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
    {
        if (!Event.IsRepeat() && OwnerHUD.IsValid())
        {
            OwnerHUD->HandlePauseKey();
        }
        return FReply::Handled();
    }
    // Left and right turn the guide's cards, and change a slider or a stepped value.
    const FIntPoint Direction = HouseMenu::ReadDirection(Key);
    if (Direction != FIntPoint::ZeroValue && IsAsking())
    {
        HouseMenu::NavigateFocus(ModalContent, Direction, Event.GetUserIndex());
        return FReply::Handled();
    }
    const bool bTurns = View == EView::Guide && !Rail->HasUserFocusedDescendants(Event.GetUserIndex());
    if (Direction.Y != 0 || (Direction.X != 0 && !bTurns && !HouseMenu::IsOnStepper(Event.GetUserIndex())))
    {
        HouseMenu::NavigateColumns(Rail, View == EView::Root ? nullptr : Panes->GetActiveWidget(), PreviousFocus.Pin(), Direction, Event.GetUserIndex());
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
}

FReply SHousePauseMenuWidget::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    // Nothing the menu did not use reaches the house: no throws, no farts, no footsteps.
    return HousePause::PassesThrough(Event.GetKey()) ? FReply::Unhandled() : FReply::Handled();
}

bool SHousePauseMenuWidget::TakeKey(const FKey& Key, const bool bRepeat)
{
    return View == EView::Settings && !IsAsking() && Settings->TakeKey(Key, bRepeat);
}

FReply SHousePauseMenuWidget::OnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
    return TakeKey(Event.GetEffectingButton(), false) ? FReply::Handled() : FReply::Unhandled();
}

FReply SHousePauseMenuWidget::OnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
    if (!HasFocusedDescendants())
    {
        bNeedsFocus = true;
    }
    return FReply::Handled();
}

FReply SHousePauseMenuWidget::OnMouseWheel(const FGeometry&, const FPointerEvent&)
{
    return FReply::Handled();
}

AHouseController* SHousePauseMenuWidget::Controller() const
{
    return OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->PlayerOwner) : nullptr;
}

UHouseTutorialDirector* SHousePauseMenuWidget::Tutorial() const
{
    return OwnerHUD.IsValid() ? UHouseTutorialDirector::Get(OwnerHUD->GetWorld()) : nullptr;
}

bool SHousePauseMenuWidget::IsHost() const
{
    const AHouseController* Player = Controller();
    return Player && Player->HasAuthority();
}

bool SHousePauseMenuWidget::CanLeave() const
{
    // Play In Editor has no title screen to go back to.
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    return World && !World->IsPlayInEditor();
}

FString SHousePauseMenuWidget::GetJoinCode() const
{
    const UWorld* World = OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr;
    const UHouseGameInstance* Service = World ? World->GetGameInstance<UHouseGameInstance>() : nullptr;
    return Service ? Service->GetHostedLobbyCode() : FString();
}
