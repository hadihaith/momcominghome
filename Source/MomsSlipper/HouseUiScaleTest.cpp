#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseControlsHudWidget.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseHudOverlay.h"
#include "HouseLobbyWidget.h"
#include "HouseMatchRules.h"
#include "HouseMenuKit.h"
#include "HousePauseMenu.h"
#include "HousePlayTest.h"
#include "HouseRoundEndWidget.h"
#include "HouseSettingsPanel.h"
#include "HouseTeamIndicators.h"
#include "HouseTestWorld.h"
#include "Input/HittestGrid.h"
#include "Layout/ArrangedChildren.h"
#include "Misc/ScopeExit.h"
#include "Rendering/DrawElements.h"
#include "Slate/SceneViewport.h"
#include "Widgets/SWindow.h"

namespace HouseUiScaleTest
{
    using namespace HousePlayTest;

    const FIntPoint Screens[] = {{1280, 720}, {1280, 800}, {1920, 1080}, {2560, 1440}, {3840, 2160}, {3440, 1440}, {5120, 1440}};
    /** As long as Steam allows. */
    const TCHAR* const LongName = TEXT("Bartholomew_The_Extremely_Sneaky");

    FString Describe(const FIntPoint Pixels, const float UiScale) { return FString::Printf(TEXT("%dx%d at %.0f%%"), Pixels.X, Pixels.Y, 100.f * UiScale); }

    /** Lays a real menu out on every kind of screen, and complains about whatever is cut off, squashed or on top of something else. */
    class FLayoutAudit
    {
    public:
        explicit FLayoutAudit(FAutomationTestBase& InTest) : Test(InTest) {}

        /** Menus keep to their rail, or to the right of it. The HUD may use the whole safe frame, and moves its parts about. */
        void Check(const TSharedPtr<SWidget>& Root, const TCHAR* Name, const bool bInMenu = true)
        {
            if (!Test.TestTrue(FString::Printf(TEXT("%s is there"), Name), Root.IsValid()))
            {
                return;
            }
            for (const FIntPoint& Pixels : Screens)
            {
                for (const auto& [UiScale, Margin] : {TPair<float, float>(FHouseUiSettings::MinScale, 0.f), {FHouseUiSettings::MaxScale, 0.f}, {FHouseUiSettings::MaxScale, FHouseUiSettings::MaxMargin}})
                {
                    const TGuardValue<float> Kept(FHouseUiSettings::Get().SafeMargin, Margin);
                    CheckOne(Root.ToSharedRef(), FString::Printf(TEXT("%s, %s with a %.0f%% margin"), Name, *Describe(Pixels, UiScale), 100.f * Margin), Pixels, UiScale, bInMenu);
                }
            }
            Test.TestTrue(FString::Printf(TEXT("%s shows something (%d words, %d buttons)"), Name, Words.Num(), Buttons), Words.Num() > 0);
        }

        /** Every value of every stepped row has to fit as well. Goes once round and back again, on the smallest screen. */
        void CheckSteps(const TSharedPtr<SWidget>& Root, const TCHAR* Name)
        {
            constexpr int32 Turns = 6;
            TArray<TSharedPtr<SWidget>> Rows;
            HouseMenu::CollectFocusable(Root, Rows);
            Rows.RemoveAll([](const TSharedPtr<SWidget>& Each) { return !Each->GetType().ToString().Contains(TEXT("SStepRow")) || !Each->IsEnabled(); });
            for (const FKey& Way : {EKeys::Right, EKeys::Left})
            {
                for (int32 Turn = 1; Turn <= Turns; ++Turn)
                {
                    for (const TSharedPtr<SWidget>& Row : Rows) { Row->OnKeyDown(Row->GetCachedGeometry(), FKeyEvent(Way, FModifierKeysState(), 0, false, 0, 0)); }
                    CheckOne(Root.ToSharedRef(), FString::Printf(TEXT("%s, %d steps to the %s"), Name, Turn, *Way.ToString()), Screens[0], FHouseUiSettings::MaxScale, true);
                }
            }
        }

