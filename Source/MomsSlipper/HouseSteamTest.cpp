#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseAchievements.h"
#include "HouseGameInstance.h"
#include "HouseHUD.h"
#include "HouseMischief.h"
#include "HousePlayTest.h"
#include "HouseSocialSettings.h"
#include "HouseSteam.h"
#include "HouseToast.h"
#include "HouseTutorial.h"
#include "HouseVoice.h"
#include "HouseVoiceClips.h"
#include "HouseVoiceTestTools.h"
#include "Misc/ConfigCacheIni.h"
#include "OnlineSessionSettings.h"

/** The private parts of the session and the kid that the Steam test needs to reach. */
struct FHouseSteamTestAccess
{
    static void OnInviteAccepted(UHouseGameInstance& Instance, const bool bSuccess) { Instance.OnInviteAccepted(bSuccess, 0, nullptr, FOnlineSessionSearchResult()); }
    static void InviteFailed(UHouseGameInstance& Instance, const FString& Problem) { Instance.InviteFailed(Problem); }
    static HouseSteam::FPresenceState Presence(UHouseGameInstance& Instance) { return Instance.DescribePresence(); }
    static void ClearBootLobby(UHouseGameInstance& Instance) { Instance.PendingBootSteamLobbyId = 0; Instance.bJoiningFriend = false; }
    static bool IsLeavingForInvite(const UHouseGameInstance& Instance) { return Instance.bLeavingForInvite; }
    static bool HasPendingInvite(const UHouseGameInstance& Instance) { return Instance.PendingInvite.IsValid(); }
    static void DropPendingInvite(UHouseGameInstance& Instance) { Instance.PendingInvite.Reset(); }

    /** Accepts a made-up invite, and stops it short of joining, which needs a real Steam lobby. */
    static void AcceptForTest(UHouseGameInstance& Instance)
    {
        Instance.AcceptInvite(FOnlineSessionSearchResult());
        Instance.bJoiningFriend = false;
    }

    /** As if the boot invite had been waiting for a Steam sign-in as long as a join may take. Play In Editor starts without the load event that marks the home screen ready. */
    static void WaitOutSteam(UHouseGameInstance& Instance)
    {
        Instance.bHomeReady = true;
        Instance.BootLobbyWaitStarted = FPlatformTime::Seconds() - UHouseGameInstance::JoinWatchdogSeconds - 1.0;
        Instance.TickOnline(0.f);
    }

    static void Fart(AHouseHider& Kid) { Kid.TriggerFartAuthority(); }
};

namespace HouseSteamTest
{
    using namespace HousePlayTest;
    using FAccess = FHouseSteamTestAccess;

    constexpr uint64 BootLobby = 109775241234567890ull;

    void ForgetAll(UHouseAchievementSubsystem& Achievements)
    {
        for (int32 Index = 0; Index < HouseAchievements::Count; ++Index) { Achievements.ForgetForTest(static_cast<EHouseAchievement>(Index)); }
    }

    bool LastToastIs(const UWorld* World, const FString& Title)
    {
        const UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(World);
        return Toasts && !Toasts->GetHistory().IsEmpty() && Toasts->GetHistory().Last().Title == Title;
    }

