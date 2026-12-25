#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseGameInstance.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HousePauseMenu.h"
#include "HouseLobbyWidget.h"
#include "HousePlayTest.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "HouseSpringArmComponent.h"
#include "HouseTutorial.h"
#include "Kismet/GameplayStatics.h"

namespace HouseTutorialTest
{
    using namespace HousePlayTest;

    /**
     * Plays House Boot Camp on the keyboard: every lesson for real, then again with nothing but Tab, then out through
     * the pause menu halfway through. Every exit has to leave a house a lobby can be opened in.
     */
    class FDriveTutorial final : public IAutomationLatentCommand
    {
    public:
        explicit FDriveTutorial(FAutomationTestBase* InTest) : Test(InTest) { FHouseSocialSettings::Get().bTutorialCompleted = false; }

        virtual ~FDriveTutorial() override
        {
            FHouseSocialSettings::Get().bTutorialCompleted = bPriorCompleted;
            FHouseSocialSettings::Get().Save();
        }

        virtual bool Update() override
        {
            if (FPlatformTime::Seconds() - StageStarted > 45.0)
            {
                Test->AddError(FString::Printf(TEXT("Timed out at stage %d: %s. %s"), Stage, *Waiting, *Describe()));
                return true;
            }
            World = nullptr;
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                if (Context.WorldType == EWorldType::PIE && Context.World() && Context.World()->HasBegunPlay()) { World = Context.World(); }
            }
            Player = World ? Cast<AHouseController>(World->GetFirstPlayerController()) : nullptr;
            State = World ? World->GetGameState<AHouseGameState>() : nullptr;
            if (!Player || !State || !Player->PlayerState) { return false; }
            Director = UHouseTutorialDirector::Get(World);
            Kid = Cast<AHouseHider>(Player->GetPawn());
            Mom = Cast<AHouseSeeker>(Player->GetPawn());
            const int32 Before = Stage;
            const bool bDone = Advance();
            if (Stage != Before)
            {
                UE_LOG(LogTemp, Display, TEXT("Tutorial test passed stage %d in %.1f s: %s"), Before, FPlatformTime::Seconds() - StageStarted, *Waiting);
                StageStarted = FPlatformTime::Seconds();
                bActed = false;
                LetGo();
            }
            return bDone;
        }

    private:
        /** For the log, when a stage never ends. */
        FString Describe() const
        {
            FString Text = Director ? FString::Printf(TEXT("Lesson %d, hint '%s'"), static_cast<int32>(Director->GetStep()), *Director->GetHint()) : FString(TEXT("No tutorial"));
            for (const AHouseCharacter* Body : TActorRange<AHouseCharacter>(World))
            {
                const AHouseHider* AsKid = Cast<AHouseHider>(Body);
                Text += FString::Printf(TEXT("; %s at %s, detention %d"), *Body->GetName(), *Body->GetActorLocation().ToCompactString(), AsKid ? static_cast<int32>(AsKid->Detention) : -1);
            }
            return Text;
        }

        double Age() const { return FPlatformTime::Seconds() - StageStarted; }

        void Hold(const FKey& Key)
        {
            if (!Held.Contains(Key))
            {
                Held.Add(Key);
                Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
            }
        }

