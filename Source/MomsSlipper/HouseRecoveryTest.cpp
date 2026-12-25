#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseGameInstance.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseLobbyWidget.h"
#include "HousePlayTest.h"
#include "HouseToast.h"
#include "HouseVoice.h"
#include "HouseVoiceClips.h"
#include "HouseVoiceTestTools.h"
#include "Kismet/GameplayStatics.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"

/** The private parts of the session that the recovery test needs to reach. */
struct FHouseRecoveryTestAccess
{
    static void Fail(UHouseGameInstance& Instance, UWorld* World, const ENetworkFailure::Type Type)
    {
        Instance.NetworkFailed(World, World->GetNetDriver(), Type, FString());
    }

    static void FailTravel(UHouseGameInstance& Instance, UWorld* World) { Instance.TravelFailed(World, ETravelFailure::ClientTravelFailure, FString()); }

    /** A LAN session on the Null subsystem, standing in for the Steam lobby a dropped guest would still hold. */
    static bool MakeStaleSession(UHouseGameInstance& Instance)
    {
        Instance.bUsingLan = true;
        const IOnlineSessionPtr Sessions = Instance.GetSessions();
        FOnlineSessionSettings Settings;
        Settings.bIsLANMatch = true;
        Settings.NumPublicConnections = 4;
        return Sessions && Sessions->CreateSession(0, NAME_GameSession, Settings) && Sessions->GetNamedSession(NAME_GameSession);
    }

    static bool HasSession(UHouseGameInstance& Instance)
    {
        const IOnlineSessionPtr Sessions = Instance.GetSessions();
        return Sessions && Sessions->GetNamedSession(NAME_GameSession);
    }

    static void EndLan(UHouseGameInstance& Instance) { Instance.bUsingLan = false; }

    /** A join to an address that never answers, with the watchdog wound down from 15 seconds so the test need not wait. */
    static void JoinNowhere(UHouseGameInstance& Instance, const double Deadline)
    {
        Instance.ConnectToLobby(TEXT("10.255.255.1:7777"));
        Instance.JoinDeadline = FPlatformTime::Seconds() + Deadline;
    }

    /** The next house's drops are noticed, and an accepted invite is answered. */
    static bool IsHomeAgain(const UHouseGameInstance& Instance)
    {
        return Instance.bHomeReady && !Instance.bPendingMenuReturn && !Instance.IsRecoveringFromNetworkFailure();
    }

    static bool HasPendingConnection(UHouseGameInstance& Instance)
    {
        const FWorldContext* Context = Instance.GetWorldContext();
        return Context && Context->PendingNetGame;
    }
};

namespace HouseRecoveryTest
{
    using namespace HousePlayTest;
    using FAccess = FHouseRecoveryTestAccess;

    int32 CountToasts(const UWorld* World)
    {
        const UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(World);
        return Toasts ? Toasts->GetHistory().Num() : 0;
    }

    FString LastToast(const UWorld* World)
    {
        const UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(World);
        return Toasts && !Toasts->GetHistory().IsEmpty() ? Toasts->GetHistory().Last().Title : FString();
    }

    /** On the home screen alone: a join that hangs is given up by the watchdog, and by Esc. */
    class FDriveWatchdog final : public IAutomationLatentCommand
    {
    public:
        explicit FDriveWatchdog(FAutomationTestBase* InTest) : Test(InTest) {}