    /** The home screen and House Boot Camp, on one PC with no lobby. */
    class FDriveAlone final : public IAutomationLatentCommand
    {
    public:
        explicit FDriveAlone(FAutomationTestBase* InTest) : Test(InTest) {}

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
            UHouseAchievementSubsystem* Achievements = UHouseAchievementSubsystem::Get(World);
            if (!Instance || !Achievements || !World->GetFirstPlayerController())
            {
                return false;
            }
            const int32 Before = Step;
            switch (Step)
            {
            case 0:
                Waiting = TEXT("the home screen");
                if (!World->GetFirstPlayerController()->GetHUD<AHouseHUD>() || !World->GetFirstPlayerController()->GetHUD<AHouseHUD>()->GetGameplayWidget())
                {
                    return false;
                }
                ForgetAll(*Achievements);
                Instance->QueueBootLobby(TEXT("MomsSlipper.exe -log +connect_lobby 109775241234567890"));
                Test->TestEqual(TEXT("+connect_lobby queues the friend's lobby"), Instance->GetPendingBootLobby(), BootLobby);
                Test->TestEqual(TEXT("and the home screen says so"), Instance->GetLobbyStatus(), FString(TEXT("Joining friend's house...")));
                Test->TestTrue(TEXT("while the lobby buttons wait"), Instance->IsJoining());
                FAccess::OnInviteAccepted(*Instance, false);
                Test->TestEqual(TEXT("Steam's answer settles the boot invite"), Instance->GetPendingBootLobby(), 0ull);
                Test->TestTrue(TEXT("A closed lobby is explained on the status line"), Instance->GetLobbyStatus().StartsWith(TEXT("Lobby no longer exists.")));
                Test->TestTrue(TEXT("and with a toast"), LastToastIs(World, TEXT("Lobby no longer exists")));
                FAccess::InviteFailed(*Instance, TEXT("Lobby is full"));
                Test->TestTrue(TEXT("A full lobby gets its own toast"), LastToastIs(World, TEXT("Lobby is full")));
                FAccess::InviteFailed(*Instance, TEXT("Version mismatch"));
                Test->TestTrue(TEXT("So does another build of the game"), LastToastIs(World, TEXT("Version mismatch")) &&
                    Instance->GetLobbyStatus().Contains(TEXT("different versions")));
                FAccess::ClearBootLobby(*Instance);
                if (!Instance->IsOnlineServiceReady())
                {
                    Instance->QueueBootLobby(TEXT("+connect_lobby 109775241234567890"));
                    FAccess::WaitOutSteam(*Instance);
                    Test->TestTrue(TEXT("Without Steam a boot invite is given up, not waited on forever"), !Instance->IsJoining() &&
                        Instance->GetPendingBootLobby() == 0 && LastToastIs(World, TEXT("Steam is not signed in")));
                }
                Test->TestTrue(TEXT("Friends see the home screen"), FAccess::Presence(*Instance).Place == HouseSteam::EPlace::Home);
                Test->TestFalse(TEXT("No match achievement on the home screen"), Achievements->Unlock(EHouseAchievement::BankShot));
                Instance->PlayTutorial();
                ++Step;
                break;
            case 1:
                Waiting = TEXT("House Boot Camp opens");
                if (UHouseTutorialDirector::Get(World))
                {
                    Test->TestTrue(TEXT("Friends see the tutorial"), FAccess::Presence(*Instance).Place == HouseSteam::EPlace::Tutorial);
                    for (const EHouseAchievement Cheese : {EHouseAchievement::BankShot, EHouseAchievement::LegoTrap, EHouseAchievement::FaceFart,
                        EHouseAchievement::FirstWinMom, EHouseAchievement::ClutchRescue})
                    {
                        Test->TestFalse(FString::Printf(TEXT("%s is not for the tutorial"), HouseAchievements::GetInfo(Cheese).Id), Achievements->Unlock(Cheese));
                    }
                    const int32 Toasts = Achievements->GetToastCount();
                    Test->TestTrue(TEXT("House Trained unlocks in the tutorial"), Achievements->Unlock(EHouseAchievement::BootCamp));
                    Test->TestFalse(TEXT("once"), Achievements->Unlock(EHouseAchievement::BootCamp));
                    Test->TestEqual(TEXT("with one toast"), Achievements->GetToastCount(), Toasts + 1);
                    Test->TestTrue(TEXT("that names it"), LastToastIs(World, TEXT("House Trained")));
                    Test->TestEqual(TEXT("headed ACHIEVEMENT UNLOCKED!"), UHouseToastSubsystem::Get(World)->GetHistory().Last().Heading, FString(TEXT("ACHIEVEMENT UNLOCKED!")));
                    FString Saved;
                    GConfig->GetString(TEXT("/Script/MomsSlipper.Achievements"), TEXT("Unlocked"), Saved, GGameUserSettingsIni);
                    Test->TestTrue(TEXT("It is remembered in GameUserSettings"), Saved.Contains(TEXT("ACH_BOOT_CAMP")));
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

    /** A host and one remote kid: presence through the lobby and a match, real unlocks, and an invite taken mid-lobby. */
    class FDriveMatch final : public FRoundDriver
    {
    public:
        explicit FDriveMatch(FAutomationTestBase* InTest) : FRoundDriver(InTest), bPriorStreamer(FHouseSocialSettings::Get().bStreamerMode) {}

        virtual ~FDriveMatch() override
        {
            FHouseSocialSettings::Get().bStreamerMode = bPriorStreamer;
            FHouseSocialSettings::Get().Save();
        }

        /** Queued behind the home screen part, so its clock starts when its own session does. */
        virtual bool Update() override
        {
            if (!bStarted)
            {
                bStarted = true;
                StepStarted = FPlatformTime::Seconds();
            }
            return FRoundDriver::Update();
        }

    private:
        UHouseGameInstance* InstanceOf(const UWorld* World) const { return World ? World->GetGameInstance<UHouseGameInstance>() : nullptr; }

        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("the kid connects");
                if (Clients.Num() == 1 && State->PlayerArray.Num() == 2 && LocalId(Clients[0]) != INDEX_NONE)
                {
                    KidId = LocalId(Clients[0]);
                    HostAchievements = UHouseAchievementSubsystem::Get(Server);
                    KidAchievements = UHouseAchievementSubsystem::Get(Clients[0]);
                    ForgetAll(*HostAchievements);
                    ForgetAll(*KidAchievements);
                    UHouseGameInstance& Session = *InstanceOf(Server);
                    const HouseSteam::FPresenceState Lobby = FAccess::Presence(Session);
                    Test->TestTrue(TEXT("Friends see the lobby"), Lobby.Place == HouseSteam::EPlace::Lobby && Lobby.Players == 2 && Lobby.Capacity == 8);
                    FHouseSocialSettings::Get().bStreamerMode = true;
                    Test->TestTrue(TEXT("Streamer Mode reaches presence"), FAccess::Presence(Session).bStreamer);
                    FHouseSocialSettings::Get().bStreamerMode = false;
                    Test->TestFalse(TEXT("Nothing is unlocked in the warm-up lobby"), KidAchievements->Unlock(EHouseAchievement::LegoTrap));
                    if (!HouseSteam::IsOverlayEnabled())
                    {
                        Session.InviteFriends();
                        Test->TestTrue(TEXT("Without the overlay, the invite button says what to do instead"),
                            LastToastIs(Server, TEXT("Steam Overlay is disabled — use Copy Join Code instead!")));
                    }
                    TArray<float> Speech = HouseVoiceTest::MakeSpeech(2.f, 48000, 0.5f, 0.2f, 0.2f);
                    Test->TestTrue(TEXT("The kid records a lobby clip"), UHouseVoiceClips::Get(Clients[0])->KeepRecording(EHouseVoiceEvent::Kid_Cry, Speech, 48000));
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
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(Server, KidId) && Kid(ClientOf(KidId), KidId))
                {
                    Test->TestTrue(TEXT("Friends see the match"), FAccess::Presence(*InstanceOf(Server)).Place == HouseSteam::EPlace::Match &&
                        FAccess::Presence(*InstanceOf(ClientOf(KidId))).Place == HouseSteam::EPlace::Match);
                    PlaceKid(KidId, FVector(900, -750, 0));
                    Place(*Mom, FVector(-1400, 1400, 0));
                    Patch = AHouseLegoPatch::Spill(*Kid(Server, KidId));
                    Test->TestNotNull(TEXT("The kid spills Lego"), Patch.Get());
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("Mom treads on the kid's Lego");
                if (Patch.IsValid())
                {
                    Place(*Mom, Patch->GetActorLocation() + FVector(HouseMischiefTuning::LegoRadius - 30.0, 0, 0));
                }
                if (KidAchievements->IsUnlocked(EHouseAchievement::LegoTrap))
                {
                    Test->TestTrue(TEXT("War Crime toasts on the kid's own screen"), LastToastIs(ClientOf(KidId), TEXT("War Crime")));
                    PlaceKid(KidId, FVector(600, -300, 0));
                    Place(*Mom, FVector(560, -300, 0));
                    FAccess::Fart(*Kid(Server, KidId));
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("Mom walks into the kid's fart");
                if (KidAchievements->IsUnlocked(EHouseAchievement::FaceFart))
                {
                    Test->TestTrue(TEXT("Biological Warfare toasts"), LastToastIs(ClientOf(KidId), TEXT("Biological Warfare")));
                    KidToasts = KidAchievements->GetToastCount();
                    HouseAchievements::Award(Host->GetPlayerState<APlayerState>(), EHouseAchievement::BankShot);
                    // Every trigger again: Steam and the toast hear about each one only once.
                    HouseAchievements::Award(Kid(Server, KidId)->GetPlayerState(), EHouseAchievement::LegoTrap);
                    HouseAchievements::Award(Kid(Server, KidId)->GetPlayerState(), EHouseAchievement::FaceFart);
                    Kid(ClientOf(KidId), KidId)->GetVoice()->Speak(EHouseVoiceEvent::Kid_Cry, 0);
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("Geometry Mom on the host, and the kid's own recording heard in the match");
                if (HostAchievements->IsUnlocked(EHouseAchievement::BankShot) && KidAchievements->IsUnlocked(EHouseAchievement::VoiceStar) && ++Settle > 30)
                {
                    Test->TestTrue(TEXT("Geometry Mom toasts on the host"), LastToastIs(Server, TEXT("Geometry Mom")));
                    Test->TestEqual(TEXT("Repeats unlock nothing twice: only Soundboard Gremlin was new"), KidAchievements->GetToastCount(), KidToasts + 1);
                    Test->TestFalse(TEXT("and a repeat says so"), KidAchievements->Unlock(EHouseAchievement::FaceFart));
                    Mode->RequestReturnToLobby(Host);
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("back in the lobby, still holding the clip");
                if (State->Round.Phase == EHousePhase::Lobby && UHouseVoiceClips::Get(ClientOf(KidId))->GetHeldBytes() > 0)
                {
                    UWorld* KidWorld = ClientOf(KidId);
                    KidWorld->GetWorldSettings()->SetTimeDilation(0.4f);
                    FAccess::AcceptForTest(*InstanceOf(KidWorld));
                    Test->TestTrue(TEXT("An invite accepted in a lobby leaves it first"), FAccess::IsLeavingForInvite(*InstanceOf(KidWorld)));
                    Test->TestEqual(TEXT("with every recorded byte wiped before the join"), UHouseVoiceClips::Get(KidWorld)->GetHeldBytes(), 0ll);
                    Test->TestEqual(TEXT("and no slow motion carried along"), KidWorld->GetWorldSettings()->TimeDilation, 1.f);
                    Test->TestTrue(TEXT("The invite waits for the home screen"), FAccess::HasPendingInvite(*InstanceOf(KidWorld)));
                    LeavingInstance = InstanceOf(KidWorld);
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("the kid's machine reaches its own home screen");
                if (LeavingInstance.IsValid() && LeavingInstance->GetWorld() && LeavingInstance->GetWorld()->GetNetMode() == NM_Standalone &&
                    LeavingInstance->GetWorld()->HasBegunPlay())
                {
                    Test->TestFalse(TEXT("The leave is over once the house is in"), FAccess::IsLeavingForInvite(*LeavingInstance));
                    Test->TestTrue(TEXT("with the invite still waiting to be joined"), FAccess::HasPendingInvite(*LeavingInstance));
                    FAccess::DropPendingInvite(*LeavingInstance);
                    return true;
                }
                break;
            default:
                return true;
            }
            return false;
        }

        bool bPriorStreamer = false;
        bool bStarted = false;
        int32 KidId = INDEX_NONE;
        int32 KidToasts = 0;
        int32 Settle = 0;
        UHouseAchievementSubsystem* HostAchievements = nullptr;
        UHouseAchievementSubsystem* KidAchievements = nullptr;
        TWeakObjectPtr<AHouseLegoPatch> Patch;
        TWeakObjectPtr<UHouseGameInstance> LeavingInstance;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseSteamTest, "MomsSlipper.Steam.AchievementsAndBootInvite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHouseSteamTest::RunTest(const FString& Parameters)
{
    using HouseSteam::EPlace;
    using HouseSteam::FPresenceState;

    TestEqual(TEXT("+connect_lobby gives its lobby"), HouseSteam::ParseConnectLobby(TEXT("MomsSlipper.exe +connect_lobby 109775241234567890")), HouseSteamTest::BootLobby);
    TestEqual(TEXT("anywhere on the line"), HouseSteam::ParseConnectLobby(TEXT("-log +connect_lobby=42 -windowed")), 42ull);
    TestEqual(TEXT("A line without it has none"), HouseSteam::ParseConnectLobby(TEXT("MomsSlipper.exe -log")), 0ull);
    TestEqual(TEXT("Nor does a broken id"), HouseSteam::ParseConnectLobby(TEXT("+connect_lobby 12ab")), 0ull);
    TestEqual(TEXT("Nor another switch that starts the same"), HouseSteam::ParseConnectLobby(TEXT("+connect_lobby_x 5")), 0ull);
    TestEqual(TEXT("Nor an id too long for Steam"), HouseSteam::ParseConnectLobby(TEXT("+connect_lobby 123456789012345678901")), 0ull);

    TSet<FString> Ids;
    for (int32 Index = 0; Index < HouseAchievements::Count; ++Index)
    {
        const FHouseAchievementInfo& Info = HouseAchievements::GetInfo(static_cast<EHouseAchievement>(Index));
        Ids.Add(Info.Id);
        FString Configured;
        GConfig->GetString(TEXT("OnlineSubsystemSteam"), *FString::Printf(TEXT("Achievement_%d_Id"), Index), Configured, GEngineIni);
        TestEqual(FString::Printf(TEXT("DefaultEngine.ini lists %s in its place"), Info.Id), Configured, FString(Info.Id));
    }
    TestEqual(TEXT("19 different achievements"), Ids.Num(), 19);

    const auto Find = [](const TArray<TPair<FString, FString>>& Keys, const TCHAR* Key)
    {
        const TPair<FString, FString>* Found = Keys.FindByPredicate([Key](const TPair<FString, FString>& Pair) { return Pair.Key == Key; });
        return Found ? Found->Value : FString(TEXT("<missing>"));
    };
    FPresenceState Home;
    TestEqual(TEXT("Home screen presence"), Find(HouseSteam::DescribePresence(Home), TEXT("status")), FString(TEXT("On the Home Screen")));
    FPresenceState Public;
    Public.Place = EPlace::Lobby;
    Public.Mode = EHouseMatchMode::CookieHeist;
    Public.Players = 3;
    Public.LobbyId = HouseSteamTest::BootLobby;
    Public.bPublic = true;
    const TArray<TPair<FString, FString>> PublicKeys = HouseSteam::DescribePresence(Public);
    TestEqual(TEXT("The lobby line counts players and names the mode"), Find(PublicKeys, TEXT("status")), FString(TEXT("Waiting in Lobby (3/8) — Cookie Heist")));
    TestEqual(TEXT("steam_display uses the localized token"), Find(PublicKeys, TEXT("steam_display")), FString(TEXT("#Status_Lobby")));
    TestEqual(TEXT("A public lobby groups the party"), Find(PublicKeys, TEXT("steam_player_group")), FString(TEXT("109775241234567890")));
    TestEqual(TEXT("with its size"), Find(PublicKeys, TEXT("steam_player_group_size")), FString(TEXT("3")));
    TestEqual(TEXT("and lets friends Join Game"), Find(PublicKeys, TEXT("connect")), FString(TEXT("+connect_lobby 109775241234567890")));
    for (const bool bStreamer : {false, true})
    {
        FPresenceState Hidden = Public;
        Hidden.bPublic = bStreamer;
        Hidden.bStreamer = bStreamer;
        const TArray<TPair<FString, FString>> Keys = HouseSteam::DescribePresence(Hidden);
        const TCHAR* Why = bStreamer ? TEXT("Streamer Mode") : TEXT("A private lobby");
        TestTrue(FString::Printf(TEXT("%s hides the party and Join Game"), Why), Find(Keys, TEXT("steam_player_group")).IsEmpty() &&
            Find(Keys, TEXT("steam_player_group_size")).IsEmpty() && Find(Keys, TEXT("connect")).IsEmpty());
    }
    FPresenceState Match = Public;
    Match.Place = EPlace::Match;
    TestEqual(TEXT("Match presence"), Find(HouseSteam::DescribePresence(Match), TEXT("status")), FString(TEXT("In Match (Cookie Heist) — Mom Is Home!")));
    TestTrue(TEXT("Presence is compared, so an unchanged state is never sent twice"), Match == Match && !(Match == Public));

    // Two sessions in a row: Play applies its settings at once, so each is applied when its session is about to start.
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
    Session(PIE_Standalone, 1, MakeShared<HouseSteamTest::FDriveAlone>(this));
    Session(PIE_ListenServer, 2, MakeShared<HouseSteamTest::FDriveMatch>(this));
    Framework.EnqueueLatentCommand(Restore);
    return true;
}

#endif
