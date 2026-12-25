#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseAIController.h"
#include "HouseAlerts.h"
#include "HouseBots.h"
#include "HouseGameInstance.h"
#include "HouseHUD.h"
#include "HouseModeration.h"
#include "HouseMomGuard.h"
#include "HousePlayTest.h"
#include "HouseToast.h"
#include "HouseVoice.h"
#include "HouseVoiceClips.h"
#include "HouseVoiceTestTools.h"
#include "IPAddress.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemTypes.h"

/** The one private thing this test does: join by address, as a guest who kept it would. */
struct FHouseModerationTestAccess
{
    static void Join(UHouseGameInstance& Instance, const FString& Address) { Instance.ConnectToLobby(Address); }
};

namespace HouseModerationTest
{
    using namespace HousePlayTest;
    using FAccess = FHouseModerationTestAccess;

    FUniqueNetIdPtr MakeId(const TCHAR* Account) { return FUniqueNetIdString::Create(Account, NULL_SUBSYSTEM); }

    FHouseToast LastToast(const UHouseGameInstance& Instance)
    {
        const UHouseToastSubsystem* Toasts = Instance.GetSubsystem<UHouseToastSubsystem>();
        return Toasts && !Toasts->GetHistory().IsEmpty() ? Toasts->GetHistory().Last() : FHouseToast();
    }

    /**
     * A host and two guests. One is kicked from the lobby and comes straight back, falls asleep as Mom and wakes up again.
     * Then they have the other one voted out, who does not get back in until the host has closed the house.
     */
    class FDriveModeration final : public FRoundDriver
    {
    public:
        explicit FDriveModeration(FAutomationTestBase* InTest) : FRoundDriver(InTest) {}

        virtual bool Update() override
        {
            if (!bStarted)
            {
                bStarted = true;
                StepStarted = FPlatformTime::Seconds();
            }
            return HostInstance.IsValid() ? AfterClosing() : FRoundDriver::Update();
        }

    private:
        static UHouseGameInstance* InstanceOf(const UWorld* World) { return World ? World->GetGameInstance<UHouseGameInstance>() : nullptr; }
        const AHousePlayerState* Member(const UWorld* World, const int32 Id) const
        {
            for (const APlayerState* Each : World->GetGameState()->PlayerArray)
            {
                if (Each && Each->GetPlayerId() == Id) { return Cast<AHousePlayerState>(Each); }
            }
            return nullptr;
        }
        /** Nothing paints without a renderer, so the alerts are ticked by hand. */
        static const SHouseAlerts& Alerts(const AHouseController& Who)
        {
            const TSharedPtr<SHouseAlerts>& Widget = Who.GetHUD<AHouseHUD>()->GetAlertsWidget();
            Widget->Tick(FGeometry(), 0.0, 0.016f);
            return *Widget;
        }
        bool IsHome(const TWeakObjectPtr<UHouseGameInstance>& Instance) const
        {
            const UWorld* World = Instance.IsValid() ? Instance->GetWorld() : nullptr;
            return World && World->GetNetMode() == NM_Standalone && World->HasBegunPlay() && !Instance->IsLobbyBusy();
        }
        FString HostAddress() const { return FString::Printf(TEXT("127.0.0.1:%d"), Server->GetNetDriver()->GetLocalAddr()->GetPort()); }
        AHouseController* OnServer(const int32 Id) const { return Cast<AHouseController>(Member(Server, Id)->GetOwner()); }
        AHouseSeeker* MomBody() const { return Cast<AHouseSeeker>(Member(Server, Sleeper)->GetPawn()); }
        UHouseMomGuard& Guard() const { return Mode->GetMomGuard(); }

