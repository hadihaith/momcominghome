#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BoxComponent.h"
#include "HouseControlsHudWidget.h"
#include "HouseHUD.h"
#include "HouseKidColors.h"
#include "HousePlayTest.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "HouseTalker.h"
#include "HouseTattletale.h"
#include "HouseTeamIndicators.h"
#include "HouseTestWorld.h"
#include "Misc/ScopeExit.h"

namespace HouseTeamTest
{
    using namespace HousePlayTest;

    const AHousePlayerState* FindPlayer(const UWorld* World, const int32 PlayerId)
    {
        for (const APlayerState* Each : World->GetGameState()->PlayerArray)
        {
            if (Each && Each->GetPlayerId() == PlayerId) { return Cast<AHousePlayerState>(Each); }
        }
        return nullptr;
    }

    const AHouseHUD* HudOf(const UWorld* World) { return World->GetFirstPlayerController()->GetHUD<AHouseHUD>(); }

    const SHouseTeamIndicators* TeamOf(const UWorld* World)
    {
        const AHouseHUD* Hud = World ? HudOf(World) : nullptr;
        return Hud && Hud->GetGameplayWidget() ? &Hud->GetGameplayWidget()->GetTeam() : nullptr;
    }

    /**
     * A listen server and two guests on a slow line. In the first round Mom is the host and a kid becomes a tattletale; in
     * the second she is a guest and the host is a kid. On every frame, nobody's screen may mark anybody on the other side.
     */
    class FDriveTeam final : public FRoundDriver
    {
    public:
        explicit FDriveTeam(FAutomationTestBase* InTest) : FRoundDriver(InTest), Prior(FHouseSocialSettings::Get())
        {
            FHouseSocialSettings::Get().TeamIndicators = EHouseTeamIndicators::Full;
        }

        virtual ~FDriveTeam() override
        {
            FHouseSocialSettings::Get() = Prior;
            Prior.Save();
        }

    private:
        virtual bool Advance() override
        {
            Watch();
            const int32 Before = Step;
            const bool bDone = Step < 10 ? PlayWithMomHosting() : PlayWithGuestMom();
            if (Step != Before) { bPressed = false; }
            return bDone;
        }

        /** The rule itself, on every machine and every frame. Nothing is painted here, so the screens are moved on by hand. */
        void Watch()
        {
            const double Now = FPlatformTime::Seconds();
            const float DeltaSeconds = WatchedAt > 0.0 ? static_cast<float>(Now - WatchedAt) : 0.f;
            WatchedAt = Now;
            for (const ENetMode Kind : {NM_ListenServer, NM_Client})
            {
                for (const UWorld* World : FindWorlds(Kind))
                {
                    const APlayerController* Local = World->GetFirstPlayerController();
                    const SHouseTeamIndicators* Team = Local && World->GetGameState() ? TeamOf(World) : nullptr;
                    if (Team)
                    {
                        HudOf(World)->GetGameplayWidget()->Refresh(DeltaSeconds);
                        HudOf(World)->GetControlsWidget()->Refresh(DeltaSeconds);
                    }
                    const AHousePlayerState* Me = Team ? Local->GetPlayerState<AHousePlayerState>() : nullptr;
                    if (!Me || Team->Num() == 0)
                    {
                        continue;
                    }
                    const EHousePhase Phase = World->GetGameState<AHouseGameState>()->Round.Phase;
                    const bool bMomSide = Me->HouseRole == EHouseRole::Seeker || Cast<AHouseSeeker>(Local->GetPawn());
                    bool bWrong = Phase != EHousePhase::Chaos && Phase != EHousePhase::Hunt;
                    for (const APlayerState* Each : World->GetGameState()->PlayerArray)
                    {
                        if (const AHousePlayerState* Member = Cast<AHousePlayerState>(Each); Member && Team->Find(Member->GetPlayerId()))
                        {
                            const bool bKid = Member->HouseRole == EHouseRole::Hider || Cast<AHouseHider>(Member->GetPawn());
                            const bool bSeeker = Member->HouseRole == EHouseRole::Seeker || Cast<AHouseSeeker>(Member->GetPawn());
                            bWrong |= Member == Me || (bMomSide ? bKid : bSeeker);
                        }
                    }
                    ++Watched;
                    Wrong += bWrong ? 1 : 0;
                }
            }
        }