        virtual bool Update() override
        {
            if (FPlatformTime::Seconds() - StepStarted > 30.0)
            {
                Test->AddError(FString::Printf(TEXT("Timed out at step %d: %s"), Step, *Waiting));
                return true;
            }
            UWorld* World = nullptr;
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                if (Context.WorldType == EWorldType::PIE && Context.World() && Context.World()->HasBegunPlay()) { World = Context.World(); }
            }
            UHouseGameInstance* Instance = World ? World->GetGameInstance<UHouseGameInstance>() : nullptr;
            const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
            const AHouseHUD* Hud = Player ? Player->GetHUD<AHouseHUD>() : nullptr;
            if (!Instance || !Hud || !Hud->GetLobbyWidget())
            {
                return false;
            }
            const int32 Before = Step;
            switch (Step)
            {
            case 0:
                Waiting = TEXT("the home screen");
                FAccess::JoinNowhere(*Instance, 1.0);
                Test->TestTrue(TEXT("The join is on its way"), Instance->IsJoining() && Instance->IsLobbyBusy());
                ++Step;
                break;
            case 1:
                Waiting = TEXT("the travel to a silent house starts");
                if (FAccess::HasPendingConnection(*Instance))
                {
                    // Nothing paints without a renderer, so the bound visibilities are brought up to date by hand.
                    Hud->GetLobbyWidget()->SlatePrepass(1.f);
                    Test->TestNotNull(TEXT("The home screen offers CANCEL JOIN"), FindLabel(Hud->GetLobbyWidget(), TEXT("CANCEL JOIN")).Get());
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the watchdog gives the join up");
                if (!Instance->IsJoining())
                {
                    Test->TestFalse(TEXT("The lobby buttons are free again"), Instance->IsLobbyBusy());
                    Test->TestFalse(TEXT("No connection is left pending"), FAccess::HasPendingConnection(*Instance));
                    Test->TestEqual(TEXT("The toast says what happened"), LastToast(World), FString(TEXT("Connection timed out while joining house.")));
                    Test->TestEqual(TEXT("and so does the status line"), Instance->GetLobbyStatus(), FString(TEXT("Connection timed out while joining house.")));
                    Test->TestTrue(TEXT("The recovery is over: the next house is watched, and invites are answered"), FAccess::IsHomeAgain(*Instance));
                    FAccess::JoinNowhere(*Instance, UHouseGameInstance::JoinWatchdogSeconds);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("a second join starts");
                if (FAccess::HasPendingConnection(*Instance))
                {
                    Hud->GetLobbyWidget()->SlatePrepass(1.f);
                    Test->TestTrue(TEXT("CANCEL JOIN gives it up at once"), ClickLabelled(Hud->GetLobbyWidget(), TEXT("CANCEL JOIN")));
                    Test->TestFalse(TEXT("leaving nothing busy"), Instance->IsJoining() || Instance->IsLobbyBusy() || FAccess::HasPendingConnection(*Instance));
                    Test->TestEqual(TEXT("with its own toast"), LastToast(World), FString(TEXT("Join cancelled.")));
                    Test->TestTrue(TEXT("and home for good"), FAccess::IsHomeAgain(*Instance));
                    ++Step;
                }
                break;
            default:
                return true;
            }
            if (Step != Before) { StepStarted = FPlatformTime::Seconds(); }
            return false;
        }

    private:
        FAutomationTestBase* Test;
        int32 Step = 0;
        FString Waiting;
        double StepStarted = FPlatformTime::Seconds();
    };

    /**
     * A host and two guests in a match. The first guest drops hard, during slow motion with the menu open; the second
     * rides out a lag spike, then the host leaves politely and the second guest is home inside a second.
     */
    class FDriveRecovery final : public FRoundDriver
    {
    public:
        explicit FDriveRecovery(FAutomationTestBase* InTest) : FRoundDriver(InTest) {}

        virtual bool Update() override
        {
            if (!bStarted)
            {
                bStarted = true;
                StepStarted = FPlatformTime::Seconds();
            }
            // Once the host has left there is no listen server for the round driver to find.
            return Step < 6 ? FRoundDriver::Update() : AfterHostLeft();
        }

    private:
        UHouseGameInstance* InstanceOf(const UWorld* World) const { return World ? World->GetGameInstance<UHouseGameInstance>() : nullptr; }
        AHouseHUD* HudOf(const int32 Id) const { return Player(Id)->GetHUD<AHouseHUD>(); }