        /** Menus in windows that nobody looks at do not start by themselves. */
        void Wake(const TSharedPtr<SWidget>& Root)
        {
            CheckOne(Root.ToSharedRef(), FString(), Screens[0], 1.f, true);
            Faults.Reset();
        }

        int32 CountWords() const
        {
            int32 Count = 0;
            for (const FWords& Each : Words)
            {
                TArray<FString> Parts;
                Count += Each.Text.ParseIntoArrayWS(Parts);
            }
            return Count;
        }

    private:
        struct FWords
        {
            FString Text;
            FSlateRect Box;
        };

        void CheckOne(const TSharedRef<SWidget>& Root, const FString& Where, const FIntPoint Pixels, const float UiScale, const bool bInMenu)
        {
            bMenu = bInMenu;
            Scale = FHouseUiFrame::GetScale(Pixels) * UiScale;
            const FVector2f Canvas = FVector2f(Pixels) / Scale;
            Frame = FHouseUiFrame::Fit(Canvas);
            const FGeometry Screen = FGeometry::MakeRoot(Canvas, FSlateLayoutTransform(Scale));
            // Text wraps to the width it had the last time it was drawn, and panes take a moment to slide in.
            for (int32 Pass = 0; Pass < 4; ++Pass)
            {
                Root->SlatePrepass(Scale);
                FSlateWindowElementList Elements(Window);
                FHittestGrid Grid;
                Root->Paint(FPaintArgs(nullptr, Grid, FVector2f::ZeroVector, 0.0, bMenu ? 0.06f : 0.f), Screen, FSlateRect(0, 0, Pixels.X, Pixels.Y), Elements, 0, FWidgetStyle(), true);
            }
            Words.Reset();
            Buttons = 0;
            Faults.Reset();
            Walk(Root, Screen, FSlateRect(FVector2f::ZeroVector, Canvas), false, 1.f);
            for (int32 First = 0; First < Words.Num(); ++First)
            {
                for (int32 Second = First + 1; Second < Words.Num(); ++Second)
                {
                    const FSlateRect Both = Words[First].Box.IntersectionWith(Words[Second].Box);
                    if (Both.GetSize().X > 2.f && Both.GetSize().Y > 3.f)
                    {
                        Faults.Add(FString::Printf(TEXT("\"%s\" is on top of \"%s\""), *Words[Second].Text, *Words[First].Text));
                    }
                }
            }
            if (!Faults.IsEmpty() && !Where.IsEmpty())
            {
                Test.AddError(FString::Printf(TEXT("%s: %d faults: %s"), *Where, Faults.Num(), *FString::JoinBy(MakeArrayView(Faults).Left(4), TEXT("; "), [](const FString& Fault) { return Fault; })));
            }
        }

        void Walk(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, FSlateRect View, bool bScrolls, float Opacity)
        {
            Opacity *= Widget->GetRenderOpacity();
            const FSlateRect Pixels = bMenu ? Geometry.GetLayoutBoundingRect() : Geometry.GetRenderBoundingRect();
            const FSlateRect Box(Pixels.Left / Scale, Pixels.Top / Scale, Pixels.Right / Scale, Pixels.Bottom / Scale);
            const FString Type = Widget->GetType().ToString();
            if (Type == TEXT("STextBlock"))
            {
                const FString Text = StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
                if (!Text.IsEmpty()) { NoteText(Text, *Widget, Geometry, Box, View, bScrolls); }
                if (bMenu && !Text.IsEmpty() && Opacity < 0.5f) { Faults.Add(FString::Printf(TEXT("\"%s\" cannot be seen"), *Text.Left(40))); }
                return;
            }
            if (Type.Contains(TEXT("Button")) || Type.Contains(TEXT("Slider")) || Type.Contains(TEXT("EditableTextBox")))
            {
                ++Buttons;
                Fit(Type, Box, bScrolls);
            }
            if (Type == TEXT("SScrollBox"))
            {
                View = View.IntersectionWith(Box);
                bScrolls = true;
                if (View.GetSize().Y < 60.f) { Faults.Add(FString::Printf(TEXT("only %.0f units are left to scroll in"), View.GetSize().Y)); }
            }
            FArrangedChildren Children(EVisibility::Visible);
            Widget->ArrangeChildren(Geometry, Children);
            for (int32 Index = 0; Index < Children.Num(); ++Index) { Walk(Children[Index].Widget, Children[Index].Geometry, View, bScrolls, Opacity); }
        }

