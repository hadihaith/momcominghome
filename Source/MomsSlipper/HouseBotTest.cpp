#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseAIController.h"
#include "HouseBed.h"
#include "HouseContraptions.h"
#include "HouseCutsceneDirector.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseKidColors.h"
#include "HouseMomBrain.h"
#include "HouseRoomLights.h"
#include "HousePlayTest.h"
#include "HouseSlapstick.h"
#include "HouseSpot.h"
#include "HouseTummy.h"
#include "HouseVictoryCutsceneDirector.h"
#include "Kismet/GameplayStatics.h"

namespace HouseBotTests
{
    using namespace HousePlayTest;

    /** What one bot got up to in a round. */
    struct FRecord
    {
        FVector Last = FVector::ZeroVector;
        double Walked = 0.0;
        double TopSpeed = 0.0;
        FString TopSpeedAt;
        FVector SpeedFrom = FVector::ZeroVector;
        double SpeedSince = 0.0;
        bool bOnFoot = false;
        TSet<FString> Plans;
        TSet<FName> Rooms;
        bool bHid = false;
        int32 Recoveries = 0;
        int32 GivenUp = 0;
    };

    class FBotDriver : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    protected:
        TArray<AHouseAIController*> FindBots() const
        {
            TArray<AHouseAIController*> Bots;
            for (TActorIterator<AHouseAIController> It(Server); It; ++It) { Bots.Add(*It); }
            return Bots;
        }

        int32 CountBotStates() const { return State->PlayerArray.FilterByPredicate([](const APlayerState* Each) { return Each->IsABot(); }).Num(); }

        AHouseAIController* FindMomBot() const
        {
            for (AHouseAIController* Bot : FindBots())
            {
                if (Bot->GetPlayerState<AHousePlayerState>()->IsMom()) { return Bot; }
            }
            return nullptr;
        }

        /** Mom walks in that far off, facing it. */
        void Meet(AHouseAIController& Rosa, const AActor& What, const FVector& There, const double Away) const
        {
            for (int32 Side = 0; Side < 16; ++Side)
            {
                FVector Floor;
                FHitResult Hit;
                if (Rosa.FindFloor(FVector(FVector2D(There), What.GetActorLocation().Z) + FRotator(0, Side * 22.5, 0).Vector() * Away, FVector(60, 60, 230), Floor) &&
                    !Server->LineTraceSingleByChannel(Hit, Floor + FVector(0, 0, 200), There, ECC_Visibility, FCollisionQueryParams(NAME_None, false, &What)))
                {
                    Place(*Rosa.GetBody(), Floor);
                    const FRotator Facing(0, (There - Floor).Rotation().Yaw, 0);
                    Rosa.SetControlRotation(Facing);
                    Rosa.GetBody()->SetActorRotation(Facing);
                    return;
                }
            }
            Test->AddError(TEXT("Nowhere to see it from: ") + What.GetActorNameOrLabel());
        }

        void Watch()
        {
            const double Now = Server->GetTimeSeconds();
            CostSum += HouseBots::GetMilliseconds();
            ++CostCount;
            CostPeak = FMath::Max(CostPeak, HouseBots::GetMilliseconds());
            for (AHouseAIController* Bot : FindBots())
            {
                const AHouseCharacter* Body = Bot->GetBody();
                if (!Body) { continue; }
                const int32 Id = Bot->GetPlayerState<APlayerState>()->GetPlayerId();
                FRecord* Record = Records.Find(Id);
                if (!Record)
                {
                    Record = &Records.Add(Id);
                    Record->Last = Body->GetActorLocation();
                }
                const AHouseHider* Kid = Cast<AHouseHider>(Body);
                const FVector Here = Body->GetActorLocation();
                // Somebody let out of the playpen is set down beside it, which is no running.
                const bool bOnFoot = Body->CanMoveNow() && (!Kid || Kid->Detention == EHouseDetention::Free);
                const bool bWasOnFoot = Record->bOnFoot;
                Record->bOnFoot = bOnFoot;
                if (!bOnFoot || !bWasOnFoot || Now - Record->SpeedSince > 0.5)
                {
                    // Half a second at a time.
                    if (const double Speed = FVector::Dist2D(Here, Record->SpeedFrom) / (Now - Record->SpeedSince); bOnFoot && bWasOnFoot && Speed > Record->TopSpeed)
                    {
                        Record->TopSpeed = Speed;
                        Record->TopSpeedAt = FString::Printf(TEXT("%s, %s to %s in %.2f s"), Bot->GetPlanName(), *Record->SpeedFrom.ToCompactString(), *Here.ToCompactString(), Now - Record->SpeedSince);
                    }
                    Record->SpeedFrom = Here;
                    Record->SpeedSince = Now;
                }
                Record->Walked += FMath::Min(200.0, FVector::Dist2D(Here, Record->Last));
                Record->Last = Here;
                Record->Plans.Add(Bot->GetPlanName());
                Record->Rooms.Add(HouseRooms::Find(Here).Name);
                Record->bHid |= Kid && Kid->HideSpot;
                Record->Recoveries = Bot->GetRecoveries();
                Record->GivenUp = Bot->GetGoalsGivenUp();
            }
            if (Now >= NextLogAt)
            {
                NextLogAt = Now + 5.0;
                FString Line;
                for (const AHouseAIController* Bot : FindBots())
                {
                    Line += FString::Printf(TEXT(" | %s %s@%s"), *Bot->GetPlayerState<APlayerState>()->GetPlayerName().RightChop(6), Bot->GetPlanName(),
                        Bot->GetPawn() ? HouseRooms::Find(Bot->GetPawn()->GetActorLocation()).Name : TEXT("-"));
                }
                UE_LOG(LogTemp, Verbose, TEXT("Bots %5.1f s left%s"), State->Round.PhaseEndServerTime - State->GetServerWorldTimeSeconds(), *Line);
            }
        }