        const SHouseTeamIndicators::FTag* Mark(const int32 Viewer, const int32 Target) const
        {
            const SHouseTeamIndicators* Team = TeamOf(Viewer == HostId ? Server : ClientOf(Viewer));
            return Team ? Team->Find(Target) : nullptr;
        }
        bool Marks(const int32 Viewer, const int32 Count) const
        {
            const SHouseTeamIndicators* Team = TeamOf(Viewer == HostId ? Server : ClientOf(Viewer));
            return Team && Team->Num() == Count;
        }
        const SHouseControlsHudWidget& Keys(const int32 Id) const { return *HudOf(Id == HostId ? Server : ClientOf(Id))->GetControlsWidget(); }
        double StepSeconds() const { return FPlatformTime::Seconds() - StepStarted; }

        void StartRound()
        {
            Mode->GlanceSeconds = 0.5f;
            Mode->ChaosSeconds = 9.f;
            Mode->HuntSeconds = 170.f;
            State->GetChaos()->SetEventsEnabled(false);
            Host->LobbyStartRound();
        }

        bool PlayWithMomHosting()
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    HostId = LocalId(Server);
                    AddLag();
                    while (State->MatchMode != EHouseMatchMode::Tattletale) { Host->LobbyChangeMatchMode(1); }
                    State->SetIntro(EHouseIntro::On);
                    StartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the kids see each other once the intro is over, and their keys");
                if (State->Round.Phase == EHousePhase::Chaos && Mark(First, Second) && Mark(Second, First))
                {
                    if (!bPressed)
                    {
                        bPressed = true;
                        ShownAt = FPlatformTime::Seconds();
                        Test->TestTrue(TEXT("One friend each"), Marks(First, 1) && Marks(Second, 1));
                        Test->TestTrue(TEXT("In the friend's colour"), Mark(First, Second)->Color == HouseHud::PlayerColor(false, FindPlayer(ClientOf(First), Second)->ColorIndex));
                    }
                    if (FPlatformTime::Seconds() - ShownAt > 7.2)
                    {
                        Test->TestTrue(TEXT("The strip of keys is there to stay"), Keys(First).IsStripShowing() && Keys(First).CountKeys() >= 7);
                        ++Step;
                    }
                }
                break;
            case 2:
                Waiting = TEXT("Mom walks in");
                if (State->Round.Phase == EHousePhase::Hunt && Mom)
                {
                    // One floor above the other, and well out of sight.
                    PlaceKid(First, FVector(900, -750, 0));
                    PlaceKid(Second, FVector(-1400, 1400, 0));
                    Place(*Mom, FVector(700, -750, 0));
                    Host->SetControlRotation(FRotator::ZeroRotator);
                    Player(First)->SetControlRotation(FRotator(0, -45, 0));
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("far away and behind walls a friend is only an arrow");
                if (const SHouseTeamIndicators::FTag* Far = Mark(First, Second); Far && StepSeconds() > 0.8 && Far->Distance > SHouseTeamIndicators::NearDistance)
                {
                    Test->TestTrue(TEXT("No name through walls"), !Far->bInSight && Far->Open == 0.f);
                    Test->TestTrue(TEXT("Mom has a kid right in front of her, and nothing on her screen"), Marks(HostId, 0));
                    PlaceKid(Second, FVector(900, -500, 0));
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("up close the arrow opens into a name, and a voice shows on it");
                if (const SHouseTeamIndicators::FTag* Near = Mark(First, Second); Near && Near->Open == 1.f)
                {
                    if (!bPressed)
                    {
                        bPressed = true;
                        Test->TestTrue(TEXT("In plain sight"), Near->bInSight && Near->Distance < SHouseTeamIndicators::NearDistance && !Near->Name.IsEmpty());
                        Kid(ClientOf(First), Second)->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
                        Kid(Server, Second)->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
                    }
                    if (Near->Voice == 1.f)
                    {
                        Test->TestTrue(TEXT("Mom hears them, and sees nothing"), Marks(HostId, 0));
                        Kid(ClientOf(First), Second)->GetTalker()->TestAmplitude.Reset();
                        Kid(Server, Second)->GetTalker()->TestAmplitude.Reset();
                        FHouseSocialSettings::Get().TeamIndicators = EHouseTeamIndicators::Minimal;
                        ++Step;
                    }
                }
                break;
            case 5:
                Waiting = TEXT("Minimal closes the name, and Off takes the arrow too");
                if (!bPressed)
                {
                    if (Mark(First, Second) && Mark(First, Second)->Open == 0.f)
                    {
                        bPressed = true;
                        FHouseSocialSettings::Get().TeamIndicators = EHouseTeamIndicators::Off;
                    }
                }
                else if (Marks(First, 0) && Marks(Second, 0))
                {
                    FHouseSocialSettings::Get().TeamIndicators = EHouseTeamIndicators::Full;
                    const_cast<AHouseHUD*>(HudOf(ClientOf(First)))->OpenPause();
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("the pause menu covers them for its own player only");
                if (!bPressed)
                {
                    if (Marks(First, 0) && Marks(Second, 1))
                    {
                        bPressed = true;
                        const_cast<AHouseHUD*>(HudOf(ClientOf(First)))->ClosePause();
                    }
                }
                else if (Marks(First, 1))
                {
                    if (!BonkAndCarry(First)) { return true; }
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("a carried kid calls for help, then calls from the playpen");
                if (const SHouseTeamIndicators::FTag* Taken = Mark(Second, First))
                {
                    if (!bPressed)
                    {
                        if (Taken->Status == EHouseKidStatus::Carried)
                        {
                            bPressed = Test->TestTrue(TEXT("Mom carries a kid, and nothing marks them"), Marks(HostId, 0));
                        }
                        break;
                    }
                    DropInPlaypen();
                    if (Taken->Status == EHouseKidStatus::Caged)
                    {
                        Test->TestTrue(TEXT("Nor in the playpen"), Marks(HostId, 0));
                        ++Step;
                    }
                }
                break;
            case 8:
                Waiting = TEXT("the caught kid changes sides, and so does their screen");
                if (const AHousePlayerState* Told = FindPlayer(ClientOf(First), First); Told->HouseRole == EHouseRole::Seeker && Mark(First, HostId) &&
                    FindPlayer(ClientOf(Second), First)->HouseRole == EHouseRole::Seeker && Mark(HostId, First))
                {
                    Test->TestTrue(TEXT("Mom and her tattletale see each other and nobody else"), Marks(HostId, 1) && Marks(First, 1));
                    Test->TestTrue(TEXT("The last kid has nobody left"), Marks(Second, 0));
                    Mode->EndRound(EHouseEnding::AllCaught);
                    ++Step;
                }
                break;
            default:
                Waiting = TEXT("the victory screen is clean, and everybody goes home");
                if (State->Round.Phase == EHousePhase::Results && !bPressed && Everywhere([](UWorld* World)
                {
                    return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Results && TeamOf(World)->Num() == 0;
                }))
                {
                    bPressed = true;
                    Host->ReturnPartyToLobby();
                }
                if (bPressed && Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Lobby; }))
                {
                    Mode->RequestSetMom(Host, First);
                    State->SetIntro(EHouseIntro::Off);
                    while (State->MatchMode != EHouseMatchMode::ToyPropHunt) { Host->LobbyChangeMatchMode(1); }
                    StartRound();
                    Mode->ChaosSeconds = 3.f;
                    ++Step;
                }
                break;
            }
            return false;
        }