        void NoteText(const FString& Text, const SWidget& Widget, const FGeometry& Geometry, const FSlateRect& Box, const FSlateRect& View, const bool bScrolls)
        {
            const FVector2f Room = Geometry.GetLocalSize();
            const FVector2f Wanted = FVector2f(Widget.GetDesiredSize());
            Fit(Text, Box, bScrolls);
            FSlateRect Seen = Box;
            Seen.Right = FMath::Min(Box.Right, Box.Left + Wanted.X);
            Seen = Seen.IntersectionWith(View);
            // Text only wraps once it is drawn, so whatever is scrolled away has no size yet.
            if (Seen.GetSize().X <= 0.f || Seen.GetSize().Y <= 0.f)
            {
                return;
            }
            Words.Add({Text, Seen});
            // Names end in dots. Everything else is ours, and has to fit, give or take the rounding of wrapped lines.
            const bool bName = Text.Contains(TEXT("Bartholomew"));
            if ((Wanted.X > Room.X + (Wanted.Y > 40.f ? 4.f : 1.f) && !bName) || Wanted.Y > Room.Y + 1.f)
            {
                Faults.Add(FString::Printf(TEXT("\"%s\" needs %.0fx%.0f and gets %.0fx%.0f"), *Text.Left(40), Wanted.X, Wanted.Y, Room.X, Room.Y));
            }
        }

        void Fit(const FString& What, const FSlateRect& Box, const bool bScrolls)
        {
            const FSlateRect& Safe = Frame.Safe;
            const bool bAcross = Box.Left >= Safe.Left - 1.f && Box.Right <= Safe.Right + 1.f;
            const bool bDown = bScrolls || (Box.Top >= Safe.Top - 1.f && Box.Bottom <= Safe.Bottom + 1.f);
            const bool bColumn = !bMenu || Box.Right <= Frame.Rail.Right + 1.f || Box.Left >= Frame.Pane.Left - 1.f;
            if (!bAcross || !bDown || !bColumn || Box.Right - Box.Left < 1.f)
            {
                Faults.Add(FString::Printf(TEXT("%s is out of place at %.0f..%.0f x %.0f..%.0f"), *What.Left(40), Box.Left, Box.Right, Box.Top, Box.Bottom));
            }
        }

        FAutomationTestBase& Test;
        const TSharedRef<SWindow> Window = SNew(SWindow).ClientSize(FVector2D(1920, 1080));
        FHouseUiFrame Frame;
        TArray<FWords> Words;
        TArray<FString> Faults;
        float Scale = 1.f;
        int32 Buttons = 0;
        bool bMenu = true;
    };

    /** A host, a guest and four bots with the longest names there are, through every screen of a match. */
    class FDriveScreens final : public FRoundDriver
    {
    public:
        explicit FDriveScreens(FAutomationTestBase* InTest) : FRoundDriver(InTest), Audit(*InTest) {}

    private:
        static AHouseHUD* HudOf(const UWorld* World) { return World->GetFirstPlayerController()->GetHUD<AHouseHUD>(); }
        double Age() const { return FPlatformTime::Seconds() - StepStarted; }