        void CheckGate()
        {
            UHouseGameInstance& Instance = *InstanceOf(Server);
            const FUniqueNetIdRepl Pest(MakeId(TEXT("76561190000000001")));
            const FUniqueNetIdRepl Friend(MakeId(TEXT("76561190000000002")));
            const auto Ask = [this](const FUniqueNetIdRepl& Id, const TCHAR* Address)
            {
                FString Error;
                Mode->PreLogin(FString(), Address, Id, Error);
                return Error;
            };
            Test->TestEqual(TEXT("Anybody may come in at first"), Ask(Pest, TEXT("203.0.113.7")), FString());
            Instance.BanFromSession(Pest, TEXT("203.0.113.7:51234"));
            Test->TestEqual(TEXT("A banned account is turned away, in words the guest is shown"), Ask(Pest, TEXT("198.51.100.4")), FString(HouseBanRefusal));
            Test->TestEqual(TEXT("so is its address, whatever the port"), Ask(FUniqueNetIdRepl(), TEXT("203.0.113.7")), FString(HouseBanRefusal));
            Test->TestEqual(TEXT("and nobody else"), Ask(Friend, TEXT("198.51.100.4")), FString());
            Test->TestFalse(TEXT("A LAN has no Steam profiles to show"), Instance.HasSteamProfile(FUniqueNetIdRepl()));
        }

        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    CheckGate();
                    Sleeper = LocalId(Clients[0]);
                    Troll = LocalId(Clients[1]);
                    Test->TestTrue(TEXT("Everybody knows who the host is"), Everywhere([this](UWorld* World)
                    {
                        const AHousePlayerState* Boss = Member(World, Host->PlayerState->GetPlayerId());
                        return Boss && Boss->bHost && !Member(World, Sleeper)->bHost;
                    }));
                    TArray<float> Speech = HouseVoiceTest::MakeSpeech(2.f, 48000, 0.5f, 0.2f, 0.2f);
                    UHouseVoiceClips::Get(ClientOf(Sleeper))->KeepRecording(EHouseVoiceEvent::Kid_Cry, Speech, 48000);
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("their recording reaches everybody");
                if (Everywhere([this](UWorld* World) { return UHouseVoiceClips::Get(World)->CountClips(Sleeper) > 0; }))
                {
                    Player(Troll)->LobbyRemove(Sleeper, true);
                    Test->TestFalse(TEXT("A guest cannot kick anybody"), OnServer(Sleeper)->IsBeingSentHome());
                    Host->LobbyRemove(Host->PlayerState->GetPlayerId(), true);
                    Test->TestFalse(TEXT("nor the host themselves"), Host->IsBeingSentHome());
                    Leaver = InstanceOf(ClientOf(Sleeper));
                    Host->LobbyRemove(Sleeper, false);
                    Test->TestEqual(TEXT("Their recording is gone the moment they are kicked"), UHouseVoiceClips::Get(Server)->CountClips(Sleeper), 0);
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the kicked guest is home, and wiped from every machine");
                if (IsHome(Leaver) && State->PlayerArray.Num() == 2)
                {
                    Test->TestEqual(TEXT("They are told what happened"), LastToast(*Leaver).Title, FString(HouseBanRefusal));
                    Test->TestEqual(TEXT("and why"), LastToast(*Leaver).Line, HouseModeration::DescribeSentHome(EHouseSentHome::Kicked));
                    Test->TestEqual(TEXT("The other guest holds nothing of theirs"), UHouseVoiceClips::Get(ClientOf(Troll))->CountClips(Sleeper), 0);
                    FAccess::Join(*Leaver, HostAddress());
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("a kick is not a ban: they are back");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Leaver->GetWorld()) != INDEX_NONE &&
                    Member(Server, LocalId(Leaver->GetWorld())))
                {
                    Sleeper = LocalId(Leaver->GetWorld());
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 1.f;
                    Mode->HuntSeconds = 170.f;
                    State->GetChaos()->SetEventsEnabled(false);
                    Host->LobbyAssignMom(Sleeper);
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("the hunt begins with a guest as Mom");
                if (State->Round.Phase == EHousePhase::Hunt && MomBody() && Player(Sleeper)->GetPawn() && Player(Sleeper)->GetViewTarget() == Player(Sleeper)->GetPawn())
                {
                    UHouseMomGuard::bAllowed = true;
                    Settled = FPlatformTime::Seconds();
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("Mom has stood still for a second");
                if (FPlatformTime::Seconds() - Settled > 1.0)
                {
                    Test->TestEqual(TEXT("Nobody is warned yet"), Member(Server, Sleeper)->AutoPilotAt, 0.0);
                    Guard().Skip(HouseMomGuardTuning::WarnSeconds - 0.5);
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("25 seconds without a key: Mom's player is warned");
                if (Member(ClientOf(Sleeper), Sleeper)->AutoPilotAt > 0.0)
                {
                    const SHouseAlerts& Mine = Alerts(*Player(Sleeper));
                    Test->TestTrue(TEXT("on their own screen"), Mine.GetBanner() == SHouseAlerts::EBanner::WakeUp);
                    Test->TestTrue(*FString::Printf(TEXT("with a countdown: %s"), *Mine.GetBannerText()), Mine.GetBannerText().StartsWith(TEXT("WAKE UP MOM! AI TAKEOVER IN ")));
                    Test->TestTrue(TEXT("and nobody else's"), Alerts(*Player(Troll)).GetBanner() == SHouseAlerts::EBanner::None && Alerts(*Host).GetBanner() == SHouseAlerts::EBanner::None);
                    Test->TestNull(TEXT("Mom is still theirs"), Guard().GetCoPilot());
                    Press(*Player(Sleeper), EKeys::W);
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("a step calls it off");
                if (Member(ClientOf(Sleeper), Sleeper)->AutoPilotAt == 0.0)
                {
                    Release(*Player(Sleeper), EKeys::W);
                    // They nod off with a finger on the crouch key.
                    Press(*Player(Sleeper), EKeys::LeftControl);
                    Settled = FPlatformTime::Seconds();
                    ++Step;
                }
                break;
            case 8:
                Waiting = TEXT("Mom has come to a halt, crouched");
                if (FPlatformTime::Seconds() - Settled > 1.0 && MomBody()->bIsCrouched)
                {
                    Guard().Skip(HouseMomGuardTuning::TakeoverSeconds);
                    Body = MomBody();
                    From = Body->GetActorLocation();
                    ++Step;
                }
                break;
            case 9:
                Waiting = TEXT("35 seconds: AI takes Mom out hunting");
                if (Member(ClientOf(Sleeper), Sleeper)->bAutoPilot && !Player(Sleeper)->GetPawn() && FVector::Dist2D(Body->GetActorLocation(), From) > 250.0)
                {
                    const AHouseController* Asleep = OnServer(Sleeper);
                    Test->TestTrue(TEXT("The same body, played by a bot"), Guard().GetCoPilot() && Guard().GetCoPilot()->GetPawn() == Body && !Asleep->GetPawn());
                    Test->TestTrue(TEXT("The player is still in the round as Mom"), Asleep->PlayerState && Asleep->GetPlayerState<AHousePlayerState>()->IsMom());
                    Test->TestEqual(TEXT("The bot is nobody new"), HouseBots::GetPlayers(*Server).Num(), 3);
                    Test->TestEqual(TEXT("and has no player state of its own"), State->PlayerArray.Num(), 3);
                    Test->TestTrue(TEXT("Everybody can see she is on autopilot"), Everywhere([this](UWorld* World) { return Member(World, Sleeper)->bAutoPilot; }));
                    Test->TestTrue(TEXT("The player goes on looking through her eyes"), Player(Sleeper)->GetViewTarget() == Player(Sleeper)->GetBody() && Player(Sleeper)->GetBody());
                    Test->TestTrue(TEXT("under a banner that says so"), Alerts(*Player(Sleeper)).GetBanner() == SHouseAlerts::EBanner::AutoPilot);
                    Test->TestFalse(TEXT("AI walks upright"), Body->bIsCrouched || Body->GetCharacterMovement()->bWantsToCrouch);
                    Release(*Player(Sleeper), EKeys::LeftControl);
                    Player(Sleeper)->GetPlayerViewPoint(SeenFrom, SeenAt);
                    PressedAt = FPlatformTime::Seconds();
                    Press(*Player(Sleeper), EKeys::W);
                    ++Step;
                }
                break;
            case 10:
                Waiting = TEXT("one key brings Mom back");
                if (Player(Sleeper)->GetPawn() && !Member(ClientOf(Sleeper), Sleeper)->bAutoPilot)
                {
                    FVector Eye;
                    FRotator Look;
                    Player(Sleeper)->GetPlayerViewPoint(Eye, Look);
                    const double Took = FPlatformTime::Seconds() - PressedAt;
                    const double Turned = FMath::RadiansToDegrees(SeenAt.Quaternion().AngularDistance(Look.Quaternion()));
                    Test->AddInfo(FString::Printf(TEXT("Back after %.0f ms; the view moved %.0f cm and turned %.1f degrees"), Took * 1000.0, FVector::Dist(Eye, SeenFrom), Turned));
                    Test->TestTrue(TEXT("at once"), Took < 0.5);
                    Test->TestTrue(TEXT("without a jump of the view"), FVector::Dist(Eye, SeenFrom) < 700.0 * Took + 60.0 && Turned < 360.0 * Took + 12.0);
                    Test->TestTrue(TEXT("in the body she was in"), OnServer(Sleeper)->GetPawn() == Body && !Guard().GetCoPilot());
                    Test->TestTrue(TEXT("She turns with the player again"), Body->bUseControllerRotationYaw && !Body->GetCharacterMovement()->bUseControllerDesiredRotation);
                    From = Body->GetActorLocation();
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("and she walks where the player walks");
                if (FVector::Dist2D(Body->GetActorLocation(), From) > 150.0)
                {
                    Release(*Player(Sleeper), EKeys::W);
                    Test->TestFalse(TEXT("on her feet, on both machines"), Body->bIsCrouched || Player(Sleeper)->GetPawn<ACharacter>()->bIsCrouched);
                    UHouseMomGuard::bAllowed = false;
                    Player(Troll)->LobbyCallVote(Host->PlayerState->GetPlayerId());
                    Player(Troll)->LobbyCallVote(Sleeper);
                    ++Step;
                }
                break;
            case 12:
                Waiting = TEXT("a vote is up on every screen");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->KickVote.IsOpen(); }))
                {
                    const FHouseKickVote& Vote = State->KickVote;
                    Test->TestEqual(TEXT("not about the host, who cannot be voted out"), Vote.TargetId, Sleeper);
                    Test->TestTrue(TEXT("Two may vote, so it takes both"), Vote.Yes == 1 && Vote.Needed == 2);
                    Test->TestTrue(TEXT("Only the host still has to answer"), Host->CanAnswerVote() && !Player(Troll)->CanAnswerVote() && !Player(Sleeper)->CanAnswerVote());
                    Test->TestTrue(TEXT("The pill is up"), Alerts(*Host).IsVoteShown() && Alerts(*Host).GetVoteText().Contains(TEXT("(1/2)")));
                    Press(*Host, EKeys::F2);
                    Test->TestTrue(TEXT("F2 is a no, and that settles it"), State->KickVote.Outcome == EHouseVoteOutcome::Failed);
                    Player(Troll)->LobbyCallVote(Sleeper);
                    ++Step;
                }
                break;
            case 13:
                Waiting = TEXT("the same guest has to wait before asking again");
                if (LastToast(*InstanceOf(ClientOf(Troll))).Title == TEXT("You called a vote just now."))
                {
                    Test->TestFalse(TEXT("No second vote"), State->KickVote.IsOpen());
                    Player(Sleeper)->LobbyCallVote(Troll);
                    ++Step;
                }
                break;
            case 14:
                Waiting = TEXT("Mom asks the house about the other guest");
                if (State->KickVote.IsOpen() && State->KickVote.TargetId == Troll)
                {
                    Leaver = InstanceOf(ClientOf(Troll));
                    Press(*Host, EKeys::F1);
                    Test->TestTrue(TEXT("F1 is a yes, and passes it"), State->KickVote.Outcome == EHouseVoteOutcome::Passed);
                    ++Step;
                }
                break;
            case 15:
                Waiting = TEXT("they are voted out, and the round goes on without them");
                if (IsHome(Leaver) && State->PlayerArray.Num() == 2)
                {
                    Test->TestEqual(TEXT("They are told why"), LastToast(*Leaver).Line, HouseModeration::DescribeSentHome(EHouseSentHome::VotedOut));
                    Test->TestTrue(TEXT("The hunt goes on"), State->Round.Phase == EHousePhase::Hunt);
                    Test->TestFalse(TEXT("Two people cannot vote each other out"), HouseModeration::CanCallVote(*State,
                        Member(Server, Sleeper), Member(Server, Host->PlayerState->GetPlayerId())));
                    ToastsBefore = Leaver->GetSubsystem<UHouseToastSubsystem>()->GetHistory().Num();
                    FAccess::Join(*Leaver, HostAddress());
                    ++Step;
                }
                break;
            case 16:
                Waiting = TEXT("they try the same house again, and are refused");
                if (IsHome(Leaver) && Leaver->GetSubsystem<UHouseToastSubsystem>()->GetHistory().Num() > ToastsBefore)
                {
                    Test->TestEqual(TEXT("in plain words"), LastToast(*Leaver).Title, FString(HouseBanRefusal));
                    Test->TestEqual(TEXT("Nobody got in"), State->PlayerArray.Num(), 2);
                    // The round ends under a sleeping Mom.
                    UHouseMomGuard::bAllowed = true;
                    Settled = FPlatformTime::Seconds();
                    ++Step;
                }
                break;
            case 17:
                Waiting = TEXT("Mom falls asleep again");
                if (FPlatformTime::Seconds() - Settled > 1.0)
                {
                    if (!Guard().GetCoPilot())
                    {
                        Guard().Skip(HouseMomGuardTuning::TakeoverSeconds);
                        return false;
                    }
                    Host->ReturnPartyToLobby();
                    Test->TestTrue(TEXT("Back in the lobby there is no autopilot left"), !Guard().GetCoPilot() && !Member(Server, Sleeper)->bAutoPilot);
                    Test->TestEqual(TEXT("and nobody is missing"), HouseBots::GetPlayers(*Server).Num(), 2);
                    ++Step;
                }
                break;
            case 18:
                Waiting = TEXT("the next round begins with the host as Mom");
                if (State->Round.Phase == EHousePhase::Lobby)
                {
                    Host->LobbyAssignMom(Host->PlayerState->GetPlayerId());
                    Host->LobbyStartRound();
                }
                else if (State->Round.Phase == EHousePhase::Hunt && Mom && Host->GetViewTarget() == Mom)
                {
                    Body = Mom;
                    From = Body->GetActorLocation();
                    Guard().Skip(HouseMomGuardTuning::TakeoverSeconds);
                    ++Step;
                }
                break;
            case 19:
                Waiting = TEXT("AI plays for the host as well");
                if (!Guard().GetCoPilot())
                {
                    Guard().Skip(HouseMomGuardTuning::TakeoverSeconds);
                }
                else if (FVector::Dist2D(Body->GetActorLocation(), From) > 150.0)
                {
                    Host->GetPlayerViewPoint(SeenFrom, SeenAt);
                    Test->TestTrue(TEXT("while the host looks on"), !Host->GetPawn() && Host->GetViewTarget() == Body);
                    Host->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX, IE_Axis, 6.f));
                    Test->TestTrue(TEXT("The mouse alone brings her back, within the same frame"), Host->GetPawn() == Body && !Guard().GetCoPilot());
                    Test->TestTrue(TEXT("looking the same way"), Host->GetControlRotation().Equals(SeenAt, 2.0));
                    HostInstance = InstanceOf(Server);
                    HostInstance->LeaveLobby();
                    ++Step;
                }
                break;
            default:
                return true;
            }
            return false;
        }

        bool AfterClosing()
        {
            if (FPlatformTime::Seconds() - StepStarted > 25.0)
            {
                Test->AddError(TEXT("Timed out: the host closes the house"));
                return true;
            }
            if (!IsHome(HostInstance))
            {
                return false;
            }
            const FUniqueNetIdRepl Id(MakeId(TEXT("76561190000000001")));
            Test->TestFalse(TEXT("The bans go with the lobby"), HostInstance->IsBannedFromSession(Id, TEXT("203.0.113.7")) ||
                HostInstance->IsBannedFromSession(FUniqueNetIdRepl(), TEXT("127.0.0.1")));
            return true;
        }

        bool bStarted = false;
        int32 Sleeper = INDEX_NONE;
        int32 Troll = INDEX_NONE;
        int32 ToastsBefore = 0;
        double Settled = 0.0;
        double PressedAt = 0.0;
        FVector From = FVector::ZeroVector;
        FVector SeenFrom = FVector::ZeroVector;
        FRotator SeenAt = FRotator::ZeroRotator;
        TWeakObjectPtr<AHouseSeeker> Body;
        TWeakObjectPtr<UHouseGameInstance> Leaver;
        TWeakObjectPtr<UHouseGameInstance> HostInstance;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseModerationTest, "MomsSlipper.Moderation.BanAndAfkMomGuard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseModerationTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("It takes more than half"), HouseModeration::GetVotesNeeded(2) == 2 && HouseModeration::GetVotesNeeded(3) == 2 &&
        HouseModeration::GetVotesNeeded(4) == 3 && HouseModeration::GetVotesNeeded(5) == 3);
    // The engine calls every refused guest an error.
    AddExpectedError(HouseBanRefusal, EAutomationExpectedErrorFlags::Contains, 0);
    HousePlayTest::Play(MakeShared<HouseModerationTest::FDriveModeration>(this));
    return true;
}

#endif
