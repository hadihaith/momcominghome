#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HousePlayTest.h"
#include "HouseSlapstick.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"

namespace HouseLag
{
    using namespace HousePlayTest;

    const FString SpotName = TEXT("Under the couch");

    AHouseSpot* FindSpot(const UWorld* World)
    {
        for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(World))
        {
            if (Spot->SpotName == SpotName) { return Spot; }
        }
        return nullptr;
    }

    /** A host and two remote clients on 60 ms connections, one of each leaving at the worst moment and one joining in the dark. */
    class FDriveLaggyRound final : public HousePlayTest::FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    AddLag();
                    Captive = LocalId(Clients[0]);
                    Rescuer = LocalId(Clients[1]);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 1.5f;
                    Mode->ChaosSeconds = 8.f;
                    Mode->HuntSeconds = 170.f;
                    State->GetChaos()->SetEventsEnabled(false);
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the round starts and both clients get a body");
                if (State->Round.Phase == EHousePhase::Chaos && Kid(Server, Captive) && Kid(ClientOf(Captive), Captive) && Kid(ClientOf(Rescuer), Rescuer))
                {
                    const AHouseSpot* Spot = FindSpot(Server);
                    for (UWorld* World : {Server, ClientOf(Captive)})
                    {
                        Place(*Kid(World, Captive), FVector(Spot->GetExitLocation().X, Spot->GetExitLocation().Y, 0));
                    }
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("a remote kid hides with E");
                // The new body's input needs a moment to be hooked up.
                if (!bPressed && FPlatformTime::Seconds() - StepStarted > 1.0 && Kid(ClientOf(Captive), Captive)->FindNearbySpot() == FindSpot(ClientOf(Captive)))
                {
                    Press(*Player(Captive));
                    bPressed = true;
                }
                if (Everywhere([this](UWorld* World) { return Kid(World, Captive) && Kid(World, Captive)->IsHiding() && Kid(World, Captive)->HideSpot == FindSpot(World); }))
                {
                    bPressed = false;
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("Mom arrives and everyone hears the sneeze");
                if (State->Round.Phase == EHousePhase::Hunt && Mom)
                {
                    if (!bPressed) { FindSpot(Server)->NotifySneeze(false); bPressed = true; }
                    if (Everywhere([](UWorld* World) { return FindSpot(World)->HasActiveSneezeAlert(World->GetTimeSeconds()); }))
                    {
                        bPressed = false;
                        Press(*Player(Captive));
                        ++Step;
                    }
                }
                break;
            case 4:
                Waiting = TEXT("the kid climbs out on every machine");
                if (Everywhere([this](UWorld* World) { return Kid(World, Captive) && !Kid(World, Captive)->HideSpot; }))
                {
                    if (!BonkAndCarry(Captive)) { return true; }
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("the carried kid is put in the playpen");
                bPressed |= Everywhere([this](UWorld* World) { return Kid(World, Captive)->Detention == EHouseDetention::Carried; });
                if (bPressed && DropInPlaypen())
                {
                    bPressed = false;
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("the lock answers the remote rescuer");
                if (Everywhere([this](UWorld* World) { return Kid(World, Captive)->Detention == EHouseDetention::Caged; }) && StartRescue(Rescuer))
                {
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("a wrong note sets off the alarm everywhere");
                if (const FLullabyLockRepState& Lock = AHouseCage::FindAny(ClientOf(Rescuer))->GetLockData();
                    !bPressed && Lock.State == EPlaypenLockState::AwaitingInput && !Lock.Sequence.IsEmpty())
                {
                    Player(Rescuer)->SubmitRescueInput(Lock.Sequence[0] % 3 + 1);
                    bPressed = true;
                }
                if (Everywhere([](UWorld* World) { return AHouseCage::FindAny(World)->HasActiveMomAlert(World->GetTimeSeconds()); }))
                {
                    bPressed = false;
                    AlarmAt = FPlatformTime::Seconds();
                    Test->TestTrue(TEXT("The power goes out"), State->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                    ++Step;
                }
                break;
            case 8:
                Waiting = TEXT("a third client joins in the dark");
                // Well after the sneeze and the alarm, so either one playing for the newcomer is a replay.
                if (!bPressed && FPlatformTime::Seconds() - AlarmAt > 3.0)
                {
                    GEditor->RequestLateJoin();
                    bPressed = true;
                }
                if (Clients.Num() == 3 && State->PlayerArray.Num() == 4)
                {
                    for (UWorld* World : Clients)
                    {
                        const int32 Id = LocalId(World);
                        if (Id != INDEX_NONE && Id != Captive && Id != Rescuer) { Newcomer = Id; }
                    }
                    if (Newcomer != INDEX_NONE && ClientOf(Newcomer) && Kid(ClientOf(Newcomer), Newcomer) && Kid(ClientOf(Newcomer), Captive) &&
                        Hud(ClientOf(Newcomer)).GetView().Kids.Num() == 3 &&
                        UHouseChaosEventComponent::Get(ClientOf(Newcomer)) && UHouseChaosEventComponent::Get(ClientOf(Newcomer))->GetAppliedDarkness() >= 1.f)
                    {
                        bPressed = false;
                        CheckNewcomer(ClientOf(Newcomer));
                        AddLag();
                        ++Step;
                    }
                }
                break;
            case 9:
                Waiting = TEXT("the rescuer starts again");
                if (StartRescue(Rescuer)) { ++Step; }
                break;
            case 10:
                Waiting = TEXT("the rescuer drops out with a hand on the lock");
                if (!bPressed && AHouseCage::FindAny(Server)->GetActiveRescuer())
                {
                    Player(Rescuer)->ConsoleCommand(TEXT("disconnect"));
                    bPressed = true;
                }
                if (bPressed && State->PlayerArray.Num() == 3 && AHouseCage::FindAny(Server)->GetLockData().State == EPlaypenLockState::Idle &&
                    Everywhere([this](UWorld* World) { return !Hud(World).GetView().FindKid(Rescuer) && Hud(World).GetView().Kids.Num() == 2; }))
                {
                    bPressed = false;
                    Test->TestEqual(TEXT("The hunt goes on without them"), State->Round.Phase, EHousePhase::Hunt);
                    Test->TestEqual(TEXT("Only the newcomer is still loose"), State->Round.HidersRemaining, 1);
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("the newcomer can use the lock at once");
                if (StartRescue(Newcomer)) { ++Step; }
                break;
            case 12:
                Waiting = TEXT("the newcomer frees the captive");
                if (const FLullabyLockRepState& Lock = AHouseCage::FindAny(ClientOf(Newcomer))->GetLockData();
                    !bPressed && Lock.State == EPlaypenLockState::AwaitingInput && Lock.Sequence.Num() >= 3)
                {
                    for (const uint8 Note : Lock.Sequence) { Player(Newcomer)->SubmitRescueInput(Note); }
                    bPressed = true;
                }
                if (Everywhere([this](UWorld* World) { return Kid(World, Captive)->Detention == EHouseDetention::Free; }))
                {
                    bPressed = false;
                    Test->TestEqual(TEXT("Both kids are loose again"), State->Round.HidersRemaining, 2);
                    if (!BonkAndCarry(Newcomer)) { return true; }
                    ++Step;
                }
                break;
            case 13:
                Waiting = TEXT("the carried kid drops out of Mom's arms");
                if (!bPressed && Everywhere([this](UWorld* World) { return Kid(World, Newcomer) && Kid(World, Newcomer)->Detention == EHouseDetention::Carried; }))
                {
                    Player(Newcomer)->ConsoleCommand(TEXT("disconnect"));
                    bPressed = true;
                }
                // The freed kid cannot be bonked again until the jailbreak grace runs out.
                if (bPressed && State->PlayerArray.Num() == 2 && !Mom->CarriedKid && !Kid(Server, Captive)->HasJailbreakGrace())
                {
                    const TActorIterator<AHouseSeeker> Seen(ClientOf(Captive));
                    if (Seen && !Seen->CarriedKid)
                    {
                        bPressed = false;
                        Test->TestEqual(TEXT("The hunt goes on with one kid"), State->Round.Phase, EHousePhase::Hunt);
                        Test->TestTrue(TEXT("Mom can move and throw again"), Mom->DetentionCheckAllowed());
                        if (!BonkAndCarry(Captive)) { return true; }
                        ++Step;
                    }
                }
                break;
            case 14:
                Waiting = TEXT("the last kid is locked up");
                if (DropInPlaypen()) { ++Step; }
                break;
            case 15:
                Waiting = TEXT("Mom wins and the slow motion ends on every machine");
                if (Everywhere([](UWorld* World)
                {
                    const AHouseGameState* Seen = World->GetGameState<AHouseGameState>();
                    return Seen->Round.Phase == EHousePhase::Results && Seen->Round.bMomWon && !TActorIterator<AHouseHider>(World) &&
                        UGameplayStatics::GetGlobalTimeDilation(World) == 1.f && UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() == 0.f;
                }))
                {
                    Host->ResultsPlayAgain();
                    ++Step;
                }
                break;
            case 16:
                Waiting = TEXT("Play Again gives the last client a fresh round");
                if (State->Round.Phase == EHousePhase::Chaos && Kid(ClientOf(Captive), Captive) &&
                    Everywhere([this](UWorld* World) { return Kid(World, Captive) && Kid(World, Captive)->Detention == EHouseDetention::Free; }))
                {
                    Test->TestTrue(TEXT("Time, lights and lock are back to normal"), Everywhere([](UWorld* World)
                    {
                        return UGameplayStatics::GetGlobalTimeDilation(World) == 1.f && UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() == 0.f &&
                            AHouseCage::FindAny(World)->GetLockData().State == EPlaypenLockState::Idle && FindSpot(World)->GetSpotState() == EHidingSpotState::Empty;
                    }));
                    UE_LOG(LogTemp, Display, TEXT("House play test passed step %d: %s"), Step, *Waiting);
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        /** True once the lock has accepted this remote kid. */
        bool StartRescue(const int32 Id)
        {
            const FVector Gate = AHouseCage::FindAny(Server)->GetActorTransform().TransformPosition({295, 65, 0});
            const FLullabyLockRepState& Lock = AHouseCage::FindAny(Server)->GetLockData();
            if (AHouseCage::FindAny(Server)->GetActiveRescuer() == Kid(Server, Id) && Lock.State != EPlaypenLockState::CooldownPenalty) { return true; }
            if (FPlatformTime::Seconds() - LastPress > 0.5)
            {
                LastPress = FPlatformTime::Seconds();
                for (UWorld* World : {Server, ClientOf(Id)}) { Place(*Kid(World, Id), Gate); }
                Player(Id)->RequestStartRescue();
            }
            return false;
        }

        /** This machine's HUD, brought up to date. */
        const SHouseGameplayHUD& Hud(UWorld* World) const
        {
            const TSharedPtr<SHouseGameplayHUD>& Widget = CastChecked<AHouseHUD>(World->GetFirstPlayerController()->GetHUD())->GetGameplayWidget();
            check(Widget);
            Widget->Refresh(0.001f);
            return *Widget;
        }

        void CheckNewcomer(UWorld* World) const
        {
            const double Now = World->GetTimeSeconds();
            Test->TestEqual(TEXT("The newcomer sees the hunt"), World->GetGameState<AHouseGameState>()->Round.Phase, EHousePhase::Hunt);
            Test->TestEqual(TEXT("The newcomer sees who is locked up"), Kid(World, Captive)->Detention, EHouseDetention::Caged);
            const SHouseGameplayHUD& Shown = Hud(World);
            const FHouseKidPip* Pip = Shown.GetView().FindKid(Captive);
            Test->TestTrue(TEXT("The newcomer's clock row shows the captive behind bars"), Pip && Pip->Status == EHouseKidStatus::Caged);
            Test->TestFalse(TEXT("The newcomer does not hear an old sneeze"), FindSpot(World)->HasActiveSneezeAlert(Now));
            Test->TestFalse(TEXT("The newcomer does not hear an old alarm"), AHouseCage::FindAny(World)->HasActiveMomAlert(Now));
            for (const APlayerState* Each : World->GetGameState<AHouseGameState>()->PlayerArray)
            {
                const AHousePlayerState* OnServer = nullptr;
                for (const APlayerState* Other : State->PlayerArray)
                {
                    if (Other->GetPlayerId() == Each->GetPlayerId()) { OnServer = Cast<AHousePlayerState>(Other); }
                }
                Test->TestTrue(TEXT("The newcomer sees everybody's colour"), OnServer && CastChecked<AHousePlayerState>(Each)->ColorIndex == OnServer->ColorIndex);
            }
        }

        int32 Captive = INDEX_NONE;
        int32 Rescuer = INDEX_NONE;
        int32 Newcomer = INDEX_NONE;
        double AlarmAt = 0.0;
        double LastPress = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseLagTest, "MomsSlipper.ListenServer.LagDropoutsAndLateJoin",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseLagTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseLag::FDriveLaggyRound>(this));
    return true;
}

#endif