        void CheckSettings(const TSharedPtr<SWidget>& Menu, const TSharedPtr<SHouseSettingsPanel>& Settings)
        {
            const TCHAR* const Names[] = {TEXT("Gameplay settings"), TEXT("Sound settings"), TEXT("Video settings"), TEXT("Controls settings"), TEXT("Credits")};
            for (int32 Tab = 0; Tab < UE_ARRAY_COUNT(Names); ++Tab)
            {
                Settings->SetTab(static_cast<SHouseSettingsPanel::ETab>(Tab));
                Audit.Check(Menu, Names[Tab]);
                Audit.CheckSteps(Menu, Names[Tab]);
            }
            Settings->SetTab(SHouseSettingsPanel::ETab::Sound);
            FlipAll(Menu, TEXT("Mute"), TEXT("Unmute"), TEXT("Sound settings, all muted"));
        }

        /** Presses every button that reads From, looks at what it says then, and presses them all back. */
        void FlipAll(const TSharedPtr<SWidget>& Menu, const TCHAR* From, const TCHAR* To, const TCHAR* Name)
        {
            const TSharedPtr<STextBlock> Before = FindLabel(Menu, From);
            const FVector2D Size = Before ? Before->GetParentWidget()->GetDesiredSize() : FVector2D::ZeroVector;
            int32 Flipped = 0;
            while (Flipped < 20 && ClickLabelled(Menu, From)) { ++Flipped; }
            Test->TestTrue(FString::Printf(TEXT("%s: %d buttons say \"%s\" now"), Name, Flipped, To), Flipped > 0 && FindLabel(Menu, To));
            if (const TSharedPtr<STextBlock> After = FindLabel(Menu, To))
            {
                Test->TestEqual(FString::Printf(TEXT("%s: the buttons keep their size"), Name), FVector2D(After->GetParentWidget()->GetDesiredSize()), Size);
            }
            Audit.Check(Menu, Name);
            for (int32 Index = 0; Index < Flipped; ++Index) { ClickLabelled(Menu, To); }
        }

        void CheckLobby(const AHouseHUD& Hud, const bool bHost)
        {
            const TSharedPtr<SHouseLobbyWidget> Lobby = Hud.GetLobbyWidget();
            Audit.Check(Lobby, TEXT("The lobby"));
            Test->TestTrue(FString::Printf(TEXT("The lobby says %d words with six in the house"), Audit.CountWords()), Audit.CountWords() <= 30);
            Test->TestTrue(TEXT("Somebody's actions open under their name"), ClickLabelled(Lobby, TEXT("•••")));
            Audit.Check(Lobby, TEXT("The lobby with a player's actions"));
            FlipAll(Lobby, TEXT("Mute clips"), TEXT("Unmute clips"), TEXT("The lobby with a player muted"));
            Test->TestTrue(TEXT("The mode opens the match pane"), ClickLabelled(Lobby, TEXT("CLASSIC")) && Lobby->GetView() == EHouseLobbyView::Match);
            Audit.Check(Lobby, TEXT("Match setup"));
            CheckRules(Lobby, bHost);
            Test->TestTrue(TEXT("The recorder takes its place"), ClickLabelled(Lobby, TEXT("Voice")) && Lobby->GetView() == EHouseLobbyView::Clips);
            Audit.Check(Lobby, TEXT("The recorder"));
            Lobby->OpenGuide();
            Audit.Check(Lobby, TEXT("How to play"));
            Lobby->Back();
            Lobby->Back();
        }

