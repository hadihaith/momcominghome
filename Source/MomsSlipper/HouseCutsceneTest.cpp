#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/PlayerCameraManager.h"
#include "HouseChaosEvents.h"
#include "HouseCutscene.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseMatchRules.h"
#include "HousePauseMenu.h"
#include "HousePlayTest.h"
#include "HousePlayerState.h"
#include "HouseTalker.h"
#include "HouseVictoryCutsceneDirector.h"
#include "HouseVictoryStage.h"
#include "Kismet/GameplayStatics.h"

namespace HouseCutsceneTest
{
    using namespace HousePlayTest;
    using HouseVictory::EShot;

    /**
     * Two rounds. The kids win the first in a power outage, with a menu open, a kid at the Lullaby Lock and a microphone
     * live, and the cutscene plays out. Mom and a tattletale win the second; somebody leaves in the middle of it and the host skips the rest.
     */
    class FDriveVictories final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    protected:
        virtual bool Advance() override
        {
            WatchShots();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    StartRound();
                }
                break;
            case 1:
                Waiting = TEXT("one kid is locked up and the other picks the lock");
                if (IsHunting())
                {
                    if (!bPressed)
                    {
                        bPressed = BonkAndCarry(Second);
                    }
                    else if (DropInPlaypen() && Kid(ClientOf(Second), Second)->Detention == EHouseDetention::Caged)
                    {
                        PlaceKid(First, AHouseCage::FindAny(Server)->GetActorTransform().TransformPosition({265, 0, 0}));
                        Test->TestTrue(TEXT("The lock opens"), AHouseCage::FindAny(Server)->StartPuzzle(*Kid(Server, First)));
                        Next();
                    }
                }
                break;
            case 2:
                Waiting = TEXT("the first hunt, in a power outage, with a menu open");
                if (IsHunting())
                {
                    if (!bPressed)
                    {
                        bPressed = Test->TestTrue(TEXT("The lights go out"), State->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                        HudOf(ClientOf(Second))->OpenPause();
                        Test->TestTrue(TEXT("A guest is in the menu"), HudOf(ClientOf(Second))->IsPauseOpen());
                    }
                    if (Everywhere([](UWorld* World) { return UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() > 0.5f; }))
                    {
                        Test->TestTrue(TEXT("The lock is still being picked"), AHouseCage::FindAny(Server)->IsRescuer(*Kid(Server, First)));
                        Mode->EndRound(EHouseEnding::TimeUp);
                        Test->TestTrue(TEXT("The impact is in slow motion"), UGameplayStatics::GetGlobalTimeDilation(Server) < 0.5f);
                        Test->TestEqual(TEXT("The banner says why"), State->Round.ClimaxBanner, FString(TEXT("FREEDOM!")));
                        Shots.Reset();
                        Next();
                    }
                }
                break;
            case 3:
                Waiting = TEXT("the kids' cutscene opens on every machine");
                if (Everywhere([this](UWorld* World) { return Stage(World) && Director(World)->IsPlaying() && UGameplayStatics::GetGlobalTimeDilation(World) == 1.f; }))
                {
                    CheckStage(TEXT("Kids win"), {First, Second}, {LocalId(Server)});
                    Test->TestTrue(TEXT("The lights are back for the show"), Everywhere([](UWorld* World) { return UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() == 0.f; }));
                    Test->TestTrue(TEXT("The lock is let go of"), Everywhere([](UWorld* World) { return AHouseCage::FindAny(World)->GetLockData().State == EPlaypenLockState::Idle; }));
                    Test->TestTrue(TEXT("The menu and the gameplay HUD are gone"), Everywhere([](UWorld* World)
                    {
                        return !HudOf(World)->IsPauseOpen() && !HudOf(World)->GetGameplayWidget()->GetView().bVisible && !HudOf(World)->AreResultsReady();
                    }));
                    // One vote out of three.
                    Press(*Player(First), EKeys::SpaceBar);
                    Next();
                }
                break;
            case 4:
                Waiting = TEXT("a guest's voice moves their double's head for everybody");
                if (AHouseCutsceneDouble* Talking = Double(ClientOf(Second), First); Talking && Talking->GetTalker())
                {
                    Talking->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
                    if (Talking->GetMouthLevel() > 0.5f)
                    {
                        Talking->GetTalker()->TestAmplitude.Reset();
                        Test->TestEqual(TEXT("One vote out of three is counted"), static_cast<int32>(State->Round.SkipVotes), 1);
                        Test->TestFalse(TEXT("and does not skip"), State->Round.bCutsceneSkipped);
                        Next();
                    }
                }
                break;
            case 5:
                Waiting = TEXT("the results slide in once the hero shot has settled");
                if (Everywhere([](UWorld* World) { return HudOf(World)->AreResultsReady(); }))
                {
                    Test->TestTrue(TEXT("All three shots played on every machine"), Everywhere([this](UWorld* World) { return Shots.FindRef(World).Num() == 3; }));
                    Test->TestTrue(TEXT("On the hero shot"), Everywhere([](UWorld* World) { return Stage(World)->GetShot() == EShot::Hero; }));
                    Test->TestTrue(TEXT("The lobby is still a full results screen away"), State->GetSecondsLeft() >= FMath::FloorToInt32(Mode->ResultsSeconds) - 3);
                    Player(First)->RequestEmote(EHouseEmote::VictoryDance);
                    Next();
                }
                break;
            case 6:
                Waiting = TEXT("the double acts out an emote on every machine");
                if (Everywhere([this](UWorld* World) { return Double(World, First) && Double(World, First)->IsEmoting(); }))
                {
                    Host->ResultsPlayAgain();
                    Next();
                }
                break;
            case 7:
                Waiting = TEXT("nothing is left of it in the next round");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase != EHousePhase::Results; }) && IsStruck())
                {
                    CheckStruck(TEXT("Play Again"));
                    Next();
                }
                break;
            case 8:
                Waiting = TEXT("the second hunt, with a second seeker");
                if (IsHunting())
                {
                    Mode->TurnIntoTattletale(*FindController(Second));
                    Next();
                }
                break;
            case 9:
                Waiting = TEXT("everybody knows about the tattletale");
                if (Everywhere([this](UWorld* World) { return FindState(World, Second) && FindState(World, Second)->bTattletale; }))
                {
                    Mode->EndRound(EHouseEnding::AllCaught);
                    Test->TestEqual(TEXT("Mom's banner"), State->Round.ClimaxBanner, FString(TEXT("ALL CAUGHT!")));
                    Next();
                }
                break;
            case 10:
                Waiting = TEXT("the seekers' cutscene opens on every machine");
                if (Everywhere([this](UWorld* World) { return Stage(World) && Director(World)->IsPlaying() && UGameplayStatics::GetGlobalTimeDilation(World) == 1.f; }))
                {
                    CheckStage(TEXT("Mom wins"), {First}, {LocalId(Server), Second});
                    Player(Second)->ConsoleCommand(TEXT("disconnect"));
                    Next();
                }
                break;
            case 11:
                Waiting = TEXT("a player leaves in the middle, and their double stays");
                if (State->PlayerArray.Num() == 2)
                {
                    const AHouseVictoryStage* Show = Stage(Server);
                    Test->TestTrue(TEXT("The show goes on with everybody in it"), Show && Show->GetKids().Num() == 1 && Show->GetSeekers().Num() == 2 && Director(Server)->IsPlaying());
                    Press(*Host, EKeys::SpaceBar);
                    SkippedAt = FPlatformTime::Seconds();
                    Next();
                }
                break;
            case 12:
                Waiting = TEXT("the host's Space takes everybody to the results");
                if (Everywhere([](UWorld* World) { return HudOf(World)->AreResultsReady() || !Stage(World); }) && HudOf(Server)->AreResultsReady() && HudOf(ClientOf(First))->AreResultsReady())
                {
                    Test->TestTrue(TEXT("At once"), FPlatformTime::Seconds() - SkippedAt < 1.0);
                    for (UWorld* World : {Server, ClientOf(First)})
                    {
                        Test->TestTrue(TEXT("on the settled hero shot"), Stage(World) && Stage(World)->GetShot() == EShot::Hero && Director(World)->GetTime() >= HouseVictory::Settle);
                        Test->TestEqual(TEXT("at normal speed"), UGameplayStatics::GetGlobalTimeDilation(World), 1.f);
                    }
                    // What a dropped connection does on its way home.
                    HudOf(ClientOf(First))->ResetForTitle();
                    Test->TestTrue(TEXT("Leaving the house strikes the set there and then"), IsStruck(ClientOf(First)));
                    Host->ReturnPartyToLobby();
                    Next();
                }
                break;
            case 13:
                Waiting = TEXT("back in the lobby with nothing left over");
                if (State->Round.Phase == EHousePhase::Lobby && IsStruck())
                {
                    CheckStruck(TEXT("Return to Lobby"));
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

    private:
        static UHouseVictoryCutsceneDirector* Director(const UWorld* World) { return UHouseVictoryCutsceneDirector::Get(World); }
        static AHouseVictoryStage* Stage(const UWorld* World) { return Director(World) ? Director(World)->GetStage() : nullptr; }
        static AHouseHUD* HudOf(const UWorld* World) { return World->GetFirstPlayerController()->GetHUD<AHouseHUD>(); }

        void Next()
        {
            ++Step;
            bPressed = false;
        }

        void StartRound()
        {
            State->SetIntro(EHouseIntro::Off);
            Mode->GlanceSeconds = 2.f;
            Mode->ChaosSeconds = 3.f;
            Mode->HuntSeconds = 120.f;
            State->GetChaos()->SetEventsEnabled(false);
            Host->LobbyStartRound();
            Next();
        }

        bool IsHunting() const
        {
            return State->Round.Phase == EHousePhase::Hunt && Mom && Everywhere([this](UWorld* World) { return Kid(World, First) && Kid(World, Second); });
        }

        static const AHousePlayerState* FindState(const UWorld* World, const int32 Id)
        {
            for (const APlayerState* Each : World->GetGameState()->PlayerArray)
            {
                if (Each && Each->GetPlayerId() == Id) { return Cast<AHousePlayerState>(Each); }
            }
            return nullptr;
        }

        APlayerController* FindController(const int32 Id) const { return FindState(Server, Id)->GetPlayerController(); }

        static AHouseCutsceneDouble* Double(const UWorld* World, const int32 Id)
        {
            const AHouseVictoryStage* Show = Stage(World);
            for (const TArray<TObjectPtr<AHouseCutsceneDouble>>* Side : {Show ? &Show->GetKids() : nullptr, Show ? &Show->GetSeekers() : nullptr})
            {
                for (int32 Index = 0; Side && Index < Side->Num(); ++Index)
                {
                    const APlayerState* Who = (*Side)[Index]->GetSpeakerState();
                    if (Who && Who->GetPlayerId() == Id) { return (*Side)[Index]; }
                }
            }
            return nullptr;
        }


        void WatchShots()
        {
            TArray<UWorld*> Worlds(Clients);
            Worlds.Add(Server);
            for (const UWorld* World : Worlds)
            {
                if (const AHouseVictoryStage* Show = Stage(World); Show && Show->GetShot() != EShot::None) { Shots.FindOrAdd(World).Add(Show->GetShot()); }
            }
        }

        void CheckStage(const TCHAR* Win, const TArray<int32>& KidIds, const TArray<int32>& SeekerIds) const
        {
            Test->TestTrue(FString::Printf(TEXT("%s: every machine has the whole cast in their own colours"), Win), Everywhere([&](UWorld* World)
            {
                const AHouseVictoryStage* Show = Stage(World);
                bool bRight = Show->GetKids().Num() == KidIds.Num() && Show->GetSeekers().Num() == SeekerIds.Num() && Show->GetSeekers()[0]->IsMom();
                for (const int32 Id : KidIds) { bRight &= Double(World, Id) && !Double(World, Id)->IsMom() && Double(World, Id)->GetColor() == FindState(World, Id)->ColorIndex; }
                for (const int32 Id : SeekerIds) { bRight &= Show->GetSeekers().Contains(Double(World, Id)); }
                return bRight;
            }));
            Test->TestTrue(FString::Printf(TEXT("%s: everybody is looking through the cutscene's camera"), Win), Everywhere([](UWorld* World)
            {
                return World->GetFirstPlayerController()->GetViewTarget() == Stage(World);
            }));
            Test->TestFalse(FString::Printf(TEXT("%s: no real body is left to walk into the shot"), Win), static_cast<bool>(TActorIterator<AHouseCharacter>(Server)));
        }

        static bool IsStruck(UWorld* World)
        {
            for (TActorIterator<AHouseCutsceneDouble> It(World); It; ++It) { return false; }
            for (TActorIterator<AHouseVictoryStage> It(World); It; ++It) { return false; }
            return !Stage(World) && !Director(World)->IsPlaying();
        }
        bool IsStruck() const { return Everywhere([](UWorld* World) { return IsStruck(World); }); }

        void CheckStruck(const TCHAR* After) const
        {
            Test->TestTrue(FString::Printf(TEXT("%s: speed, gate and view are back to normal everywhere"), After), Everywhere([](UWorld* World)
            {
                const AActor* View = World->GetFirstPlayerController()->GetViewTarget();
                return UGameplayStatics::GetGlobalTimeDilation(World) == 1.f && AHouseCage::FindAny(World)->IsGateShut() && !(View && View->IsA<AHouseVictoryStage>());
            }));
        }

        TMap<const UWorld*, TSet<EShot>> Shots;
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        double SkippedAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseCutsceneTest, "MomsSlipper.Cutscene.VictoryFlows",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseCutsceneTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Three shots, cut in order"), HouseVictory::GetShot(-0.1) == HouseVictory::EShot::None && HouseVictory::GetShot(0.0) == HouseVictory::EShot::First &&
        HouseVictory::GetShot(HouseVictory::CutTwo) == HouseVictory::EShot::Second && HouseVictory::GetShot(HouseVictory::Settle + 60.0) == HouseVictory::EShot::Hero);
    HousePlayTest::Play(MakeShared<HouseCutsceneTest::FDriveVictories>(this));
    return true;
}

#endif