        void LetGo()
        {
            for (const FKey& Key : Held) { Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f)); }
            Held.Reset();
        }

        /** Down until this stage is over: a tap within a single frame would never reach an input action. */
        bool PressOnce(const FKey& Key)
        {
            if (bActed) { return false; }
            bActed = true;
            Hold(Key);
            return true;
        }

        /** Holds W towards a place. */
        bool WalkTo(const FVector& Place, const double Near = 45.0)
        {
            const FVector Way = Place - Player->GetPawn()->GetActorLocation();
            if (Way.Size2D() <= Near) { return true; }
            Player->SetControlRotation(FRotator(0.0, Way.Rotation().Yaw, 0.0));
            Hold(EKeys::W);
            return false;
        }

        bool Lesson(const EHouseTutorialStep Step) const { return Director && Director->GetStep() == Step && !Director->GetSplash().IsOn(); }
        bool IsTicked(const int32 Task) const { return Director && Director->GetTasks().IsValidIndex(Task) && Director->GetTasks()[Task].bDone; }

        AHouseHider* Timmy() const
        {
            for (AHouseHider* Other : UHouseWorldRegistry::Get<AHouseHider>(World))
            {
                if (Other != Kid && !Other->IsActorBeingDestroyed()) { return Other; }
            }
            return nullptr;
        }

        AHouseSeeker* MomDummy() const
        {
            for (AHouseSeeker* Other : UHouseWorldRegistry::Get<AHouseSeeker>(World))
            {
                if (Other != Mom && !Other->IsActorBeingDestroyed()) { return Other; }
            }
            return nullptr;
        }

        void Next(const TCHAR* Text)
        {
            ++Stage;
            NextWaiting = Text;
        }

        bool IsPractice() const
        {
            // Nothing paints it without a screen.
            SHouseGameplayHUD& HUD = *Player->GetHUD<AHouseHUD>()->GetGameplayWidget();
            HUD.Refresh(0.f);
            return HUD.GetView().bPractice;
        }

        /** The ordinary house with nothing of the tutorial in it. */
        bool IsHome() const { return !Director && State->Round.Phase == EHousePhase::Lobby && Player->GetHUD<AHouseHUD>() && Player->GetHUD<AHouseHUD>()->GetGameplayWidget(); }

        void CheckHome(const TCHAR* After) const
        {
            int32 Puppets = 0, Beacons = 0, Bodies = 0;
            for (TActorIterator<AHouseTutorialPuppet> It(World); It; ++It) { ++Puppets; }
            for (TActorIterator<AHouseTutorialBeacon> It(World); It; ++It) { ++Beacons; }
            for (TActorIterator<AHouseCharacter> It(World); It; ++It) { ++Bodies; }
            Test->TestTrue(FString::Printf(TEXT("%s: no dummies, beacons or bodies are left"), After), Puppets + Beacons + Bodies == 0);
            Test->TestEqual(FString::Printf(TEXT("%s: only the player is in the house"), After), State->PlayerArray.Num(), 1);
            Test->TestFalse(FString::Printf(TEXT("%s: this is the ordinary game mode"), After), World->GetAuthGameMode()->IsA<AHouseTutorialMode>());
            Test->TestFalse(FString::Printf(TEXT("%s: the HUD is an ordinary round's"), After), IsPractice());
            Test->TestEqual(FString::Printf(TEXT("%s: nobody is in the playpen"), After), AHouseCage::FindAny(World)->GetPrisonerCount(), 0);
        }

        bool Advance()
        {
            Waiting = NextWaiting;
            const AHouseCage* Cage = AHouseCage::FindAny(World);
            switch (Stage)
            {
            case 0:
                if (IsHome())
                {
                    World->GetGameInstance<UHouseGameInstance>()->PlayTutorial();
                    Next(TEXT("the tutorial opens on its first lesson"));
                }
                break;
            case 1:
                if (Lesson(EHouseTutorialStep::Scramble) && Kid && Player->GetHUD<AHouseHUD>()->GetGameplayWidget())
                {
                    Test->TestTrue(TEXT("The player starts as a kid"), Player->GetPlayerState<AHousePlayerState>()->HouseRole == EHouseRole::Hider);
                    Test->TestNotNull(TEXT("With the house's own camera boom"), Kid->FindComponentByClass<UHouseSpringArmComponent>());
                    Test->TestEqual(TEXT("The first card has three lines"), Director->GetTasks().Num(), 3);
                    Test->TestTrue(TEXT("The HUD knows this is practice"), IsPractice());
                    Test->TestTrue(TEXT("A waypoint shows the way"), Director->HasMarker());
                    Next(TEXT("the kid runs to the sofa on W"));
                }
                break;
            case 2:
                WalkTo(FVector(-700, 360, 0));
                if (IsTicked(0)) { Next(TEXT("Space climbs the sofa")); }
                break;
            case 3:
                // Up to the seat, and over the edge of it.
                WalkTo(FVector(-760, 520, 0), 10.0);
                if (Age() > 0.5) { Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::SpaceBar, FMath::Frac(Age()) < 0.5 ? IE_Pressed : IE_Released, 1.f)); }
                if (IsTicked(1)) { Next(TEXT("Ctrl sneaks behind the sofa")); }
                break;
            case 4:
                if (!bActed && Age() > 0.3)
                {
                    bActed = true;
                    Place(*Kid, FVector(-600, 690, 0));
                }
                if (bActed)
                {
                    Hold(EKeys::LeftControl);
                    WalkTo(FVector(-760, 690, 0));
                }
                if (IsTicked(2)) { Next(TEXT("Mom's first slipper hits a kid who stands still")); }
                break;
            case 5:
                if (Lesson(EHouseTutorialStep::Dodge) && Kid && Kid->Detention == EHouseDetention::Downed)
                {
                    Test->TestTrue(TEXT("Real players are never counted as caught here"), State->Round.Phase == EHousePhase::Hunt && !Player->GetPlayerState<AHousePlayerState>()->bCaught);
                    Next(TEXT("the kid is back up after a moment"));
                }
                break;
            case 6:
                if (Kid && Kid->IsFreeOnFoot() && !Director->GetHint().IsEmpty())
                {
                    Test->TestTrue(TEXT("Quickly"), Age() < 6.0);
                    Next(TEXT("C rolls through the next slipper"));
                }
                break;
            case 7:
                if (Director->IsSlipperComing())
                {
                    // A player needs a moment as well.
                    ReactAt = ReactAt > 0.0 ? ReactAt : FPlatformTime::Seconds() + 0.25;
                    if (FPlatformTime::Seconds() >= ReactAt) { Hold(EKeys::C); }
                }
                else
                {
                    ReactAt = 0.0;
                    LetGo();
                }
                if (IsTicked(0)) { Next(TEXT("the next lesson sends Mom away and the kid walks round the sofa to the couch")); }
                break;
            case 8:
                if (Lesson(EHouseTutorialStep::Hide))
                {
                    Test->TestNull(TEXT("Mom is gone"), MomDummy());
                    if (!bActed)
                    {
                        bActed = true;
                        Place(*Kid, FVector(-1230, 560, 0));
                    }
                    if (WalkTo(FVector(-1050, 290, 0), 60.0)) { Next(TEXT("E hops into the hiding spot")); }
                }
                break;
            case 9:
                PressOnce(EKeys::E);
                if (IsTicked(0) && Kid->IsHiding()) { Next(TEXT("looking round ticks the second line")); }
                break;
            case 10:
                if (Age() > 1.0) { Player->SetControlRotation(Player->GetControlRotation() + FRotator(0.0, 0.6, 0.0)); }
                if (IsTicked(1)) { Next(TEXT("the kid needs to sneeze and the lit key holds it in")); }
                break;
            case 11:
                if (Kid && Kid->SneezeKey != 0 && Age() > 0.5)
                {
                    constexpr int32 KeyCount = 3;
                    const FKey Lit[KeyCount] = {EKeys::F, EKeys::G, EKeys::H};
                    PressOnce(Lit[Kid->SneezeKey - 1]);
                }
                if (IsTicked(2)) { Next(TEXT("E hops back out")); }
                break;
            case 12:
                if (Age() > 0.3) { PressOnce(EKeys::E); }
                if (IsTicked(3)) { Next(TEXT("Q yeets a prop while Mom is outside")); }
                break;
            case 13:
                if (Lesson(EHouseTutorialStep::Pranks) && Kid)
                {
                    Test->TestTrue(TEXT("Yeeting is open"), State->Round.Phase == EHousePhase::Chaos);
                    if (!bActed) { Place(*Kid, FVector(-900, 330, 0)); }
                    if (Age() > 1.8) { PressOnce(EKeys::Q); }
                    if (IsTicked(0)) { Next(TEXT("Mom comes closer and X stinks her out")); }
                }
                break;
            case 14:
                if (const AHouseSeeker* Dummy = MomDummy(); Dummy && Kid)
                {
                    if (!bActed && FVector::Dist2D(Dummy->GetActorLocation(), Kid->GetActorLocation()) > 400.0 && Kid->GetActorLocation().Y < 600.0)
                    {
                        Test->TestTrue(TEXT("The kid was given Legos too"), Kid->bHasLegos);
                        Place(*Kid, FVector(-560, 690, 0));
                    }
                    if (FVector::Dist2D(Dummy->GetActorLocation(), Kid->GetActorLocation()) < 135.0) { PressOnce(EKeys::X); }
                }
                if (IsTicked(1)) { Next(TEXT("a kid cries in the playpen and E starts the lock")); }
                break;
            case 15:
                if (Lesson(EHouseTutorialStep::Jailbreak) && Kid)
                {
                    Test->TestEqual(TEXT("One kid is locked up"), Cage->GetPrisonerCount(), 1);
                    if (!bActed) { Place(*Kid, Cage->GetActorTransform().TransformPosition({250, 0, 0})); }
                    if (Age() > 2.2) { PressOnce(EKeys::E); }
                    if (IsTicked(0)) { Next(TEXT("1 2 3 repeats the tune and breaks the kid out")); }
                }
                break;
            case 16:
            {
                const FLullabyLockRepState& Lock = Cage->GetLockData();
                constexpr int32 KeyCount = 3;
                const FKey Notes[KeyCount] = {EKeys::One, EKeys::Two, EKeys::Three};
                LetGo();
                if (Lock.State == EPlaypenLockState::AwaitingInput && Lock.Sequence.IsValidIndex(Lock.CurrentStepIndex) && FPlatformTime::Seconds() > ReactAt)
                {
                    ReactAt = FPlatformTime::Seconds() + 0.3;
                    Hold(Notes[Lock.Sequence[Lock.CurrentStepIndex] - 1]);
                }
                if (IsTicked(1))
                {
                    Test->TestTrue(TEXT("The freed kid is faster for a moment"), Timmy() && Timmy()->HasJailbreakGrace());
                    Next(TEXT("the splash swaps the player into Mom"));
                }
                break;
            }
            case 17:
                if (Director && Director->GetSplash().IsOn() && !bActed)
                {
                    bActed = true;
                    Test->TestEqual(TEXT("The splash says so"), FString(Director->GetSplash().Title), FString(TEXT("NOW YOU'RE MOM!")));
                }
                if (Lesson(EHouseTutorialStep::Snipe) && Mom)
                {
                    Test->TestTrue(TEXT("After a splash"), bActed);
                    Test->TestTrue(TEXT("The player's role is Mom"), Player->GetPlayerState<AHousePlayerState>()->IsMom());
                    Test->TestEqual(TEXT("Only the runaway is left of the kids"), UHouseWorldRegistry::Get<AHouseHider>(World).Num(), 1);
                    Test->TestNull(TEXT("There is one Mom"), MomDummy());
                    RunawayAt = Timmy()->GetActorLocation();
                    Next(TEXT("the left mouse button bonks the runaway"));
                }
                break;
            case 18:
                if (AHouseHider* Target = Timmy(); Target && Mom && Age() > 0.6)
                {
                    bRan |= FVector::Dist2D(RunawayAt, Target->GetActorLocation()) > 60.0;
                    // Close enough that nobody has to lead the throw.
                    const FVector Aim = Target->GetActorLocation() + 0.12 * Target->GetVelocity() - Player->PlayerCameraManager->GetCameraLocation();
                    Player->SetControlRotation(Aim.Rotation());
                    if (!bActed && FVector::Dist2D(Mom->GetActorLocation(), Target->GetActorLocation()) > 330.0) { Place(*Mom, FVector(-355, -230, 0)); }
                    LetGo();
                    if (Mom->IsSlipperReady(State->GetServerWorldTimeSeconds()) && Age() > 1.2) { Hold(EKeys::LeftMouseButton); }
                }
                if (IsTicked(0))
                {
                    Test->TestTrue(TEXT("The runaway really ran"), bRan);
                    Next(TEXT("a hiding spot rattles and sneezes"));
                }
                break;
            case 19:
                if (Lesson(EHouseTutorialStep::Flush) && Timmy() && Timmy()->IsHiding() && Timmy()->HideSpot->HasActiveSneezeAlert(World->GetTimeSeconds()))
                {
                    Place(*Mom, FVector(FVector2D(Timmy()->HideSpot->GetExitLocation()), 0.0));
                    Next(TEXT("E pulls the kid out of it"));
                }
                break;
            case 20:
                if (const AHouseHider* Hidden = Timmy(); Hidden && Hidden->HideSpot) { Player->SetControlRotation((Hidden->GetActorLocation() - Mom->GetActorLocation()).Rotation()); }
                if (Age() > 0.5) { PressOnce(EKeys::E); }
                if (IsTicked(0)) { Next(TEXT("E scoops them up")); }
                break;
            case 21:
                if (Lesson(EHouseTutorialStep::Deposit) && Timmy() && Timmy()->Detention == EHouseDetention::Downed && !bActed)
                {
                    Place(*Mom, FVector(FVector2D(Timmy()->GetActorLocation()) + FVector2D(90, 0), 0.0));
                    PressOnce(EKeys::E);
                }
                if (Lesson(EHouseTutorialStep::Deposit) && IsTicked(0)) { Next(TEXT("E drops them in the playpen and finishes the tutorial")); }
                break;
            case 22:
                if (!bActed) { Place(*Mom, Cage->GetActorTransform().TransformPosition({265, 0, 0})); }
                if (Age() > 1.2) { PressOnce(EKeys::E); }
                if (Lesson(EHouseTutorialStep::Done))
                {
                    Test->TestEqual(TEXT("The kid sits in the playpen"), Cage->GetPrisonerCount(), 1);
                    Test->TestTrue(TEXT("Nothing ended a round"), State->Round.Phase == EHousePhase::Hunt && State->Round.MomWins == 0);
                    bool bSaved = false;
                    GConfig->GetBool(TEXT("/Script/MomsSlipper.SocialSettings"), TEXT("bTutorialCompleted"), bSaved, GGameUserSettingsIni);
                    Test->TestTrue(TEXT("The tutorial is remembered as completed"), bSaved);
                    Next(TEXT("R replays it from the top"));
                }
                break;
            case 23:
                PressOnce(EKeys::R);
                if (Lesson(EHouseTutorialStep::Scramble) && Kid)
                {
                    Test->TestEqual(TEXT("Nothing is left of the first run but this lesson's beacon"), Director->CountLeftovers(), 1);
                    Test->TestEqual(TEXT("The playpen is empty again"), Cage->GetPrisonerCount(), 0);
                    Seen = EHouseTutorialStep::Scramble;
                    Next(TEXT("Tab skips through every lesson"));
                }
                break;
            case 24:
                if (Director && Director->GetStep() != Seen)
                {
                    Test->TestEqual(TEXT("Tab moves on by one lesson"), static_cast<int32>(Director->GetStep()), static_cast<int32>(Seen) + 1);
                    Seen = Director->GetStep();
                    Test->TestTrue(FString::Printf(TEXT("%s: the player has the right body"), UHouseTutorialDirector::GetTitle(Seen)), UHouseTutorialDirector::IsMomStep(Seen) ? Mom != nullptr : Kid != nullptr);
                    Test->TestTrue(FString::Printf(TEXT("%s: never more than the two dummies and a beacon"), UHouseTutorialDirector::GetTitle(Seen)), Director->CountLeftovers() <= 7);
                    LetGo();
                    ReactAt = FPlatformTime::Seconds() + 0.6;
                }
                if (Lesson(EHouseTutorialStep::Done)) { Next(TEXT("Enter goes back to the home screen")); }
                else if (Director && !Director->GetSplash().IsOn() && FPlatformTime::Seconds() > ReactAt) { Hold(EKeys::Tab); }
                break;
            case 25:
                PressOnce(EKeys::Enter);
                if (IsHome())
                {
                    CheckHome(TEXT("After finishing"));
                    World->GetGameInstance<UHouseGameInstance>()->PlayTutorial();
                    Next(TEXT("Esc pauses in the middle of a lesson, with dummies about"));
                }
                break;
            case 26:
                if (Lesson(EHouseTutorialStep::Dodge) && MomDummy()) { PressOnce(EKeys::Escape); }
                else if (Lesson(EHouseTutorialStep::Scramble)) { Hold(EKeys::Tab); }
                if (const AHouseHUD* Hud = Player->GetHUD<AHouseHUD>(); bActed && Hud && Hud->IsPauseOpen())
                {
                    Test->TestTrue(TEXT("Esc really pauses House Boot Camp"), World->IsPaused());
                    Test->TestTrue(TEXT("and stops the kid where they stand"), Player->IsMoveInputIgnored() && Player->IsLookInputIgnored());
                    Test->TestTrue(TEXT("EXIT TUTORIAL is in the menu"), ClickLabelled(Hud->GetPauseWidget(), TEXT("EXIT TUTORIAL")));
                    Next(TEXT("EXIT TUTORIAL leaves in the middle of a lesson"));
                }
                break;
            case 27:
                if (IsHome())
                {
                    Test->TestFalse(TEXT("Nothing is left paused"), World->IsPaused());
                    CheckHome(TEXT("After leaving early"));
                    // What hosting does once Steam or the LAN service has made the session.
                    UGameplayStatics::OpenLevel(World, TEXT("/Game/House/L_House"), true, TEXT("listen"));
                    Next(TEXT("a lobby opens in the same session"));
                }
                break;
            case 28:
                if (World->GetNetMode() == NM_ListenServer && IsHome())
                {
                    CheckHome(TEXT("In the hosted lobby"));
                    AHouseGameMode* Mode = World->GetAuthGameMode<AHouseGameMode>();
                    Mode->GetGameState<AHouseGameState>()->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 1.f;
                    // The latest local player to arrive is the one who may start.
                    CastChecked<AHouseController>(UGameplayStatics::CreatePlayer(World))->LobbyStartRound();
                    Next(TEXT("and an ordinary round reaches its hunt"));
                }
                break;
            case 29:
                if (State->Round.Phase == EHousePhase::Hunt)
                {
                    Test->TestTrue(TEXT("With a clock, a Mom and a kid"), State->Round.PhaseEndServerTime > State->GetServerWorldTimeSeconds() && Mom && Timmy());
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        FAutomationTestBase* Test;
        const bool bPriorCompleted = FHouseSocialSettings::Get().bTutorialCompleted;
        UWorld* World = nullptr;
        AHouseController* Player = nullptr;
        AHouseGameState* State = nullptr;
        UHouseTutorialDirector* Director = nullptr;
        AHouseHider* Kid = nullptr;
        AHouseSeeker* Mom = nullptr;
        TArray<FKey> Held;
        FVector RunawayAt = FVector::ZeroVector;
        FString Waiting;
        FString NextWaiting = TEXT("the home screen is up");
        EHouseTutorialStep Seen = EHouseTutorialStep::Waiting;
        int32 Stage = 0;
        bool bActed = false;
        bool bRan = false;
        double ReactAt = 0.0;
        double StageStarted = FPlatformTime::Seconds();
    };

    /** The How to Play cards, open on the host and on both clients, with the lobby going on behind them. */
    class FDriveGuide final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        static SHouseLobbyWidget* Lobby(const UWorld* World)
        {
            const AHouseHUD* HUD = World->GetFirstPlayerController()->GetHUD<AHouseHUD>();
            return HUD ? HUD->GetLobbyWidget().Get() : nullptr;
        }

        bool EveryoneSees(const EHouseLobbyView View) const
        {
            return Everywhere([View](const UWorld* World) { return Lobby(World) && Lobby(World)->GetView() == View; });
        }

        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && EveryoneSees(EHouseLobbyView::Connected))
                {
                    RoundBefore = State->Round.RoundNumber;
                    Everywhere([](const UWorld* World)
                    {
                        Lobby(World)->OpenGuide(2);
                        return true;
                    });
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the cards stay open on every machine");
                if (FPlatformTime::Seconds() - StepStarted > 2.0)
                {
                    Test->TestTrue(TEXT("Host and clients read the cards"), EveryoneSees(EHouseLobbyView::Guide));
                    Test->TestTrue(TEXT("Nobody left, and nothing started"), State->PlayerArray.Num() == 3 && State->Round.Phase == EHousePhase::Lobby && State->Round.RoundNumber == RoundBefore);
                    Lobby(Clients[0])->Back();
                    Test->TestEqual(TEXT("A client goes back to the roster"), Lobby(Clients[0])->GetView(), EHouseLobbyView::Connected);
                    // The others are still reading when the round starts.
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 60.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the round starts over open cards");
                if (Everywhere([](const UWorld* World)
                    {
                        return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Chaos && Lobby(World) && !Lobby(World)->GetVisibility().IsVisible();
                    }))
                {
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        int32 RoundBefore = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseGuideLobbyTest, "MomsSlipper.Tutorial.GuideInLobby",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseGuideLobbyTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseTutorialTest::FDriveGuide>(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseTutorialFlowTest, "MomsSlipper.Tutorial.Flow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseTutorialFlowTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseTutorialTest::FDriveTutorial>(this), PIE_Standalone, 1);
    return true;
}

#endif
