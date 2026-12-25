#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/DecalComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Light.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HouseBots.h"
#include "HouseFootprints.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseLatchDoor.h"
#include "HouseMatchRules.h"
#include "HouseNannyCam.h"
#include "HouseNannyMonitor.h"
#include "HousePlayTest.h"
#include "HouseRoomLights.h"
#include "HouseRulesConfig.h"

namespace HouseDetectiveTest
{
    using namespace HousePlayTest;

    /** A host and two guests at 60 ms. First the first guest is Mom with the whole kit, then the host is Mom for a moment. */
    class FDriveDetective final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    HostId = LocalId(Server);
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    AddLag();
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    Mode->ChaosSeconds = 2.f;
                    Mode->HuntSeconds = 280.f;
                    CheckHouse();
                    Next();
                }
                break;
            case 1:
                Waiting = TEXT("the first guest hunts the host and the other guest");
                if (Begin(First))
                {
                    PlaceKid(Second, FVector(-1240, 2700, 0));
                    Place(*Kid(Server, HostId), FVector(-1100, -700, 0));
                    Next();
                }
                break;
            case 2:
                Waiting = TEXT("Q puts up a cam that is there on every machine");
                if (PutUpCam(-300.0) && HasCams(1))
                {
                    const AHouseNannyCam* Cam = AHouseNannyCam::GetActive(Server)[0];
                    Test->TestEqual(TEXT("It is number one"), static_cast<int32>(Cam->GetNumber()), 1);
                    Test->TestEqual(TEXT("flat on the wall"), Cam->GetActorLocation().Y, 2000.0, 1.0);
                    Test->TestTrue(TEXT("and looks into the hallway, a little down"), Cam->GetActorForwardVector().Y < -0.8 && Cam->GetActorForwardVector().Z < 0.0);
                    Oldest = Cam;
                    Next();
                }
                break;
            case 3:
                Waiting = TEXT("the second cam goes up beside it");
                if (PutUpCam(500.0) && HasCams(2)) { Next(); }
                break;
            case 4:
                Waiting = TEXT("the third takes the place of the first");
                if (PutUpCam(-560.0) && Everywhere([](UWorld* World)
                {
                    const auto Cams = AHouseNannyCam::GetActive(World);
                    return Cams.Num() == HouseNannyCamTuning::MaxActiveCams && Cams[0]->GetNumber() == 1 && Cams[0]->GetActorLocation().X < -450.0;
                }))
                {
                    Test->TestTrue(TEXT("The oldest one came down"), !Oldest.IsValid() || !Oldest->IsAvailable());
                    const auto Cams = AHouseNannyCam::GetActive(Server);
                    Test->TestTrue(TEXT("and the second still hangs"), Cams[1]->GetNumber() == 2 && Cams[1]->GetActorLocation().X > 400.0);
                    PlaceKeeper(FVector(1300, 1750, 0));
                    Next();
                }
                break;
            case 5:
                Waiting = TEXT("the old cam is gone for good");
                if (!Oldest.IsValid() && CountCams() == HouseNannyCamTuning::MaxActiveCams)
                {
                    PlaceKid(Second, FVector(-170, 1750, 0));
                    Player(Second)->SetControlRotation(FRotator::ZeroRotator);
                    Hold(*Player(Second), EKeys::LeftControl);
                    Hold(*Player(Second), EKeys::W);
                    Next();
                }
                break;
            case 6:
                Waiting = TEXT("a kid sneaks along between the two cams");
                {
                    const AHouseHider* Sneak = Kid(Server, Second);
                    const bool bSneaking = Sneak->bIsCrouched && Sneak->GetVelocity().Size2D() > HouseNannyCamTuning::WalkSpeed;
                    SneakedSeconds += bSneaking ? FApp::GetDeltaTime() : 0.0;
                    for (const AHouseNannyCam* Cam : AHouseNannyCam::GetActive(Server))
                    {
                        const double Away = FVector::Dist(Cam->GetLens(), Sneak->GetActorLocation());
                        if (Away > HouseNannyCamTuning::NoiseRange || Cam->IsInCone(Sneak->GetActorLocation())) { Test->AddError(TEXT("The sneak left the stretch this is about")); }
                    }
                }
                if (SneakedSeconds > 1.2)
                {
                    Test->TestEqual(TEXT("and nothing goes off"), CountAlerts(), 0);
                    Test->TestEqual(TEXT("nor does Mom hear of it"), CountPings(ClientOf(First)), 0);
                    Release(*Player(Second), EKeys::LeftControl);
                    Release(*Player(Second), EKeys::W);
                    PlaceKid(Second, FVector(-150, 1750, 0));
                    Next();
                }
                break;
            case 7:
                Waiting = TEXT("the same kid runs, and both cams tell Mom");
                if (!bPressed && !Kid(Server, Second)->bIsCrouched && GetStepSeconds() > 0.4)
                {
                    Hold(*Player(Second), EKeys::W);
                    bPressed = true;
                }
                if (CountPings(ClientOf(First)) == 2)
                {
                    Release(*Player(Second), EKeys::W);
                    const AHouseSeeker* Hers = MomOn(ClientOf(First));
                    Test->TestEqual(TEXT("Once each"), CountAlerts(), 2);
                    Test->TestEqual(TEXT("It says where"), Hers->GetCamPing(0).Label, FString(TEXT("CAM 1 · HALLWAY")));
                    Test->TestEqual(TEXT("for two seconds"), Hers->GetCamPing(0).Until - ClientOf(First)->GetTimeSeconds(), 2.0, 0.2);
                    Test->TestFalse(TEXT("without panic"), Hers->GetCamPing(0).bPanic);
                    Test->TestTrue(TEXT("The kids' machines know nothing"), CountPings(Server) == 0 && CountPings(ClientOf(Second)) == 0);
                    CheckEyes();
                    AHouseNannyCam::Hear(*Kid(Server, Second), Kid(Server, Second)->GetActorLocation(), EHouseCamAlert::Cupboard);
                    Test->TestEqual(TEXT("A cam that just went off is quiet"), CountAlerts(), 2);
                    Next();
                }
                break;
            case 8:
                Waiting = TEXT("after four seconds they are awake again, and hear a jump");
                if (!bPressed && GetStepSeconds() > HouseNannyCamTuning::AlertCooldownSeconds + 0.3)
                {
                    PlaceKid(Second, FVector(-50, 1750, 0));
                    Press(*Player(Second), EKeys::SpaceBar);
                    bPressed = true;
                }
                if (bPressed && CountPings(ClientOf(First)) == 4)
                {
                    Release(*Player(Second), EKeys::SpaceBar);
                    Test->TestEqual(TEXT("Twice each by now"), CountAlerts(), 4);
                    WalkSpeed = Keeper->GetCharacterMovement()->MaxWalkSpeed;
                    PlaceKeeper(FVector(1300, 1750, 0));
                    Test->TestEqual(TEXT("No picture was taken yet"), Monitor().GetFramesTaken(), 0);
                    Press(*Player(First), EKeys::G);
                    Next();
                }
                break;
            case 9:
                Waiting = TEXT("G brings up the monitor, and Mom slows down");
                if (Monitor().IsOpen() && Keeper->IsPeeking())
                {
                    Release(*Player(First), EKeys::G);
                    CheckLens();
                    const float Peeking = WalkSpeed * HouseMonitorTuning::WalkScale;
                    Test->TestEqual(TEXT("On the server"), Keeper->GetCharacterMovement()->MaxWalkSpeed, Peeking, 1.f);
                    Test->TestEqual(TEXT("and at home"), MomOn(ClientOf(First))->GetCharacterMovement()->MaxWalkSpeed, Peeking, 1.f);
                    FramesBefore = Monitor().GetFramesTaken();
                    Next();
                }
                break;
            case 10:
                Waiting = TEXT("it takes no more than twenty pictures a second");
                if (GetStepSeconds() > 1.5)
                {
                    const int32 Frames = Monitor().GetFramesTaken() - FramesBefore;
                    Test->TestTrue(FString::Printf(TEXT("%d in a second and a half"), Frames), Frames > 5 && Frames <= FMath::CeilToInt(GetStepSeconds() * 20.0) + 1);
                    Test->TestTrue(TEXT("It is a tap, so the monitor stays"), Monitor().IsOpen());
                    CheckLens();
                    Test->TestEqual(TEXT("The first cam is on screen"), Hud(ClientOf(First)).GetMonitorScreen().GetLabel(), FString(TEXT("CAM 01")));
                    Press(*Player(First), EKeys::Q);
                    Next();
                }
                break;
            case 11:
                Waiting = TEXT("Q shows the other cam");
                if (Monitor().GetCam()->GetNumber() == 2 && GetStepSeconds() > 0.2)
                {
                    Test->TestEqual(TEXT("and says so"), Hud(ClientOf(First)).GetMonitorScreen().GetLabel(), FString(TEXT("CAM 02")));
                    Test->TestEqual(TEXT("It puts up no new one"), CountCams(), 2);
                    Monitor().Cycle();
                    Release(*Player(First), EKeys::Q);
                    PlaceKid(Second, BesideCam());
                    Next();
                }
                break;
            case 12:
                Waiting = TEXT("a kid beside the cam slaps a sticker on it");
                if (!bPressed && GetStepSeconds() > 0.3)
                {
                    bPressed = LookAt(*Player(Second), *CamOn(ClientOf(Second)));
                    if (bPressed)
                    {
                        Press(*Player(Second));
                        PressedAt = FPlatformTime::Seconds();
                    }
                }
                if (Everywhere([](UWorld* World) { return CamOn(World)->IsStickered(); }))
                {
                    Release(*Player(Second));
                    Test->TestTrue(TEXT("It takes 0.8 seconds"), FPlatformTime::Seconds() - PressedAt >= HouseNannyCamTuning::StickerSeconds);
                    Test->TestFalse(TEXT("The cam sees nobody now"), SeesWalkerInFront());
                    FramesBefore = -1;
                    Next();
                }
                break;
            case 13:
                Waiting = TEXT("the monitor has nothing to show");
                if (FramesBefore < 0 && GetStepSeconds() > 0.2) { FramesBefore = Monitor().GetFramesTaken(); }
                if (GetStepSeconds() > 0.8)
                {
                    Test->TestTrue(TEXT("so it takes no pictures"), Monitor().IsOpen() && Monitor().GetFramesTaken() == FramesBefore);
                    PlaceKid(Second, FVector(-50, 1750, 0));
                    PlaceKeeper(InFrontOfCam(170.0));
                    Next();
                }
                break;
            case 14:
                Waiting = TEXT("Mom peels it off with E");
                if (!bPressed && GetStepSeconds() > 0.3)
                {
                    bPressed = LookAt(*Player(First), *CamOn(ClientOf(First)));
                    if (bPressed)
                    {
                        Test->TestEqual(TEXT("She is told so"), FString(CamOn(ClientOf(First))->GetMomPrompt(*MomOn(ClientOf(First)))), FString(TEXT("Peel sticker")));
                        Press(*Player(First));
                    }
                }
                if (bPressed && HasCams(2) && Everywhere([](UWorld* World) { return !CamOn(World)->IsStickered(); }))
                {
                    Release(*Player(First));
                    Test->TestTrue(TEXT("The cam sees again"), SeesWalkerInFront());
                    PlaceKeeper(FVector(1300, 1750, 0));
                    PlaceKid(Second, BesideCam());
                    Next();
                }
                break;
            case 15:
                Waiting = TEXT("a fart fogs the lens and starts a panic");
                if (!bPressed && GetStepSeconds() > 0.4)
                {
                    Press(*Player(Second), EKeys::X);
                    bPressed = true;
                }
                if (Everywhere([](UWorld* World) { return CamOn(World)->IsFogged(); }) && MomOn(ClientOf(First))->GetCamPing(0).bPanic)
                {
                    Release(*Player(Second), EKeys::X);
                    Test->TestFalse(TEXT("The other cam is fine"), AHouseNannyCam::GetActive(Server)[1]->IsFogged());
                    Test->TestTrue(TEXT("Nobody but Mom panics"), CountPings(Server) == 0 && CountPings(ClientOf(Second)) == 0);
                    Test->TestFalse(TEXT("The cam sees nobody through it"), SeesWalkerInFront());
                    FramesBefore = -1;
                    Next();
                }
                break;
            case 16:
                Waiting = TEXT("eight seconds later the air is clear");
                if (FramesBefore < 0 && GetStepSeconds() > 0.3) { FramesBefore = Monitor().GetFramesTaken(); }
                if (!CamOn(Server)->IsFogged())
                {
                    Test->TestTrue(TEXT("Not before"), GetStepSeconds() > HouseNannyCamTuning::FogSeconds - 1.0);
                    if (Monitor().GetFramesTaken() > FramesBefore)
                    {
                        Test->TestTrue(TEXT("The picture is back"), Monitor().GetFramesTaken() - FramesBefore < 8);
                        Press(*Player(First), EKeys::G);
                        Next();
                    }
                }
                else if (FramesBefore >= 0 && CamOn(ClientOf(First))->IsFogged() && Monitor().GetFramesTaken() != FramesBefore)
                {
                    Test->AddError(TEXT("A picture was taken through the fog"));
                    return true;
                }
                break;
            case 17:
                Waiting = TEXT("G puts the monitor away");
                if (!Monitor().IsOpen() && !Keeper->IsPeeking())
                {
                    Release(*Player(First), EKeys::G);
                    FramesBefore = Monitor().GetFramesTaken();
                    Test->TestEqual(TEXT("Mom walks as before"), Keeper->GetCharacterMovement()->MaxWalkSpeed, WalkSpeed, 1.f);
                    Next();
                }
                break;
            case 18:
                Waiting = TEXT("put away, it does nothing at all");
                if (GetStepSeconds() > 0.7)
                {
                    Test->TestEqual(TEXT("Not one picture"), Monitor().GetFramesTaken(), FramesBefore);
                    CheckLens();
                    Test->TestTrue(TEXT("and nothing on screen"), Hud(ClientOf(First), 1.f).GetMonitorScreen().IsResting());
                    Test->TestTrue(TEXT("Only Mom's own machine has a receiver"), CountFeeds() == 1);
                    PlaceKid(Second, FVector(750, 390, 0));
                    Next();
                }
                break;
            case 19:
                Waiting = TEXT("flour sticks to small feet");
                if (Everywhere([this](UWorld* World) { return Kid(World, Second)->GetCoatedSeconds() > 5.f && Kid(World, Second)->GetSoles().Kind == EHouseSpillKind::Flour; }))
                {
                    Player(Second)->SetControlRotation(FRotator(0, 180, 0));
                    Hold(*Player(Second), EKeys::W);
                    Next();
                }
                break;
            case 20:
                Waiting = TEXT("it leaves tracks on every machine");
                if (Everywhere([](UWorld* World) { return Prints(World).CountVisible() >= 4; }) || Kid(Server, Second)->GetActorLocation().X < 200.0)
                {
                    Release(*Player(Second), EKeys::W);
                    for (UWorld* World : GetWorlds()) { CheckTracks(World, 1.f); }
                    PlaceKid(Second, FVector(750, 390, 0));
                    Hold(*Player(Second), EKeys::LeftControl);
                    Next();
                }
                break;
            case 21:
                Waiting = TEXT("crouched, the tracks are half as bright");
                if (!bPressed && GetStepSeconds() > 0.6)
                {
                    for (UWorld* World : GetWorlds()) { ClearTracks(World); }
                    Hold(*Player(Second), EKeys::W);
                    bPressed = true;
                }
                if (bPressed && Everywhere([](UWorld* World) { return Newest(World, 0).Strength < 0.75f && Newest(World, 2).Strength < 0.75f && Newest(World, 2).At > 0.0; }))
                {
                    Release(*Player(Second), EKeys::W);
                    Release(*Player(Second), EKeys::LeftControl);
                    for (UWorld* World : GetWorlds()) { CheckTracks(World, HouseFootprintTuning::CrouchedBrightness); }
                    for (UWorld* World : GetWorlds()) { CheckRing(World); }
                    PlaceKid(Second, FVector(-1240, 3250, 0));
                    Next();
                }
                break;
            case 22:
                Waiting = TEXT("every print has faded");
                if (Everywhere([](UWorld* World) { return Prints(World).CountVisible() == 0; }) && GetStepSeconds() > HouseFootprintTuning::FadeSeconds + 0.7)
                {
                    for (UWorld* World : GetWorlds())
                    {
                        Test->TestEqual(TEXT("and none is drawn any more"), CountDecals(World, true), 0);
                        Test->TestEqual(TEXT("All of them wait for their next turn"), CountDecals(World, false), HouseFootprintTuning::MaxDecals);
                    }
                    Kid(Server, Second)->CoatSoles(EHouseSpillKind::Water);
                    CoatedAt = Server->GetTimeSeconds();
                    Next();
                }
                break;
            case 23:
                Waiting = TEXT("a rug wipes them twice as fast");
                if (const double Passed = Server->GetTimeSeconds() - CoatedAt; Passed > 2.0)
                {
                    const double Dry = HouseFootprintTuning::CoatedSeconds - Kid(Server, Second)->GetCoatedSeconds();
                    Test->TestEqual(TEXT("Two seconds count as four"), Dry, HouseFootprintTuning::RugWipe * Passed, 0.4);
                    PlaceKid(Second, FVector(-1515, 2210, 0));
                    for (UWorld* World : GetWorlds()) { NoteLamps(World); }
                    Next();
                }
                break;
            case 24:
                Waiting = TEXT("a kid on tiptoe turns off the bedroom light");
                if (!bPressed && GetStepSeconds() > 0.4)
                {
                    bPressed = LookAt(*Player(Second), *FindSwitch(ClientOf(Second), KidsRoom));
                    if (bPressed) { Press(*Player(Second)); }
                }
                if (Everywhere([](UWorld* World) { return GetMask(World) == ~(1u << KidsRoom); }))
                {
                    Release(*Player(Second));
                    CheckLamps(1u << KidsRoom);
                    FindSwitch(Server, KidsRoom)->Flick();
                    Test->TestFalse(TEXT("Not twice in a second and a half"), State->IsRoomLit(KidsRoom));
                    PlaceKeeper(FVector(755, 1290, 0));
                    Next();
                }
                break;
            case 25:
                Waiting = TEXT("Mom turns off the kitchen");
                if (!bPressed && GetStepSeconds() > 0.4)
                {
                    bPressed = LookAt(*Player(First), *FindSwitch(ClientOf(First), Kitchen));
                    if (bPressed) { Press(*Player(First)); }
                }
                if (Everywhere([](UWorld* World) { return GetMask(World) == ~((1u << KidsRoom) | (1u << Kitchen)); }))
                {
                    Release(*Player(First));
                    CheckLamps((1u << KidsRoom) | (1u << Kitchen));
                    Test->TestTrue(TEXT("The power goes out"), State->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                    Next();
                }
                break;
            case 26:
                Waiting = TEXT("in the dark a switch does nothing to see");
                if (!bPressed && Everywhere([](UWorld* World) { return ChaosOf(World).GetAppliedDarkness() > 0.99f; }))
                {
                    CheckLamps(MAX_uint32);
                    FindSwitch(Server, KidsRoom)->Flick();
                    Test->TestTrue(TEXT("though it moves"), State->IsRoomLit(KidsRoom));
                    bPressed = true;
                }
                if (bPressed && Everywhere([](UWorld* World) { return GetMask(World) == ~(1u << Kitchen); }))
                {
                    CheckLamps(MAX_uint32);
                    State->GetChaos()->FinishEvent();
                    Next();
                }
                break;
            case 27:
                Waiting = TEXT("the power is back, and only the kitchen is dark");
                if (Everywhere([](UWorld* World) { return ChaosOf(World).GetAppliedDarkness() <= 0.f; }))
                {
                    CheckLamps(1u << Kitchen);
                    PlaceKeeper(FVector(340, 1290, 0));
                    PlaceKid(Second, FVector(330, 700, 0));
                    Next();
                }
                break;
            case 28:
                Waiting = TEXT("Mom latches the kitchen door");
                if (!bPressed && GetStepSeconds() > 0.4)
                {
                    bPressed = LookAt(*Player(First), *Door(ClientOf(First)));
                    if (bPressed) { Press(*Player(First)); }
                }
                if (Everywhere([](UWorld* World) { return Door(World)->IsLatched(); }))
                {
                    Release(*Player(First));
                    Test->TestTrue(TEXT("It stays open for her"), Everywhere([](UWorld* World) { return !Door(World)->IsShut() && !IsBlocked(World); }));
                    PlaceKeeper(FVector(1300, -500, 0));
                    Next();
                }
                break;
            case 29:
                Waiting = TEXT("it slides shut behind her");
                if (Everywhere([](UWorld* World) { return Door(World)->IsShut(); }))
                {
                    Test->TestTrue(TEXT("Nobody gets through"), Everywhere([](UWorld* World) { return IsBlocked(World); }));
                    PlaceKid(Second, FVector(330, 1370, 0));
                    Next();
                }
                break;
            case 30:
                Waiting = TEXT("a short fumble with the latch is not enough");
                if (!bPressed && GetStepSeconds() > 0.4)
                {
                    bPressed = LookAt(*Player(Second), *Door(ClientOf(Second)));
                    if (bPressed)
                    {
                        Press(*Player(Second));
                        PressedAt = FPlatformTime::Seconds();
                    }
                }
                if (bPressed && FPlatformTime::Seconds() - PressedAt > 0.8)
                {
                    Test->TestTrue(TEXT("The kid is at it"), Door(Server)->GetHolder() == Kid(Server, Second));
                    Release(*Player(Second));
                    Next();
                }
                break;
            case 31:
                Waiting = TEXT("1.4 seconds are");
                if (!bPressed && GetStepSeconds() > 0.7)
                {
                    Test->TestTrue(TEXT("Still shut"), Door(Server)->IsLatched() && !Door(Server)->GetHolder());
                    Press(*Player(Second));
                    PressedAt = FPlatformTime::Seconds();
                    bPressed = true;
                }
                if (bPressed && Everywhere([](UWorld* World) { return !Door(World)->IsLatched() && !Door(World)->IsShut(); }))
                {
                    Release(*Player(Second));
                    Test->TestTrue(TEXT("Not less"), FPlatformTime::Seconds() - PressedAt >= HouseLatchTuning::UnlatchSeconds);
                    Test->TestTrue(TEXT("The way is free"), Everywhere([](UWorld* World) { return !IsBlocked(World); }));
                    PlaceKid(Second, FVector(-1240, 2700, 0));
                    const auto Doors = AHouseLatchDoor::GetAll(Server);
                    for (AHouseLatchDoor* Each : Doors) { Test->TestTrue(TEXT("Every door latches"), Each->SetLatched(true)); }
                    Test->TestTrue(TEXT("Two at most: the first one springs open"), Doors.Num() == 3 && !Doors[0]->IsLatched() && Doors[1]->IsLatched() && Doors[2]->IsLatched());
                    Next();
                }
                break;
            case 32:
                Waiting = TEXT("two doors are latched everywhere, and Mom takes a cam back");
                if (!bPressed && Everywhere([](UWorld* World) { return CountLatched(World) == HouseLatchTuning::MaxLatched; }))
                {
                    PlaceKeeper(InFrontOfCam(170.0));
                    bPressed = true;
                    PressedAt = FPlatformTime::Seconds();
                }
                if (bPressed && HasCams(2) && FPlatformTime::Seconds() - PressedAt > 0.4 && LookAt(*Player(First), *CamOn(ClientOf(First)))) { Press(*Player(First)); }
                if (bPressed && HasCams(1))
                {
                    Release(*Player(First));
                    Test->TestEqual(TEXT("The other one stays"), static_cast<int32>(AHouseNannyCam::GetActive(Server)[0]->GetNumber()), 2);
                    Mode->EndRound(EHouseEnding::TimeUp);
                    Next();
                }
                break;
            case 33:
                Waiting = TEXT("back to the lobby");
                if (!bPressed && State->Round.Phase == EHousePhase::Results && GetStepSeconds() > 1.0)
                {
                    Host->ReturnPartyToLobby();
                    bPressed = true;
                }
                if (bPressed && State->Round.Phase == EHousePhase::Lobby) { Next(); }
                break;
            case 34:
                Waiting = TEXT("the host hunts two guests in a tidy house");
                if (Begin(HostId))
                {
                    Test->TestTrue(TEXT("No cam, no latch and every light on, on every machine"), Everywhere([](UWorld* World)
                    {
                        return AHouseNannyCam::GetActive(World).IsEmpty() && CountLatched(World) == 0 && GetMask(World) == MAX_uint32;
                    }));
                    CheckLamps(0u);
                    PlaceKid(First, FVector(-150, 1750, 0));
                    PlaceKid(Second, FVector(-1240, 2700, 0));
                    Next();
                }
                break;
            case 35:
                Waiting = TEXT("the host puts up a cam, and a running kid sets it off on the host's screen only");
                if (!bPressed)
                {
                    if (!PutUpCam(-300.0) || !HasCams(1)) { break; }
                    bPressed = true;
                    Press(*Host, EKeys::G);
                    Player(First)->SetControlRotation(FRotator::ZeroRotator);
                    Hold(*Player(First), EKeys::W);
                }
                if (CountPings(Server) > 0)
                {
                    Release(*Player(First), EKeys::W);
                    Test->TestTrue(TEXT("Neither guest hears it"), CountPings(ClientOf(First)) == 0 && CountPings(ClientOf(Second)) == 0);
                    Next();
                }
                break;
            case 36:
                Waiting = TEXT("a long press shows the monitor only for as long as it lasts");
                if (!bPressed && GetStepSeconds() > 0.6)
                {
                    Test->TestTrue(TEXT("It is up"), Monitor().IsOpen() && Monitor().GetFramesTaken() > 0);
                    CheckLens();
                    Release(*Host, EKeys::G);
                    bPressed = true;
                }
                if (bPressed && GetStepSeconds() > 0.9)
                {
                    Test->TestFalse(TEXT("and gone"), Monitor().IsOpen() || Mom->IsPeeking());
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        void Next()
        {
            bPressed = bPutUp = false;
            ++Step;
        }

        static constexpr int32 Kitchen = 1, KidsRoom = 3;

        /** Down until it is released. Press is for keys that act once. */
        static void Hold(APlayerController& Who, const FKey& Key) { Who.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); }

        double GetStepSeconds() const { return FPlatformTime::Seconds() - StepStarted; }
        TArray<UWorld*> GetWorlds() const { return {Server, Clients[0], Clients[1]}; }
        static AHouseSeeker* MomOn(const UWorld* World)
        {
            const auto Moms = UHouseWorldRegistry::Get<AHouseSeeker>(World);
            return Moms.IsEmpty() ? nullptr : Moms[0];
        }
        static UHouseFootprints& Prints(const UWorld* World) { return *UHouseFootprints::Get(World); }
        static uint32 GetMask(const UWorld* World) { return World->GetGameState<AHouseGameState>()->GetRoomLightMask(); }
        static const UHouseChaosEventComponent& ChaosOf(const UWorld* World) { return *World->GetGameState<AHouseGameState>()->GetChaos(); }
        /** The cam with number one. */
        static AHouseNannyCam* CamOn(const UWorld* World) { return AHouseNannyCam::GetActive(World)[0]; }
        /** The receiver of whoever is Mom, on their own machine. */
        UHouseNannyMonitor& Monitor() const { return MomOn(Keeper == Mom ? Server : ClientOf(First))->GetMonitor(); }

        const SHouseGameplayHUD& Hud(UWorld* World, const float DeltaSeconds = 0.001f) const
        {
            const TSharedPtr<SHouseGameplayHUD>& Widget = CastChecked<AHouseHUD>(World->GetFirstPlayerController()->GetHUD())->GetGameplayWidget();
            check(Widget);
            Widget->Refresh(DeltaSeconds);
            return *Widget;
        }

        bool Begin(const int32 MomId)
        {
            const auto StateOf = [this](const int32 Id)
            {
                const TObjectPtr<APlayerState>* Found = State->PlayerArray.FindByPredicate([Id](const APlayerState* Each) { return Each->GetPlayerId() == Id; });
                return Found ? Cast<AHousePlayerState>(Found->Get()) : nullptr;
            };
            if (!bPressed)
            {
                if (State->Round.Phase != EHousePhase::Lobby) { return false; }
                FHouseRulesConfig Quick;
                Quick.CooldownScale = 0.25f;
                State->SetHouseRules(Quick);
                Host->LobbyAssignMom(MomId);
                if (!StateOf(MomId) || StateOf(MomId)->HouseRole != EHouseRole::Seeker) { return false; }
                Host->LobbyStartRound();
                bPressed = true;
            }
            const bool bReady = State->Round.Phase == EHousePhase::Hunt && Everywhere([this, MomId](UWorld* World)
            {
                for (const int32 Id : {HostId, First, Second})
                {
                    if (Id != MomId && !Kid(World, Id)) { return false; }
                }
                return MomOn(World) != nullptr;
            });
            if (bReady) { Keeper = MomOn(Server); }
            return bReady;
        }

        void PlaceKeeper(const FVector& Feet) const
        {
            Place(*Keeper, Feet);
            if (Keeper != Mom) { Place(*MomOn(ClientOf(First)), Feet); }
        }

        /** Turns the player's camera until the fixture is what E would use. */
        static bool LookAt(AHouseController& Who, const AHouseFixture& Fixture)
        {
            FVector Eye;
            FRotator Look;
            Who.GetPlayerViewPoint(Eye, Look);
            Who.SetControlRotation((Fixture.GetInteractPoint() - Eye).Rotation());
            double Aim = 0.0;
            return AHouseFixture::FindLookedAt(*CastChecked<AHouseCharacter>(Who.GetPawn()), Aim) == &Fixture;
        }

        // Cams

        /** Mom in the hallway, facing its north wall there, presses Q. */
        bool PutUpCam(const double X)
        {
            AHouseController& Who = Keeper == Mom ? *Host : *Player(First);
            if (!bPutUp)
            {
                if (GetStepSeconds() < 0.05) { PlaceKeeper(FVector(X, 1790, 0)); }
                Who.SetControlRotation(FRotator(-4, 90, 0));
                FVector Point;
                if (GetStepSeconds() < 1.0 || !CastChecked<AHouseSeeker>(Who.GetPawn())->FindCamPoint(Point)) { return false; }
                Press(Who, EKeys::Q);
                bPutUp = true;
                PressedAt = FPlatformTime::Seconds();
            }
            if (FPlatformTime::Seconds() - PressedAt < 0.3) { return false; }
            Release(Who, EKeys::Q);
            const bool bUp = CountCams() > 0;
            bPutUp &= FPlatformTime::Seconds() - PressedAt < 1.0;
            return bUp;
        }

        bool HasCams(const int32 Count) const { return Everywhere([Count](UWorld* World) { return AHouseNannyCam::GetActive(World).Num() == Count; }); }
        int32 CountCams() const { return AHouseNannyCam::GetActive(Server).Num(); }

        int32 CountAlerts() const
        {
            int32 Count = 0;
            for (const AHouseNannyCam* Cam : AHouseNannyCam::GetActive(Server)) { Count += Cam->GetAlertCount(); }
            return Count;
        }

        /** What Mom has been told on that machine. */
        static int32 CountPings(const UWorld* World)
        {
            int32 Count = 0;
            for (int32 Index = 0; Index < HouseNannyCamTuning::MaxActiveCams; ++Index) { Count += MomOn(World)->GetCamPing(Index).Heard; }
            return Count;
        }

        FVector BesideCam() const { return FVector(CamOn(Server)->GetLens().X + 115.0, 1935.0, 0.0); }
        FVector InFrontOfCam(const double Away) const
        {
            const AHouseNannyCam* Cam = CamOn(Server);
            return FVector(FVector2D(Cam->GetLens() + Cam->GetActorForwardVector().GetSafeNormal2D() * Away), 0.0);
        }

        /** Whether the first cam sees a kid who walks past it. */
        bool SeesWalkerInFront(const bool bCrouched = false, const double Side = 0.0) const
        {
            AHouseHider* Walker = Kid(Server, Second);
            const FVector Before = Walker->GetActorLocation();
            const FVector Speed = Walker->GetCharacterMovement()->Velocity;
            const bool bWas = Walker->bIsCrouched;
            Walker->SetActorLocation(InFrontOfCam(280.0) + FVector(Side, 0, Before.Z));
            Walker->GetCharacterMovement()->Velocity = FVector(120, 0, 0);
            Walker->bIsCrouched = bCrouched;
            const bool bSeen = CamOn(Server)->SeesWalking(*Walker);
            Walker->bIsCrouched = bWas;
            Walker->GetCharacterMovement()->Velocity = Speed;
            Walker->SetActorLocation(Before);
            return bSeen;
        }

        void CheckEyes() const
        {
            Test->TestTrue(TEXT("A kid who walks in front of the lens is seen"), SeesWalkerInFront());
            Test->TestFalse(TEXT("not crouched"), SeesWalkerInFront(true));
            Test->TestFalse(TEXT("nor outside the cone"), SeesWalkerInFront(false, 330.0));
            const AHouseNannyCam* Cam = CamOn(Server);
            const FVector Ahead = Cam->GetActorForwardVector(), Up = Cam->GetActorUpVector();
            Test->TestTrue(TEXT("The cone is 65 degrees wide"), Cam->IsInCone(Cam->GetLens() + Ahead.RotateAngleAxis(32.0, Up) * 500.0) &&
                !Cam->IsInCone(Cam->GetLens() + Ahead.RotateAngleAxis(33.0, Up) * 500.0));
            Test->TestTrue(TEXT("and ten metres long"), Cam->IsInCone(Cam->GetLens() + Ahead * 995.0) && !Cam->IsInCone(Cam->GetLens() + Ahead * 1005.0));
        }

        /** One small picture that is only taken on demand. */
        void CheckLens() const
        {
            const USceneCaptureComponent2D* Lens = Monitor().GetLens();
            const UTextureRenderTarget2D* Feed = Monitor().GetFeed();
            if (!Test->TestTrue(TEXT("There is a lens and a picture"), Lens && Feed)) { return; }
            Test->TestFalse(TEXT("Never every frame"), static_cast<bool>(Lens->bCaptureEveryFrame));
            Test->TestFalse(TEXT("nor whenever it moves"), static_cast<bool>(Lens->bCaptureOnMovement));
            Test->TestFalse(TEXT("nor by ticking"), Lens->IsComponentTickEnabled() || Monitor().IsComponentTickEnabled());
            Test->TestNull(TEXT("Between two pictures it has nothing to draw into"), Lens->TextureTarget.Get());
            Test->TestTrue(TEXT("512 by 384"), Feed->SizeX == 512 && Feed->SizeY == 384);
        }

        int32 CountFeeds() const
        {
            int32 Count = 0;
            for (const UWorld* World : GetWorlds()) { Count += MomOn(World)->GetMonitor().GetFeed() ? 1 : 0; }
            return Count;
        }

        // Footprints

        /** The print that many before the last one. */
        static const FHouseFootprint& Newest(const UWorld* World, const int32 Back)
        {
            const int32 Count = Prints(World).GetStampedCount();
            constexpr int32 Size = HouseFootprintTuning::MaxDecals;
            return Prints(World).GetPrints()[((Count - 1 - Back) % Size + Size) % Size];
        }

        static void ClearTracks(UWorld* World)
        {
            for (int32 Index = 0; Index < HouseFootprintTuning::MaxDecals; ++Index)
            {
                Prints(World).Stamp(FVector(0, 0, -5000), FVector::ForwardVector, Index % 2 == 0, 1.f, EHouseSpillKind::Mud);
            }
        }

        void CheckTracks(const UWorld* World, const float Strength) const
        {
            bool bGood = true, bAlternating = true, bOnFloor = true;
            for (int32 Back = 0; Back < 3; ++Back)
            {
                const FHouseFootprint& Print = Newest(World, Back);
                bGood &= Print.Kind == EHouseSpillKind::Flour && FMath::IsNearlyEqual(Print.Strength, Strength);
                bAlternating &= Back == 0 || Print.bLeft != Newest(World, Back - 1).bLeft;
                bOnFloor &= FMath::Abs(Print.Place.Z) < 6.0;
            }
            Test->TestTrue(TEXT("White with flour, and as strong as they should be"), bGood);
            Test->TestTrue(TEXT("Left, right, left"), bAlternating);
            Test->TestTrue(TEXT("On the floor"), bOnFloor);
        }

        static int32 CountDecals(const UWorld* World, const bool bShownOnly)
        {
            int32 Count = 0;
            for (TActorIterator<AActor> It(World); It; ++It)
            {
                if (It->IsA<AHouseSpill>()) { continue; }
                It->ForEachComponent<UDecalComponent>(false, [&Count, bShownOnly](const UDecalComponent* Decal)
                {
                    const UMaterialInstance* Ink = Cast<UMaterialInstance>(Decal->GetDecalMaterial());
                    Count += Ink && Ink->Parent && Ink->Parent->GetName() == TEXT("M_Footprint") && (!bShownOnly || Decal->IsVisible()) ? 1 : 0;
                });
            }
            return Count;
        }

        void CheckRing(UWorld* World) const
        {
            constexpr int32 Size = HouseFootprintTuning::MaxDecals;
            const FHouseFootprint* const Where = Prints(World).GetPrints().GetData();
            for (int32 Index = 0; Index < 4 * Size + 7; ++Index)
            {
                Prints(World).Stamp(FVector(Index, 0, 0), FVector::ForwardVector, Index % 2 == 0, 1.f, EHouseSpillKind::Paint);
            }
            Test->TestEqual(TEXT("Two hundred prints fit in 48 places"), Prints(World).GetPrints().Num(), Size);
            Test->TestEqual(TEXT("which never move"), Prints(World).GetPrints().GetData(), Where);
            Test->TestTrue(TEXT("with 48 decals"), Prints(World).CountDecals() == Size && CountDecals(World, false) == Size && CountDecals(World, true) == Size);
            Test->TestTrue(TEXT("and the last ones in them"), Newest(World, 0).Place.X > 4 * Size && Newest(World, Size - 1).Place.X > 3 * Size);
        }

        // Switches

        static AHouseLightSwitch* FindSwitch(UWorld* World, const int32 Room)
        {
            for (TActorIterator<AHouseLightSwitch> It(World); It; ++It) { if (It->GetRoom() == Room) { return *It; } }
            return nullptr;
        }

        static void ForEachLamp(const UWorld* World, const TFunctionRef<void(const ULocalLightComponent&, int32)> Visit)
        {
            for (TActorIterator<ALight> It(World); It; ++It)
            {
                const ULocalLightComponent* Lamp = Cast<ULocalLightComponent>(It->GetLightComponent());
                if (Lamp && !It->ActorHasTag(HouseRooms::AlwaysLitTag)) { Visit(*Lamp, HouseRooms::FindIndex(Lamp->GetComponentLocation())); }
            }
        }

        void NoteLamps(const UWorld* World)
        {
            ForEachLamp(World, [this](const ULocalLightComponent& Lamp, int32) { Bright.Add(&Lamp, Lamp.Intensity); });
        }

        /** On every machine the lamps of these rooms are dark and all others as bright as they were. */
        void CheckLamps(const uint32 Off) const
        {
            for (const UWorld* World : GetWorlds())
            {
                int32 Wrong = 0, Dark = 0;
                ForEachLamp(World, [&](const ULocalLightComponent& Lamp, const int32 Room)
                {
                    const bool bOff = Off == MAX_uint32 || (Room != INDEX_NONE && (Off & (1u << Room)));
                    Dark += bOff ? 1 : 0;
                    Wrong += FMath::IsNearlyEqual(Lamp.Intensity, bOff ? 0.f : Bright.FindRef(&Lamp), 0.01f) ? 0 : 1;
                });
                Test->TestEqual(TEXT("Lamps that are not as they should be"), Wrong, 0);
                Test->TestTrue(TEXT("Some of them are off"), Off == 0u || Dark > 0);
            }
        }

        /** Every switch is flat on a wall, within reach of a kid and works a lamp; every door has its doorway and every spill lies flat. */
        void CheckHouse() const
        {
            TSet<int32> Rooms;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseDetectiveTest), false);
            for (TActorIterator<AHouseLightSwitch> It(Server); It; ++It)
            {
                const FString Name = It->GetActorLabel();
                const FVector Out = It->GetActorForwardVector(), At = It->GetActorLocation();
                Query.ClearIgnoredSourceObjects();
                Query.AddIgnoredActor(*It);
                Test->TestTrue(Name + TEXT(" has a room of its own"), It->GetRoom() != INDEX_NONE && !Rooms.Contains(It->GetRoom()));
                Rooms.Add(It->GetRoom());
                FHitResult Wall;
                Test->TestTrue(Name + TEXT(" is on a wall"), Server->LineTraceSingleByChannel(Wall, At + Out * 12.0, At - Out * 6.0, ECC_Visibility, Query) &&
                    FMath::Abs(Wall.Distance - 12.f) < 1.f && FVector::DotProduct(Wall.ImpactNormal, Out) > 0.99);
                bool bReachable = false;
                for (const double Turn : {0.0, 40.0, -40.0, 65.0, -65.0})
                {
                    FHitResult Floor;
                    const FVector Stand = At + Out.RotateAngleAxis(Turn, FVector::UpVector) * 125.0;
                    bReachable |= Server->LineTraceSingleByChannel(Floor, Stand, Stand - FVector(0, 0, 260), ECC_Visibility, Query) && At.Z - Floor.ImpactPoint.Z < 210.0 &&
                        !Server->OverlapBlockingTestByProfile(Floor.ImpactPoint + FVector(0, 0, 70), FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(30.f, 62.f), Query) &&
                        !Server->LineTraceTestByChannel(Floor.ImpactPoint + FVector(0, 0, 200), It->GetInteractPoint(), ECC_Visibility, Query);
                }
                Test->TestTrue(Name + TEXT(" can be reached"), bReachable);
                int32 Lamps = 0;
                ForEachLamp(Server, [&](const ULocalLightComponent&, const int32 Room) { Lamps += Room == It->GetRoom() ? 1 : 0; });
                Test->TestTrue(Name + TEXT(" has a lamp"), Lamps > 0);
            }
            Test->TestTrue(TEXT("Every major room has a switch"), Rooms.Num() >= 12);

            TSet<EHouseSpillKind> Kinds;
            int32 Spills = 0;
            for (TActorIterator<AHouseSpill> It(Server); It; ++It)
            {
                ++Spills;
                Kinds.Add(It->Kind);
                FHitResult Floor;
                Test->TestTrue(It->GetActorLabel() + TEXT(" lies on the floor"), Server->LineTraceSingleByChannel(Floor, It->GetActorLocation() + FVector(0, 0, 40),
                    It->GetActorLocation() - FVector(0, 0, 40), ECC_Visibility) && FMath::Abs(Floor.ImpactPoint.Z - It->GetActorLocation().Z) < 5.0 && It->GetActorForwardVector().Z < -0.999);
            }
            Test->TestTrue(TEXT("Five spills of four kinds"), Spills == 5 && Kinds.Num() == 4);

            for (AHouseLatchDoor* Each : AHouseLatchDoor::GetAll(Server))
            {
                Query.ClearIgnoredSourceObjects();
                Query.AddIgnoredActor(Each);
                const FTransform& At = Each->GetActorTransform();
                const float Half = 0.5f * Each->Width;
                bool bClear = true, bJambs = true;
                for (const double Height : {60.0, 200.0, 380.0})
                {
                    const FVector Middle = At.TransformPosition(FVector(Each->Track, 0, Height));
                    for (const double Side : {-1.0, 1.0})
                    {
                        const FVector Along = At.TransformVector(FVector(0, Side, 0));
                        bClear &= !Server->LineTraceTestByChannel(Middle, Middle + Along * (Half - 3.0), ECC_Visibility, Query);
                        // The garden door shuts against its glass half, which runs on a track of its own.
                        bJambs &= Server->SweepTestByChannel(Middle, Middle + Along * (Half + 20.0), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(26.f), Query);
                    }
                }
                Test->TestTrue(Each->GetActorLabel() + TEXT(" fits its doorway"), bClear && bJambs);
                Test->TestFalse(Each->GetActorLabel() + TEXT(" is open to begin with"), Each->IsLatched() || Each->IsShut());
            }
        }

        // Latches

        /** The one between the kitchen and the hallway. */
        static AHouseLatchDoor* Door(const UWorld* World)
        {
            for (AHouseLatchDoor* Each : AHouseLatchDoor::GetAll(World))
            {
                if (FVector::Dist2D(Each->GetActorLocation(), FVector(500, 1480, 0)) < 50.0) { return Each; }
            }
            return nullptr;
        }

        static int32 CountLatched(const UWorld* World)
        {
            int32 Count = 0;
            for (const AHouseLatchDoor* Each : AHouseLatchDoor::GetAll(World)) { Count += Each->IsLatched() ? 1 : 0; }
            return Count;
        }

        /** Whether a kid's body is stopped on the way through. */
        static bool IsBlocked(const UWorld* World)
        {
            FHitResult Hit;
            return World->SweepSingleByObjectType(Hit, FVector(500, 1390, 75), FVector(500, 1570, 75), FQuat::Identity,
                FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), FCollisionShape::MakeCapsule(28.f, 60.f)) ||
                World->SweepSingleByProfile(Hit, FVector(500, 1390, 75), FVector(500, 1570, 75), FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(28.f, 60.f));
        }

        int32 HostId = INDEX_NONE;
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        /** Mom's body on the server, whoever plays her. */
        AHouseSeeker* Keeper = nullptr;
        TWeakObjectPtr<const AHouseNannyCam> Oldest;
        TMap<const ULocalLightComponent*, float> Bright;
        bool bPutUp = false;
        int32 FramesBefore = 0;
        float WalkSpeed = 0.f;
        double SneakedSeconds = 0.0;
        double PressedAt = 0.0;
        double CoatedAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseDetectiveTest, "MomsSlipper.Detective.NannyCamFootprintsAndSwitches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseDetectiveTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseDetectiveTest::FDriveDetective>(this));
    return true;
}

#endif
