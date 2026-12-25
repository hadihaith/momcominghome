#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/AudioComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"
#include "HouseGameInstance.h"
#include "HousePlayTest.h"
#include "HouseSocialSettings.h"
#include "HouseVoiceClips.h"
#include "HouseVoiceTestTools.h"

namespace HouseVoiceTest
{
    using namespace HousePlayTest;

    class FVoiceDriver : public HousePlayTest::FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;
        virtual ~FVoiceDriver() override { FHouseSocialSettings::Get().ClipFilter = PriorFilter; }

    protected:
        static UHouseVoiceClips& Clips(const UWorld* World) { return *UHouseVoiceClips::Get(World); }

        static void Record(const UWorld* World, const EHouseVoiceEvent Slot, const float Seconds)
        {
            TArray<float> Raw = MakeSpeech(Seconds, 48000, 0.4f);
            Clips(World).KeepRecording(Slot, Raw, 48000);
        }

        const AHouseCharacter* Body(const UWorld* World, const bool bMom) const
        {
            if (!bMom) { return Kid(World, Talker); }
            const THouseActorList<AHouseSeeker> Moms = UHouseWorldRegistry::Get<AHouseSeeker>(World);
            return Moms.IsEmpty() ? nullptr : Moms[0];
        }

        /** Everybody hears the recording, except that Friend has muted the kid and hears the default. */
        bool EveryoneHears(const bool bMom, const EHouseVoiceEvent Event, const bool bClip = true) const
        {
            return Everywhere([this, bMom, Event, bClip](UWorld* World)
            {
                const AHouseCharacter* Seen = Body(World, bMom);
                return Seen && Seen->GetVoice()->GetSpeaking() == Event && Seen->GetVoice()->IsSpeakingClip() == (bClip && (bMom || LocalId(World) != Friend));
            });
        }

        /** All eight clips, and to the last sample what their owners recorded. */
        bool HasEverything(const UWorld* World) const
        {
            for (int32 Index = 0; Index < HouseVoice::SlotCount; ++Index)
            {
                const EHouseVoiceEvent Slot = static_cast<EHouseVoiceEvent>(Index);
                const bool bMom = Slot < EHouseVoiceEvent::Kid_PickedUp;
                const int32 Owner = bMom ? LocalId(Server) : Talker;
                const FHouseVoiceClip* Here = Clips(World).Find(Owner, Slot);
                const FHouseVoiceClip* There = Clips(bMom ? Server : ClientOf(Talker)).Find(Owner, Slot);
                if (!Here || !There || Copy(*Here->Samples) != Copy(*There->Samples)) { return false; }
            }
            return true;
        }

        void WatchBacklog()
        {
            for (UWorld* World : Clients) { WatchBacklog(World->GetFirstPlayerController()); }
            for (FConstPlayerControllerIterator It = Server->GetPlayerControllerIterator(); It; ++It) { WatchBacklog(It->Get()); }
        }

        void WatchBacklog(APlayerController* Controller)
        {
            UNetConnection* Connection = Controller ? Controller->GetNetConnection() : nullptr;
            const UActorChannel* Channel = Connection ? Connection->FindActorChannelRef(Controller) : nullptr;
            WorstBacklog = FMath::Max(WorstBacklog, Channel ? Channel->NumOutRec : 0);
        }