        void Report(const TCHAR* Match)
        {
            for (const TPair<int32, FRecord>& Each : Records)
            {
                UE_LOG(LogTemp, Display, TEXT("%s: bot %d walked %.0f through %d rooms, hid %d, freed itself %d times, gave up %d goals: %s"), Match, Each.Key, Each.Value.Walked,
                    Each.Value.Rooms.Num(), Each.Value.bHid, Each.Value.Recoveries, Each.Value.GivenUp, *FString::Join(Each.Value.Plans, TEXT(" ")));
            }
            UE_LOG(LogTemp, Display, TEXT("%s: bots cost %.3f ms a frame on average, %.3f ms at most"), Match, CostSum / FMath::Max(1, CostCount), CostPeak);
        }

        void Forget()
        {
            Records.Reset();
            CostSum = 0.0;
            CostCount = 0;
            CostPeak = 0.f;
        }

        /** Rounds take minutes; the steps of one are given all the time it takes. */
        void KeepWaiting() { StepStarted = FPlatformTime::Seconds(); }

        TMap<int32, FRecord> Records;
        double CostSum = 0.0;
        int32 CostCount = 0;
        float CostPeak = 0.f;
        double NextLogAt = 0.0;
    };

    /** A host alone in the lobby: bots come and go, make room for a friend, then play two whole rounds. */
    class FDriveBotRounds final : public FBotDriver
    {
    public:
        using FBotDriver::FBotDriver;

    private:
        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("the host is in the lobby");
                if (State->PlayerArray.Num() == 1 && LocalId(Server) != INDEX_NONE)
                {
                    CheckLobby();
                    GEditor->RequestLateJoin();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("a friend joins the full house and a bot makes room");
                if (Clients.Num() == 1 && LocalId(Clients[0]) != INDEX_NONE && HouseBots::CountHumans(Server) == 2)
                {
                    const AGameStateBase* Theirs = Clients[0]->GetGameState();
                    if (!Theirs || Theirs->PlayerArray.Num() != HouseBots::FullHouse || HouseBots::CountHumans(Clients[0]) != 2) { break; }
                    Test->TestEqual(TEXT("The house is still full"), State->PlayerArray.Num(), HouseBots::FullHouse);
                    Test->TestEqual(TEXT("with one bot fewer"), FindBots().Num(), 4);
                    Test->TestEqual(TEXT("and its state gone, too"), CountBotStates(), 4);
                    Clients[0]->GetFirstPlayerController()->ConsoleCommand(TEXT("disconnect"));
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("the friend leaves again, and the bots stay");
                if (HouseBots::CountHumans(Server) == 1 && Clients.IsEmpty())
                {
                    Test->TestEqual(TEXT("The bots are still there"), FindBots().Num(), 4);
                    Host->LobbyChangeRoles(1);
                    Test->TestTrue(TEXT("Humans can be kids"), State->Roles == EHouseRolePreference::HumansAsKids);
                    Host->LobbyAddBot();
                    const AHouseAIController* Rosa = FindMomBot();
                    Test->TestTrue(TEXT("A bot is Mom"), Rosa && Rosa->GetPlayerState<APlayerState>()->GetPlayerName() == HouseBots::MomName);
                    Test->TestFalse(TEXT("and the host is a kid"), Host->GetPlayerState<AHousePlayerState>()->IsMom());
                    Begin(14.f, 100.f);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("five bots and the host have bodies");
                if (State->Round.Phase == EHousePhase::Chaos)
                {
                    Watch();
                    KeepWaiting();
                }
                if (State->Round.Phase == EHousePhase::Hunt && Host->GetPawn())
                {
                    Test->TestEqual(TEXT("Every kid has a body"), UHouseWorldRegistry::Get<AHouseHider>(Server).Num(), 5);
                    Test->TestEqual(TEXT("and so has Mom"), UHouseWorldRegistry::Get<AHouseSeeker>(Server).Num(), 1);
                    TSet<FName> Rooms;
                    for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(Server))
                    {
                        if (HouseBots::IsBot(Kid->GetController())) { Rooms.Add(HouseRooms::Find(Kid->GetActorLocation()).Name); }
                    }
                    Test->TestTrue(FString::Printf(TEXT("The kids scatter (%d rooms)"), Rooms.Num()), Rooms.Num() >= 3);
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("the round against an AI Mom is decided");
                if (State->Round.Phase == EHousePhase::Hunt)
                {
                    Watch();
                    KeepWaiting();
                    if (const AHouseAIController* Rosa = FindMomBot(); Rosa && Rosa->GetBrain())
                    {
                        MomRooms = static_cast<const FHouseMomBrain*>(Rosa->GetBrain())->GetRoomsVisited();
                        MomWalked = Records.FindRef(Rosa->GetPlayerState<APlayerState>()->GetPlayerId()).Walked;
                        MomThrows = static_cast<const FHouseMomBrain*>(Rosa->GetBrain())->GetThrows();
                        MomBonks = Rosa->GetPlayerState<AHousePlayerState>()->SlipperBonks;
                    }
                }
                else if (State->Round.Phase == EHousePhase::Results)
                {
                    Report(TEXT("AI Mom"));
                    UE_LOG(LogTemp, Display, TEXT("AI Mom: %d rooms, %d throws, %d bonks. %s"), MomRooms, MomThrows, MomBonks, *State->Round.Result);
                    // Between 3 and 14 rooms and at least 246 metres in 56 rounds: it depends on whom she meets first.
                    Test->TestTrue(FString::Printf(TEXT("Mom gets about (%d rooms, %.0f cm)"), MomRooms, MomWalked), MomRooms >= 2 && MomWalked > 15000.0);
                    Test->TestFalse(TEXT("Somebody wins"), State->Round.Result.IsEmpty());
                    Test->TestEqual(TEXT("Bots are in the standings and up for awards"), State->Round.RosterSummary.Num(), 6);
                    CheckRecords(true);
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("back to the lobby, and every bot is gone");
                if (!bPressed && FPlatformTime::Seconds() - StepStarted > 1.0)
                {
                    SetSpeed(1.f);
                    Host->ReturnPartyToLobby();
                    bPressed = true;
                }
                if (bPressed && State->Round.Phase == EHousePhase::Lobby)
                {
                    CheckGone();
                    bPressed = false;
                    for (int32 Index = 0; Index < 5; ++Index) { Host->LobbyAddBot(); }
                    Test->TestTrue(TEXT("The host is Mom again"), Host->GetPlayerState<AHousePlayerState>()->IsMom());
                    Begin(2.f, 170.f);
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("Mom puts a kid in the playpen");
                if (State->Round.Phase == EHousePhase::Hunt && Mom)
                {
                    AHouseCage* Cage = AHouseCage::FindAny(Server);
                    if (!Captive.IsValid())
                    {
                        for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(Server))
                        {
                            if (Kid->Detention != EHouseDetention::Free || !Kid->CanMoveNow()) { continue; }
                            Captive = Kid;
                            Place(*Kid, FVector(900, -750, 0));
                            Place(*Mom, FVector(760, -750, 0));
                            Test->TestTrue(TEXT("Mom bonks a bot"), Mode->Catch(Kid));
                            Mom->HandleCarryInteraction();
                            Test->TestTrue(TEXT("and carries it off"), Mom->CarriedKid == Kid);
                            break;
                        }
                    }
                    else if (Mom->CarriedKid)
                    {
                        Place(*Mom, Cage->GetActorTransform().TransformPosition({265, 0, 0}));
                        Mom->HandleCarryInteraction();
                    }
                    else if (Cage->HasPrisoner())
                    {
                        // To the far end of the basement.
                        Place(*Mom, FVector(3300, 3300, -640));
                        CapturedAt = Captive->GetActorLocation();
                        ++Step;
                    }
                }
                break;
            case 7:
            {
                Waiting = TEXT("another bot works the lock, note by note, and the kid is out");
                const AHouseCage* Cage = AHouseCage::FindAny(Server);
                const FLullabyLockRepState& Lock = Cage->GetLockData();
                const double Now = State->GetServerWorldTimeSeconds();
                Watch();
                if (Cage->HasPrisoner())
                {
                    Test->TestTrue(TEXT("The kid inside stays put"), !bPressed || FVector::Dist2D(Captive->GetActorLocation(), CapturedAt) < 30.0);
                    // The baby takes a moment to be set down.
                    if (!bPressed && FPlatformTime::Seconds() - StepStarted > 1.0) { bPressed = true; CapturedAt = Captive->GetActorLocation(); }
                    if (FPlatformTime::Seconds() - RoundStarted < 100.0) { KeepWaiting(); }
                }
                if (Lock.PressEventId != SeenPress && Lock.LastPressResult == 1)
                {
                    if (SeenPress != 0 && Lock.SequenceGenerationId == SeenSequence) { ShortestNote = FMath::Min(ShortestNote, Now - NoteAt); }
                    SeenPress = Lock.PressEventId;
                    SeenSequence = Lock.SequenceGenerationId;
                    NoteAt = Now;
                    ++Notes;
                }
                if (!Cage->HasPrisoner() && Notes > 0)
                {
                    UE_LOG(LogTemp, Display, TEXT("AI rescue: %d notes, the quickest %.2f s after the one before"), Notes, ShortestNote);
                    Test->TestTrue(TEXT("It took the whole tune"), Notes >= 3);
                    Test->TestTrue(TEXT("one note at a time"), ShortestNote > 0.5);
                    Test->TestTrue(TEXT("The kid is free"), Captive->Detention == EHouseDetention::Free);
                    bPressed = false;
                    ++Step;
                }
                break;
            }
            case 8:
                Waiting = TEXT("Mom rounds up all five and wins");
                if (State->Round.Phase == EHousePhase::Hunt)
                {
                    Watch();
                    if (FPlatformTime::Seconds() - RoundStarted < 130.0) { KeepWaiting(); }
                    RoundUp();
                }
                else if (State->Round.Phase == EHousePhase::Results)
                {
                    Report(TEXT("Human Mom"));
                    Test->TestEqual(TEXT("Mom wins"), State->Round.MomWins, MomWinsBefore + 1);
                    CheckRecords(false);
                    ++Step;
                }
                break;
            case 9:
                Waiting = TEXT("back to the lobby once more");
                if (!bPressed && FPlatformTime::Seconds() - StepStarted > 1.0)
                {
                    Host->ReturnPartyToLobby();
                    bPressed = true;
                }
                if (bPressed && State->Round.Phase == EHousePhase::Lobby)
                {
                    SetSpeed(1.f);
                    CheckGone();
                    return true;
                }
                break;
            }
            return false;
        }

        /** One kid after the other, whenever one is out in the open. */
        void RoundUp()
        {
            if (Mom->CarriedKid)
            {
                Place(*Mom, AHouseCage::FindAny(Server)->GetActorTransform().TransformPosition({265, 0, 0}));
                Mom->HandleCarryInteraction();
                return;
            }
            for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(Server))
            {
                if (Kid->Detention != EHouseDetention::Free || !Kid->CanMoveNow() || Kid->HasJailbreakGrace() || !Mom->CanMoveNow()) { continue; }
                Place(*Kid, FVector(900, -750, 0));
                Place(*Mom, FVector(760, -750, 0));
                Mode->Catch(Kid);
                Mom->HandleCarryInteraction();
                return;
            }
            // The rest are hiding, and will not come out next to her.
            const FVector Away(900, -750, 0);
            if (Mom->CanMoveNow() && FVector::Dist2D(Mom->GetActorLocation(), Away) > 300.0) { Place(*Mom, Away); }
        }

        void CheckLobby()
        {
            State->SetIntro(EHouseIntro::Off);
            State->GetChaos()->SetEventsEnabled(false);
            for (int32 Index = 0; Index < 8; ++Index) { Host->LobbyAddBot(); }
            TSet<FString> Names;
            TSet<int32> Colors, Ids;
            const TArray<AHouseAIController*> Bots = FindBots();
            Test->TestEqual(TEXT("Bots fill the house, and no more"), Bots.Num(), HouseBots::FullHouse - 1);
            for (const AHouseAIController* Bot : Bots)
            {
                const AHousePlayerState* Member = Bot->GetPlayerState<AHousePlayerState>();
                if (!Test->TestTrue(TEXT("A bot is a player, marked as a bot"), Member && Member->IsABot() && State->PlayerArray.Contains(Member))) { continue; }
                Names.Add(Member->GetPlayerName());
                Colors.Add(Member->ColorIndex);
                Ids.Add(Member->GetPlayerId());
            }
            Test->TestEqual(TEXT("Each has a name of its own"), Names.Num(), Bots.Num());
            Test->TestEqual(TEXT("a colour of its own"), Colors.Num(), Bots.Num());
            Test->TestEqual(TEXT("and an id of its own"), Ids.Num(), Bots.Num());
            Host->LobbyKickBot(Bots[1]->GetPlayerState<APlayerState>()->GetPlayerId());
            Test->TestEqual(TEXT("One bot is kicked"), CountBotStates(), 4);
            Host->LobbyRemoveBot();
            Test->TestEqual(TEXT("another is sent home"), CountBotStates(), 3);
            Host->LobbyAddBot();
            Host->LobbyAddBot();
            Test->TestEqual(TEXT("and the house is full again"), State->PlayerArray.Num(), HouseBots::FullHouse);
            Host->LobbyChangeRoles(-1);
            Test->TestTrue(TEXT("Roles can be drawn"), State->Roles == EHouseRolePreference::Random);
            Host->LobbyChangeRoles(1);
            Test->TestTrue(TEXT("or go back to the host as Mom"), State->Roles == EHouseRolePreference::HostAsMom && Host->GetPlayerState<AHousePlayerState>()->IsMom());
        }

        void Begin(const float Chaos, const float Hunt)
        {
            Mode->GlanceSeconds = 1.f;
            Mode->ChaosSeconds = Chaos;
            Mode->HuntSeconds = Hunt;
            Forget();
            MomWinsBefore = State->Round.MomWins;
            RoundStarted = FPlatformTime::Seconds();
            Host->LobbyStartRound();
            SetSpeed(2.f);
        }

        void SetSpeed(const float Speed) const { UGameplayStatics::SetGlobalTimeDilation(Server, Speed); }

        void CheckRecords(const bool bOwnLegs) const
        {
            int32 Movers = 0;
            for (const TPair<int32, FRecord>& Each : Records)
            {
                Movers += Each.Value.Walked > 600.0 ? 1 : 0;
                Test->TestTrue(FString::Printf(TEXT("Bot %d goes nowhere faster than its legs carry it (%.0f: %s)"), Each.Key, Each.Value.TopSpeed, *Each.Value.TopSpeedAt), !bOwnLegs || Each.Value.TopSpeed < 1100.0);
                Test->TestTrue(FString::Printf(TEXT("Bot %d seldom gets stuck (%d)"), Each.Key, Each.Value.Recoveries), Each.Value.Recoveries <= 12);
            }
            Test->TestEqual(TEXT("Five bots played"), Records.Num(), 5);
            Test->TestTrue(FString::Printf(TEXT("and got about (%d)"), Movers), Movers >= 4);
            Test->TestTrue(FString::Printf(TEXT("for next to nothing (%.3f ms)"), CostSum / FMath::Max(1, CostCount)), CostSum / FMath::Max(1, CostCount) < 0.4);
        }

        void CheckGone() const
        {
            Test->TestEqual(TEXT("No bot is left in the lobby"), FindBots().Num(), 0);
            Test->TestEqual(TEXT("nor its state"), State->PlayerArray.Num(), 1);
            Test->TestEqual(TEXT("nor a body"), UHouseWorldRegistry::Get<AHouseHider>(Server).Num() + UHouseWorldRegistry::Get<AHouseSeeker>(Server).Num(), 0);
        }

        TWeakObjectPtr<AHouseHider> Captive;
        FVector CapturedAt = FVector::ZeroVector;
        int32 MomRooms = 0;
        double MomWalked = 0.0;
        int32 MomThrows = 0;
        int32 MomBonks = 0;
        int32 MomWinsBefore = 0;
        int32 SeenPress = 0;
        int32 SeenSequence = 0;
        int32 Notes = 0;
        double NoteAt = 0.0;
        double ShortestNote = 100.0;
        double RoundStarted = 0.0;
    };

    /** The host leaves everything to an AI Mom and four AI kids, in every mode and at every skill. */
    class FDriveEveryMode final : public FBotDriver
    {
    public:
        using FBotDriver::FBotDriver;

    private:
        virtual bool Advance() override
        {
            static const TCHAR* const Names[] = {TEXT("Classic"), TEXT("Cookie Heist"), TEXT("Tattletale"), TEXT("Toy Prop Hunt"), TEXT("Midnight Snack Run")};
            constexpr EHouseBotSkill Skills[] = {EHouseBotSkill::Chill, EHouseBotSkill::Menace, EHouseBotSkill::Rowdy, EHouseBotSkill::Menace, EHouseBotSkill::Rowdy};
            switch (Step % 3)
            {
            case 0:
                Waiting = FString::Printf(TEXT("a lobby for %s"), Names[Match]);
                if (State->Round.Phase == EHousePhase::Lobby && LocalId(Server) != INDEX_NONE)
                {
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(true);
                    State->SetMatchMode(static_cast<EHouseMatchMode>(Match));
                    State->SetBotSkill(Skills[Match]);
                    if (Match == 0) { Host->LobbyChangeRoles(1); }
                    for (int32 Index = 0; Index < 5; ++Index) { Host->LobbyAddBot(); }
                    if (Match > 0) { Host->LobbyChangeRoles(1); }
                    Test->TestTrue(TEXT("The house is full and a bot is Mom"), FindBots().Num() == 5 && FindMomBot());
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 12.f;
                    Mode->HuntSeconds = 100.f;
                    Forget();
                    Stolen = Disguised = Turned = Throws = Bonks = Eaten = BackInBed = Checked = 0;
                    Host->LobbyStartRound();
                    UGameplayStatics::SetGlobalTimeDilation(Server, 3.f);
                    ++Step;
                }
                break;
            case 1:
                Waiting = FString::Printf(TEXT("a round of %s"), Names[Match]);
                if (State->Round.Phase != EHousePhase::Results)
                {
                    KeepWaiting();
                    Watch();
                    Count();
                }
                else
                {
                    Report(Names[Match]);
                    UE_LOG(LogTemp, Display, TEXT("%s, %s: %d throws, %d bonks, %d jars, %d disguises, %d turned, %d snacks, %d back in bed, %d beds checked. %s"), Names[Match], HouseBots::GetSkillName(State->BotSkill),
                        Throws, Bonks, Stolen, Disguised, Turned, Eaten, BackInBed, Checked, *State->Round.Result);
                    // Now and then Mom keeps them busy for a whole round. That one is played again.
                    bAgain = (Match == 1 ? Stolen : Match == 3 ? Disguised : Match == 4 ? FMath::Min(Eaten, BackInBed) : 1) == 0 && ++Tries < 3;
                    if (Match == 1 && !bAgain) { Test->TestTrue(TEXT("Bots steal cookies"), Stolen > 0); }
                    if (Match == 3 && !bAgain) { Test->TestTrue(TEXT("Bots dress up as lamps"), Disguised > 0); }
                    if (Match == 4 && !bAgain) { Test->TestTrue(TEXT("Bots eat midnight snacks and go back to bed"), Eaten > 0 && BackInBed > 0); }
                    ++Step;
                }
                break;
            default:
                Waiting = TEXT("back to the lobby");
                if (!bPressed && FPlatformTime::Seconds() - StepStarted > 0.5)
                {
                    Host->ReturnPartyToLobby();
                    bPressed = true;
                }
                if (bPressed && State->Round.Phase == EHousePhase::Lobby)
                {
                    bPressed = false;
                    UGameplayStatics::SetGlobalTimeDilation(Server, 1.f);
                    Test->TestEqual(TEXT("The bots have gone home"), FindBots().Num(), 0);
                    ++Step;
                    if (bAgain) { return false; }
                    Tries = 0;
                    return ++Match == 5;
                }
                break;
            }
            return false;
        }

        void Count()
        {
            int32 Jars = 0, Lamps = 0;
            for (AHouseAIController* Bot : FindBots())
            {
                const AHousePlayerState* Member = Bot->GetPlayerState<AHousePlayerState>();
                Jars += Member->CookiesStolen;
                const AHouseHider* Kid = Cast<AHouseHider>(Bot->GetBody());
                const bool bInBed = Kid && AHouseBed::FindUnder(*Kid);
                BackInBed += bInBed && WereUp.Contains(Bot) ? 1 : 0;
                if (bInBed) { WereUp.Remove(Bot); }
                else if (Kid) { WereUp.Add(Bot); }
                Lamps += Member->TimeDisguisedSeconds > 0.f ? 1 : 0;
                Turned = FMath::Max(Turned, Member->bTattletale ? 1 : 0);
                if (Bot->GetBody() && Bot->GetBody()->IsA<AHouseSeeker>() && Member->IsMom())
                {
                    Throws = static_cast<const FHouseMomBrain*>(Bot->GetBrain())->GetThrows();
                    Bonks = Member->SlipperBonks;
                }
            }
            Stolen = FMath::Max(Stolen, Jars);
            Eaten = State->Round.StolenSnacks;
            for (TActorIterator<AHouseBed> It(Server); It; ++It)
            {
                const bool bChecking = It->GetRepState().CheckingSeeker != nullptr;
                Checked += bChecking && !BeingChecked.Contains(*It) ? 1 : 0;
                if (bChecking) { BeingChecked.Add(*It); }
                else { BeingChecked.Remove(*It); }
            }
            Disguised = FMath::Max(Disguised, Lamps);
        }

        int32 Match = 0;
        int32 Tries = 0;
        bool bAgain = false;
        int32 Stolen = 0;
        int32 Eaten = 0;
        int32 BackInBed = 0;
        int32 Checked = 0;
        TSet<const AHouseAIController*> WereUp;
        TSet<const AHouseBed*> BeingChecked;
        int32 Disguised = 0;
        int32 Turned = 0;
        int32 Throws = 0;
        int32 Bonks = 0;
    };

    /** A kid takes the chute and both bounces of the trampoline, then Mom falls for a pillow. */
    class FDriveShortcuts final : public FBotDriver
    {
    public:
        using FBotDriver::FBotDriver;

    private:
        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("a lobby with an AI Mom and an AI kid");
                if (State->Round.Phase == EHousePhase::Lobby && LocalId(Server) != INDEX_NONE)
                {
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    Host->LobbyChangeRoles(1);
                    Host->LobbyAddBot();
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 32.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the kid is on its feet");
                for (AHouseAIController* Each : FindBots())
                {
                    if (State->Round.Phase != EHousePhase::Chaos || !Cast<AHouseHider>(Each->GetPawn())) { continue; }
                    // It keeps its legs, and the test does the thinking.
                    Bot = Each;
                    Server->GetTimerManager().ClearAllTimersForObject(Each);
                    const AHouseLaundryChute* Chute = *TActorIterator<AHouseLaundryChute>(Server);
                    Send(Chute->GetInteractPoint() + Chute->GetActorForwardVector() * 150.0, Chute->GetRidePoint(1.f));
                    ++Step;
                    break;
                }
                break;
            case 2:
            {
                Waiting = TEXT("down the laundry chute");
                const FVector Here = Bot->GetPawn()->GetActorLocation();
                bRode |= Here.Z > 250.0 && Here.Z < 600.0 && FVector::Dist2D(Here, TActorIterator<AHouseLaundryChute>(Server)->GetActorLocation()) < 400.0;
                if (HasArrived())
                {
                    Test->TestTrue(TEXT("The kid slid down, and did not take the stairs"), bRode);
                    Bounce(0);
                    ++Step;
                }
                break;
            }
            case 3:
            case 4:
                Waiting = FString::Printf(TEXT("up to landing %d of the trampoline"), Step - 3);
                if (HasArrived())
                {
                    Test->TestTrue(TEXT("The trampoline did it"), TActorIterator<AHouseTrampoline>(Server)->GetBouncesShown() > BouncesBefore);
                    if (Step == 3) { Bounce(1); }
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("Mom comes home");
                KeepWaiting();
                if (AHouseAIController* Rosa = State->Round.Phase == EHousePhase::Hunt ? FindMomBot() : nullptr; Rosa && Rosa->GetBody())
                {
                    AHouseHider* Me = CastChecked<AHouseHider>(Host->GetPawn());
                    Place(*Me, FVector(900, -750, 0));
                    Decoy = AHouseDecoy::Place(*Me, nullptr);
                    Place(*Me, FVector(3300, 3300, -640));
                    Place(*Bot->GetBody(), FVector(3100, 3300, -640));
                    if (Test->TestTrue(TEXT("A pillow in pyjamas stands on the floor"), Decoy.IsValid() && Decoy->IsPlaced())) { Meet(*Rosa, *Decoy, Decoy->GetActorLocation() + FVector(0, 0, 45), 700.0); }
                    ++Step;
                }
                break;
            default:
                Waiting = TEXT("Mom falls for the decoy");
                if (!Decoy.IsValid() || Decoy->IsPopped())
                {
                    UE_LOG(LogTemp, Display, TEXT("Mom fell for it after %.1f s and %d throws"), FPlatformTime::Seconds() - StepStarted,
                        static_cast<const FHouseMomBrain*>(FindMomBot()->GetBrain())->GetThrows());
                    return true;
                }
                break;
            }
            return false;
        }

        void Send(const FVector& From, const FVector& To)
        {
            FVector Start;
            Test->TestTrue(TEXT("There is floor at both ends"), Bot->FindFloor(From, FVector(120, 120, 260), Start) && Bot->FindFloor(To, FVector(120, 120, 260), Goal));
            Place(*Bot->GetBody(), Start);
            Bot->Go(Goal);
        }

        void Bounce(const int32 Landing)
        {
            const AHouseTrampoline* Trampoline = *TActorIterator<AHouseTrampoline>(Server);
            const FVector To = Trampoline->GetActorTransform().TransformPosition(Trampoline->Landings[Landing]);
            BouncesBefore = Trampoline->GetBouncesShown();
            Send(Trampoline->GetActorLocation() - (To - Trampoline->GetActorLocation()).GetSafeNormal2D() * 380.0, To);
        }

        bool HasArrived() const { return Bot->IsNear(Goal, 90.f) && Bot->GetBody()->GetCharacterMovement()->IsMovingOnGround(); }

        TWeakObjectPtr<AHouseAIController> Bot;
        TWeakObjectPtr<AHouseDecoy> Decoy;
        FVector Goal = FVector::ZeroVector;
        int32 BouncesBefore = 0;
        bool bRode = false;
    };

    /** An AI Mom in the door of a dark bedroom, and somebody in there sleeps with a cake in their arms. */
    class FDriveBedCheck final : public FBotDriver
    {
    public:
        using FBotDriver::FBotDriver;

    private:
        virtual bool Advance() override
        {
            AHouseAIController* Rosa = FindMomBot();
            AHouseHider* Me = Cast<AHouseHider>(Host->GetPawn());
            switch (Step)
            {
            case 0:
                Waiting = TEXT("a lobby with an AI Mom");
                if (State->Round.Phase == EHousePhase::Lobby && LocalId(Server) != INDEX_NONE)
                {
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    State->SetMatchMode(EHouseMatchMode::MidnightSnack);
                    Host->LobbyAddBot();
                    Host->LobbyChangeRoles(1);
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 4.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("Mom wakes up");
                if (State->Round.Phase == EHousePhase::Hunt && Rosa && Rosa->GetBody() && Me)
                {
                    Bed = Cast<AHouseBed>(Me->HideSpot);
                    if (!Test->TestTrue(TEXT("I am in bed"), Bed.IsValid())) { return true; }
                    Room = HouseRooms::FindIndex(Bed->GetActorLocation());
                    Test->TestFalse(TEXT("It is dark in here"), State->IsRoomLit(Room));
                    Me->GetTummy()->Take(EHouseSnack::Cake);
                    Test->TestTrue(TEXT("That will not go unnoticed"), Me->GetTummy()->GetTell() == EHouseBedTell::Snack);
                    // The switch is by the door that she comes in through.
                    const AHouseLightSwitch* Switch = nullptr;
                    for (TActorIterator<AHouseLightSwitch> It(Server); It; ++It) { if (It->GetRoom() == Room) { Switch = *It; } }
                    FVector Floor;
                    if (!Test->TestNotNull(TEXT("The bedroom has a switch"), Switch) ||
                        !Test->TestTrue(TEXT("with floor by it"), Rosa->FindStand(Switch->GetInteractPoint(), *Switch, HouseFixtureTuning::MomRange - 25.f, Floor)))
                    {
                        return true;
                    }
                    Place(*Rosa->GetBody(), Floor);
                    Rosa->SetControlRotation(FRotator(0, (Bed->GetActorLocation() - Floor).Rotation().Yaw, 0));
                    ++Step;
                }
                break;
            default:
                Waiting = TEXT("Mom turns on the light, looks under the covers and finds the cake");
                if (Bed->GetRepState().CheckingSeeker && !bChecked)
                {
                    bChecked = true;
                    Test->TestTrue(TEXT("Lights on first"), State->IsRoomLit(Room));
                    Test->TestTrue(TEXT("It is the AI Mom who looks"), Bed->GetRepState().CheckingSeeker == Rosa->GetBody());
                }
                if (Me->Detention != EHouseDetention::Free)
                {
                    Test->TestTrue(TEXT("Busted in bed"), bChecked && Rosa->GetPlayerState<AHousePlayerState>()->SlipperBonks == 1);
                    UE_LOG(LogTemp, Display, TEXT("Mom took %.1f s for the light and the bed"), FPlatformTime::Seconds() - StepStarted);
                    return true;
                }
                break;
            }
            return false;
        }

        TWeakObjectPtr<AHouseBed> Bed;
        int32 Room = INDEX_NONE;
        bool bChecked = false;
    };

    /** Two friends on a 60 ms connection against an AI Mom, with the opening and the ending. */
    class FDriveCoop final : public FBotDriver
    {
    public:
        using FBotDriver::FBotDriver;

    private:
        virtual bool Advance() override
        {
            UWorld* Client = Clients.IsEmpty() ? nullptr : Clients[0];
            switch (Step)
            {
            case 0:
                Waiting = TEXT("a friend is in the lobby");
                if (Client && State->PlayerArray.Num() == 2 && LocalId(Client) != INDEX_NONE)
                {
                    AddLag();
                    State->SetIntro(EHouseIntro::Fast);
                    State->GetChaos()->SetEventsEnabled(false);
                    Mode->ChaosSeconds = 8.f;
                    Mode->HuntSeconds = 40.f;
                    Host->LobbyChangeRoles(1);
                    for (int32 Index = 0; Index < 4; ++Index) { Host->LobbyAddBot(); }
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("both see who is Mom");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::IntroCutscene && UHouseIntroCutsceneDirector::Get(World) && UHouseIntroCutsceneDirector::Get(World)->IsPlaying(); }))
                {
                    // The roles take a moment to get there.
                    const bool bRosa = Everywhere([](UWorld* World)
                    {
                        const TObjectPtr<APlayerState>* Star = World->GetGameState()->PlayerArray.FindByPredicate([](const APlayerState* Each) { return CastChecked<AHousePlayerState>(Each)->IsMom(); });
                        return Star && (*Star)->IsABot() && (*Star)->GetPlayerName() == HouseBots::MomName;
                    });
                    if (bRosa) { ++Step; }
                }
                break;
            case 2:
                Waiting = TEXT("the round runs its course");
                if (State->Round.Phase == EHousePhase::Chaos || State->Round.Phase == EHousePhase::Hunt || State->Round.Phase == EHousePhase::IntroCutscene) { KeepWaiting(); }
                if (State->Round.Phase == EHousePhase::Chaos || State->Round.Phase == EHousePhase::Hunt)
                {
                    Watch();
                    Compare(*Client);
                }
                if (State->Round.Phase == EHousePhase::Results) { ++Step; }
                break;
            case 3:
                Waiting = TEXT("both watch the ending");
                if (Everywhere([](UWorld* World) { return UHouseVictoryCutsceneDirector::Get(World) && UHouseVictoryCutsceneDirector::Get(World)->IsPlaying(); }))
                {
                    Report(TEXT("Co-op"));
                    UE_LOG(LogTemp, Display, TEXT("Co-op: bots seen %d times by the friend, %.0f cm out on average, %.0f at worst for a walking one; body jumps %d; %s"), Compared,
                        ErrorSum / FMath::Max(1, Compared), WorstError, Jumps, *State->Round.Result);
                    Test->TestTrue(TEXT("The friend saw the bots all along"), Compared > 500);
                    Test->TestTrue(FString::Printf(TEXT("where they are (%.0f cm)"), ErrorSum / FMath::Max(1, Compared)), ErrorSum / FMath::Max(1, Compared) < 110.0);
                    Test->TestTrue(FString::Printf(TEXT("moving smoothly (%d jumps in %d)"), Jumps, Compared), Jumps < Compared / 50);
                    Test->TestTrue(TEXT("and walking, not sliding"), bSawAnimation);
                    return true;
                }
                break;
            }
            return false;
        }

        void Compare(UWorld& Client)
        {
            for (const AHouseAIController* Bot : FindBots())
            {
                const AHouseCharacter* Real = Bot->GetBody();
                const int32 Id = Bot->GetPlayerState<APlayerState>()->GetPlayerId();
                if (!Real || Real->GetVelocity().SizeSquared2D() < FMath::Square(100.0)) { Shown.Remove(Id); continue; }
                for (TActorIterator<AHouseCharacter> It(&Client); It; ++It)
                {
                    if (!It->GetPlayerState() || It->GetPlayerState()->GetPlayerId() != Id) { continue; }
                    const FVector Body = It->GetMesh()->GetComponentLocation();
                    const double Error = FVector::Dist2D(It->GetActorLocation(), Real->GetActorLocation());
                    ++Compared;
                    ErrorSum += Error;
                    WorstError = FMath::Max(WorstError, Error);
                    if (const FVector* Before = Shown.Find(Id); Before && FVector::Dist2D(Body, *Before) > 45.0 + 1100.0 * Client.GetDeltaSeconds()) { ++Jumps; }
                    Shown.Add(Id, Body);
                    bSawAnimation |= It->GetMesh()->GetAnimInstance() && It->GetVelocity().Size2D() > 100.0;
                }
            }
        }

        TMap<int32, FVector> Shown;
        int32 Compared = 0;
        int32 Jumps = 0;
        double ErrorSum = 0.0;
        double WorstError = 0.0;
        bool bSawAnimation = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseBotRoundTest, "MomsSlipper.AI.BotLifecycleAndRound",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseBotRoundTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseBotTests::FDriveBotRounds>(this), PIE_ListenServer, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseBotModesTest, "MomsSlipper.AI.EveryModeAndSkill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseBotModesTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseBotTests::FDriveEveryMode>(this), PIE_ListenServer, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseBotShortcutTest, "MomsSlipper.AI.ShortcutsAndDecoy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseBotShortcutTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseBotTests::FDriveShortcuts>(this), PIE_ListenServer, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseBotBedCheckTest, "MomsSlipper.AI.MomChecksABed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseBotBedCheckTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseBotTests::FDriveBedCheck>(this), PIE_ListenServer, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseBotCoopTest, "MomsSlipper.AI.CoopUnderLag",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseBotCoopTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseBotTests::FDriveCoop>(this), PIE_ListenServer, 2);
    return true;
}

#endif