        void CheckRules(const TSharedPtr<SHouseLobbyWidget>& Lobby, const bool bHost)
        {
            Test->TestTrue(TEXT("The rules pill opens their drawer"), ClickLabelled(Lobby, TEXT("HOUSE RULES: STANDARD")) && Lobby->GetView() == EHouseLobbyView::Rules);
            Audit.Check(Lobby, TEXT("The house rules"));
            if (!bHost)
            {
                Test->TestTrue(TEXT("A guest reads every rule and presses none"), FindLabel(Lobby, TEXT("Hardcore kids")) && !FindLabel(Lobby, TEXT("PINBALL CHANCLA")) && !FindLabel(Lobby, TEXT("RESET TO STANDARD")));
                return;
            }
            Test->TestFalse(TEXT("There is nothing to reset yet"), ClickLabelled(Lobby, TEXT("RESET TO STANDARD")));
            Test->TestTrue(TEXT("One click picks a party"), ClickLabelled(Lobby, TEXT("PINBALL CHANCLA")) && FindLabel(Lobby, TEXT("PRESET: PINBALL CHANCLA")));
            Audit.Check(Lobby, TEXT("The house rules with a preset"));
            // The D-pad goes down to the row and changes it; what is out of sight scrolls into it.
            TSharedPtr<SWidget> Row = FindLabel(Lobby, TEXT("Hardcore kids"));
            while (Row && !Row->SupportsKeyboardFocus()) { Row = Row->GetParentWidget(); }
            if (Test->TestTrue(TEXT("Every rule has a row"), Row.IsValid()))
            {
                const FKeyEvent Right(EKeys::Gamepad_DPad_Right, FModifierKeysState(), 0, false, 0, 0);
                Row->OnKeyDown(Row->GetCachedGeometry(), Right);
                Test->TestTrue(TEXT("Right on the D-pad turns it"), FindLabel(Lobby, TEXT("HOUSE RULES: CUSTOM (4)")).IsValid());
            }
            Test->TestTrue(TEXT("and the footer puts everything back"), ClickLabelled(Lobby, TEXT("RESET TO STANDARD")) && FindLabel(Lobby, TEXT("HOUSE RULES: STANDARD")));
        }

        void CheckPause(AHouseHUD& Hud)
        {
            Hud.OpenPause();
            const TSharedPtr<SHousePauseMenuWidget> Pause = Hud.GetPauseWidget();
            Audit.Check(Pause, TEXT("The pause menu"));
            for (const auto& [View, Name] : {TPair<SHousePauseMenuWidget::EView, const TCHAR*>(SHousePauseMenuWidget::EView::Roster, TEXT("The pause roster")),
                {SHousePauseMenuWidget::EView::Leave, TEXT("Ways to leave")}, {SHousePauseMenuWidget::EView::Guide, TEXT("How to play, in a match")}})
            {
                Pause->SetView(View);
                Audit.Check(Pause, Name);
            }
            Pause->SetView(SHousePauseMenuWidget::EView::Settings);
            CheckSettings(Pause, Pause->GetSettings());
            Hud.ClosePause();
        }

        /** A mark belongs to the same spot of the picture on every screen, and to the one the engine itself draws it at. */
        void CheckMarks(APlayerController& Who, const FVector& Head)
        {
            // Without a graphics card behind it, a window has no size of its own.
            FSceneViewport* Window = Who.GetLocalPlayer()->ViewportClient->GetGameViewport();
            Window->SetFixedViewportSize(1280, 720);
            ON_SCOPE_EXIT { Window->SetFixedViewportSize(0, 0); };
            int32 Width = 0, Height = 0;
            Who.GetViewportSize(Width, Height);
            FVector2D Pixel;
            if (!Test->TestTrue(FString::Printf(TEXT("The friend is in front of the kid, on a screen of %dx%d"), Width, Height), Who.ProjectWorldLocationToScreen(Head, Pixel) && Width > 0 && Height > 0))
            {
                return;
            }
            const FVector2f Share(Pixel.X / Width, Pixel.Y / Height);
            for (const FIntPoint& Pixels : Screens)
            {
                for (const float UiScale : {FHouseUiSettings::MinScale, 1.f, FHouseUiSettings::MaxScale})
                {
                    const float Scale = FHouseUiFrame::GetScale(Pixels) * UiScale;
                    const FGeometry Screen = FGeometry::MakeRoot(FVector2f(Pixels) / Scale, FSlateLayoutTransform(Scale));
                    FVector2f Point;
                    const bool bFound = FHouseHudLens(&Who, Screen.GetLocalSize()).Find(Head, Point);
                    const FVector2f Off = Screen.LocalToAbsolute(Point) - Share * FVector2f(Pixels);
                    Test->TestTrue(FString::Printf(TEXT("%s: the mark is on the friend's head, off by %.2f px"), *Describe(Pixels, UiScale), Off.Size()), bFound && Off.Size() < 1.5f);
                }
            }
        }

