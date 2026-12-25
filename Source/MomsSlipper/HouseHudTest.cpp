#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HouseChaosEvents.h"
#include "HouseController.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseInputDevice.h"
#include "HouseNews.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"
#include "HouseSpectatorCam.h"
#include "HouseSpot.h"
#include "HouseTalker.h"
#include "HouseTeamIndicators.h"
#include "HouseTestWorld.h"
#include "Input/HittestGrid.h"
#include "Layout/ArrangedChildren.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseHudTest, "MomsSlipper.Hud.ClockPipsPillsAndNews",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseHudTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient HUD test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        HouseTestWorld::Destroy(*World);
    };
    AActor* Foundation = World->SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Foundation);
    Foundation->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({4000, 4000, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();
    World->InitializeActorsForPlay(FURL());
    World->SetBegunPlay(true);
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    State->GameModeClass = AHouseGameMode::StaticClass();
    World->SetGameState(State);
    State->GetChaos()->SetEventsEnabled(false);

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    if (!TestTrue(TEXT("The characters load"), BabyClass && MomClass))
    {
        return false;
    }

    auto AddPlayer = [World](const int32 Id, const TCHAR* Name, const EHouseRole Role)
    {
        AHousePlayerState* Player = World->SpawnActor<AHousePlayerState>();
        Player->SetPlayerId(Id);
        Player->SetPlayerName(Name);
        Player->HouseRole = Role;
        Player->AssignColor();
        return Player;
    };
    auto AddBody = [World](UClass* Class, AHousePlayerState* Player, const FVector& Where)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AHouseCharacter* Body = World->SpawnActor<AHouseCharacter>(Class, Where, FRotator::ZeroRotator, Params);
        Body->GetCharacterMovement()->bRunPhysicsWithNoController = true;
        Body->SetPlayerState(Player);
        return Body;
    };
    AHousePlayerState* Me = AddPlayer(1, TEXT("Coral"), EHouseRole::Hider);
    AHousePlayerState* Friend = AddPlayer(2, TEXT("Minty"), EHouseRole::Hider);
    AHousePlayerState* MomPlayer = AddPlayer(3, TEXT("Grown Up"), EHouseRole::Seeker);
    AHouseController* Controller = World->SpawnActor<AHouseController>();
    if (Controller->PlayerState && Controller->PlayerState != Me)
    {
        Controller->PlayerState->Destroy();
    }
    Controller->PlayerState = Me;
    FActorSpawnParameters Owned;
    Owned.Owner = Controller;
    AHouseHUD* HUD = World->SpawnActor<AHouseHUD>(Owned);
    AHouseHider* Kid = Cast<AHouseHider>(AddBody(BabyClass, Me, {0, 0, 60}));
    AHouseHider* FriendKid = Cast<AHouseHider>(AddBody(BabyClass, Friend, {300, 0, 60}));
    AHouseSeeker* Mom = Cast<AHouseSeeker>(AddBody(MomClass, MomPlayer, {2500, 0, 100}));
    if (!TestTrue(TEXT("Two kids and Mom"), Kid && FriendKid && Mom))
    {
        return false;
    }
    Controller->SetPawn(Kid);

    const TSharedRef<SHouseGameplayHUD> Widget = SNew(SHouseGameplayHUD).OwnerHUD(HUD);
    const FHouseHudView& View = Widget->GetView();
    auto Now = [State] { return State->GetServerWorldTimeSeconds(); };
    auto Phase = [&](const EHousePhase To, const double Seconds)
    {
        State->Round.Phase = To;
        State->Round.PhaseEndServerTime = Now() + Seconds;
        Widget->Refresh(0.02f);
    };
    auto Play = [&](const float Seconds)
    {
        for (float Left = Seconds; Left > 0.f; Left -= 0.05f)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, 0.05f);
            Widget->Refresh(0.05f);
        }
    };
    const TSharedRef<SWindow> Window = SNew(SWindow).ClientSize(FVector2D(1920, 1080));
    auto Paint = [&](const TCHAR* What, const bool bShown)
    {
        for (const FVector2f& Size : {FVector2f(1920, 1080), FVector2f(3840, 2160), FVector2f(3440, 1440)})
        {
            FSlateWindowElementList Elements(Window);
            FHittestGrid Grid;
            const float Scale = Size.Y / 1080.f;
            Widget->SlatePrepass(Scale);
            const int32 Top = Widget->Paint(FPaintArgs(nullptr, Grid, FVector2f::ZeroVector, 0.0, 0.f),
                FGeometry::MakeRoot(Size / Scale, FSlateLayoutTransform(Scale)), FSlateRect(0, 0, Size.X, Size.Y), Elements, 0, FWidgetStyle(), true);
            TestEqual(FString::Printf(TEXT("%s at %.0fx%.0f"), What, Size.X, Size.Y), Top > 3, bShown);
        }
    };

    // Nothing over the home screen, the lobby or the victory screen.
    Phase(EHousePhase::Lobby, 0.0);
    TestFalse(TEXT("No HUD in the lobby"), View.bVisible);
    Paint(TEXT("The lobby stays clean"), false);

    // The clock.
    Phase(EHousePhase::Glance, 5.0);
    TestTrue(TEXT("Kids wait in the dark while Mom parks"), View.bVisible && View.bBlackout);
    Paint(TEXT("The blackout paints"), true);
    Phase(EHousePhase::Chaos, 40.0);
    TestTrue(TEXT("0:40 is no alarm while hiding"), Widget->GetClock().GetMood() == EHouseClockMood::Calm);
    TestFalse(TEXT("Nobody is in the dark now"), View.bBlackout);
    Phase(EHousePhase::Hunt, 100.0);
    TestTrue(TEXT("The arrival is news"), Widget->GetEventPill().GetLine() == TEXT("MOM IS HOME!"));
    Phase(EHousePhase::Hunt, 46.0);
    TestTrue(TEXT("Calm at 0:46"), View.Mood == EHouseClockMood::Calm);
    Phase(EHousePhase::Hunt, 44.9);
    TestTrue(TEXT("Amber from 0:45"), View.Mood == EHouseClockMood::Warning);
    Phase(EHousePhase::Hunt, 9.9);
    TestTrue(TEXT("Red for the last ten seconds"), View.Mood == EHouseClockMood::Critical);
    Paint(TEXT("The last seconds paint"), true);
    Phase(EHousePhase::Hunt, 150.0);
    Play(2.5f);
    TestTrue(TEXT("It is gone after two seconds"), Widget->GetEventPill().IsResting());

    // One pip per kid, in one order, and none for Mom.
    auto Status = [&](const AHousePlayerState* Player) { const FHouseKidPip* Pip = View.FindKid(Player->GetPlayerId()); return Pip ? Pip->Status : EHouseKidStatus::Free; };
    TestEqual(TEXT("Two pips"), View.Kids.Num(), 2);
    TestTrue(TEXT("Mine is marked"), View.FindKid(1) && View.FindKid(1)->bMe && View.FindKid(1)->ColorIndex == Me->ColorIndex && !View.FindKid(2)->bMe);
    FriendKid->Detention = EHouseDetention::Downed;
    FriendKid->KnockdownEndsAt = Now() + 20.0;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("A bonked kid's pip says so"), Status(Friend) == EHouseKidStatus::Down && Status(Me) == EHouseKidStatus::Free);
    TestEqual(TEXT("It is nobody else's business"), Widget->GetPills().CountShown(), 0);
    FriendKid->Detention = EHouseDetention::Carried;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("So does a carried one's"), Status(Friend) == EHouseKidStatus::Carried);
    FriendKid->Detention = EHouseDetention::Caged;
    Friend->bCaught = true;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("And a caged one's"), Status(Friend) == EHouseKidStatus::Caged);
    Paint(TEXT("The pips paint"), true);
    FriendKid->Detention = EHouseDetention::Free;
    Friend->bCaught = false;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("A freed kid glows again"), Status(Friend) == EHouseKidStatus::Free);

    // My own troubles.
    Kid->Detention = EHouseDetention::Downed;
    Kid->KnockdownEndsAt = Now() + 14.2;
    Widget->Refresh(0.02f);
    const FHouseEffectState& Down = View.Get(EHouseEffect::Down);
    TestTrue(TEXT("Being down counts the seconds"), Down.bOn && !Down.bUrgent && FMath::IsNearlyEqual(Down.Seconds, 14.2f, 0.1f) && Widget->GetPills().CountShown() == 1);
    Mom->SetActorLocation({500, 0, 100});
    Widget->Refresh(0.2f);
    TestTrue(TEXT("And flashes when Mom comes near"), View.Get(EHouseEffect::Down).bUrgent);
    Paint(TEXT("The pill paints"), true);
    Mom->SetActorLocation({2500, 0, 100});
    Kid->Detention = EHouseDetention::Carried;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("Captured is shown by the keys, not as a pill"), View.bCarried && !View.Get(EHouseEffect::Down).bOn);
    Widget->Refresh(0.4f);
    TestEqual(TEXT("The old pill is still fading"), Widget->GetPills().CountShown(), 1);
    Widget->Refresh(0.4f);
    TestEqual(TEXT("And then gone"), Widget->GetPills().CountShown(), 0);
    Kid->Detention = EHouseDetention::Free;
    Kid->GiveSpeedBoost(EHouseBoost::SugarRush);
    Widget->Refresh(0.02f);
    TestTrue(TEXT("Sugar rush"), View.Get(EHouseEffect::Sugar).bOn && View.Get(EHouseEffect::Sugar).Ratio > 0.9f);
    AHouseSpot* Spot = World->SpawnActor<AHouseSpot>(FVector(0, 1500, 60), FRotator::ZeroRotator);
    Spot->bDusty = true;
    Kid->HideSpot = Spot;
    Kid->DustPercent = 60;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("The nose starts to tickle"), View.Get(EHouseEffect::Nose).bOn && FMath::IsNearlyEqual(View.Get(EHouseEffect::Nose).Ratio, 0.6f, 0.01f) && !View.Get(EHouseEffect::Nose).bUrgent);
    Kid->SneezeKey = 2;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("And then it has to be held"), View.Get(EHouseEffect::Nose).bUrgent);
    Paint(TEXT("Two pills paint"), true);
    Kid->SneezeKey = 0;
    Kid->DustPercent = 0;
    Kid->HideSpot = nullptr;

    // Mom's own.
    Controller->PlayerState = MomPlayer;
    Controller->SetPawn(Mom);
    Mom->StunnedUntil = Now() + 3.0;
    Mom->LegoHopUntil = Now() + 1.0;
    Mom->StinkSlowUntil = Now() + 1.0;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("Mom sees what hit her"), View.bMom && View.Get(EHouseEffect::Stunned).bOn && View.Get(EHouseEffect::Lego).bOn && View.Get(EHouseEffect::Stink).bOn);
    Paint(TEXT("Mom's screen paints"), true);
    Mom->StunnedUntil = Mom->LegoHopUntil = Mom->StinkSlowUntil = 0.0;
    Controller->PlayerState = Me;
    Controller->SetPawn(Kid);

    // The news.
    Play(1.f);
    HouseNews::Post(World, EHouseNews::Caged, Friend);
    HouseNews::Post(World, EHouseNews::Jailbreak, Friend, 2);
    Widget->Refresh(0.02f);
    const SHouseEventPill& Pill = Widget->GetEventPill();
    TestEqual(TEXT("The jailbreak matters more"), Pill.GetLine(), FString(TEXT("PLAYPEN UNLOCKED!")));
    Paint(TEXT("The event pill paints"), true);
    Play(1.1f);
    TestEqual(TEXT("The kid is named once that has been read"), Pill.GetLine(), FString(TEXT("MINTY CAUGHT")));
    for (int32 Index = 0; Index < 3; ++Index) { HouseNews::Post(World, EHouseNews::JarEmptied, nullptr, 3 - Index); }
    Widget->Refresh(0.02f);
    TestEqual(TEXT("The latest wins"), Pill.GetLine(), FString(TEXT("ONE JAR LEFT!")));
    HouseNews::Post(World, EHouseNews::Caged, Me);
    Widget->Refresh(0.02f);
    TestEqual(TEXT("My own is about me"), Pill.GetLine(), FString(TEXT("YOU'RE CAUGHT!")));
    HouseNews::Post(World, EHouseNews::JarEmptied, nullptr, 1);
    Widget->Refresh(0.02f);
    TestEqual(TEXT("And nothing lesser covers it"), Pill.GetLine(), FString(TEXT("YOU'RE CAUGHT!")));
    Play(5.f);
    TestTrue(TEXT("Old news goes away"), Pill.IsResting() && Pill.GetVisibility() == EVisibility::Collapsed);
    Play(HouseNews::FreshSeconds);
    const TSharedRef<SHouseGameplayHUD> Newcomer = SNew(SHouseGameplayHUD).OwnerHUD(HUD);
    Newcomer->Refresh(0.02f);
    TestFalse(TEXT("A newcomer is not told what they missed"), Newcomer->GetEventPill().IsShowing());
    for (uint8 Kind = 1; Kind <= static_cast<uint8>(EHouseNews::TurnedTattletale); ++Kind)
    {
        FHouseNews News;
        News.Kind = static_cast<EHouseNews>(Kind);
        News.Name = TEXT("Minty");
        for (const bool bAboutMe : {false, true})
        {
            TArray<FString> Words;
            const FString Line = HouseNews::Describe(News, bAboutMe).Line;
            TestTrue(FString::Printf(TEXT("One to four words: %s"), *Line), Line.ParseIntoArrayWS(Words) >= 1 && Words.Num() <= 4);
        }
    }

    // Voices.
    TestEqual(TEXT("Quiet"), Widget->GetVoices().Num(), 0);
    if (FriendKid->GetTalker())
    {
        FriendKid->SetActorLocation({300, 0, 60});
        FriendKid->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
        Play(0.6f);
        TestTrue(TEXT("A friend who talks shows it over their head"), Widget->GetVoices().Num() == 0 && Widget->GetTeam().Find(2) && Widget->GetTeam().Find(2)->Voice == 1.f);
        FriendKid->GetTalker()->TestAmplitude.Reset();
        Kid->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
        Play(0.6f);
        TestTrue(TEXT("My own microphone gets a chip"), Widget->GetVoices().Num() == 1 && View.Voices.Num() == 1 && View.Voices[0].bMe);
        Paint(TEXT("The chip paints"), true);
        Kid->GetTalker()->TestAmplitude.Reset();
        Play(1.5f);
        TestEqual(TEXT("And loses it again"), Widget->GetVoices().Num(), 0);
    }

    // The playpen.
    Phase(EHousePhase::Hunt, 100.0);
    const auto Measure = [&](const TSharedRef<SHouseDock>& Dock, const bool bMenuOpen)
    {
        Dock->Update(View, *Controller, bMenuOpen);
        Dock->SlatePrepass(1.f);
        return Dock->GetDesiredSize().X;
    };
    // What the capsule would like to have, before it is held to its width.
    const auto Wants = [](const TSharedRef<SHouseDock>& Dock) { return Dock->GetChildren()->GetChildAt(0)->GetChildren()->GetChildAt(0)->GetDesiredSize().X; };
    const TSharedRef<SHouseDock> Capsule = SNew(SHouseDock);
    TestTrue(TEXT("No capsule at large"), Measure(Capsule, false) == 0.0 && !View.bCaged && !Widget->GetDock().IsTossing());
    Kid->Detention = EHouseDetention::Caged;
    Widget->Refresh(0.02f);
    const double Tossing = Measure(Capsule, false);
    TestTrue(TEXT("A captive is offered toys and a friend"), View.bCaged && View.bCanWatchTeam && Capsule->IsTossing() && Widget->GetDock().IsTossing());
    TestTrue(FString::Printf(TEXT("in one small capsule (%.0f)"), Tossing), Tossing > 120.0 && Tossing <= SHouseDock::MaxWidth);
    Paint(TEXT("The toy capsule paints"), true);
    FHouseInputDevice& Device = FHouseInputDevice::Get();
    for (const EHouseInputDevice Each : {EHouseInputDevice::Gamepad, EHouseInputDevice::KeyboardMouse})
    {
        Device.NoteButton(Each, FPlatformTime::Seconds());
        Measure(Capsule, false);
        TestTrue(FString::Printf(TEXT("Its words fit with any buttons (%.0f)"), Wants(Capsule)), Wants(Capsule) <= SHouseDock::MaxWidth);
        Friend->SetPlayerName(TEXT("[BOT] Gremlin Gus"));
        FHouseHudView Orbit = View;
        Orbit.Spectated = Friend;
        const TSharedRef<SHouseDock> Orbiting = SNew(SHouseDock);
        Orbiting->Update(Orbit, *Controller, false);
        Orbiting->SlatePrepass(1.f);
        TestTrue(FString::Printf(TEXT("and so does a friend's name (%.0f)"), Wants(Orbiting)), Orbiting->IsWatching() &&
            Orbiting->GetShownName().ToString() == TEXT("Gremlin Gus") && Wants(Orbiting) <= SHouseDock::MaxWidth);
        Friend->SetPlayerName(TEXT("Minty"));
    }
    TestTrue(TEXT("The pause menu has the screen to itself"), Measure(Capsule, true) == 0.0 && !Capsule->IsTossing());
    FriendKid->Detention = EHouseDetention::Downed;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("Without a friend at large only the toys are left"), !View.bCanWatchTeam && Measure(Capsule, false) < Tossing);
    FriendKid->Detention = EHouseDetention::Free;
    Kid->Detention = EHouseDetention::Free;
    Widget->Refresh(0.02f);
    TestTrue(TEXT("Back at large, back to a clean screen"), !View.bCaged && !Widget->GetDock().IsTossing());

    // Leaving.
    FriendKid->Destroy();
    Friend->Destroy();
    Widget->Refresh(0.02f);
    TestTrue(TEXT("A kid who leaves takes their pip along"), View.Kids.Num() == 1 && !View.FindKid(2));

    // Waiting for the next round.
    Controller->SetPawn(nullptr);
    AHousePlayerState* Late = AddPlayer(9, TEXT("Late Larry"), EHouseRole::Waiting);
    Controller->PlayerState = Late;
    Controller->Player = NewObject<ULocalPlayer>(GEngine);
    Controller->PlayerTick(0.02f);
    Widget->Refresh(0.02f);
    TestTrue(TEXT("A waiting player follows the first player"), Controller->GetSpectatorCam().GetTarget() == Me && Widget->GetDock().IsWatching() &&
        Widget->GetDock().GetShownName().ToString() == TEXT("Coral"));
    Paint(TEXT("The spectator bar paints"), true);
    Me->SetPlayerName(TEXT("Bartholomew the Magnificent of Upper Playpen"));
    const TSharedRef<SHouseDock> Watching = SNew(SHouseDock);
    const double Watched = Measure(Watching, false);
    TestTrue(FString::Printf(TEXT("Even the longest name keeps to one small capsule (%.0f)"), Watched), Watching->IsWatching() && Watched <= SHouseDock::MaxWidth);
    Me->SetPlayerName(TEXT("Coral"));
    {
        FHouseSocialSettings& Social = FHouseSocialSettings::Get();
        const TGuardValue<bool> Streaming(Social.bStreamerMode, true), Hiding(Social.bHideLobbyNames, true);
        Widget->Refresh(0.02f);
        TestTrue(TEXT("Hide names also hides the one already there"), Widget->GetDock().GetShownName().ToString().EndsWith(TEXT(" kid")));
        FHouseNews Caught;
        Caught.Kind = EHouseNews::Caged;
        Caught.Name = TEXT("Bartholomew the Great");
        Caught.ColorIndex = 5;
        TestEqual(TEXT("and nobody's stand-in name is cut short"), HouseNews::Describe(Caught, false).Line, FString(TEXT("THE TANGERINE ORANGE KID CAUGHT")));
    }
    Controller->GetSpectatorCam().Cycle(1);
    Widget->Refresh(0.02f);
    TestEqual(TEXT("Next is Mom"), Widget->GetDock().GetShownName().ToString(), FString(TEXT("MOM")));
    Controller->GetSpectatorCam().Cycle(1);
    Widget->Refresh(0.02f);
    TestEqual(TEXT("Then the whole house"), Widget->GetDock().GetShownName().ToString(), FString(TEXT("THE HOUSE")));
    Controller->GetSpectatorCam().Cycle(-1);
    TestTrue(TEXT("And back"), Controller->GetSpectatorCam().GetTarget() == MomPlayer);
    Controller->PlayerInput = NewObject<UPlayerInput>(Controller);
    Controller->PlayerTick(0.02f);
    const double Facing = Controller->GetViewTarget()->GetActorRotation().Yaw;
    for (int32 Frame = 0; Frame < 8; ++Frame)
    {
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_RightX, IE_Axis, 1.f, 1));
        Controller->PlayerTick(0.02f);
    }
    const double Turned = FMath::FindDeltaAngleDegrees(Facing, Controller->GetViewTarget()->GetActorRotation().Yaw);
    TestTrue(FString::Printf(TEXT("The right stick looks around (%.1f degrees)"), Turned), Turned > 10.0 && Turned < 30.0);

    HouseNews::Post(World, EHouseNews::Caged, Me);
    Widget->Refresh(0.02f);
    Phase(EHousePhase::Results, 0.0);
    TestTrue(TEXT("The victory screen is clean"), !View.bVisible && !Widget->GetEventPill().IsShowing() && Widget->GetTeam().Num() == 0 && !Widget->GetDock().IsWatching());
    Paint(TEXT("Nothing paints over the victory screen"), false);
    Controller->Player = nullptr;
    return true;
}

#endif