        const TSet<FString> FilesBefore = FindSavedSounds();
        const EHouseClipFilter PriorFilter = FHouseSocialSettings::Get().ClipFilter;
        int32 Talker = INDEX_NONE;
        int32 Friend = INDEX_NONE;
        int32 WorstBacklog = 0;
    };

    /** A host and two remote clients on 60 ms connections who recorded everything; then a third one joins and one leaves. */
    class FDriveVoices final : public FVoiceDriver
    {
    public:
        using FVoiceDriver::FVoiceDriver;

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
                    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::All;
                    Talker = LocalId(Clients[0]);
                    Friend = LocalId(Clients[1]);
                    State->GetChaos()->SetEventsEnabled(false);
                    for (const EHouseVoiceEvent Slot : {EHouseVoiceEvent::Mom_Arrives, EHouseVoiceEvent::Mom_CatchKid, EHouseVoiceEvent::Mom_SlipperBonk, EHouseVoiceEvent::Mom_LegoStep})
                    {
                        Record(Server, Slot, 3.f);
                    }
                    for (const EHouseVoiceEvent Slot : {EHouseVoiceEvent::Kid_PickedUp, EHouseVoiceEvent::Kid_Cry, EHouseVoiceEvent::Kid_Fart, EHouseVoiceEvent::Kid_Jailbreak})
                    {
                        Record(ClientOf(Talker), Slot, Slot == EHouseVoiceEvent::Kid_Cry ? 9.f : 3.f);
                    }
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("all eight clips reach everybody in the lobby");
                WatchBacklog();
                if (Everywhere([this](UWorld* World) { return HasEverything(World); }))
                {
                    UE_LOG(LogTemp, Display, TEXT("Eight voice clips shared over 60 ms connections in %.1f s, with %d packets waiting at most"),
                        FPlatformTime::Seconds() - StepStarted, WorstBacklog);
                    Test->TestTrue(TEXT("Sending never fills a connection"), WorstBacklog < 100);
                    Test->TestTrue(TEXT("Nine seconds were cut to five"), Clips(Server).Find(Talker, EHouseVoiceEvent::Kid_Cry)->Samples->GetSeconds() <= 5.f);
                    Clips(ClientOf(Friend)).SetMuted(Talker, true);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 3.f;
                    Mode->HuntSeconds = 170.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("Mom arrives with her own words");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && EveryoneHears(true, EHouseVoiceEvent::Mom_Arrives)) { ++Step; }
                break;
            case 3:
                Waiting = TEXT("the fart is the player's own");
                if (const AHouseHider* Mine = Kid(ClientOf(Talker), Talker); !bPressed && Mine && Mine->CanFartNow())
                {
                    Press(*Player(Talker), EKeys::X);
                    bPressed = true;
                }
                // The muted machine plays a real fart at the kid's back instead, so the mouth stays shut there.
                bHeard |= bPressed && Everywhere([this](UWorld* World)
                {
                    const AHouseCharacter* Seen = Body(World, false);
                    return Seen && Seen->GetVoice()->IsSpeakingClip() == (LocalId(World) != Friend);
                });
                // A remark about the slipper would not interrupt her coming home.
                if (bHeard && Everywhere([this](UWorld* World) { return !Body(World, true)->GetVoice()->IsSpeaking(); }))
                {
                    bPressed = false;
                    PlaceKid(Talker, FVector(900, -750, 0));
                    Place(*Mom, FVector(760, -750, 0));
                    Test->TestTrue(TEXT("Mom bonks the kid"), Mode->Catch(Kid(Server, Talker), nullptr, Mom));
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("Mom has something to say about the bonk");
                if (EveryoneHears(true, EHouseVoiceEvent::Mom_SlipperBonk))
                {
                    Mom->HandleCarryInteraction();
                    Test->TestTrue(TEXT("Mom picks the kid up"), Mom->CarriedKid != nullptr);
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("both of them speak when the kid is picked up");
                if (EveryoneHears(true, EHouseVoiceEvent::Mom_CatchKid) && EveryoneHears(false, EHouseVoiceEvent::Kid_PickedUp)) { ++Step; }
                break;
            case 6:
                Waiting = TEXT("the kid cries on demand and the head moves");
                if (!bPressed && Kid(ClientOf(Talker), Talker)->CanCryNow())
                {
                    Press(*Player(Talker), EKeys::LeftMouseButton);
                    bPressed = true;
                }
                if (EveryoneHears(false, EHouseVoiceEvent::Kid_Cry) && Kid(Server, Talker)->GetMouthLevel() > 0.3f && Kid(ClientOf(Talker), Talker)->GetMouthLevel() > 0.3f)
                {
                    bPressed = false;
                    const UAudioComponent* Emitter = Kid(Server, Talker)->GetVoice()->GetEmitter();
                    Test->TestTrue(TEXT("From the kid's head, in 3D"), Emitter->GetAttachSocketName() == TEXT("head") && Emitter->AttenuationSettings);
                    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::Off;
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("with custom clips off everybody hears the default");
                if (!bPressed && Kid(ClientOf(Talker), Talker)->CanCryNow())
                {
                    Press(*Player(Talker), EKeys::LeftMouseButton);
                    bPressed = true;
                }
                if (bPressed && EveryoneHears(false, EHouseVoiceEvent::Kid_Cry, false))
                {
                    bPressed = false;
                    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::All;
                    GEditor->RequestLateJoin();
                    ++Step;
                }
                break;
            case 8:
                Waiting = TEXT("a newcomer is sent every clip during the hunt");
                if (Clients.Num() == 3 && State->PlayerArray.Num() == 4 && Everywhere([this](UWorld* World) { return HasEverything(World); }))
                {
                    Test->TestTrue(TEXT("Mom treads on a Lego"), Mom->StepOnLego());
                    ++Step;
                }
                break;
            case 9:
                Waiting = TEXT("everybody hears Mom's Lego line, the newcomer too");
                if (EveryoneHears(true, EHouseVoiceEvent::Mom_LegoStep))
                {
                    Player(Talker)->ConsoleCommand(TEXT("disconnect"));
                    ++Step;
                }
                break;
            case 10:
                Waiting = TEXT("the kid leaves and every machine forgets the voice");
                if (State->PlayerArray.Num() == 3 && Everywhere([this](UWorld* World) { return Clips(World).CountClips(Talker) == 0; }))
                {
                    Test->TestTrue(TEXT("Mom's clips stay"), Everywhere([this](UWorld* World) { return Clips(World).CountClips(LocalId(Server)) == 4; }));
                    Clips(Server).ClearAllMine();
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("clearing Mom's clips leaves nothing on any machine, not even on the one that left");
                if (Everywhere([](UWorld* World) { return Clips(World).GetHeldBytes() == 0; }) && FHouseClipSamples::GetLiveBytes() == 0)
                {
                    Test->TestTrue(TEXT("Nothing was written to Saved"), FindSavedSounds().Difference(FilesBefore).IsEmpty());
                    UE_LOG(LogTemp, Display, TEXT("House play test passed step %d: %s"), Step, *Waiting);
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        bool bHeard = false;
    };

    /** Everything at once: nervous fingers on REC, two rounds, over a minute of the same clips, and everybody going home. */
    class FDriveStress final : public FVoiceDriver
    {
    public:
        using FVoiceDriver::FVoiceDriver;

        virtual bool Update() override
        {
            if (!bLeaving)
            {
                return FVoiceDriver::Update();
            }
            // The host has gone back to the title, which is a new world: there is no round left to drive.
            if (FHouseClipSamples::GetLiveBytes() == 0 && FindWorlds(NM_ListenServer).IsEmpty())
            {
                Test->TestTrue(TEXT("Nothing was written to Saved"), FindSavedSounds().Difference(FilesBefore).IsEmpty());
                UE_LOG(LogTemp, Display, TEXT("Leaving the lobby left 0 bytes of recorded sound"));
                return true;
            }
            if (FPlatformTime::Seconds() - StepStarted > 25.0)
            {
                Test->AddError(FString::Printf(TEXT("Leaving the lobby left %lld bytes of recorded sound"), FHouseClipSamples::GetLiveBytes()));
                return true;
            }
            return false;
        }

    private:
        /** Every machine has the same clips, and as many as were recorded. */
        bool IsShared(const int32 Owner, const int32 Count) const
        {
            UWorld* Home = Owner == LocalId(Server) ? Server : ClientOf(Owner);
            return Everywhere([this, Owner, Count, Home](UWorld* World)
            {
                if (Clips(World).CountClips(Owner) != Count) { return false; }
                for (int32 Index = 0; Index < HouseVoice::SlotCount; ++Index)
                {
                    const EHouseVoiceEvent Slot = static_cast<EHouseVoiceEvent>(Index);
                    const FHouseVoiceClip* Here = Clips(World).Find(Owner, Slot);
                    const FHouseVoiceClip* There = Clips(Home).Find(Owner, Slot);
                    if (!Here != !There || (Here && Copy(*Here->Samples) != Copy(*There->Samples))) { return false; }
                }
                return true;
            });
        }

        bool EveryoneHearsClip(const bool bMom, const EHouseVoiceEvent Event) const
        {
            return Everywhere([this, bMom, Event](UWorld* World)
            {
                const AHouseCharacter* Seen = Body(World, bMom);
                const UHouseVoiceComponent* Voice = Seen ? Seen->GetVoice() : nullptr;
                return Voice && Voice->GetSpeaking() == Event && Voice->IsSpeakingClip() && IsValid(Voice->GetEmitter()->Sound);
            });
        }

        /** Says it, hears it on every machine, waits for the end, and all over again. */
        bool Repeat(const bool bMom, const EHouseVoiceEvent Event, const int32 Times)
        {
            const bool bQuiet = Everywhere([this, bMom](UWorld* World) { const AHouseCharacter* Seen = Body(World, bMom); return Seen && !Seen->GetVoice()->IsSpeaking(); });
            if (!bSaid && bQuiet)
            {
                if (bMom)
                {
                    Mom->Bark(Event);
                    bSaid = true;
                }
                else if (const AHouseHider* Mine = Kid(ClientOf(Talker), Talker);
                    Mine && (Event == EHouseVoiceEvent::Kid_Cry ? Mine->CanCryNow() : Mine->CanFartNow()))
                {
                    Press(*Player(Talker), Event == EHouseVoiceEvent::Kid_Cry ? EKeys::LeftMouseButton : EKeys::X);
                    bSaid = true;
                }
            }
            else if (bSaid && EveryoneHearsClip(bMom, Event))
            {
                bSaid = false;
                ++Heard[static_cast<int32>(Event)];
                StepStarted = FPlatformTime::Seconds();
                GEngine->ForceGarbageCollection(true);
                if (++Said >= Times)
                {
                    Said = 0;
                    return true;
                }
            }
            return false;
        }

        virtual bool Advance() override
        {
            const double Now = FPlatformTime::Seconds();
            WatchBacklog();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    AddLag();
                    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::All;
                    Talker = LocalId(Clients[0]);
                    Friend = LocalId(Clients[1]);
                    State->GetChaos()->SetEventsEnabled(false);
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("both clients record, cancel, clear and record again without a break");
                if (Now >= NextAt)
                {
                    NextAt = Now + 0.12;
                    UHouseVoiceClips& Mine = Clips(ClientOf(Talker));
                    UHouseVoiceClips& Theirs = Clips(ClientOf(Friend));
                    TArray<float> Raw = MakeSpeech(0.5f, 48000, 0.3f);
                    FHouseMicRecorder::Feed(*Mine.StartTestRecording(EHouseVoiceEvent::Kid_Cry), Raw.GetData(), Raw.Num(), 1, 48000);
                    if (Takes % 4 == 1) { Mine.CancelRecording(); }
                    else if (Takes % 4 == 2) { Mine.ClearMine(EHouseVoiceEvent::Kid_Cry); }
                    Record(ClientOf(Talker), (Takes % 2) ? EHouseVoiceEvent::Kid_Cry : EHouseVoiceEvent::Kid_Fart, 1.f + 0.1f * Takes);
                    Record(ClientOf(Friend), EHouseVoiceEvent::Kid_Cry, 4.f);
                    if (Takes % 3 == 0) { Theirs.ClearAllMine(); }
                    if (++Takes == 30)
                    {
                        Mine.CancelRecording();
                        Record(ClientOf(Talker), EHouseVoiceEvent::Kid_Cry, 1.7f);
                        Record(ClientOf(Talker), EHouseVoiceEvent::Kid_Fart, 1.6f);
                        Record(ClientOf(Talker), EHouseVoiceEvent::Kid_PickedUp, 1.5f);
                        Record(ClientOf(Friend), EHouseVoiceEvent::Kid_Cry, 2.f);
                        Record(Server, EHouseVoiceEvent::Mom_CatchKid, 1.8f);
                        ++Step;
                    }
                }
                break;
            case 2:
                Waiting = TEXT("only the last takes are left, the same ones everywhere");
                if (IsShared(Talker, 3) && IsShared(Friend, 1) && IsShared(LocalId(Server), 1))
                {
                    Test->TestEqual(TEXT("Nobody was thrown out"), State->PlayerArray.Num(), 3);
                    Clips(ClientOf(Talker)).StartTestRecording(EHouseVoiceEvent::Kid_Jailbreak);
                    Clips(Server).StartTestRecording(EHouseVoiceEvent::Mom_Arrives);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 2.f;
                    Mode->HuntSeconds = 95.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("the round starts in the middle of a recording, and Mom picks up the kid");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(Server, Talker) && Kid(ClientOf(Talker), Talker))
                {
                    Test->TestTrue(TEXT("Every microphone is closed"), Everywhere([](UWorld* World) { return !Clips(World).IsRecording(); }));
                    RoundAt = Now;
                    if (!BonkAndCarry(Talker)) { return true; }
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("both of them have their own words for it");
                if (EveryoneHearsClip(true, EHouseVoiceEvent::Mom_CatchKid) && EveryoneHearsClip(false, EHouseVoiceEvent::Kid_PickedUp)) { ++Step; }
                break;
            case 5:
                Waiting = TEXT("Mom's clip plays three more times");
                if (Repeat(true, EHouseVoiceEvent::Mom_CatchKid, 3)) { ++Step; }
                break;
            case 6:
                Waiting = TEXT("the cry plays three times");
                if (Repeat(false, EHouseVoiceEvent::Kid_Cry, 3)) { ++Step; }
                break;
            case 7:
                Waiting = TEXT("the fart plays three times");
                if (Repeat(false, EHouseVoiceEvent::Kid_Fart, 3)) { ++Step; }
                break;
            case 8:
                Waiting = TEXT("more of the same until the engine has collected its garbage");
                // The kid has wriggled free by now: twenty seconds is all Mom gets.
                if (Repeat(false, EHouseVoiceEvent::Kid_Fart, 1) && Now - RoundAt > 68.0) { ++Step; }
                break;
            case 9:
                Waiting = TEXT("after more than a minute the kid is picked up again");
                if (const AHouseHider* Loose = Kid(Server, Talker);
                    !Mom->CarriedKid && Loose->Detention == EHouseDetention::Free && !Loose->HasJailbreakGrace() && !Loose->GetVoice()->IsSpeaking() && !Mom->GetVoice()->IsSpeaking())
                {
                    if (!BonkAndCarry(Talker)) { return true; }
                    ++Step;
                }
                break;
            case 10:
                Waiting = TEXT("and all the clips still play");
                bCaught |= EveryoneHearsClip(true, EHouseVoiceEvent::Mom_CatchKid) && EveryoneHearsClip(false, EHouseVoiceEvent::Kid_PickedUp);
                if (bCaught && Repeat(false, EHouseVoiceEvent::Kid_Cry, 1))
                {
                    ++Heard[static_cast<int32>(EHouseVoiceEvent::Mom_CatchKid)];
                    UE_LOG(LogTemp, Display, TEXT("In %.0f s of one round: %d catches, %d cries, %d farts, all with the recorded clip"), Now - RoundAt,
                        Heard[static_cast<int32>(EHouseVoiceEvent::Mom_CatchKid)], Heard[static_cast<int32>(EHouseVoiceEvent::Kid_Cry)],
                        Heard[static_cast<int32>(EHouseVoiceEvent::Kid_Fart)]);
                    FirstBody = Kid(Server, Talker);
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("time runs out, and the host wants to play again");
                if (State->Round.Phase == EHousePhase::Results)
                {
                    Host->ResultsPlayAgain();
                    ++Step;
                }
                break;
            case 12:
                Waiting = TEXT("the clips are still there in the second round, with new bodies");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(Server, Talker) && Kid(ClientOf(Talker), Talker) &&
                    IsShared(Talker, 3) && IsShared(Friend, 1) && IsShared(LocalId(Server), 1))
                {
                    Test->TestTrue(TEXT("The kid was spawned anew"), FirstBody.Get() != Kid(Server, Talker));
                    if (!BonkAndCarry(Talker)) { return true; }
                    ++Step;
                }
                break;
            case 13:
                Waiting = TEXT("and they are heard");
                if (EveryoneHearsClip(true, EHouseVoiceEvent::Mom_CatchKid) && EveryoneHearsClip(false, EHouseVoiceEvent::Kid_PickedUp)) { ++Step; }
                break;
            case 14:
                Waiting = TEXT("the kid drops out in the middle of crying");
                if (Repeat(false, EHouseVoiceEvent::Kid_Cry, 1))
                {
                    Player(Talker)->ConsoleCommand(TEXT("disconnect"));
                    ++Step;
                }
                break;
            case 15:
                Waiting = TEXT("their clips are gone everywhere, and nobody else's");
                if (State->PlayerArray.Num() == 2 && Everywhere([this](UWorld* World) { return Clips(World).CountClips(Talker) == 0; }))
                {
                    Test->TestTrue(TEXT("The others keep theirs"), IsShared(Friend, 1) && IsShared(LocalId(Server), 1));
                    Test->TestTrue(FString::Printf(TEXT("The connections were never in danger (%d packets waiting at most)"), WorstBacklog), WorstBacklog < 128);
                    UE_LOG(LogTemp, Display, TEXT("Voice stress: %d takes, %d packets waiting at most"), Takes, WorstBacklog);
                    UE_LOG(LogTemp, Display, TEXT("House play test passed step %d: %s"), Step, *Waiting);
                    StepStarted = Now;
                    bLeaving = true;
                    Player(Friend)->ConsoleCommand(TEXT("disconnect"));
                    Host->GetGameInstance<UHouseGameInstance>()->LeaveLobby();
                }
                break;
            default:
                break;
            }
            return false;
        }

        int32 Heard[static_cast<int32>(EHouseVoiceEvent::Count)] = {};
        int32 Takes = 0;
        int32 Said = 0;
        double NextAt = 0.0;
        double RoundAt = 0.0;
        TWeakObjectPtr<AHouseHider> FirstBody;
        bool bSaid = false;
        bool bCaught = false;
        bool bLeaving = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseVoiceStressTest, "MomsSlipper.Voice.ThreePlayerStress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseVoiceStressTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseVoiceTest::FDriveStress>(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseVoiceNetworkTest, "MomsSlipper.ListenServer.VoiceClips",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseVoiceNetworkTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseVoiceTest::FDriveVoices>(this));
    return true;
}

#endif