        virtual bool Advance() override
        {
            // Windows behind other windows are not drawn, and so their widgets stand still.
            const double Now = FPlatformTime::Seconds();
            const float DeltaSeconds = FMath::Min(0.1f, static_cast<float>(Now - LastRefresh));
            LastRefresh = Now;
            for (const UWorld* World : {static_cast<const UWorld*>(Server), Clients.IsEmpty() ? nullptr : static_cast<const UWorld*>(Clients[0])})
            {
                const APlayerController* Local = World ? World->GetFirstPlayerController() : nullptr;
                if (const AHouseHUD* Hud = Local ? Local->GetHUD<AHouseHUD>() : nullptr; Hud && Hud->GetGameplayWidget())
                {
                    Hud->GetGameplayWidget()->Refresh(DeltaSeconds);
                    Hud->GetControlsWidget()->Refresh(DeltaSeconds);
                }
            }
            switch (Step)
            {
            case 0:
                Waiting = TEXT("a guest connects");
                if (Clients.Num() == 1 && LocalId(Clients[0]) != INDEX_NONE)
                {
                    Guest = LocalId(Clients[0]);
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 1.f;
                    Mode->HuntSeconds = 170.f;
                    for (int32 Bot = 0; Bot < 4; ++Bot) { Host->LobbyAddBot(); }
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("six names of thirty-two letters reach the guest");
                for (APlayerState* Each : State->PlayerArray)
                {
                    if (Each->GetPlayerName() != LongName) { Each->SetPlayerName(LongName); }
                }
                if (Everywhere([](const UWorld* World)
                {
                    const AGameStateBase* Game = World->GetGameState();
                    return Game->PlayerArray.Num() == 6 && !Game->PlayerArray.ContainsByPredicate([](const APlayerState* Each) { return Each->GetPlayerName() != LongName; }) &&
                        HudOf(World) && HudOf(World)->GetLobbyWidget();
                }) && Age() > 1.0)
                {
                    CheckLobby(*HudOf(Server), true);
                    CheckLobby(*HudOf(Clients[0]), false);
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the hunt begins");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(Clients[0], Guest) && HudOf(Clients[0])->GetControlsWidget()->IsStripShowing())
                {
                    PlaceKid(Guest, FVector(900, -750, 0));
                    Place(*Mom, FVector(-1400, 1400, 0));
                    Audit.Check(HudOf(Clients[0])->GetControlsWidget(), TEXT("A kid's keys"), false);
                    Audit.Check(HudOf(Server)->GetControlsWidget(), TEXT("Mom's keys"), false);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("the first event's pill has gone");
                Place(*Mom, FVector(-1400, 1400, 0));
                if (Age() > SHouseControlsHudWidget::HintSeconds + SHouseEventPill::ShowSeconds)
                {
                    const SHouseGameplayHUD& Hud = *HudOf(Clients[0])->GetGameplayWidget();
                    const SHouseControlsHudWidget& Keys = *HudOf(Clients[0])->GetControlsWidget();
                    Test->TestTrue(TEXT("The clock stays"), Hud.GetClock().GetVisibility() == EVisibility::HitTestInvisible);
                    Test->TestTrue(FString::Printf(TEXT("in a capsule of %.0f units"), Hud.GetClock().GetWidth()), Hud.GetClock().GetWidth() <= SHouseMatchClock::MostWidth);
                    const TPair<const SWidget*, const TCHAR*> Idle[] = {{&Hud.GetPills(), TEXT("effect pills")}, {&Hud.GetVoices(), TEXT("voices")},
                        {&Hud.GetEventPill(), TEXT("event pill")}, {&Hud.GetScore(), TEXT("score")}};
                    for (const auto& [Zone, Name] : Idle)
                    {
                        Test->TestTrue(FString::Printf(TEXT("At rest the %s are Collapsed"), Name), Zone->GetVisibility() == EVisibility::Collapsed);
                    }
                    Test->TestTrue(FString::Printf(TEXT("The clock and the friends' names are all there is (%d parts)"), Hud.CountZonesShown()), Hud.CountZonesShown() <= 2);
                    Test->TestTrue(FString::Printf(TEXT("The kid's keys stay on screen (%d)"), Keys.CountKeys()), Keys.IsStripShowing() && Keys.CountKeys() >= 7);
                    const SHouseControlsHudWidget& MomKeys = *HudOf(Server)->GetControlsWidget();
                    Test->TestTrue(FString::Printf(TEXT("and so do Mom's (%d)"), MomKeys.CountKeys()), MomKeys.IsStripShowing() && MomKeys.CountKeys() == 7);

                    AHouseHider* Me = Kid(Clients[0], Guest);
                    CheckMarks(*Player(Guest), Player(Guest)->PlayerCameraManager->GetCameraLocation() + Player(Guest)->PlayerCameraManager->GetCameraRotation().RotateVector(FVector(600, 170, 60)));
                    Test->TestTrue(TEXT("The kid is a kid"), Me && Me->Detention == EHouseDetention::Free);
                    CheckPause(*HudOf(Clients[0]));
                    CheckPause(*HudOf(Server));
                    Mode->EndRound(EHouseEnding::TimeUp);
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("the victory scene settles on both screens");
                if (!Everywhere([](const UWorld* World) { return HudOf(World)->AreResultsReady(); }))
                {
                    ReadyAt = 0.0;
                }
                else if (ReadyAt == 0.0)
                {
                    ReadyAt = Now;
                    for (const UWorld* World : {Server, Clients[0]}) { Audit.Wake(HudOf(World)->GetRoundEndWidget()); }
                }
                // The awards come in one by one.
                else if (Now - ReadyAt > 2.0)
                {
                    for (const UWorld* World : {Server, Clients[0]})
                    {
                        const TSharedPtr<SHouseRoundEndWidget> Result = HudOf(World)->GetRoundEndWidget();
                        Audit.Check(Result, TEXT("The result"));
                        Test->TestTrue(FString::Printf(TEXT("The result says %d words"), Audit.CountWords()), Audit.CountWords() <= 28);
                        Test->TestTrue(TEXT("Match Stats opens beside it"), ClickLabelled(Result, TEXT("Match Stats")) && Result->AreStatsShown());
                        Audit.Check(Result, TEXT("The scoreboard"));
                        Result->ShowStats(false);
                    }
                    return true;
                }
                break;
            }
            return false;
        }

        FLayoutAudit Audit;
        int32 Guest = INDEX_NONE;
        double LastRefresh = FPlatformTime::Seconds();
        double ReadyAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseResponsiveTest, "MomsSlipper.UI.ResponsiveScaleAndSafeFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseResponsiveTest::RunTest(const FString& Parameters)
{
    using namespace HouseUiScaleTest;
    TestEqual(TEXT("1080p is the size everything is drawn for"), FHouseUiFrame::GetScale({1920, 1080}), 1.f);
    TestEqual(TEXT("4K is twice that"), FHouseUiFrame::GetScale({3840, 2160}), 2.f);
    TestEqual(TEXT("and as far as it goes"), FHouseUiFrame::GetScale({7680, 4320}), FHouseUiFrame::HighestScale);
    TestEqual(TEXT("720p stays readable"), FHouseUiFrame::GetScale({1280, 720}), FHouseUiFrame::LowestScale);
    TestEqual(TEXT("and so does a Steam Deck"), FHouseUiFrame::GetScale({1280, 800}), FHouseUiFrame::LowestScale);
    TestEqual(TEXT("A wide screen goes by its height"), FHouseUiFrame::GetScale({5120, 1440}), FHouseUiFrame::GetScale({2560, 1440}));

    for (const FIntPoint& Pixels : Screens)
    {
        for (const float UiScale : {FHouseUiSettings::MinScale, 1.f, FHouseUiSettings::MaxScale})
        {
            const float Scale = FHouseUiFrame::GetScale(Pixels) * UiScale;
            const FVector2f Canvas = FVector2f(Pixels) / Scale;
            // A point is four thirds of a unit.
            const float Letters = FHouseUIStyle::SmallestText * 96.f / 72.f * Scale;
            TestTrue(FString::Printf(TEXT("%s: the smallest text is %.1f px"), *Describe(Pixels, UiScale), Letters), Letters >= 12.f);
            for (const float Margin : {0.f, FHouseUiSettings::MaxMargin})
            {
                const FString Where = FString::Printf(TEXT("%s with a %.0f%% margin"), *Describe(Pixels, UiScale), 100.f * Margin);
                const FHouseUiFrame Frame = FHouseUiFrame::Fit(Canvas, Margin);
                const FSlateRect Screen(FVector2f::ZeroVector, Canvas);
                TestTrue(FString::Printf(TEXT("%s: the safe frame is on the screen"), *Where), Frame.GetSafeWidth() > 0.f && Frame.GetSafeHeight() > 0.f && FSlateRect::IsRectangleContained(Screen, Frame.Safe));
                TestTrue(FString::Printf(TEXT("%s: no wider than 1.85"), *Where), Frame.GetSafeWidth() <= FHouseUiFrame::WidestAspect * Frame.GetSafeHeight() + 1.f);
                TestTrue(FString::Printf(TEXT("%s: in the middle"), *Where), FMath::IsNearlyEqual(Frame.Safe.Left, Canvas.X - Frame.Safe.Right, 0.5f));
                TestTrue(FString::Printf(TEXT("%s: the rail (%.0f) and the pane (%.0f) fit side by side"), *Where, Frame.Rail.GetSize().X, Frame.Pane.GetSize().X),
                    Frame.Rail.GetSize().X >= 320.f && Frame.Pane.GetSize().X >= 380.f && Frame.Rail.Right < Frame.Pane.Left &&
                    Frame.Rail.Left >= Frame.Safe.Left && Frame.Pane.Right <= Frame.Safe.Right && Frame.Rail.GetSize().Y >= 400.f);
            }
        }
    }

    const UWorld::InitializationValues Setup = UWorld::InitializationValues().CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    {
        AHouseController* Owner = World->SpawnActor<AHouseController>();
        AHouseHUD* Hud = World->SpawnActor<AHouseHUD>();
        Hud->PlayerOwner = Owner;
        FLayoutAudit Audit(*this);
        const TSharedRef<SHouseLobbyWidget> Home = SNew(SHouseLobbyWidget).OwnerHUD(Hud);
        Audit.Check(Home, TEXT("The home screen"));
        TestTrue(FString::Printf(TEXT("The home screen says %d words"), Audit.CountWords()), Audit.CountWords() <= 14);
        Home->bOnlineServiceReady = true;
        Home->NextOnlineCheck = TNumericLimits<double>::Max();
        Home->OnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::F2, FModifierKeysState(), 0, false, 0, 0));
        TestEqual(TEXT("The browser opens"), Home->GetView(), EHouseLobbyView::Browser);
        Audit.Check(Home, TEXT("JOIN HOUSE"));
        Home->Back();
        TestTrue(TEXT("SETTINGS opens"), ClickLabelled(Home, TEXT("SETTINGS")) && Home->GetView() == EHouseLobbyView::Options);
        for (const TCHAR* Tab : {TEXT("Sound"), TEXT("Video"), TEXT("Controls"), TEXT("Credits"), TEXT("Gameplay")})
        {
            TestTrue(TEXT("Every tab opens"), ClickLabelled(Home, Tab));
            Audit.Check(Home, Tab);
        }
        Home->OpenGuide();
        for (int32 Card = 0; Card < 3; ++Card)
        {
            Home->OpenGuide(Card);
            Audit.Check(Home, TEXT("How to play"));
        }
    }
    HouseTestWorld::Destroy(*World);

    Play(MakeShared<FDriveScreens>(this), PIE_ListenServer, 2);
    return true;
}

#endif