        bool PlayWithGuestMom()
        {
            AHouseSeeker* Guest = Cast<AHouseSeeker>(Player(First)->GetPawn());
            AHouseHider* Mine = Cast<AHouseHider>(Host->GetPawn());
            switch (Step)
            {
            case 10:
                Waiting = TEXT("a hunt with Mom on a guest's machine");
                if (State->Round.Phase == EHousePhase::Hunt && Guest && Mine && Kid(ClientOf(Second), Second) && Mark(HostId, Second) && Mark(Second, HostId))
                {
                    Place(*Mine, FVector(900, -750, 0));
                    PlaceKid(Second, FVector(900, -500, 0));
                    for (TActorIterator<AHouseSeeker> It(Server); It; ++It) { Place(**It, FVector(600, -650, 0)); }
                    Place(*Guest, FVector(600, -650, 0));
                    Player(First)->SetControlRotation(FRotator::ZeroRotator);
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("the host and the other guest see each other's names");
                if (Mark(HostId, Second) && Mark(HostId, Second)->Open == 1.f && Mark(Second, HostId) && Mark(Second, HostId)->Open == 1.f)
                {
                    Test->TestTrue(TEXT("A guest Mom sees neither kid"), Marks(First, 0));
                    Test->TestTrue(TEXT("The strip of keys is there in the second round too"), Keys(HostId).IsStripShowing() && Keys(Second).IsStripShowing());
                    Mode->Catch(Kid(Server, Second));
                    ++Step;
                }
                break;
            case 12:
                Waiting = TEXT("a kid on the floor in front of a guest Mom");
                if (Kid(ClientOf(First), Second) && Kid(ClientOf(First), Second)->Detention == EHouseDetention::Downed && StepSeconds() > 1.0)
                {
                    Test->TestTrue(TEXT("Still nothing on her screen"), Marks(First, 0));
                    Test->TestTrue(FString::Printf(TEXT("Nobody ever saw the other side (%d of %d frames)"), Wrong, Watched), Wrong == 0 && Watched > 500);
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        FHouseSocialSettings Prior;
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        int32 HostId = INDEX_NONE;
        int32 Watched = 0;
        int32 Wrong = 0;
        double ShownAt = 0.0;
        double WatchedAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseTeamTooltipTest, "MomsSlipper.HUD.TeamTooltipVisibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseTeamTooltipTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient team test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    const FHouseSocialSettings Prior = FHouseSocialSettings::Get();
    ON_SCOPE_EXIT
    {
        FHouseSocialSettings::Get() = Prior;
        HouseTestWorld::Destroy(*World);
    };
    FHouseSocialSettings& Social = FHouseSocialSettings::Get();
    Social.TeamIndicators = EHouseTeamIndicators::Full;
    Social.bStreamerMode = false;
    AActor* Wall = World->SpawnActor<AActor>();
    UBoxComponent* Bricks = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Bricks);
    Bricks->InitBoxExtent({10, 400, 400});
    Bricks->SetCollisionProfileName(TEXT("BlockAll"));
    Bricks->RegisterComponent();
    Wall->SetActorLocation({0, 5000, 0});
    World->InitializeActorsForPlay(FURL());
    World->SetBegunPlay(true);
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    State->GameModeClass = AHouseGameMode::StaticClass();
    World->SetGameState(State);
    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    if (!TestTrue(TEXT("The characters load"), BabyClass && MomClass))
    {
        return false;
    }
    auto AddPlayer = [&](const int32 Id, const TCHAR* Name, const EHouseRole Role, const FVector& Where)
    {
        AHousePlayerState* Player = World->SpawnActor<AHousePlayerState>();
        Player->SetPlayerId(Id);
        Player->SetPlayerName(Name);
        Player->HouseRole = Role;
        Player->AssignColor();
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AHouseCharacter* Body = World->SpawnActor<AHouseCharacter>(Role == EHouseRole::Hider ? BabyClass : MomClass, Where, FRotator::ZeroRotator, Params);
        Body->SetPlayerState(Player);
        return Player;
    };
    AHousePlayerState* KidA = AddPlayer(1, TEXT("Ada"), EHouseRole::Hider, {0, 0, 60});
    AHousePlayerState* KidB = AddPlayer(2, TEXT("Bartholomew the Third"), EHouseRole::Hider, {600, 0, 60});
    AHousePlayerState* Mom = AddPlayer(3, TEXT("Grown Up"), EHouseRole::Seeker, {600, 300, 100});
    AHousePlayerState* Dad = AddPlayer(4, TEXT("The Other One"), EHouseRole::Seeker, {600, -300, 100});

    // The rule, in every mode, with two seekers.
    for (const EHouseMatchMode Each : {EHouseMatchMode::Classic, EHouseMatchMode::CookieHeist, EHouseMatchMode::Tattletale, EHouseMatchMode::ToyPropHunt, EHouseMatchMode::MidnightSnack})
    {
        State->MatchMode = Each;
        for (const AHousePlayerState* Kid : {KidA, KidB})
        {
            for (const AHousePlayerState* Seeker : {Mom, Dad})
            {
                TestFalse(TEXT("Mom never sees a kid"), ShouldShowTeammateTooltip(Seeker, Kid));
                TestFalse(TEXT("A kid never sees Mom"), ShouldShowTeammateTooltip(Kid, Seeker));
                TestFalse(TEXT("Nobody sees themselves"), ShouldShowTeammateTooltip(Seeker, Seeker) || ShouldShowTeammateTooltip(Kid, Kid));
            }
        }
        TestTrue(TEXT("Kids see each other"), ShouldShowTeammateTooltip(KidA, KidB) && ShouldShowTeammateTooltip(KidB, KidA));
        TestTrue(TEXT("Seekers see each other"), ShouldShowTeammateTooltip(Mom, Dad) && ShouldShowTeammateTooltip(Dad, Mom));
        for (const bool bCaught : {false, true})
        {
            KidB->bCaught = bCaught;
            TestFalse(TEXT("Caught or not"), ShouldShowTeammateTooltip(Mom, KidB));
        }
        KidB->bCaught = false;
    }
    TestFalse(TEXT("Nobody is on nobody's team"), ShouldShowTeammateTooltip(nullptr, KidA) || ShouldShowTeammateTooltip(KidA, nullptr));
    State->MatchMode = EHouseMatchMode::Tattletale;
    KidB->HouseRole = EHouseRole::Seeker;
    KidB->bTattletale = true;
    TestTrue(TEXT("A tattletale is off the kids' screens at once, and the kids off theirs"),
        !ShouldShowTeammateTooltip(KidA, KidB) && !ShouldShowTeammateTooltip(KidB, KidA) && ShouldShowTeammateTooltip(KidB, Mom) && ShouldShowTeammateTooltip(Mom, KidB));
    KidB->HouseRole = EHouseRole::Waiting;
    KidA->HouseRole = EHouseRole::Waiting;
    TestFalse(TEXT("Waiting is no team"), ShouldShowTeammateTooltip(KidA, KidB));
    KidA->HouseRole = KidB->HouseRole = EHouseRole::Hider;
    KidB->bTattletale = false;

    // The screen itself.
    AHouseController* Controller = World->SpawnActor<AHouseController>();
    if (Controller->PlayerState) { Controller->PlayerState->Destroy(); }
    FActorSpawnParameters Owned;
    Owned.Owner = Controller;
    AHouseHUD* HUD = World->SpawnActor<AHouseHUD>(Owned);
    const TSharedRef<SHouseGameplayHUD> Widget = SNew(SHouseGameplayHUD).OwnerHUD(HUD);
    const SHouseTeamIndicators& Team = Widget->GetTeam();
    auto Watch = [&](AHousePlayerState* As)
    {
        Controller->PlayerState = As;
        Controller->SetPawn(As->GetPawn());
        Controller->SetControlRotation(FRotator(0, 90, 0));
        Widget->Refresh(0.02f);
    };
    auto Play = [&](const float Seconds)
    {
        for (float Left = Seconds; Left > 0.f; Left -= 0.02f) { Widget->Refresh(0.02f); }
    };
    State->Round.Phase = EHousePhase::Hunt;
    State->Round.PhaseEndServerTime = State->GetServerWorldTimeSeconds() + 150.0;
    Watch(KidA);
    TestTrue(TEXT("A kid sees the other kid, and neither seeker"), Team.Num() == 1 && Team.Find(2));
    Play(0.5f);
    TestTrue(TEXT("Near and in sight there is a name"), Team.Find(2)->bInSight && Team.Find(2)->Open == 1.f);
    TestTrue(TEXT("No longer than fourteen letters"), Team.Find(2)->Name.Len() <= HouseHud::NameLength && Team.Find(2)->Name.StartsWith(TEXT("Bartholomew")));
    Wall->SetActorLocation({300, 0, 0});
    Play(0.5f);
    TestTrue(TEXT("Behind a wall there is an arrow"), Team.Num() == 1 && !Team.Find(2)->bInSight && Team.Find(2)->Open == 0.f);
    Social.bStreamerMode = Social.bHideLobbyNames = true;
    Play(1.2f);
    TestTrue(TEXT("Streamer mode names the outfit"), Team.Find(2)->Name == FString(HouseKidColors::GetName(KidB->ColorIndex)));
    Social.bStreamerMode = false;
    KidB->GetPawn()->SetActorHiddenInGame(true);
    Play(0.02f);
    TestEqual(TEXT("A hidden body has none"), Team.Num(), 0);
    KidB->GetPawn()->SetActorHiddenInGame(false);
    for (AHousePlayerState* Seeker : {Mom, Dad})
    {
        Watch(Seeker);
        Controller->SetControlRotation((KidA->GetPawn()->GetActorLocation() - Seeker->GetPawn()->GetActorLocation()).Rotation());
        for (const EHouseDetention Each : {EHouseDetention::Free, EHouseDetention::Downed, EHouseDetention::Carried, EHouseDetention::Caged})
        {
            for (const AHousePlayerState* Kid : {KidA, KidB}) { Cast<AHouseHider>(Kid->GetPawn())->Detention = Each; }
            Play(0.3f);
            TestTrue(TEXT("A seeker sees the other seeker and no kid, whatever state they are in"), Team.Num() == 1 && !Team.Find(1) && !Team.Find(2));
        }
    }
    for (const AHousePlayerState* Kid : {KidA, KidB}) { Cast<AHouseHider>(Kid->GetPawn())->Detention = EHouseDetention::Free; }

    // The frame a kid changes sides, before the new body is there.
    Watch(KidA);
    TestEqual(TEXT("Still friends"), Team.Num(), 1);
    KidB->HouseRole = EHouseRole::Seeker;
    Widget->Refresh(0.02f);
    TestEqual(TEXT("Gone from the friend's screen in the same frame"), Team.Num(), 0);
    Watch(KidB);
    TestEqual(TEXT("And their own is empty until they are somebody new"), Team.Num(), 0);
    KidB->HouseRole = EHouseRole::Hider;
    Watch(KidA);
    for (const EHousePhase Phase : {EHousePhase::Lobby, EHousePhase::IntroCutscene, EHousePhase::Glance, EHousePhase::Results})
    {
        State->Round.Phase = EHousePhase::Hunt;
        Widget->Refresh(0.02f);
        TestEqual(TEXT("Shown in the hunt"), Team.Num(), 1);
        State->Round.Phase = Phase;
        Widget->Refresh(0.02f);
        TestEqual(TEXT("And at no other time"), Team.Num(), 0);
    }

    // A full house.
    State->Round.Phase = EHousePhase::Hunt;
    for (int32 Index = 0; Index < HouseBots::MostPlayers - 2; ++Index) { AddPlayer(10 + Index, TEXT("Extra"), EHouseRole::Hider, FVector(200 * Index, 900, 60)); }
    Play(0.5f);
    TestEqual(TEXT("Everybody fits"), Team.Num(), HouseBots::MostPlayers - 1);
    SHouseTeamIndicators& Layer = const_cast<SHouseTeamIndicators&>(Team);
    TArray<double> Took;
    for (int32 Frame = 0; Frame < 1000; ++Frame)
    {
        const double Before = FPlatformTime::Seconds();
        Layer.Advance(Widget->GetView(), *HUD, 0.016f);
        Took.Add((FPlatformTime::Seconds() - Before) * 1000.0);
    }
    Took.Sort();
    AddInfo(FString::Printf(TEXT("Seven friends take %.4f ms a frame (median), %.4f ms at the 95th percentile"), Took[500], Took[950]));
    TestTrue(TEXT("Under 0.03 ms"), Took[500] < 0.03);

    HousePlayTest::Play(MakeShared<HouseTeamTest::FDriveTeam>(this));
    return true;
}

#endif
