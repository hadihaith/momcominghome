#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/TargetPoint.h"
#include "HouseAchievements.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseMidnightSnack.h"
#include "HousePlayTest.h"
#include "HouseRoomLights.h"
#include "HouseSkins.h"
#include "HouseSeeker.h"
#include "HouseTummy.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace HouseMidnightTest
{
    using namespace HousePlayTest;

    /** The host is Mom, and two guests at 60 ms raid the kitchen. */
    class FDriveMidnight final : public FRoundDriver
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
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    AddLag();
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    Mode->HuntSeconds = 280.f;
                    for (const int32 Id : {First, Second}) { UHouseAchievementSubsystem::Get(ClientOf(Id))->ForgetForTest(EHouseAchievement::OscarSleeper); }
                    CheckHouse();
                    Begin(EHouseMatchMode::MidnightSnack);
                }
                break;
            case 1:
                Waiting = TEXT("every kid wakes up in a bed of their own upstairs, on every machine");
                if (AsleepSince == 0.0 && Everywhere([this](UWorld* World)
                {
                    const AHouseSpot* Mine = BedOf(World, First);
                    const AHouseSpot* Theirs = BedOf(World, Second);
                    return Mine && Theirs && Mine != Theirs && CountSnacks(World) == HouseBedtimeTuning::SnacksOut;
                }))
                {
                    AsleepSince = FPlatformTime::Seconds();
                }
                // Lying down takes a moment.
                if (AsleepSince > 0.0 && FPlatformTime::Seconds() - AsleepSince > 1.5)
                {
                    Test->TestTrue(TEXT("Mom is not there yet"), State->Round.Phase == EHousePhase::Chaos);
                    for (const int32 Id : {First, Second})
                    {
                        Test->TestTrue(TEXT("Upstairs"), BedOf(Server, Id)->GetActorLocation().Z > UpstairsZ);
                        Test->TestTrue(TEXT("and fast asleep, for all anybody can tell"), BedOf(Server, Id)->CheckBed() == EHouseBedCheck::Asleep);
                    }
                    Test->TestTrue(TEXT("Two snacks for each kid"), Everywhere([](UWorld* World) { return RoundOf(World).TargetSnacks == 4 && RoundOf(World).StolenSnacks == 0; }));
                    CheckNight();
                    CheckSleeper();
                    Test->TestEqual(TEXT("All a kid is told is 0/4"), PillOf(ClientOf(First)).GetLine(), FString(TEXT("0/4")));
                    Test->TestFalse(TEXT("and nothing of a tummy that is still full"), PillOf(ClientOf(First)).IsHungry());
                    ++Step;
                }
                break;
            case 2:
                Waiting = TEXT("Mom wakes up downstairs, and somebody has been at the fridge");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && CountOpenLarders(Server) == 1)
                {
                    Test->TestTrue(TEXT("Downstairs"), Mom->GetActorLocation().Z < UpstairsZ - 300.0);
                    Test->TestEqual(TEXT("She heard it"), Mom->BamboozledLine, FString(TEXT("WHO'S AWAKE?!")));
                    CheckNoBedIsSafe();
                    Place(*Mom, FarFromBeds);
                    Press(*Player(First), EKeys::SpaceBar);
                    ++Step;
                }
                break;
            case 3:
                Waiting = TEXT("Space leaps out of bed");
                if (Everywhere([this](UWorld* World) { return !Kid(World, First)->HideSpot; }))
                {
                    Release(*Player(First), EKeys::SpaceBar);
                    ++Step;
                }
                break;
            case 4:
                Waiting = TEXT("E takes a snack out of a cupboard, and its door swings open for everybody to see");
                if (!bPressed && GetStepSeconds() > 0.5) { bPressed = StealFrom(FindStockedLarder()); }
                if (bPressed && Everywhere([this](UWorld* World) { return Tummy(World, First).GetSnack() != EHouseSnack::None && CountOpenLarders(World) > 0; }))
                {
                    Release(*Player(First));
                    Test->TestEqual(TEXT("It has left the shelf"), CountSnacks(Server), HouseBedtimeTuning::SnacksOut - 1);
                    Test->TestEqual(TEXT("Nothing is eaten yet"), RoundOf(Server).StolenSnacks, 0);
                    PlaceKid(First, Hallway);
                    ++Step;
                    bPressed = false;
                }
                break;
            case 5:
                Waiting = TEXT("the left mouse button crunches away for 2.2 seconds");
                if (!bPressed && GetStepSeconds() > 0.5)
                {
                    Hold(*Player(First), EKeys::LeftMouseButton);
                    bPressed = true;
                }
                if (Tummy(Server, First).IsEating() && EatingSince == 0.0) { EatingSince = Server->GetTimeSeconds(); }
                if (Everywhere([this](UWorld* World) { return RoundOf(World).StolenSnacks == 1 && Tummy(World, First).IsSmudged(); }))
                {
                    Release(*Player(First), EKeys::LeftMouseButton);
                    Test->TestTrue(TEXT("Not less"), Server->GetTimeSeconds() - EatingSince > HouseBedtimeTuning::EatSeconds - 0.1);
                    Test->TestTrue(TEXT("The hands are empty"), Everywhere([this](UWorld* World) { return Tummy(World, First).GetSnack() == EHouseSnack::None; }));
                    Test->TestTrue(TEXT("The tummy is full"), Tummy(Server, First).GetHungerRemaining() > HouseBedtimeTuning::HungerSeconds - 2.f);
                    Test->TestTrue(TEXT("and the legs are quick"), Kid(Server, First)->SpeedBoost.Kind == EHouseBoost::FullTummy && Kid(Server, First)->GetSpeedBoostRemaining() > 0.f);
                    Test->TestEqual(TEXT("It counts for the one who ate it"), Kid(Server, First)->GetPlayerState<AHousePlayerState>()->SnacksEaten, 1);
                    Test->TestEqual(TEXT("and for the team"), PillOf(ClientOf(Second)).GetLine(), FString(TEXT("1/4")));
                    GoToBed(First, 0);
                }
                break;
            case 6:
                Waiting = TEXT("into bed with chocolate on the face");
                if (IsInBed(First))
                {
                    CheckGuilty(First, EHouseBedTell::Smudges);
                    LeaveBed(First);
                }
                break;
            case 7:
                Waiting = TEXT("R wipes it off");
                if (!bPressed && !Kid(ClientOf(First), First)->HideSpot && Kid(Server, First)->IsFreeOnFoot())
                {
                    Release(*Player(First), EKeys::SpaceBar);
                    Press(*Player(First), EKeys::R);
                    bPressed = true;
                }
                bWiped |= Tummy(Server, First).IsWiping();
                if (bPressed && bWiped && Everywhere([this](UWorld* World) { return !Tummy(World, First).IsSmudged() && !Tummy(World, First).IsWiping(); }))
                {
                    Release(*Player(First), EKeys::R);
                    Test->TestFalse(TEXT("which is no fart"), Kid(Server, First)->bRagdoll);
                    GoToBed(First, 0);
                }
                break;
            case 8:
                Waiting = TEXT("back under the covers, clean and calm, and Mom looks");
                if (!bPressed && IsInBed(First))
                {
                    Test->TestTrue(TEXT("Nothing to see"), Tummy(Server, First).GetTell() == EHouseBedTell::None);
                    Test->TestTrue(TEXT("Asleep"), BedOf(Server, First)->CheckBed() == EHouseBedCheck::Asleep);
                    LookUnder(First);
                    bPressed = true;
                }
                if (bPressed && Everywhere([this](UWorld* World) { return BedOf(World, First) && BedOf(World, First)->GetRestRemaining() > 0.f; }))
                {
                    Release(*Host);
                    const double Now = State->GetServerWorldTimeSeconds();
                    Test->TestTrue(TEXT("Mom tiptoes away"), Mom->IsTiptoeing(Now));
                    Test->TestTrue(TEXT("at 0.45 of her speed"), Mom->GetCharacterMovement()->MaxWalkSpeed < 0.5f * GetDefault<AHouseSeeker>()->GetCharacterMovement()->MaxWalkSpeed);
                    Test->TestEqual(TEXT("Aww"), Mom->BamboozledLine, FString(TEXT("Aww... fast asleep.")));
                    Test->TestFalse(TEXT("The bed is left alone for a while"), BedOf(Server, First)->CanManualCheck(*Mom));
                    Test->TestTrue(TEXT("The kid is still in it"), Kid(Server, First)->Detention == EHouseDetention::Free);
                    ++Step;
                    bPressed = false;
                }
                break;
            case 9:
                Waiting = TEXT("she has fallen for it, which earns a prize on the kid's own machine");
                if (UHouseAchievementSubsystem::Get(ClientOf(First))->IsUnlocked(EHouseAchievement::OscarSleeper) && !Mom->IsTiptoeing(State->GetServerWorldTimeSeconds()))
                {
                    Test->TestFalse(TEXT("and on no other"), UHouseAchievementSubsystem::Get(ClientOf(Second))->IsUnlocked(EHouseAchievement::OscarSleeper));
                    Place(*Mom, FarFromBeds);
                    LeaveBed(Second);
                }
                break;
            case 10:
                Waiting = TEXT("the other kid runs along the gallery");
                if (!bPressed && !Kid(ClientOf(Second), Second)->HideSpot && Kid(Server, Second)->IsFreeOnFoot())
                {
                    Release(*Player(Second), EKeys::SpaceBar);
                    PlaceKid(Second, FVector(-900, 1750, 700));
                    Player(Second)->SetControlRotation(FRotator::ZeroRotator);
                    Hold(*Player(Second), EKeys::W);
                    bPressed = true;
                }
                if (bPressed && Tummy(Server, Second).IsBreathless())
                {
                    Release(*Player(Second), EKeys::W);
                    GoToBed(Second, 1);
                }
                break;
            case 11:
                Waiting = TEXT("and pants under the blanket for a while");
                if (!bPressed && IsInBed(Second))
                {
                    CheckGuilty(Second, EHouseBedTell::Panting);
                    bPressed = true;
                }
                if (bPressed && BedOf(Server, Second)->CheckBed() == EHouseBedCheck::Asleep)
                {
                    Test->TestTrue(TEXT("Everybody sees the blanket calm down"), !Tummy(Server, Second).IsPanting());
                    Tummy(Server, Second).Take(EHouseSnack::Cake);
                    CheckGuilty(Second, EHouseBedTell::Snack);
                    Tummy(Server, Second).Take(EHouseSnack::None);
                    Test->TestTrue(TEXT("Without it they are innocent again"), BedOf(Server, Second)->CheckBed() == EHouseBedCheck::Asleep);
                    LeaveBed(Second);
                }
                break;
            case 12:
                Waiting = TEXT("a dive with Mom six metres away leaves a foot sticking out");
                if (!bPressed && !Kid(ClientOf(Second), Second)->HideSpot && Kid(Server, Second)->IsFreeOnFoot())
                {
                    Release(*Player(Second), EKeys::SpaceBar);
                    const AHouseBed* Bed = GetBeds(Server)[1];
                    Place(*Mom, FVector(FVector2D(Bed->GetActorLocation() + Bed->GetOutwardDirection() * 420.0), UpstairsZ));
                    PressIntoBed(Second, 1);
                    bPressed = true;
                }
                if (bPressed && IsInBed(Second))
                {
                    CheckGuilty(Second, EHouseBedTell::Sock);
                    Place(*Mom, FarFromBeds);
                    ++Step;
                    bPressed = false;
                }
                break;
            case 13:
                Waiting = TEXT("an empty stomach rumbles through the house, and again seven seconds later");
                if (!bPressed && !Tummy(Server, Second).IsSockOut())
                {
                    Tummy(Server, Second).Begin(1.f);
                    bPressed = true;
                }
                if (bPressed && FirstRumble == 0.0 && Everywhere([this](UWorld* World) { return Tummy(World, Second).GetSecondsSinceRumble() < 2.f; }))
                {
                    CheckGuilty(Second, EHouseBedTell::Rumble);
                    Test->TestTrue(TEXT("The kid themselves saw it coming"), PillOf(ClientOf(Second)).IsHungry());
                    Test->TestFalse(TEXT("Nobody else is told"), PillOf(ClientOf(First)).IsHungry() || PillOf(Server).IsHungry());
                    FirstRumble = State->GetServerWorldTimeSeconds() - Tummy(Server, Second).GetSecondsSinceRumble();
                }
                if (FirstRumble > 0.0)
                {
                    const double Latest = State->GetServerWorldTimeSeconds() - Tummy(Server, Second).GetSecondsSinceRumble();
                    if (Latest > FirstRumble + 1.0)
                    {
                        Test->TestEqual(TEXT("Every seven seconds"), Latest - FirstRumble, static_cast<double>(HouseBedtimeTuning::RumbleSeconds), 0.3);
                        LookUnder(Second);
                        ++Step;
                        bPressed = false;
                    }
                }
                break;
            case 14:
                Waiting = TEXT("Mom heard that, and the covers fly");
                if (Everywhere([this](UWorld* World) { return Kid(World, Second)->Detention == EHouseDetention::Downed && !Kid(World, Second)->HideSpot; }))
                {
                    Release(*Host);
                    Test->TestEqual(TEXT("AHA"), Mom->BamboozledLine, FString(TEXT("AHA! I HEARD THAT TUMMY!")));
                    Test->TestFalse(TEXT("No tiptoeing after that"), Mom->IsTiptoeing(State->GetServerWorldTimeSeconds()));
                    ++Step;
                }
                break;
            case 15:
                Waiting = TEXT("the kid goes to the playpen");
                if (!bPressed && GetStepSeconds() > 0.8)
                {
                    Place(*Mom, FVector(FVector2D(Kid(Server, Second)->GetActorLocation() + FVector(60, 0, 0)), UpstairsZ));
                    Mom->HandleCarryInteraction();
                    bPressed = Mom->CarriedKid != nullptr;
                }
                if (bPressed && DropInPlaypen())
                {
                    Place(*Mom, FarFromBeds);
                    UHouseMidnightSnackRules& Rules = *CastChecked<UHouseMidnightSnackRules>(&Mode->GetRules());
                    CheckVerdicts(Rules);
                    // Two more, and the last one for real.
                    for (int32 Count = 0; Count < 2; ++Count) { Rules.OnSnackEaten(*Kid(Server, First)); }
                    LeaveBed(First);
                }
                break;
            case 16:
                Waiting = TEXT("the last snack is eaten, and everybody hears that it is time for bed");
                if (!bPressed && !Kid(ClientOf(First), First)->HideSpot && Kid(Server, First)->IsFreeOnFoot())
                {
                    Release(*Player(First), EKeys::SpaceBar);
                    PlaceKid(First, Hallway);
                    Tummy(Server, First).Take(EHouseSnack::Sandwich);
                    Hold(*Player(First), EKeys::LeftMouseButton);
                    bPressed = true;
                }
                if (bPressed && !Tummy(Server, First).IsEating() && Tummy(ClientOf(First), First).GetSnack() != EHouseSnack::None && GetStepSeconds() > 2.0 && !bAgain)
                {
                    Press(*Player(First), EKeys::LeftMouseButton);
                    bAgain = true;
                }
                if (Everywhere([](UWorld* World) { return RoundOf(World).StolenSnacks == 4; }))
                {
                    Release(*Player(First), EKeys::LeftMouseButton);
                    for (UWorld* World : {Server, ClientOf(First), ClientOf(Second)}) { Test->TestEqual(TEXT("The pill says so"), PillOf(World).GetLine(), FString(TEXT("BACK TO BED!"))); }
                    ++Step;
                    bPressed = false;
                }
                break;
            case 17:
                Waiting = TEXT("the round goes on for as long as a free kid is up");
                if (GetStepSeconds() > 1.0)
                {
                    Test->TestTrue(TEXT("Still on"), State->Round.Phase == EHousePhase::Hunt);
                    GoToBed(First, 2);
                }
                break;
            case 18:
                Waiting = TEXT("the only free kid is tucked in, and the kids win");
                if (Everywhere([](UWorld* World)
                {
                    const FHouseRound& Round = RoundOf(World);
                    return Round.Phase == EHousePhase::Results && !Round.bMomWon && Round.ClimaxBanner == TEXT("FULL TUMMIES & TUCKED IN!") && !Round.Subtitle.IsEmpty() &&
                        Round.Awards.ContainsByPredicate([](const FHouseAward& Each) { return Each.Id == EHouseAwardId::BottomlessTummy; });
                }))
                {
                    Release(*Player(First));
                    Host->ReturnPartyToLobby();
                    ++Step;
                }
                break;
            case 19:
                Waiting = TEXT("the lobby is clean, and Classic comes next");
                if (State->Round.Phase == EHousePhase::Lobby && Everywhere([](UWorld* World)
                {
                    return RoundOf(World).TargetSnacks == 0 && RoundOf(World).StolenSnacks == 0 && CountSnacks(World) == 0 && CountOpenLarders(World) == 0;
                }))
                {
                    Begin(EHouseMatchMode::Classic);
                }
                break;
            case 20:
                Waiting = TEXT("in Classic a bed is a bed, and the lights are on");
                if (State->Round.Phase == EHousePhase::Hunt && Everywhere([this](UWorld* World) { return Kid(World, First) && Kid(World, Second); }))
                {
                    Test->TestTrue(TEXT("Nobody can hide in one"), Everywhere([this](UWorld* World)
                    {
                        for (const AHouseBed* Bed : GetBeds(World))
                        {
                            if (Bed->IsOpen() || Bed->CanEnter(*Kid(World, First))) { return false; }
                        }
                        return World->GetGameState<AHouseGameState>()->GetRoomLightMask() == MAX_uint32 && CountSnacks(World) == 0;
                    }));
                    Test->TestTrue(TEXT("Kids start on their feet, and never hungry"), !Kid(Server, First)->HideSpot && Tummy(Server, First).GetHungerRemaining() > 500.f);
                    Test->TestTrue(TEXT("No cookie beside the clock"), PillOf(ClientOf(First)).IsResting());
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

        static constexpr double UpstairsZ = 700.0;
        static inline const FVector FarFromBeds = FVector(-500, 60, 0);
        static inline const FVector Hallway = FVector(-240, 1750, 0);

        /** Down until it is released. */
        static void Hold(APlayerController& Who, const FKey& Key) { Who.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); }

        double GetStepSeconds() const { return FPlatformTime::Seconds() - StepStarted; }
        static const FHouseRound& RoundOf(const UWorld* World) { return World->GetGameState<AHouseGameState>()->Round; }
        static UHouseTummyComponent& Tummy(const UWorld* World, const int32 Id) { return *Kid(World, Id)->GetTummy(); }
        static AHouseBed* BedOf(const UWorld* World, const int32 Id) { return Kid(World, Id) ? AHouseBed::FindUnder(*Kid(World, Id)) : nullptr; }

        /** In the same order on every machine. */
        static TArray<AHouseBed*> GetBeds(UWorld* World)
        {
            TArray<AHouseBed*> Beds;
            for (TActorIterator<AHouseBed> It(World); It; ++It) { Beds.Add(*It); }
            Beds.Sort([](const AHouseBed& A, const AHouseBed& B)
            {
                const FVector One = A.GetActorLocation(), Two = B.GetActorLocation();
                return One.X != Two.X ? One.X < Two.X : One.Y < Two.Y;
            });
            return Beds;
        }

        static int32 CountSnacks(UWorld* World)
        {
            int32 Count = 0;
            for (TActorIterator<AHouseMidnightSnack> It(World); It; ++It) { ++Count; }
            return Count;
        }

        static int32 CountOpenLarders(UWorld* World)
        {
            int32 Count = 0;
            for (TActorIterator<AHouseLarder> It(World); It; ++It) { Count += It->IsOpen() ? 1 : 0; }
            return Count;
        }

        static const SHouseSnackPill& PillOf(UWorld* World)
        {
            const TSharedPtr<SHouseGameplayHUD>& Widget = CastChecked<AHouseHUD>(World->GetFirstPlayerController()->GetHUD())->GetGameplayWidget();
            check(Widget);
            Widget->Refresh(0.001f);
            return Widget->GetSnacks();
        }

        void Begin(const EHouseMatchMode Kind)
        {
            Mode->RequestSetMatchMode(Host, Kind);
            Test->TestEqual(TEXT("The host picks the mode"), State->MatchMode, Kind);
            Mode->ChaosSeconds = 4.f;
            Host->LobbyAssignMom(LocalId(Server));
            Host->LobbyStartRound();
            ++Step;
        }

        /** A bed for every kid a full house can have, each with a way in, and all upstairs. */
        void CheckHouse() const
        {
            const TArray<AHouseBed*> Beds = GetBeds(Server);
            Test->TestTrue(TEXT("Seven beds, for a Mom and seven kids"), Beds.Num() >= 7);
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBedTest), false);
            const UCapsuleComponent* Small = GetDefault<AHouseHider>()->GetCapsuleComponent();
            for (const AHouseBed* Bed : Beds)
            {
                Test->TestTrue(Bed->SpotName + TEXT(" is upstairs"), Bed->GetActorLocation().Z > UpstairsZ);
                Test->TestEqual(Bed->SpotName + TEXT(" is in a bedroom"), IsBedroom(Bed->GetActorLocation()), true);
                bool bStanding = false;
                for (const double Away : {95.0, 125.0, 160.0})
                {
                    const FVector Feet(FVector2D(Bed->GetActorLocation() + Bed->GetOutwardDirection() * Away), UpstairsZ + 3.0);
                    bStanding |= !Server->OverlapBlockingTestByProfile(Feet + FVector(0, 0, Small->GetUnscaledCapsuleHalfHeight() + 1.0), FQuat::Identity, TEXT("Pawn"),
                        FCollisionShape::MakeCapsule(Small->GetUnscaledCapsuleRadius(), Small->GetUnscaledCapsuleHalfHeight()), Query);
                }
                Test->TestTrue(Bed->SpotName + TEXT(" has room beside it"), bStanding);
            }
            int32 Places = 0, Larders = 0;
            for (TActorIterator<ATargetPoint> It(Server); It; ++It) { Places += It->ActorHasTag(AHouseMidnightSnack::PointTag) ? 1 : 0; }
            for (TActorIterator<AHouseLarder> It(Server); It; ++It)
            {
                Test->TestTrue(TEXT("Every larder has a door"), !It->Leaf.IsEmpty() && !It->Leaf.Contains(nullptr));
                ++Larders;
            }
            Test->TestTrue(TEXT("More places for snacks than snacks"), Places > HouseBedtimeTuning::SnacksOut + 2);
            Test->TestTrue(TEXT("Some of them behind doors"), Larders >= 2);
        }

        /** Every bed can be checked from somewhere that Mom can walk to. */
        void CheckNoBedIsSafe() const
        {
            const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Server);
            const ANavigationData* Mesh = Navigation->GetNavDataForProps(Mom->GetNavAgentPropertiesRef(), Mom->GetNavAgentLocation());
            FNavLocation Home;
            if (!Test->TestNotNull(TEXT("Mom's navmesh"), Mesh) ||
                !Test->TestTrue(TEXT("with Mom on it"), Navigation->ProjectPointToNavigation(Mom->GetNavAgentLocation(), Home, FVector(150, 150, 260), Mesh)))
            {
                return;
            }
            for (const AHouseBed* Bed : GetBeds(Server))
            {
                int32 Places = 0;
                for (int32 Cell = 0; Cell < 25 * 25; ++Cell)
                {
                    const FVector Where(Bed->GetActorLocation().X + (Cell % 25 - 12) * 30.0, Bed->GetActorLocation().Y + (Cell / 25 - 12) * 30.0, UpstairsZ);
                    FNavLocation Floor;
                    if (!Navigation->ProjectPointToNavigation(Where, Floor, FVector(12, 12, 50), Mesh) ||
                        !Navigation->TestPathSync(FPathFindingQuery(Mom, *Mesh, Home.Location, Floor.Location)))
                    {
                        continue;
                    }
                    Place(*Mom, Floor.Location);
                    double Distance = 0.0;
                    Places += Mom->CanReachSpot(*Bed, 0.f, Distance) ? 1 : 0;
                }
                Test->AddInfo(FString::Printf(TEXT("%s: Mom can check it from %d places"), *Bed->SpotName, Places));
                Test->TestTrue(Bed->SpotName + TEXT(" is not safe from Mom"), Places >= 6);
            }
        }

        static bool IsBedroom(const FVector& Where)
        {
            const TArray<HouseRooms::FRoom> Rooms = HouseRooms::GetAll();
            const int32 Room = HouseRooms::FindIndex(Where);
            return Rooms.IsValidIndex(Room) && (FCString::Stricmp(Rooms[Room].Name, TEXT("PLAYROOM")) == 0 || FCString::Stricmp(Rooms[Room].Name, TEXT("MASTER SUITE")) == 0);
        }

        void CheckNight() const
        {
            const TArray<HouseRooms::FRoom> Rooms = HouseRooms::GetAll();
            for (const TCHAR* Name : {TEXT("PLAYROOM"), TEXT("MASTER SUITE"), TEXT("HALLWAY"), TEXT("UPSTAIRS GALLERY")})
            {
                const int32 Room = Rooms.IndexOfByPredicate([Name](const HouseRooms::FRoom& Each) { return FCString::Stricmp(Each.Name, Name) == 0; });
                Test->TestTrue(FString::Printf(TEXT("%s is dark on every machine"), Name), Room != INDEX_NONE &&
                    Everywhere([Room](UWorld* World) { return !World->GetGameState<AHouseGameState>()->IsRoomLit(Room); }));
            }
        }

        /** On the pillow and in plain sight, on Mom's machine too. */
        void CheckSleeper() const
        {
            for (UWorld* World : {Server, ClientOf(Second)})
            {
                const AHouseBed* Bed = BedOf(World, First);
                const AHouseHider* Sleeper = Kid(World, First);
                const FVector Head = Bed->GetActorTransform().InverseTransformPosition(Sleeper->GetVisibleBody()->GetBoneLocation(TEXT("head")));
                Test->TestTrue(TEXT("A sleeping kid can be seen"), Sleeper->GetVisibleBody()->IsVisible());
                Test->TestTrue(FString::Printf(TEXT("with the head on the pillow, not at %s"), *Head.ToCompactString()), Head.X < -45.0 && Head.X > -110.0 && FMath::Abs(Head.Y) < 30.0 &&
                    Head.Z > 8.0 && Head.Z < 60.0);
            }
        }

        AHouseLarder* FindStockedLarder() const
        {
            for (TActorIterator<AHouseMidnightSnack> It(Server); It; ++It)
            {
                if (AHouseLarder* Larder = AHouseLarder::FindAround(*Server, It->GetActorLocation())) { return Larder; }
            }
            // None this time: the first snack moves in.
            const TActorIterator<AHouseMidnightSnack> Any(Server);
            for (TActorIterator<ATargetPoint> It(Server); Any && It; ++It)
            {
                AHouseLarder* Larder = It->ActorHasTag(AHouseMidnightSnack::PointTag) ? AHouseLarder::FindAround(*Server, It->GetActorLocation()) : nullptr;
                if (Larder)
                {
                    Any->SetActorLocation(It->GetActorLocation());
                    return Larder;
                }
            }
            return nullptr;
        }

        bool StealFrom(const AHouseLarder* Larder) const
        {
            const TActorIterator<AHouseMidnightSnack> Any(Server);
            if (!Larder || !Any) { return false; }
            const FVector Front = Larder->GetFront();
            const FVector Feet(FVector2D(Front - Larder->GetActorRightVector() * 45.0), 0.0);
            PlaceKid(First, Feet);
            Player(First)->SetControlRotation((FVector2D(Front) - FVector2D(Feet)).IsNearlyZero() ? FRotator::ZeroRotator : FVector(FVector2D(Front - Feet), 0).Rotation());
            Press(*Player(First));
            return true;
        }

        /** Beside that bed, calm, and E. */
        void PressIntoBed(const int32 Id, const int32 Index) const
        {
            const AHouseBed* Bed = GetBeds(Server)[Index];
            PlaceKid(Id, FVector(FVector2D(Bed->GetActorLocation() + Bed->GetOutwardDirection() * 105.0), UpstairsZ));
            Player(Id)->SetControlRotation((-Bed->GetOutwardDirection()).Rotation());
            Press(*Player(Id));
        }

        void GoToBed(const int32 Id, const int32 Index)
        {
            PressIntoBed(Id, Index);
            ++Step;
            bPressed = false;
        }

        bool IsInBed(const int32 Id) const
        {
            const bool bIn = Everywhere([Id](UWorld* World) { return BedOf(World, Id) != nullptr; }) && BedOf(Server, Id)->GetSpotState() == EHidingSpotState::Occupied;
            if (bIn) { Release(*Player(Id)); }
            return bIn;
        }

        void LeaveBed(const int32 Id)
        {
            Press(*Player(Id), EKeys::SpaceBar);
            ++Step;
            bPressed = false;
        }

        void CheckGuilty(const int32 Id, const EHouseBedTell Tell) const
        {
            Test->TestTrue(*UEnum::GetValueAsString(Tell), Tummy(Server, Id).GetTell() == Tell);
            Test->TestTrue(TEXT("and Mom would find it"), BedOf(Server, Id) && BedOf(Server, Id)->CheckBed() == EHouseBedCheck::Busted);
        }

        /** Mom walks up to that kid's bed and presses E. */
        void LookUnder(const int32 Id) const
        {
            const AHouseBed* Bed = BedOf(Server, Id);
            Place(*Mom, FVector(FVector2D(Bed->GetActorLocation() + Bed->GetOutwardDirection() * 150.0), UpstairsZ));
            Host->SetControlRotation((Bed->GetActorLocation() - Mom->GetActorLocation()).Rotation());
            double Distance = 0.0;
            Test->TestTrue(TEXT("Mom reaches the bed"), Mom->CanReachSpot(*Bed, 0.f, Distance));
            Press(*Host);
        }

        void CheckVerdicts(const UHouseMidnightSnackRules& Rules) const
        {
            FHouseRound& Round = State->Round;
            const TGuardValue<int32> Eaten(Round.StolenSnacks, 1);
            Test->TestTrue(TEXT("Sunrise with a quarter eaten is Mom's"), Rules.Judge(EHouseEnding::TimeUp).bMomWon);
            Round.StolenSnacks = 2;
            Test->TestFalse(TEXT("with half of it, the kids'"), Rules.Judge(EHouseEnding::TimeUp).bMomWon);
            const FHouseVerdict Grounded = Rules.Judge(EHouseEnding::AllCaught);
            Test->TestTrue(TEXT("Everybody in the playpen is Mom's"), Grounded.bMomWon);
            Test->TestEqual(TEXT("and has consequences"), FString(Grounded.Banner), FString(TEXT("GROUNDED TILL COLLEGE!")));
        }

        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        double AsleepSince = 0.0;
        double EatingSince = 0.0;
        double FirstRumble = 0.0;
        bool bPressed = false;
        bool bWiped = false;
        bool bAgain = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseMidnightTest, "MomsSlipper.Modes.MidnightSnackBluffAndWin", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseMidnightTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseMidnightTest::FDriveMidnight>(this));
    return true;
}

#endif