        /** The staying guest's machine drops every packet from the host, as on a bad Wi-Fi moment, or stops dropping them. */
        void Quiet(const bool bQuiet) const
        {
            FPacketSimulationSettings Settings;
            Settings.PktIncomingLoss = bQuiet ? 100 : 0;
            ClientOf(Staying)->GetNetDriver()->SetPacketSimulationSettings(Settings);
        }

        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    Dropped = LocalId(Clients[0]);
                    Staying = LocalId(Clients[1]);
                    TArray<float> Speech = HouseVoiceTest::MakeSpeech(2.f, 48000, 0.5f, 0.2f, 0.2f);
                    Test->TestTrue(TEXT("The first guest records a clip"), UHouseVoiceClips::Get(ClientOf(Dropped))->KeepRecording(EHouseVoiceEvent::Kid_Cry, Speech, 48000));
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
                Waiting = TEXT("the hunt begins");
                if (State->Round.Phase == EHousePhase::Hunt && HudOf(Dropped)->CanOpenPause())
                {
                    UWorld* World = ClientOf(Dropped);
                    UHouseGameInstance& Instance = *InstanceOf(World);
                    DroppedInstance = &Instance;
                    Test->TestTrue(TEXT("The guest holds a session the drop will leave behind"), FAccess::MakeStaleSession(Instance));
                    UGameplayStatics::SetGlobalTimeDilation(World, 0.25f);
                    HudOf(Dropped)->OpenPause();
                    const int32 ToastsBefore = CountToasts(World);
                    // The same drop, reported three times in one frame, as the engine does.
                    FAccess::Fail(Instance, World, ENetworkFailure::ConnectionLost);
                    FAccess::Fail(Instance, World, ENetworkFailure::ConnectionTimeout);
                    FAccess::FailTravel(Instance, World);
                    Test->TestEqual(TEXT("Recovery runs once: one toast"), CountToasts(World), ToastsBefore + 1);
                    Test->TestEqual(TEXT("in plain words"), LastToast(World), FString(TEXT("The Host left the house.")));
                    Test->TestTrue(TEXT("The guest is recovering"), Instance.IsRecoveringFromNetworkFailure());
                    Test->TestEqual(TEXT("Every recorded byte is wiped"), UHouseVoiceClips::Get(World)->GetHeldBytes(), 0ll);
                    Test->TestEqual(TEXT("The slow motion is over"), UGameplayStatics::GetGlobalTimeDilation(World), 1.f);
                    Test->TestFalse(TEXT("Nothing is paused"), World->IsPaused());
                    Test->TestFalse(TEXT("The menu is gone"), HudOf(Dropped)->IsPauseOpen());
                    Test->TestTrue(TEXT("The HUD steps aside for the home screen"), HudOf(Dropped)->IsResetForTitle());
                    Test->TestTrue(TEXT("with the cursor out"), Player(Dropped)->bShowMouseCursor);
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the dropped guest reaches its own home screen");
                if (DroppedInstance.IsValid() && DroppedInstance->GetWorld() && DroppedInstance->GetWorld()->GetNetMode() == NM_Standalone &&
                    DroppedInstance->GetWorld()->HasBegunPlay())
                {
                    UHouseGameInstance& Instance = *DroppedInstance;
                    Test->TestFalse(TEXT("The left-over session is destroyed"), FAccess::HasSession(Instance));
                    Test->TestFalse(TEXT("so Host and Join work on the next click"), Instance.IsLobbyBusy() || Instance.IsRecoveringFromNetworkFailure());
                    Test->TestEqual(TEXT("The home screen says why"), Instance.GetLobbyStatus(), FString(TEXT("The Host left the house.")));
                    Test->TestEqual(TEXT("at normal speed"), UGameplayStatics::GetGlobalTimeDilation(Instance.GetWorld()), 1.f);
                    FAccess::EndLan(Instance);
                    Quiet(true);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("the other guest notices the host has gone quiet");
                HudOf(Staying)->GetGameplayWidget()->Refresh(1.f / 60.f);
                if (HudOf(Staying)->GetGameplayWidget()->GetSignalChip().IsShowing())
                {
                    Test->TestTrue(TEXT("after at least two quiet seconds"), HudOf(Staying)->GetGameplayWidget()->GetView().HostSilenceSeconds > 2.f);
                    Quiet(false);
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("the warning goes as soon as the host is heard again");
                HudOf(Staying)->GetGameplayWidget()->Refresh(1.f / 60.f);
                if (!HudOf(Staying)->GetGameplayWidget()->GetSignalChip().IsShowing())
                {
                    Test->TestTrue(TEXT("The host never shows the warning"), !Host->GetHUD<AHouseHUD>()->GetGameplayWidget() ||
                        Host->GetHUD<AHouseHUD>()->GetGameplayWidget()->GetView().HostSilenceSeconds == 0.f);
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("the host leaves the match");
                StayingInstance = InstanceOf(ClientOf(Staying));
                LeftAt = FPlatformTime::Seconds();
                InstanceOf(Server)->LeaveLobby();
                ++Step;
                break;
            default:
                return true;
            }
            return false;
        }

        bool AfterHostLeft()
        {
            Waiting = TEXT("the remaining guest is home after the host left");
            if (FPlatformTime::Seconds() - StepStarted > 25.0)
            {
                Test->AddError(FString::Printf(TEXT("Timed out at step %d: %s"), Step, *Waiting));
                return true;
            }
            UWorld* World = StayingInstance.IsValid() ? StayingInstance->GetWorld() : nullptr;
            if (!World || World->GetNetMode() != NM_Standalone || !World->HasBegunPlay())
            {
                return false;
            }
            const double Took = FPlatformTime::Seconds() - LeftAt;
            Test->TestTrue(FString::Printf(TEXT("The guest is home within a second, not a timeout (%.2f s)"), Took), Took < 1.0);
            Test->TestEqual(TEXT("and is told the host closed the lobby"), StayingInstance->GetLobbyStatus(), FString(TEXT("The Host closed the lobby.")));
            Test->TestEqual(TEXT("with a toast"), LastToast(World), FString(TEXT("The Host closed the lobby.")));
            Test->TestFalse(TEXT("ready to host or join again"), StayingInstance->IsLobbyBusy() || StayingInstance->IsRecoveringFromNetworkFailure());
            return true;
        }

        bool bStarted = false;
        int32 Dropped = INDEX_NONE;
        int32 Staying = INDEX_NONE;
        double LeftAt = 0.0;
        TWeakObjectPtr<UHouseGameInstance> DroppedInstance;
        TWeakObjectPtr<UHouseGameInstance> StayingInstance;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseRecoveryTest, "MomsSlipper.Network.RecoveryAndCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHouseRecoveryTest::RunTest(const FString& Parameters)
{
    const auto Says = [this](const ENetworkFailure::Type Type, const TCHAR* Reason, const TCHAR* Expected)
    {
        TestEqual(FString::Printf(TEXT("%s reads as '%s'"), ENetworkFailure::ToString(Type), Expected),
            UHouseGameInstance::DescribeNetworkFailure(Type, Reason), FString(Expected));
    };
    Says(ENetworkFailure::PendingConnectionFailure, HouseBanRefusal, HouseBanRefusal);
    Says(ENetworkFailure::ConnectionLost, TEXT(""), TEXT("The Host left the house."));
    Says(ENetworkFailure::FailureReceived, TEXT(""), TEXT("The Host left the house."));
    Says(ENetworkFailure::ConnectionTimeout, TEXT(""), TEXT("Lost connection to the Host (Timed Out)."));
    Says(ENetworkFailure::PendingConnectionFailure, TEXT(""), TEXT("Couldn't reach that house. The lobby may have closed."));
    Says(ENetworkFailure::OutdatedClient, TEXT(""), TEXT("Game version mismatch — make sure everyone updated on Steam!"));
    Says(ENetworkFailure::OutdatedServer, TEXT(""), TEXT("Game version mismatch — make sure everyone updated on Steam!"));
    Says(ENetworkFailure::FailureReceived, TEXT("Server full."), TEXT("That house is already full!"));
    Says(ENetworkFailure::FailureReceived, HouseJoinCodeRefusal, HouseJoinCodeRefusal);
    TestEqual(TEXT("A failed travel reads plainly"), UHouseGameInstance::DescribeTravelFailure(ETravelFailure::ClientTravelFailure, FString()),
        FString(TEXT("Couldn't reach that house. The lobby may have closed.")));

    // Two sessions in a row: each applies its own play settings when it is about to start.
    using HousePlayTest::FRestorePlaySettings;
    FAutomationTestFramework& Framework = FAutomationTestFramework::Get();
    const TSharedRef<FRestorePlaySettings> Restore = MakeShared<FRestorePlaySettings>();
    const auto Session = [&Framework](const EPlayNetMode Net, const int32 Players, const TSharedRef<IAutomationLatentCommand>& Driver)
    {
        Framework.EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([Net, Players] { FRestorePlaySettings::Apply(Net, Players, true); return true; }));
        Framework.EnqueueLatentCommand(MakeShared<FEditorLoadMap>(TEXT("/Game/House/L_House")));
        Framework.EnqueueLatentCommand(MakeShared<FStartPIECommand>(false));
        Framework.EnqueueLatentCommand(Driver);
        Framework.EnqueueLatentCommand(MakeShared<FEndPlayMapCommand>());
    };
    Session(PIE_Standalone, 1, MakeShared<HouseRecoveryTest::FDriveWatchdog>(this));
    Session(PIE_ListenServer, 3, MakeShared<HouseRecoveryTest::FDriveRecovery>(this));
    Framework.EnqueueLatentCommand(Restore);
    return true;
}

#endif
