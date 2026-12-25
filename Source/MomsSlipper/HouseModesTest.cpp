#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HouseCookieHeist.h"
#include "HouseDisguise.h"
#include "HouseHUD.h"
#include "HouseHudOverlay.h"
#include "HouseMatchRules.h"
#include "HousePlayTest.h"
#include "HouseProp.h"
#include "HouseSlipper.h"
#include "HouseTattletale.h"

namespace HouseModes
{
    using namespace HousePlayTest;

    TArray<AHouseCookieJar*> FindJars(const UWorld* World)
    {
        TArray<AHouseCookieJar*> Jars;
        for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(World))
        {
            if (AHouseCookieJar* Jar = Cast<AHouseCookieJar>(Pickup)) { Jars.Add(Jar); }
        }
        return Jars;
    }

    /** Jars marked on this machine's screen, which has to be moved on by hand because nothing is painted here. */
    int32 CountJarMarks(const UWorld* World)
    {
        const AHouseHUD* Hud = World->GetFirstPlayerController()->GetHUD<AHouseHUD>();
        if (!Hud || !Hud->GetGameplayWidget()) { return INDEX_NONE; }
        Hud->GetGameplayWidget()->Refresh(0.f);
        return Hud->GetGameplayWidget()->GetMarkers().Count(EHouseIcon::Cookie);
    }

    AHouseProp* FindProp(const UWorld* World, const TCHAR* Name)
    {
        for (AHouseProp* Prop : UHouseWorldRegistry::Get<AHouseProp>(World))
        {
            if (Prop->PropName == Name) { return Prop; }
        }
        return nullptr;
    }

    AHouseTattletale* FindTattletale(UWorld* World, const int32 PlayerId)
    {
        for (TActorIterator<AHouseTattletale> It(World); It; ++It)
        {
            if (It->GetPlayerState() && It->GetPlayerState()->GetPlayerId() == PlayerId) { return *It; }
        }
        return nullptr;
    }

    const AHousePlayerState* FindPlayer(const UWorld* World, const int32 PlayerId)
    {
        for (const APlayerState* Player : World->GetGameState<AHouseGameState>()->PlayerArray)
        {
            if (Player && Player->GetPlayerId() == PlayerId) { return Cast<AHousePlayerState>(Player); }
        }
        return nullptr;
    }

    /** One evening with a host and two remote clients: every mode in turn, through the lobby each time. */
    class FDriveEveryMode final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        virtual bool Advance() override
        {
            const int32 Before = Step;
            const bool bDone = Step < 10 ? PlayHeist() : Step < 20 ? PlayTattletale() : Step < 30 ? PlayPropHunt() : PlayClassic();
            if (Step != Before)
            {
                bPressed = false;
                bHolding = false;
            }
            return bDone;
        }

        bool PlayHeist()
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two clients connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    AddLag();
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 1.f;
                    State->GetChaos()->SetEventsEnabled(false);
                    Test->TestEqual(TEXT("A new lobby plays Classic"), State->MatchMode, EHouseMatchMode::Classic);
                    Mode->RequestSetMatchMode(Cast<AHouseController>(FindPlayer(Server, First)->GetOwner()), EHouseMatchMode::Tattletale);
                    Test->TestEqual(TEXT("Only the host picks the mode"), State->MatchMode, EHouseMatchMode::Classic);
                    Host->LobbyChangeMatchMode(-1);
                    Test->TestEqual(TEXT("The selector wraps around"), State->MatchMode, EHouseMatchMode::MidnightSnack);
                    Host->LobbyChangeMatchMode(1);
                    StartRound(1, EHouseMatchMode::CookieHeist, 4.f, 170.f);
                }
                break;
            case 1:
                Waiting = TEXT("five hot jars stand in the house on every machine");
                if (BodiesAreReady() && Everywhere([](UWorld* World) { return FindJars(World).Num() == HouseHeistTuning::JarCount; }))
                {
                    AHouseCookieJar* Jar = FindJars(Server)[0];
                    GoToJar(First, *Jar);
                    Test->TestFalse(TEXT("Nobody can rob a jar before Mom is home"), Jar->UseByKid(*Kid(Server, First)));
                    Host->LobbyChangeMatchMode(1);
                    Test->TestEqual(TEXT("The mode is fixed while a round is on"), State->MatchMode, EHouseMatchMode::CookieHeist);
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("a remote kid holds E and everybody sees the theft");
                if (State->Round.Phase != EHousePhase::Hunt) { break; }
                if (!bPressed)
                {
                    Place(*Mom, FVector(900, -750, 0));
                    FindJars(Server)[0]->SetCoolAt(State->GetServerWorldTimeSeconds());
                    GoToJar(First, *FindJars(Server)[0]);
                    bPressed = true;
                }
                else if (!bHolding && Cast<AHouseCookieJar>(Kid(ClientOf(First), First)->FindNearbyMischief()))
                {
                    Press(*Player(First));
                    bHolding = true;
                }
                if (Everywhere([this](UWorld* World)
                {
                    const AHouseCookieJar* Robbed = Kid(World, First) ? AHouseCookieJar::FindRobbedBy(*Kid(World, First)) : nullptr;
                    return Robbed && Robbed->GetProgress() > 0.2f;
                }))
                {
                    Release(*Player(First));
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("letting go starts the jar over, and Mom and the kids see where all five are");
                if (Everywhere([this](UWorld* World) { return !AHouseCookieJar::FindRobbedBy(*Kid(World, First)) && CountJarMarks(World) == HouseHeistTuning::JarCount; }))
                {
                    Test->TestEqual(TEXT("A nibble is not a theft"), State->Round.CookiesStolen, 0);
                    Press(*Player(First));
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("three seconds of holding E empties the jar, and its mark goes everywhere");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.CookiesStolen == 1 && CountJarMarks(World) == HouseHeistTuning::JarCount - 1; }))
                {
                    Release(*Player(First));
                    Test->TestTrue(TEXT("It took the whole hold"), FPlatformTime::Seconds() - StepStarted >= HouseHeistTuning::HeistSeconds - 0.1);
                    Test->TestEqual(TEXT("The thief gets the credit"), FindPlayer(Server, First)->CookiesStolen, 1);
                    ++Step;
                }
                break;
            case 5:
                Waiting = TEXT("a bonk breaks up a theft");
                if (!bPressed)
                {
                    AHouseCookieJar* Jar = FindFullJar();
                    Jar->SetCoolAt(State->GetServerWorldTimeSeconds());
                    GoToJar(Second, *Jar);
                    Test->TestTrue(TEXT("The second kid digs in"), Jar->UseByKid(*Kid(Server, Second)));
                    Test->TestFalse(TEXT("and nobody else until they are done"), Jar->UseByKid(*Kid(Server, First)));
                    bPressed = true;
                }
                else if (!bHolding)
                {
                    Test->TestTrue(TEXT("Mom bonks the thief"), Mode->Catch(Kid(Server, Second)));
                    bHolding = true;
                }
                else if (Everywhere([this](UWorld* World) { return !AHouseCookieJar::FindRobbedBy(*Kid(World, Second)); }))
                {
                    ++Step;
                }
                break;
            case 6:
                Waiting = TEXT("the other four jars are emptied and the kids win");
                if (AHouseCookieJar* Jar = State->Round.Phase == EHousePhase::Hunt && !AHouseCookieJar::FindRobbedBy(*Kid(Server, First)) ? FindFullJar() : nullptr)
                {
                    Jar->SetCoolAt(State->GetServerWorldTimeSeconds());
                    GoToJar(First, *Jar);
                    Jar->UseByKid(*Kid(Server, First));
                }
                if (SeesResults(false, TEXT("COOKIES GONE!"), EHouseAwardId::CookieMonster))
                {
                    Test->TestEqual(TEXT("Every jar counted"), State->Round.CookiesStolen, HouseHeistTuning::JarCount);
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 7:
                Waiting = TEXT("the lobby is clean and still set to Cookie Heist");
                if (LobbyIsClean()) { StartRound(0, EHouseMatchMode::CookieHeist, 2.f, 3.f); }
                break;
            case 8:
                Waiting = TEXT("the clock runs out on the cookie thieves");
                if (SeesResults(true, TEXT("BEDTIME!")))
                {
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 9:
                Waiting = TEXT("the lobby is clean after a lost heist");
                if (LobbyIsClean()) { StartRound(1, EHouseMatchMode::Tattletale, 3.f, 170.f); }
                break;
            default:
                break;
            }
            return false;
        }

        bool PlayTattletale()
        {
            switch (Step)
            {
            case 10:
                Waiting = TEXT("Mom bonks the first kid");
                if (BodiesAreReady() && State->Round.Phase == EHousePhase::Hunt)
                {
                    Test->TestTrue(TEXT("No jars outside Cookie Heist"), FindJars(Server).IsEmpty());
                    if (!BonkAndCarry(First)) { return true; }
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("the kid is grounded on every machine");
                DropInPlaypen();
                if (Everywhere([this](UWorld* World)
                {
                    return FindPlayer(World, First)->SwitchesSidesAt > 0.0 && Kid(World, First) && Kid(World, First)->Detention == EHouseDetention::Caged;
                }))
                {
                    Test->TestEqual(TEXT("The hunt goes on"), State->Round.Phase, EHousePhase::Hunt);
                    ++Step;
                }
                break;
            case 12:
                Waiting = TEXT("the grounded kid comes back as a tattletale on every machine");
                if (Everywhere([this](UWorld* World)
                {
                    const AHouseTattletale* Seen = FindTattletale(World, First);
                    const AHousePlayerState* Info = FindPlayer(World, First);
                    return Seen && Seen->Slipper && !Kid(World, First) && Info->bTattletale && Info->HouseRole == EHouseRole::Seeker && Info->SwitchesSidesAt == 0.0;
                }))
                {
                    const double Took = FPlatformTime::Seconds() - StepStarted;
                    Test->TestTrue(FString::Printf(TEXT("After about three seconds (%.1f)"), Took), Took > 2.0 && Took < 5.0);
                    Test->TestEqual(TEXT("One kid is left"), State->Round.HidersRemaining, 1);
                    Test->TestFalse(TEXT("The playpen is empty again"), AHouseCage::FindAny(Server)->HasPrisoner());
                    Test->TestTrue(TEXT("Mom is still Mom"), Mom && !Mom->IsA<AHouseTattletale>() && FindPlayer(Server, MomId())->IsMom());
                    ++Step;
                }
                break;
            case 13:
                Waiting = TEXT("the tattletale's own throw misses and floors them for a moment");
                if (!bPressed && FPlatformTime::Seconds() - StepStarted > 1.0)
                {
                    // Out of the way, or the aim assist finds them.
                    PlaceKid(Second, FVector(-900, -1000, 0));
                    for (UWorld* World : {Server, ClientOf(First)}) { Place(*FindTattletale(World, First), FVector(500, -750, 0)); }
                    FindTattletale(ClientOf(First), First)->RequestThrow();
                    bPressed = true;
                }
                if (const AHouseTattletale* Thrower = FindTattletale(Server, First); bPressed && Thrower->bPassedOut)
                {
                    const double Down = Thrower->StunnedUntil - State->GetServerWorldTimeSeconds();
                    Test->TestTrue(FString::Printf(TEXT("Back up sooner than Mom (%.2f)"), Down), Down > 0.5 && Down <= HouseTattletaleTuning::StunSeconds);
                    ++Step;
                }
                break;
            case 14:
                Waiting = TEXT("the tattletale slippers the last kid");
                if (AHouseTattletale* Thrower = FindTattletale(Server, First);
                    !bPressed && !Thrower->bPassedOut && Thrower->IsSlipperReady(State->GetServerWorldTimeSeconds()))
                {
                    PlaceKid(Second, FVector(760, -750, 0));
                    Throw(*Thrower, Kid(Server, Second)->GetActorLocation());
                    bPressed = true;
                }
                if (Everywhere([this](UWorld* World) { return Kid(World, Second) && Kid(World, Second)->Detention == EHouseDetention::Downed; }))
                {
                    Test->TestEqual(TEXT("The tattletale gets the bonk"), FindPlayer(Server, First)->SlipperBonks, 1);
                    Test->TestEqual(TEXT("Mom keeps only her own"), FindPlayer(Server, MomId())->SlipperBonks, 1);
                    AHouseTattletale* Thrower = FindTattletale(Server, First);
                    const FVector Beside = Kid(Server, Second)->GetActorLocation() * FVector(1, 1, 0) - FVector(120, 0, 0);
                    Place(*Thrower, Beside);
                    Thrower->HandleCarryInteraction();
                    Test->TestNull(TEXT("A tattletale cannot carry anybody"), Thrower->CarriedKid.Get());
                    Place(*Thrower, FVector(200, -750, 0));
                    PickUp(Second);
                    ++Step;
                }
                break;
            case 15:
                Waiting = TEXT("grounding the last kid ends the round");
                if (State->Round.Phase == EHousePhase::Hunt) { DropInPlaypen(); }
                if (SeesResults(true, TEXT("ALL GROUNDED!"), EHouseAwardId::OriginalMom))
                {
                    const FHousePlayerSummary* Row = FindRow(First);
                    Test->TestTrue(TEXT("The results know who told"), Row && Row->bTattletale);
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 16:
                Waiting = TEXT("the tattletale is a kid again in the lobby");
                if (LobbyIsClean()) { StartRound(0, EHouseMatchMode::Tattletale, 3.f, 12.f); }
                break;
            case 17:
                Waiting = TEXT("Mom bonks one kid with little time left");
                if (BodiesAreReady() && State->Round.Phase == EHousePhase::Hunt)
                {
                    if (!BonkAndCarry(First)) { return true; }
                    ++Step;
                }
                break;
            case 18:
                Waiting = TEXT("one free kid at 0:00 wins");
                if (State->Round.Phase == EHousePhase::Hunt) { DropInPlaypen(); }
                bPressed |= FindTattletale(Server, First) != nullptr;
                if (SeesResults(false, TEXT("TIME'S UP!"), EHouseAwardId::LastKidStanding))
                {
                    Test->TestTrue(TEXT("One kid had switched sides"), bPressed);
                    const FHouseAward* Crown = State->Round.Awards.FindByPredicate([](const FHouseAward& Each) { return Each.Id == EHouseAwardId::LastKidStanding; });
                    Test->TestEqual(TEXT("The crown goes to the kid who kept quiet"), Crown->WinnerName, FindPlayer(Server, Second)->GetPlayerName());
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 19:
                Waiting = TEXT("the lobby is clean after Tattletale");
                if (LobbyIsClean()) { StartRound(1, EHouseMatchMode::ToyPropHunt, 4.f, 170.f); }
                break;
            default:
                break;
            }
            return false;
        }

        bool PlayPropHunt()
        {
            const TCHAR* Ball = TEXT("the soccer ball");
            switch (Step)
            {
            case 20:
                Waiting = TEXT("a remote kid looks at a ball and becomes it with E");
                if (!BodiesAreReady()) { break; }
                if (!bPressed)
                {
                    PlaceKid(First, FVector(-1300, 2760, 700));
                    bPressed = true;
                }
                // The new body's input needs a moment to be hooked up.
                if (!bHolding && FPlatformTime::Seconds() - StepStarted > 1.5)
                {
                    LookAt(*Player(First), FindProp(ClientOf(First), Ball)->Mesh->Bounds.Origin);
                    if (const AHouseProp* Seen = Kid(ClientOf(First), First)->GetDisguise()->FindPropInView(); Seen && Seen->PropName == Ball)
                    {
                        Press(*Player(First));
                        bHolding = true;
                    }
                }
                if (Everywhere([this, Ball](UWorld* World)
                {
                    const AHouseHider* Seen = Kid(World, First);
                    return Seen && Seen->GetDisguise()->IsDisguised() && Seen->GetDisguise()->GetProp() == FindProp(World, Ball) && !Seen->GetVisibleBody()->IsVisible();
                }))
                {
                    Test->TestTrue(TEXT("The next disguise has to wait"), Kid(Server, First)->GetDisguise()->GetCooldownRemaining() > 4.f);
                    Test->TestFalse(TEXT("So a second one is refused"), Kid(Server, First)->GetDisguise()->Become(FindProp(Server, TEXT("the giant toy block"))));
                    Press(*Player(First), EKeys::R);
                    ++Step;
                }
                break;
            case 21:
                Waiting = TEXT("R locks the rotation on every machine");
                if (Everywhere([this](UWorld* World) { return Kid(World, First)->GetDisguise()->IsLocked(); }))
                {
                    Test->TestFalse(TEXT("R does not make a ball faint"), Kid(Server, First)->bRagdoll);
                    ++Step;
                }
                break;
            case 22:
                Waiting = TEXT("a throw over the ball goes through the kid who is not there");
                if (State->Round.Phase != EHousePhase::Hunt) { break; }
                if (!bPressed)
                {
                    HuntStartedAt = FPlatformTime::Seconds();
                    PlaceKid(First, FVector(760, -750, 0));
                    PlaceKid(Second, FVector(-900, -750, 0));
                    Place(*Mom, FVector(360, -750, 0));
                    Throw(*Mom, Kid(Server, First)->GetActorLocation() + FVector(0, 0, 25));
                    bPressed = true;
                }
                if (Mom->bPassedOut)
                {
                    Test->TestEqual(TEXT("The ball was not hit"), Kid(Server, First)->Detention, EHouseDetention::Free);
                    Test->TestTrue(TEXT("And is still a ball"), Kid(Server, First)->GetDisguise()->IsDisguised());
                    ++Step;
                }
                break;
            case 23:
                Waiting = TEXT("a real plant only stings");
                if (!bPressed && !Mom->bPassedOut && Mom->IsSlipperReady(State->GetServerWorldTimeSeconds()))
                {
                    PlaceKid(First, FVector(500, -300, 0));
                    const FVector Plant = FindProp(Server, TEXT("Mom's favorite plant"))->Mesh->Bounds.Origin;
                    Place(*Mom, FVector(Plant.X - 300, Plant.Y, 0));
                    Throw(*Mom, Plant);
                    bPressed = true;
                }
                if (bPressed && Mom->BamboozledLine.StartsWith(TEXT("JUST ")))
                {
                    const float Wait = Mom->GetSlipperCooldownRemaining(State->GetServerWorldTimeSeconds());
                    Test->TestTrue(FString::Printf(TEXT("One second without a slipper (%.2f, %s)"), Wait, *Mom->BamboozledLine),
                        Wait > 0.5f && Wait <= HouseDisguiseTuning::RecoilSeconds);
                    Test->TestFalse(TEXT("Mom stays on her feet"), Mom->bPassedOut);
                    ++Step;
                }
                break;
            case 24:
                Waiting = TEXT("a giggle gives the ball away on every machine");
                if (Everywhere([this](UWorld* World) { return Kid(World, First)->GetDisguise()->GetTauntCount() > 0; }))
                {
                    const double After = FPlatformTime::Seconds() - HuntStartedAt;
                    Test->TestTrue(FString::Printf(TEXT("About twenty seconds in (%.1f)"), After), After > HouseDisguiseTuning::TauntMinSeconds - 1.0);
                    ++Step;
                }
                break;
            case 25:
                Waiting = TEXT("the slipper hits the ball and a kid falls out");
                if (!bPressed && Mom->IsSlipperReady(State->GetServerWorldTimeSeconds()))
                {
                    PlaceKid(First, FVector(760, -750, 0));
                    Place(*Mom, FVector(460, -750, 0));
                    Throw(*Mom, FVector(760, -750, 24));
                    bPressed = true;
                }
                if (Everywhere([this](UWorld* World)
                {
                    const AHouseHider* Seen = Kid(World, First);
                    return Seen->Detention == EHouseDetention::Downed && !Seen->GetDisguise()->IsDisguised() && Seen->GetVisibleBody()->IsVisible();
                }))
                {
                    PickUp(First);
                    ++Step;
                }
                break;
            case 26:
                Waiting = TEXT("a caged kid stays a kid");
                if (DropInPlaypen())
                {
                    Test->TestEqual(TEXT("Nobody switches sides in Prop Hunt"), FindPlayer(Server, First)->SwitchesSidesAt, 0.0);
                    if (!BonkAndCarry(Second)) { return true; }
                    ++Step;
                }
                break;
            case 27:
                Waiting = TEXT("Mom clears out the furniture");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Mom->CarriedKid) { DropInPlaypen(); }
                if (SeesResults(true, TEXT("ALL CAUGHT!"), EHouseAwardId::MasterOfDisguise))
                {
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 28:
                Waiting = TEXT("the lobby is clean after Toy Prop Hunt");
                if (LobbyIsClean())
                {
                    StartRound(2, EHouseMatchMode::Classic, 3.f, 8.f);
                    Step = 30;
                }
                break;
            default:
                break;
            }
            return false;
        }

        bool PlayClassic()
        {
            switch (Step)
            {
            case 30:
                Waiting = TEXT("Classic has no jars and no disguises");
                if (BodiesAreReady() && State->Round.Phase == EHousePhase::Hunt)
                {
                    Test->TestTrue(TEXT("No jars"), FindJars(Server).IsEmpty());
                    Test->TestFalse(TEXT("No disguises"), Kid(Server, First)->GetDisguise()->CanDisguise());
                    if (!BonkAndCarry(First)) { return true; }
                    ++Step;
                }
                break;
            case 31:
                Waiting = TEXT("the kids win Classic on the clock");
                if (State->Round.Phase == EHousePhase::Hunt) { DropInPlaypen(); }
                if (SeesResults(false, TEXT("FREEDOM!")))
                {
                    const FHousePlayerSummary* Row = FindRow(First);
                    Test->TestTrue(TEXT("The caught kid sat out the round in the playpen"), Row && Row->Role == EHouseRole::Hider && !Row->bTattletale && Row->bDetained);
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            default:
                Waiting = TEXT("back in a clean Classic lobby");
                return LobbyIsClean() && State->MatchMode == EHouseMatchMode::Classic;
            }
            return false;
        }

        void StartRound(const int32 ModeStep, const EHouseMatchMode Expected, const float ChaosSeconds, const float HuntSeconds)
        {
            Host->LobbyChangeMatchMode(ModeStep);
            Test->TestEqual(TEXT("The host picked the next mode"), State->MatchMode, Expected);
            Mode->ChaosSeconds = ChaosSeconds;
            Mode->HuntSeconds = HuntSeconds;
            Host->LobbyStartRound();
            ++Step;
        }

        bool BodiesAreReady() const
        {
            return State->Round.Phase != EHousePhase::Glance && Kid(Server, First) && Kid(Server, Second) &&
                Kid(ClientOf(First), First) && Kid(ClientOf(Second), Second) &&
                Everywhere([this](UWorld* World) { return HouseMatch::IsMode(World, State->MatchMode); });
        }

        bool SeesResults(const bool bMomWon, const TCHAR* Banner, const EHouseAwardId Prize = EHouseAwardId::None) const
        {
            return Everywhere([bMomWon, Banner, Prize](UWorld* World)
            {
                const FHouseRound& Round = World->GetGameState<AHouseGameState>()->Round;
                return Round.Phase == EHousePhase::Results && Round.bMomWon == bMomWon && Round.ClimaxBanner == Banner && !Round.Subtitle.IsEmpty() &&
                    (Prize == EHouseAwardId::None || Round.Awards.ContainsByPredicate([Prize](const FHouseAward& Each) { return Each.Id == Prize; }));
            });
        }

        bool LobbyIsClean() const
        {
            return Everywhere([this](UWorld* World)
            {
                for (const int32 Id : {First, Second})
                {
                    const AHousePlayerState* Each = FindPlayer(World, Id);
                    if (!Each || Each->HouseRole != EHouseRole::Hider || Each->bTattletale || Each->bCaught || Each->SwitchesSidesAt != 0.0 || Each->CookiesStolen != 0)
                    {
                        return false;
                    }
                }
                const FHouseRound& Round = World->GetGameState<AHouseGameState>()->Round;
                return Round.Phase == EHousePhase::Lobby && Round.CookiesStolen == 0 && Round.Subtitle.IsEmpty() && FindJars(World).IsEmpty() &&
                    !TActorIterator<AHouseHider>(World) && !TActorIterator<AHouseSeeker>(World) && !AHouseCage::FindAny(World)->HasPrisoner();
            });
        }

        int32 MomId() const { return Host->PlayerState->GetPlayerId(); }

        const FHousePlayerSummary* FindRow(const int32 Id) const
        {
            return State->Round.RosterSummary.FindByPredicate([Id](const FHousePlayerSummary& Each) { return Each.PlayerId == Id; });
        }

        void GoToJar(const int32 Id, const AHouseCookieJar& Jar) const { PlaceKid(Id, Jar.GetActorLocation() + FVector(0, 85, 0)); }

        AHouseCookieJar* FindFullJar() const
        {
            const TArray<AHouseCookieJar*> Jars = FindJars(Server);
            AHouseCookieJar* const* Found = Jars.FindByPredicate([](const AHouseCookieJar* Jar) { return !Jar->IsStolen(); });
            return Found ? *Found : nullptr;
        }

        static void LookAt(APlayerController& Who, const FVector& Target)
        {
            FVector Eye;
            FRotator Look;
            Who.GetPlayerViewPoint(Eye, Look);
            Who.SetControlRotation((Target - Eye).Rotation());
        }

        static void Throw(AHouseSeeker& Who, const FVector& Target)
        {
            Who.Slipper->Throw((Target - Who.Slipper->GetActorLocation()).GetSafeNormal());
        }

        void PickUp(const int32 Id) const
        {
            AHouseHider* Downed = Kid(Server, Id);
            Place(*Mom, Downed->GetActorLocation() * FVector(1, 1, 0) - FVector(120, 0, 0));
            Mom->HandleCarryInteraction();
            Test->TestTrue(TEXT("Mom carries the kid off"), Mom->CarriedKid == Downed);
        }

        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        bool bHolding = false;
        double HuntStartedAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseModesTest, "MomsSlipper.ListenServer.GameModes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseModesTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseModes::FDriveEveryMode>(this));
    return true;
}

#endif
