#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "HouseControlSettings.h"
#include "HouseHUD.h"
#include "HouseMatchRules.h"
#include "HousePauseMenu.h"
#include "HousePlayTest.h"
#include "HouseRosterActions.h"
#include "HouseSocialSettings.h"
#include "HouseVoiceClips.h"
#include "Misc/ConfigCacheIni.h"

namespace HousePauseTest
{
    using namespace HousePlayTest;

    /**
     * Esc in a live match with a host and two remote clients: nobody's game stops, the player does, the Lullaby Lock
     * comes first, and a bonk, the clock or the host's call takes the menu away cleanly.
     */
    class FDrivePauseMenu final : public FRoundDriver
    {
    public:
        explicit FDrivePauseMenu(FAutomationTestBase* InTest) : FRoundDriver(InTest), PriorControls(FHouseControlSettings::Get()) {}

        virtual ~FDrivePauseMenu() override
        {
            FHouseControlSettings::Get() = PriorControls;
            PriorControls.Save();
        }

    private:
        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    Test->TestFalse(TEXT("The lobby has no pause menu"), OpenOn(Host));
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 1.f;
                    Mode->HuntSeconds = 170.f;
                    State->GetChaos()->SetEventsEnabled(false);
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the hunt begins with both kids on their own machines");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(ClientOf(First), First) && Kid(ClientOf(Second), Second))
                {
                    PlaceKid(First, FVector(900, -750, 0));
                    Place(*Mom, FVector(-1400, 1400, 0));
                    Player(First)->SetControlRotation(FRotator::ZeroRotator);
                    Press(*Player(First), EKeys::W);
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the first kid runs");
                if (Push(First) > 0.5)
                {
                    Press(*Player(First), EKeys::Escape);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("Esc opens the menu mid-run");
                if (const AHouseHUD* Hud = HudOf(First); Hud->IsPauseOpen())
                {
                    Test->TestTrue(TEXT("with the cursor out"), Player(First)->bShowMouseCursor);
                    Test->TestTrue(TEXT("and the kid's legs and eyes stopped"), Player(First)->IsMoveInputIgnored() && Player(First)->IsLookInputIgnored());
                    Test->TestFalse(TEXT("A match is never paused"), ClientOf(First)->IsPaused() || Server->IsPaused());
                    Test->TestNotNull(TEXT("The match badge is up"), FindLabel(Hud->GetPauseWidget(), TEXT("MATCH LIVE")).Get());
                    Test->TestNotNull(TEXT("The header names the mode"), FindLabel(Hud->GetPauseWidget(), TEXT("CLASSIC")).Get());
                    Test->TestTrue(TEXT("LEAVE opens beside the rail"), ClickLabelled(Hud->GetPauseWidget(), TEXT("LEAVE")) && FindLabel(Hud->GetPauseWidget(), TEXT("Stay")));
                    Test->TestNull(TEXT("Only the host can call the party back"), FindLabel(Hud->GetPauseWidget(), TEXT("Everyone to lobby")).Get());
                    Test->TestNull(TEXT("Play In Editor has no title to leave to"), FindLabel(Hud->GetPauseWidget(), TEXT("Leave match")).Get());
                    HudOf(First)->HandlePauseKey();
                    Test->TestTrue(TEXT("Esc closes the pane, not the menu"), Hud->GetPauseWidget()->GetView() == SHousePauseMenuWidget::EView::Root && Hud->IsPauseOpen());
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("the paused kid comes to a stop although W was held");
                if (Age() > 0.8)
                {
                    Test->TestTrue(FString::Printf(TEXT("The paused kid stops pushing (%.2f) and stands still (%.0f cm/s)"), Push(First), Speed(First)),
                        Push(First) < 0.01 && Speed(First) < 20.0);
                    Test->TestTrue(TEXT("and the clock still runs for everybody"), State->Round.PhaseEndServerTime > State->GetServerWorldTimeSeconds());
                    Press(*Player(First), EKeys::Escape);
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("Esc again resumes");
                if (!HudOf(First)->IsPauseOpen())
                {
                    Test->TestTrue(TEXT("with the cursor gone and the kid free to move"),
                        !Player(First)->bShowMouseCursor && !Player(First)->IsMoveInputIgnored() && !Player(First)->IsLookInputIgnored());
                    // Out of the way of the kid Mom is about to carry off.
                    PlaceKid(First, FVector(-900, -1000, 0));
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("the second kid is locked in the playpen");
                if (!bPressed)
                {
                    bPressed = BonkAndCarry(Second);
                }
                else if (DropInPlaypen() && Kid(ClientOf(Second), Second)->Detention == EHouseDetention::Caged)
                {
                    const AHouseCage* Cage = AHouseCage::FindAny(Server);
                    PlaceKid(First, Cage->GetActorTransform().TransformPosition({265, 0, 0}));
                    Test->TestTrue(TEXT("The first kid starts on the Lullaby Lock"), AHouseCage::FindAny(Server)->StartPuzzle(*Kid(Server, First)));
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("the first kid's machine shows the Lullaby Lock");
                if (AHouseCage::FindActiveFor(*Kid(ClientOf(First), First)))
                {
                    Press(*Player(First), EKeys::Escape);
                    ++Step;
                }
                break;
            case 8:
                Waiting = TEXT("Esc backs the kid away from the lock");
                if (!AHouseCage::FindActiveFor(*Kid(Server, First)) && !AHouseCage::FindActiveFor(*Kid(ClientOf(First), First)))
                {
                    Test->TestFalse(TEXT("Esc on the Lullaby Lock does not open the menu"), HudOf(First)->IsPauseOpen());
                    Press(*Player(First), EKeys::Escape);
                    ++Step;
                }
                break;
            case 9:
                Waiting = TEXT("the next Esc opens the menu");
                if (HudOf(First)->IsPauseOpen())
                {
                    Test->TestTrue(TEXT("Mom bonks the paused kid"), Mode->Catch(Kid(Server, First)));
                    ++Step;
                }
                break;
            case 10:
                Waiting = TEXT("the bonk closes the menu on the kid's machine");
                if (!HudOf(First)->IsPauseOpen())
                {
                    Test->TestTrue(TEXT("Nothing is left stuck"), !Player(First)->bShowMouseCursor && !Player(First)->IsMoveInputIgnored());
                    Test->TestTrue(TEXT("The bonk arrived"), Kid(ClientOf(First), First)->Detention == EHouseDetention::Downed);
                    CheckRosterAndSettings();
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("the player's field of view reaches the body's camera");
                if (const AHouseHider* Caged = Kid(ClientOf(Second), Second); Caged && FMath::IsNearlyEqual(Caged->Camera->FieldOfView, 100.f, 1.f))
                {
                    Test->TestTrue(TEXT("The caged kid opens the menu too"), OpenOn(Player(Second)));
                    Mode->EndRound(EHouseEnding::TimeUp);
                    ++Step;
                }
                break;
            case 12:
                Waiting = TEXT("bedtime closes the caged kid's menu");
                if (!HudOf(Second)->IsPauseOpen() && ClientOf(Second)->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Results)
                {
                    Test->TestFalse(TEXT("Nothing is left ignoring the player"), Player(Second)->IsMoveInputIgnored() || Player(Second)->IsLookInputIgnored());
                    Test->TestFalse(TEXT("The victory screen has no pause menu"), OpenOn(Player(Second)));
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 13:
                Waiting = TEXT("back in the lobby for a second round");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Lobby; }))
                {
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 14:
                Waiting = TEXT("the second round's hunt");
                if (State->Round.Phase == EHousePhase::Hunt && Kid(ClientOf(First), First))
                {
                    Test->TestTrue(TEXT("A client opens the menu"), OpenOn(Player(First)));
                    Test->TestTrue(TEXT("So does the host"), OpenOn(Host));
                    const TSharedPtr<SHousePauseMenuWidget> Menu = HudOf(Host)->GetPauseWidget();
                    Test->TestTrue(TEXT("LEAVE is in the host's menu"), ClickLabelled(Menu, TEXT("LEAVE")));
                    Test->TestTrue(TEXT("and calls everybody back"), ClickLabelled(Menu, TEXT("Everyone to lobby")));
                    ++Step;
                }
                break;
            case 15:
                Waiting = TEXT("everybody is back in the same lobby, menus closed");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Lobby; }))
                {
                    Test->TestTrue(TEXT("The party is still together"), State->PlayerArray.Num() == 3 && Clients.Num() == 2);
                    Test->TestFalse(TEXT("Every menu went away"), HudOf(Host)->IsPauseOpen() || HudOf(First)->IsPauseOpen());
                    Test->TestTrue(TEXT("Everyone is told why"), ClientOf(First)->GetGameState<AHouseGameState>()->Round.Result.Contains(TEXT("host called")));
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        /** The roster's mutes and the shared settings, on the caged kid's machine. */
        void CheckRosterAndSettings()
        {
            AHouseHUD* Hud = HudOf(Second);
            Test->TestTrue(TEXT("The caged kid opens the menu"), OpenOn(Player(Second)));
            const TSharedPtr<SHousePauseMenuWidget> Menu = Hud->GetPauseWidget();
            Test->TestTrue(TEXT("ROSTER is in a match's menu"), ClickLabelled(Menu, TEXT("ROSTER")));
            Test->TestNull(TEXT("What can be done about a player waits behind their [•••]"), FindLabel(Menu, TEXT("Mute voice")).Get());
            Test->TestTrue(TEXT("which is there to press"), ClickLabelled(Menu, TEXT("•••")));
            Test->TestTrue(TEXT("Every other player has a voice mute"), ClickLabelled(Menu, TEXT("Mute voice")));
            int32 Muted = 0;
            for (const APlayerState* Other : ClientOf(Second)->GetGameState<AHouseGameState>()->PlayerArray)
            {
                Muted += Other != Player(Second)->PlayerState && Other->GetUniqueId().IsValid() && Player(Second)->IsPlayerMuted(*Other->GetUniqueId());
            }
            Test->TestEqual(TEXT("Mute voice mutes exactly one player"), Muted, 1);
            UHouseVoiceClips* Voice = UHouseVoiceClips::Get(ClientOf(Second));
            Voice->SetMuted(First, true);
            Test->TestTrue(TEXT("Clip mutes are per player"), Voice->IsMuted(First) && !Voice->IsMuted(Host->PlayerState->GetPlayerId()));
            Voice->SetMuted(First, false);
            CheckRosterFocus(Menu);
            CheckHiddenNames(Menu);
            Hud->HandlePauseKey();
            Test->TestEqual(TEXT("Esc leaves the roster for the menu"), Menu->GetView(), SHousePauseMenuWidget::EView::Root);
            Test->TestTrue(TEXT("SETTINGS opens the shared panel"), ClickLabelled(Menu, TEXT("SETTINGS")));
            Test->TestTrue(TEXT("The credits the CC BY recordings need are in every build"), ClickLabelled(Menu, TEXT("Credits")) &&
                FindLabel(Menu, TEXT("FART SOUNDS")) && FindLabel(Menu, TEXT("“Farts // pieruja” by YleArkisto, freesound.org/s/425594. "
                    "Licensed under CC BY 4.0 (creativecommons.org/licenses/by/4.0), edited.")));
            FHouseControlSettings& Controls = FHouseControlSettings::Get();
            Controls.FieldOfView = 100.f;
            Controls.LookSensitivity = 2.f;
            Controls.Save();
            float Saved = 0.f;
            GConfig->GetFloat(TEXT("/Script/MomsSlipper.ControlSettings"), TEXT("FieldOfView"), Saved, GGameUserSettingsIni);
            Test->TestEqual(TEXT("Field of view is written to GameUserSettings"), Saved, 100.f);
            Test->TestEqual(TEXT("Look sensitivity scales and flips the stick"), Controls.ApplyToLook(FVector2D(1.0, 1.0)), FVector2D(2.0, 2.0));
            Controls.bInvertY = true;
            Test->TestEqual(TEXT("Invert Y flips only the pitch"), Controls.ApplyToLook(FVector2D(1.0, 1.0)), FVector2D(2.0, -2.0));
            Controls.bInvertY = false;
            Hud->HandlePauseKey();
            Hud->HandlePauseKey();
            Test->TestFalse(TEXT("Esc twice from Settings resumes"), Hud->IsPauseOpen());
        }

        /** With a controller there is no pointer to find the way back with. */
        void CheckRosterFocus(const TSharedPtr<SHousePauseMenuWidget>& Menu) const
        {
            FSlateApplication& App = FSlateApplication::Get();
            const TSharedPtr<SHouseRosterList>& Roster = Menu->GetRoster();
            const auto IsOnMore = [&App, &Roster] { return Roster->HasFocusedDescendants() && FindLabel(App.GetKeyboardFocusedWidget(), TEXT("•••")); };
            TArray<TSharedPtr<SWidget>> Buttons;
            HouseMenu::CollectFocusable(Roster, Buttons);
            if (!Test->TestTrue(TEXT("Somebody's [•••] takes the focus"), !Buttons.IsEmpty() && App.SetKeyboardFocus(Buttons[0]) && IsOnMore())) { return; }
            for (const TCHAR* What : {TEXT("closed"), TEXT("opened")})
            {
                const TSharedPtr<SWidget> Before = App.GetKeyboardFocusedWidget();
                StaticCastSharedPtr<SButton>(Before)->SimulateClick();
                Test->TestTrue(FString::Printf(TEXT("The focus stays on it once it is %s"), What), IsOnMore() && App.GetKeyboardFocusedWidget() != Before);
            }
        }

        /** Streamer Mode with Hide names on. */
        void CheckHiddenNames(const TSharedPtr<SHousePauseMenuWidget>& Menu) const
        {
            FHouseSocialSettings& Social = FHouseSocialSettings::Get();
            const TGuardValue<bool> Streaming(Social.bStreamerMode, true);
            const TGuardValue<bool> Hiding(Social.bHideLobbyNames, true);
            Menu->GetRoster()->Refresh();
            const APlayerState* Me = Player(Second)->PlayerState;
            for (const APlayerState* Each : ClientOf(Second)->GetGameState()->PlayerArray)
            {
                Test->TestEqual(TEXT("On stream only the player's own name is in the roster"), FindLabel(Menu->GetRoster(), Each->GetPlayerName()).IsValid(), Each == Me);
            }
            Test->TestTrue(TEXT("Mom is Mom there"), FindLabel(Menu->GetRoster(), TEXT("Mom")).IsValid());
        }

        bool OpenOn(AHouseController* Who) const
        {
            AHouseHUD* Hud = Who->GetHUD<AHouseHUD>();
            Hud->OpenPause();
            return Hud->IsPauseOpen();
        }

        AHouseHUD* HudOf(const int32 Id) const { return Player(Id)->GetHUD<AHouseHUD>(); }
        static AHouseHUD* HudOf(const AHouseController* Who) { return Who->GetHUD<AHouseHUD>(); }
        double Speed(const int32 Id) const { return Kid(ClientOf(Id), Id)->GetVelocity().Size2D(); }
        /** How hard the player is pushing the kid along, 0 to 1, on their own machine. */
        double Push(const int32 Id) const
        {
            const UCharacterMovementComponent* Legs = Kid(ClientOf(Id), Id)->GetCharacterMovement();
            return Legs->GetCurrentAcceleration().Size() / FMath::Max(1.f, Legs->GetMaxAcceleration());
        }
        double Age() const { return FPlatformTime::Seconds() - StepStarted; }

        FHouseControlSettings PriorControls;
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHousePauseMenuTest, "MomsSlipper.ListenServer.PauseMenu",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHousePauseMenuTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HousePauseTest::FDrivePauseMenu>(this));
    return true;
}

#endif
