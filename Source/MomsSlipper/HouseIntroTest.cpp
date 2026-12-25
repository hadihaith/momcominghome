#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "HouseCutscene.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseIntroStage.h"
#include "HouseIntroWidget.h"
#include "HouseMatchRules.h"
#include "HousePlayTest.h"
#include "HouseTalker.h"
#include "HouseVoiceClips.h"
#include "HouseVoiceTestTools.h"

namespace HouseIntroTest
{
    using namespace HousePlayTest;
    using HouseIntro::EShot;

    /**
     * Three intros over 60 ms connections. The first plays out in Classic with Mom's own recording, the second has two
     * seekers in Cookie Heist and is voted away by the guests, the third is the short one, which its players walk out of, and
     * somebody walks into the fourth.
     */
    class FDriveIntros final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    protected:
        virtual bool Advance() override
        {
            Watch();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    AddLag();
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    HostId = LocalId(Server);
                    TArray<float> Speech = HouseVoiceTest::MakeSpeech(2.f, 48000, 0.5f, 0.2f, 0.2f);
                    Test->TestTrue(TEXT("Mom records her arrival"), UHouseVoiceClips::Get(Server)->KeepRecording(EHouseVoiceEvent::Mom_Arrives, Speech, 48000));
                    Next();
                }
                break;
            case 1:
                Waiting = TEXT("everybody has Mom's recording");
                if (Everywhere([this](UWorld* World) { return UHouseVoiceClips::Get(World)->Find(HostId, EHouseVoiceEvent::Mom_Arrives) != nullptr; }))
                {
                    Mode->ChaosSeconds = 5.f;
                    Mode->HuntSeconds = 170.f;
                    StartRound(EHouseIntro::On);
                }
                break;
            case 2:
                Waiting = TEXT("the intro opens on every machine");
                if (IsShowing())
                {
                    CheckCast(TEXT("Classic"), {First, Second}, {HostId});
                    CheckHeld(TEXT("Classic"));
                    Test->TestTrue(TEXT("The hide clock has not started"), State->Round.PhaseEndServerTime - State->Round.CutsceneStartedAt <= HouseIntro::End + 0.1);
                    Test->TestFalse(TEXT("Chaos is asleep"), State->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                    Test->TestTrue(TEXT("The set's front door stands in for the house's"), Everywhere([](UWorld* World) { return IsFrontDoorHidden(World); }));
                    Next();
                }
                break;
            case 3:
                Waiting = TEXT("a guest's voice moves their double's head for everybody");
                if (AHouseCutsceneDouble* Talking = Double(ClientOf(Second), First); Talking && Talking->GetTalker())
                {
                    Talking->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
                    if (Talking->GetMouthLevel() > 0.5f)
                    {
                        Talking->GetTalker()->TestAmplitude.Reset();
                        // Down from here on, through the cameras, until it counts. Press() is only a tap.
                        Player(First)->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Pressed, 1.f));
                        Next();
                    }
                }
                break;
            case 4:
                Waiting = TEXT("the banner names Mom on every machine");
                if (Everywhere([](UWorld* World) { return Stage(World) && Stage(World)->GetShot() == EShot::Reveal; }))
                {
                    CheckBanner(FindState(Server, HostId)->GetSafeName().ToUpper() + TEXT(" IS MOM!"), TEXT("Survive 3:00 & Crack the Playpen"));
                    CheckHeld(TEXT("Holding W"));
                    Next();
                }
                break;
            case 5:
                Waiting = TEXT("Mom bursts in with her own words");
                if (Everywhere([](UWorld* World)
                {
                    const UHouseVoiceComponent* Voice = Stage(World) && !Stage(World)->GetSeekers().IsEmpty() ? Stage(World)->GetSeekers()[0]->GetVoice() : nullptr;
                    return Voice && Voice->GetSpeaking() == EHouseVoiceEvent::Mom_Arrives && Voice->IsSpeakingClip();
                }))
                {
                    Next();
                }
                break;
            case 6:
                Waiting = TEXT("the kids are let go and run");
                if (Loose.Num() == 3 && HasMoved(First))
                {
                    Release(*Player(First), EKeys::W);
                    Test->TestTrue(TEXT("Five seconds after it began"), FMath::IsNearlyEqual(Loose[Server] - Began, HouseIntro::End, 0.4));
                    CheckLoose(TEXT("Played out"));
                    Test->TestTrue(TEXT("Every shot played on every machine"), Everywhere([this](UWorld* World) { return Shots.FindRef(World).Num() == 4; }));
                    Test->TestTrue(TEXT("The whole hide time is left"), State->GetSecondsLeft() >= 4);
                    Next();
                }
                break;
            case 7:
                Waiting = TEXT("the set is struck, but for Mom's own porch");
                if (IsStruck(ClientOf(First)) && IsStruck(ClientOf(Second)) && Director(Server)->GetTime() > HouseIntro::End)
                {
                    Test->TestTrue(TEXT("Mom waits on the porch"), State->Round.Phase == EHousePhase::Chaos && Director(Server)->IsOnPorch() && Host->GetViewTarget() == Stage(Server));
                    Test->TestTrue(TEXT("with no doubles of the kids"), Stage(Server) && Stage(Server)->GetKids().IsEmpty());
                    CheckOwnEyes(TEXT("Played out"));
                    Next();
                }
                break;
            case 8:
                Waiting = TEXT("the hunt begins with nothing left of the intro");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && IsStruck() && Host->GetViewTarget() == Mom)
                {
                    Test->TestTrue(TEXT("The house has its front door back"), Everywhere([](UWorld* World) { return !IsFrontDoorHidden(World); }));
                    Host->ReturnPartyToLobby();
                    Next();
                }
                break;
            case 9:
                Waiting = TEXT("back in the lobby for Cookie Heist");
                if (IsInLobby())
                {
                    Test->TestTrue(TEXT("Cookie Heist"), State->SetMatchMode(EHouseMatchMode::CookieHeist));
                    StartRound(EHouseIntro::On);
                    // No mode starts with two seekers, so the second is cast before the roster leaves the server.
                    for (FHousePlayerSummary& Row : State->Round.RosterSummary) { if (Row.PlayerId == Second) { Row.Role = EHouseRole::Seeker; } }
                }
                break;
            case 10:
                Waiting = TEXT("the intro opens with two seekers");
                if (IsShowing())
                {
                    CheckCast(TEXT("Cookie Heist"), {First}, {HostId, Second});
                    CheckHeld(TEXT("Cookie Heist"));
                    Press(*Player(First), EKeys::SpaceBar);
                    Next();
                }
                break;
            case 11:
                Waiting = TEXT("one vote is counted");
                if (State->Round.SkipVotes == 1 && Everywhere([](UWorld* World) { return Stage(World) && Stage(World)->GetShot() == EShot::Reveal; }))
                {
                    Test->TestFalse(TEXT("One of three does not skip"), State->Round.bCutsceneSkipped);
                    const FString Names[] = {FindState(Server, HostId)->GetSafeName().ToUpper(), FindState(Server, Second)->GetSafeName().ToUpper()};
                    const TSharedPtr<SHouseIntroWidget> Banner = HudOf(Server)->GetIntroWidget();
                    Banner->Refresh(0.05f);
                    Test->TestTrue(TEXT("The banner names both"), Banner->GetHeadline().Contains(Names[0]) && Banner->GetHeadline().Contains(Names[1]) && Banner->GetHeadline().EndsWith(TEXT(" ARE HOME!")));
                    Test->TestEqual(TEXT("and the job"), Banner->GetObjective(), FString(TEXT("Steal 5 Cookie Jars to Escape!")));
                    Press(*Player(Second), EKeys::SpaceBar);
                    Next();
                }
                break;
            case 12:
                Waiting = TEXT("two votes of three take everybody out of it");
                if (State->Round.bCutsceneSkipped && SkippedAt == 0.0)
                {
                    SkippedAt = FPlatformTime::Seconds();
                    CheckHeld(TEXT("Skipped, cameras gliding home"), false);
                }
                if (Loose.Num() == 3)
                {
                    Test->TestTrue(TEXT("Well before the end"), Loose[Server] - Began < HouseIntro::End - 0.5);
                    Test->TestTrue(TEXT("After the glide home"), FMath::IsNearlyEqual(Loose[Server] - SkippedAt, HouseIntro::End - HouseIntro::HandOff, 0.25));
                    CheckLoose(TEXT("Skipped"));
                    Next();
                }
                break;
            case 13:
                Waiting = TEXT("the skipped set is struck");
                if (IsStruck(ClientOf(First)) && IsStruck(ClientOf(Second)) && Director(Server)->GetTime() > HouseIntro::End)
                {
                    CheckOwnEyes(TEXT("Skipped"));
                    Test->TestTrue(TEXT("No banner stays"), Everywhere([](UWorld* World) { return !Director(World)->IsPlaying(); }));
                    Host->ReturnPartyToLobby();
                    Next();
                }
                break;
            case 14:
                Waiting = TEXT("a guest is Mom next");
                if (IsInLobby())
                {
                    if (!bPressed)
                    {
                        bPressed = true;
                        Host->LobbyAssignMom(First);
                    }
                    if (Everywhere([this](UWorld* World) { return FindState(World, First) && FindState(World, First)->HouseRole == EHouseRole::Seeker; })) { StartRound(EHouseIntro::Fast); }
                }
                break;
            case 15:
                Waiting = TEXT("the short intro opens at the door");
                if (IsShowing())
                {
                    CheckCast(TEXT("Fast"), {HostId, Second}, {First});
                    Test->TestTrue(TEXT("Nobody sees the party"), Everywhere([this](UWorld* World) { return !Shots.FindRef(World).Contains(EShot::Party); }));
                    Test->TestTrue(TEXT("Shorter by the party"), FMath::IsNearlyEqual(State->Round.PhaseEndServerTime - State->Round.CutsceneStartedAt, HouseIntro::End, 0.1));
                    Player(Second)->ConsoleCommand(TEXT("disconnect"));
                    Next();
                }
                break;
            case 16:
                Waiting = TEXT("a kid leaves in the middle");
                if (State->PlayerArray.Num() == 2)
                {
                    Test->TestTrue(TEXT("The show goes on with everybody in it"), State->Round.Phase == EHousePhase::IntroCutscene && Stage(Server) &&
                        Stage(Server)->GetKids().Num() == 2 && Stage(Server)->GetSeekers().Num() == 1);
                    HudOf(ClientOf(First))->ResetForTitle();
                    Test->TestTrue(TEXT("Going home strikes the set there and then"), IsStruck(ClientOf(First)) && !IsFrontDoorHidden(ClientOf(First)));
                    Player(First)->ConsoleCommand(TEXT("disconnect"));
                    Next();
                }
                break;
            case 17:
                Waiting = TEXT("Mom leaves too, and the host is back in a clean lobby");
                if (State->Round.Phase == EHousePhase::Lobby && IsStruck(Server))
                {
                    Test->TestTrue(TEXT("The house has its front door back"), !IsFrontDoorHidden(Server));
                    Test->TestFalse(TEXT("No body stays behind"), static_cast<bool>(TActorIterator<AHouseCharacter>(Server)));
                    Test->TestEqual(TEXT("No votes stay behind"), static_cast<int32>(State->Round.SkipVotes), 0);
                    GEditor->RequestLateJoin();
                    Next();
                }
                break;
            case 18:
                Waiting = TEXT("a new guest arrives in the lobby");
                if (Clients.Num() == 1 && State->PlayerArray.Num() == 2 && LocalId(Clients[0]) != INDEX_NONE && FindState(Clients[0], LocalId(Clients[0])))
                {
                    First = LocalId(Clients[0]);
                    StartRound(EHouseIntro::On);
                    GEditor->RequestLateJoin();
                }
                break;
            case 19:
                Waiting = TEXT("somebody else walks in on the intro");
                if (State->PlayerArray.Num() == 3)
                {
                    const AHousePlayerState* Late = Cast<AHousePlayerState>(State->PlayerArray.Last());
                    Test->TestTrue(TEXT("In the middle of it"), State->Round.Phase == EHousePhase::IntroCutscene);
                    Second = Late->GetPlayerId();
                    Test->TestTrue(TEXT("They have a body, and it is held like the others"), Kid(Server, Second) && Kid(Server, Second)->GetCharacterMovement()->MovementMode == MOVE_None);
                    Next();
                }
                break;
            case 20:
                Waiting = TEXT("they are let go with the rest");
                if (State->Round.Phase == EHousePhase::Chaos && ClientOf(Second) && IsStruck(ClientOf(First)) && IsStruck(ClientOf(Second)) &&
                    IsLoose(Kid(Server, First)) && IsLoose(Kid(Server, Second)) && IsLoose(Kid(ClientOf(Second), Second)))
                {
                    CheckOwnEyes(TEXT("Walked in on"));
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

    private:
        static UHouseIntroCutsceneDirector* Director(const UWorld* World) { return UHouseIntroCutsceneDirector::Get(World); }
        static AHouseIntroStage* Stage(const UWorld* World) { return Director(World) ? Director(World)->GetStage() : nullptr; }
        static AHouseHUD* HudOf(const UWorld* World) { return World->GetFirstPlayerController()->GetHUD<AHouseHUD>(); }
        static bool IsLoose(const AHouseHider* Body) { return Body && Body->GetCharacterMovement()->MovementMode != MOVE_None && !Body->IsHidden(); }

        void Next()
        {
            ++Step;
            bPressed = false;
        }

        void StartRound(const EHouseIntro Intro)
        {
            Shots.Reset();
            Loose.Reset();
            Stood.Reset();
            SkippedAt = 0.0;
            State->GetChaos()->SetEventsEnabled(false);
            Test->TestTrue(TEXT("The host sets the intro"), State->SetIntro(Intro));
            Host->LobbyStartRound();
            Test->TestTrue(TEXT("The round opens with its intro"), State->Round.Phase == EHousePhase::IntroCutscene);
            Test->TestEqual(TEXT("Held until every guest has set the stage"), State->Round.bStageHeld, !Clients.IsEmpty());
            Next();
        }

        static const AHousePlayerState* FindState(const UWorld* World, const int32 Id)
        {
            for (const APlayerState* Each : World->GetGameState()->PlayerArray)
            {
                if (Each && Each->GetPlayerId() == Id) { return Cast<AHousePlayerState>(Each); }
            }
            return nullptr;
        }

        static AHouseCutsceneDouble* Double(const UWorld* World, const int32 Id)
        {
            const AHouseIntroStage* Show = Stage(World);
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

        static bool IsFrontDoorHidden(const UWorld* World)
        {
            for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
            {
                const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
                if (Mesh && Mesh->GetFName() == TEXT("SM_FrontDoor")) { return It->IsHidden(); }
            }
            return false;
        }

        /** The shots each machine has shown, and when its kids were first free to move. */
        void Watch()
        {
            if (State->Round.bStageHeld) { Began = FPlatformTime::Seconds(); }
            TArray<UWorld*> Worlds(Clients);
            Worlds.Add(Server);
            for (const UWorld* World : Worlds)
            {
                if (const AHouseIntroStage* Show = Stage(World); Show && Director(World)->IsPlaying() && Show->GetShot() != EShot::None) { Shots.FindOrAdd(World).Add(Show->GetShot()); }
                const int32 Id = World == Server ? First : LocalId(World);
                const AHouseHider* Body = Id == INDEX_NONE ? nullptr : Kid(World, Id);
                if (Body && Body->GetCharacterMovement()->MovementMode == MOVE_None) { Stood.FindOrAdd(World, Body->GetActorLocation()); }
                if (Stood.Contains(World) && !Loose.Contains(World) && IsLoose(Body)) { Loose.Add(World, FPlatformTime::Seconds()); }
            }
        }

        bool IsShowing() const
        {
            return !State->Round.bStageHeld && Everywhere([](UWorld* World) { return Stage(World) && Director(World)->IsPlaying() && World->GetFirstPlayerController()->GetViewTarget() == Stage(World); }) &&
                Everywhere([this](UWorld* World) { return World == Server || FindState(World, LocalId(World))->HouseRole == EHouseRole::Seeker || Kid(World, LocalId(World)); });
        }

        bool IsInLobby() const
        {
            return IsStruck() && Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Lobby; });
        }

        bool HasMoved(const int32 Id) const
        {
            const FVector* From = Stood.Find(Server);
            const AHouseHider* Body = Kid(Server, Id);
            return From && Body && FVector::Dist2D(*From, Body->GetActorLocation()) > 30.0;
        }

        void CheckCast(const TCHAR* What, const TArray<int32>& KidIds, const TArray<int32>& SeekerIds) const
        {
            Test->TestTrue(FString::Printf(TEXT("%s: every machine has the whole cast in their own colours"), What), Everywhere([&](UWorld* World)
            {
                const AHouseIntroStage* Show = Stage(World);
                bool bRight = Show->GetKids().Num() == KidIds.Num() && Show->GetSeekers().Num() == SeekerIds.Num();
                for (const int32 Id : KidIds) { bRight &= Double(World, Id) && !Double(World, Id)->IsMom() && Double(World, Id)->GetColor() == FindState(World, Id)->ColorIndex; }
                for (const int32 Id : SeekerIds) { bRight &= Double(World, Id) && Show->GetSeekers().Contains(Double(World, Id)); }
                return bRight;
            }));
            Test->TestTrue(FString::Printf(TEXT("%s: no HUD over it"), What), Everywhere([](UWorld* World) { return !HudOf(World)->GetGameplayWidget()->GetView().bVisible; }));
        }

        /** Real bodies stand where they spawned, out of sight unless the cameras are already on their way to them. */
        void CheckHeld(const TCHAR* What, const bool bUnseen = true) const
        {
            Test->TestTrue(FString::Printf(TEXT("%s: nobody can move yet"), What), Everywhere([this, bUnseen](UWorld* World)
            {
                bool bHeld = true;
                for (TActorIterator<AHouseHider> It(World); It; ++It)
                {
                    bHeld &= It->GetCharacterMovement()->MovementMode == MOVE_None && (!bUnseen || It->IsHidden());
                }
                return bHeld;
            }));
            Test->TestTrue(FString::Printf(TEXT("%s: and nobody has"), What), State->Round.Phase == EHousePhase::IntroCutscene && !HasMoved(First));
        }

        void CheckBanner(const FString& Headline, const TCHAR* Objective) const
        {
            Test->TestTrue(TEXT("The banner and the job are right everywhere"), Everywhere([&](UWorld* World)
            {
                const TSharedPtr<SHouseIntroWidget> Banner = HudOf(World)->GetIntroWidget();
                Banner->Refresh(0.05f);
                return Banner->GetHeadline() == Headline && Banner->GetObjective() == Objective;
            }));
        }

        void CheckLoose(const TCHAR* What) const
        {
            double Earliest = MAX_dbl, Latest = 0.0;
            for (const TPair<const UWorld*, double>& Each : Loose)
            {
                Earliest = FMath::Min(Earliest, Each.Value);
                Latest = FMath::Max(Latest, Each.Value);
            }
            UE_LOG(LogTemp, Display, TEXT("Intro, %s: kids let go %.2f s after the start, all machines within %.0f ms"), What, Loose.FindRef(Server) - Began, (Latest - Earliest) * 1000.0);
            Test->TestTrue(FString::Printf(TEXT("%s: every machine lets go on the same beat"), What), Latest - Earliest < 0.3);
        }

        void CheckOwnEyes(const TCHAR* What) const
        {
            Test->TestTrue(FString::Printf(TEXT("%s: the kids look through their own eyes"), What), Player(First)->GetViewTarget() == Player(First)->GetPawn() &&
                Player(Second)->GetViewTarget() == Player(Second)->GetPawn());
        }

        /** No stage, double, light or prop of it is left. */
        static bool IsStruck(UWorld* World)
        {
            for (TActorIterator<AHouseCutsceneDouble> It(World); It; ++It) { return false; }
            for (TActorIterator<AHouseCutsceneStage> It(World); It; ++It) { return false; }
            return !Stage(World) && !Director(World)->IsPlaying();
        }
        bool IsStruck() const { return Everywhere([](UWorld* World) { return IsStruck(World); }); }

        TMap<const UWorld*, TSet<EShot>> Shots;
        TMap<const UWorld*, double> Loose;
        TMap<const UWorld*, FVector> Stood;
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        int32 HostId = INDEX_NONE;
        double Began = 0.0;
        double SkippedAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseIntroTest, "MomsSlipper.Cutscene.PreRoundIntro",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseIntroTest::RunTest(const FString& Parameters)
{
    using namespace HouseIntro;
    TestTrue(TEXT("Four shots, cut in order"), GetShot(0.0) == EShot::Party && GetShot(CutDoor) == EShot::Door && GetShot(CutReveal) == EShot::Reveal && GetShot(CutScatter) == EShot::Scatter);
    TestTrue(TEXT("Half the players skip it"), GetVotesNeeded(1) == 1 && GetVotesNeeded(2) == 1 && GetVotesNeeded(3) == 2 && GetVotesNeeded(8) == 4);
    HousePlayTest::Play(MakeShared<HouseIntroTest::FDriveIntros>(this));
    return true;
}

#endif
