#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/AnimInstance.h"
#include "HouseCharacterMovement.h"
#include "HouseCutscene.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseIntroStage.h"
#include "HouseMatchRules.h"
#include "HouseMischief.h"
#include "HousePlayTest.h"
#include "HouseServerClock.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseVictoryCutsceneDirector.h"
#include "HouseVictoryStage.h"

namespace HouseParityTest
{
    using namespace HousePlayTest;

    /**
     * Two rounds on a bad line: 80 ms each way, 15 ms of jitter and 2% of the packets lost. In the first a guest runs,
     * races another for a hiding spot and picks the lock; in the second that guest is Mom, on her feet and crouched.
     */
    class FDriveParity final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    protected:
        virtual bool Advance() override
        {
            Watch();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    AddLag({TEXT("Net PktLag=80"), TEXT("Net PktLagVariance=15"), TEXT("Net PktLoss=2")});
                    Mode->ChaosSeconds = 44.f;
                    State->GetChaos()->SetEventsEnabled(false);
                    State->SetIntro(EHouseIntro::On);
                    Next();
                }
                break;
            case 1:
                Waiting = TEXT("the clocks settle on the bad line");
                if (GetStepSeconds() > 3.0)
                {
                    Host->LobbyStartRound();
                    Next();
                }
                break;
            case 2:
                Waiting = TEXT("the intro plays out");
                if (Loose.Num() == 3)
                {
                    CheckCutscene(TEXT("Intro"), 4);
                    double Earliest = MAX_dbl, Latest = 0.0;
                    for (const TPair<const UWorld*, double>& Each : Loose)
                    {
                        Earliest = FMath::Min(Earliest, Each.Value);
                        Latest = FMath::Max(Latest, Each.Value);
                    }
                    UE_LOG(LogTemp, Display, TEXT("Parity: movement unlocked on every machine within %.0f ms"), (Latest - Earliest) * 1000.0);
                    Test->TestTrue(TEXT("Every machine unlocks its player on the same beat"), Latest - Earliest < 0.1);
                    PlaceKid(First, Track);
                    PlaceKid(Second, FVector(0, 600, 0));
                    Next();
                }
                break;
            case 3:
                Waiting = TEXT("sprinting back and forth");
                if (Run(4.0)) { CheckRun(TEXT("Sprint")); }
                break;
            case 4:
                Waiting = TEXT("sneaking back and forth");
                if (!bPressed)
                {
                    bPressed = true;
                    Hold(EKeys::LeftControl);
                }
                if (Run(4.0))
                {
                    Test->TestTrue(TEXT("The kid was crouched"), Kid(Server, First)->bIsCrouched);
                    Release(*Player(First), EKeys::LeftControl);
                    CheckRun(TEXT("Crouch-sneak"));
                }
                break;
            case 5:
                Waiting = TEXT("a sugar rush and its crash");
                if (!bPressed)
                {
                    bPressed = true;
                    Kid(Server, First)->GiveSpeedBoost(EHouseBoost::SugarRush);
                }
                Fastest = FMath::Max(Fastest, Kid(ClientOf(First), First)->GetVelocity().Size2D());
                if (Run(HouseChaosTuning::SugarRushSeconds + HouseSlapstickTuning::SugarCrashSeconds + 1.0))
                {
                    Test->TestTrue(TEXT("The rush was felt on the kid's own machine"), Fastest > Kid(Server, First)->GetVelocity().Size2D() * 1.1);
                    CheckRun(TEXT("Sugar rush and crash"));
                }
                break;
            case 6:
                Waiting = TEXT("rolling at a run");
                if (GetStepSeconds() > 0.6 + Rolls * 2.8 && Rolls < 3)
                {
                    ++Rolls;
                    Press(*Player(First), EKeys::C);
                }
                bRolled |= Kid(Server, First)->HasDodgeRollInvulnerability();
                if (Run(8.0))
                {
                    Test->TestTrue(TEXT("The server saw the roll"), bRolled);
                    CheckRun(TEXT("Dodge rolls"));
                    Release(*Player(First), EKeys::W);
                    if (!Test->TestTrue(TEXT("There is a sofa to climb"),
                        PlaceNearMantle(Kid(ClientOf(First), First), Kid(Server, First), TEXT("Living sofa | seat collision"), Ledge)))
                    {
                        return true;
                    }
                }
                break;
            case 7:
                Waiting = TEXT("climbing the sofa");
                if (!bPressed && GetStepSeconds() > 1.0)
                {
                    bPressed = true;
                    AHouseHider* Body = Kid(ClientOf(First), First);
                    Body->SetActorRotation((Ledge - Body->GetActorLocation()).GetSafeNormal2D().Rotation());
                    Movement().ResetCorrections();
                    Test->TestTrue(TEXT("The mantle starts at once on the kid's own machine"), Body->TryMantle());
                }
                if (bPressed && GetStepSeconds() > 2.6)
                {
                    const AHouseHider* Body = Kid(Server, First);
                    Test->TestTrue(TEXT("The server has the kid on the sofa"), Body->GetCharacterMovement()->IsMovingOnGround() &&
                        FVector::Dist(Body->GetActorLocation(), Ledge + FVector(0, 0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) < 48.0);
                    CheckRun(TEXT("Mantle"));
                }
                break;
            case 8:
                Waiting = TEXT("two kids stand at the same hiding spot");
                if (!Contested)
                {
                    Contested = FindSharedSpot();
                    if (!Test->TestNotNull(TEXT("A hiding spot with room for two in front of it"), Contested.Get())) { return true; }
                }
                if (GetStepSeconds() > 1.0)
                {
                    for (const int32 Id : {First, Second})
                    {
                        AHouseSpot* Seen = Cast<AHouseSpot>(FindTwin(*Contested, ClientOf(Id)));
                        Player(Id)->RequestInteract(Seen);
                        Test->TestTrue(TEXT("The reach shows at once"), Player(Id)->GetPendingInteract() == Seen);
                    }
                    Next();
                }
                break;
            case 9:
                Waiting = TEXT("one of them gets it");
                if (GetStepSeconds() > 1.6)
                {
                    const AHouseHider* Winner = Contested->GetOccupant();
                    const int32 WinnerId = Winner ? Winner->GetPlayerState()->GetPlayerId() : INDEX_NONE;
                    const int32 LoserId = WinnerId == First ? Second : First;
                    Test->TestTrue(TEXT("There is a winner"), Winner != nullptr);
                    Test->TestTrue(TEXT("The same one on every machine, and only one"), Winner && Everywhere([&](UWorld* World)
                    {
                        const AHouseSpot* Seen = Cast<AHouseSpot>(FindTwin(*Contested, World));
                        return Seen && Seen->GetOccupant() == Kid(World, WinnerId) && Seen->GetSpotState() == Contested->GetSpotState() &&
                            Kid(World, WinnerId)->IsHiding() && !Kid(World, LoserId)->IsHiding();
                    }));
                    const AHouseHider* Loser = Kid(ClientOf(LoserId), LoserId);
                    Test->TestTrue(TEXT("The loser is told, and can go elsewhere at once"), !Player(LoserId)->GetPendingInteract() && !Loser->IsAwaitingSpot() &&
                        Loser->GetCharacterMovement()->MovementMode == MOVE_Walking);
                    Player(WinnerId)->RequestInteract(FindTwin(*Contested, ClientOf(WinnerId)));
                    Next();
                }
                break;
            case 10:
                Waiting = TEXT("the spot is free again everywhere");
                if (Everywhere([this](UWorld* World)
                {
                    const AHouseSpot* Seen = Cast<AHouseSpot>(FindTwin(*Contested, World));
                    return Seen->GetSpotState() == EHidingSpotState::Empty && !Seen->GetOccupant() && !Kid(World, First)->HideSpot && !Kid(World, Second)->HideSpot;
                }))
                {
                    Mode->HuntSeconds = 170.f;
                    Next();
                }
                break;
            case 11:
                Waiting = TEXT("Mom comes home");
                if (State->Round.Phase == EHousePhase::Hunt && Mom)
                {
                    if (!BonkAndCarry(Second)) { return true; }
                    Next();
                }
                break;
            case 12:
                Waiting = TEXT("the captive reaches the playpen");
                bPressed |= Everywhere([this](UWorld* World) { return Kid(World, Second)->Detention == EHouseDetention::Carried; });
                if (bPressed && DropInPlaypen()) { Next(); }
                break;
            case 13:
                Waiting = TEXT("the guest starts on the lock");
                if (Everywhere([this](UWorld* World) { return Kid(World, Second)->Detention == EHouseDetention::Caged; }))
                {
                    if (AHouseCage::FindAny(Server)->GetActiveRescuer() == Kid(Server, First)) { Next(); }
                    else if (FPlatformTime::Seconds() - LastPress > 0.8)
                    {
                        LastPress = FPlatformTime::Seconds();
                        PlaceKid(First, AHouseCage::FindAny(Server)->GetActorTransform().TransformPosition({295, 65, 0}));
                        Player(First)->RequestStartRescue();
                    }
                }
                break;
            case 14:
                Waiting = TEXT("the guest plays the tune back");
                {
                    AHouseCage* Cage = AHouseCage::FindAny(ClientOf(First));
                    const FLullabyLockRepState& Lock = Cage->GetLockData();
                    if (!bPressed && Lock.State == EPlaypenLockState::AwaitingInput)
                    {
                        bPressed = true;
                        Test->TestEqual(TEXT("The prompt is the first note"), Lock.CurrentPromptKey, Lock.Sequence[0]);
                        const uint8 Asked = Lock.CurrentPromptKey;
                        Player(First)->SubmitRescueInput(Asked);
                        Test->TestEqual(TEXT("The press lights up at once"), Cage->LockVisual(ClientOf(First)->GetTimeSeconds()).ActiveNote, Asked);
                        for (int32 Index = 1; Index < Lock.Sequence.Num(); ++Index) { Player(First)->SubmitRescueInput(Lock.Sequence[Index]); }
                    }
                }
                if (Everywhere([this](UWorld* World) { return Kid(World, Second)->Detention == EHouseDetention::Free && AHouseCage::FindAny(World)->GetLockData().State == EPlaypenLockState::Idle; }))
                {
                    CheckLock();
                    Test->TestTrue(TEXT("The power goes out"), State->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                    Next();
                }
                break;
            case 15:
                Waiting = TEXT("colours, darkness, clocks and detention agree everywhere");
                if (GetStepSeconds() > 2.0)
                {
                    CheckState();
                    Mode->EndRound(EHouseEnding::TimeUp);
                    Shown.Reset();
                    WorstSpread = 0.0;
                    Next();
                }
                break;
            case 16:
                Waiting = TEXT("the victory cutscene plays out");
                if (Everywhere([](UWorld* World) { return Victory(World)->GetTime() > HouseVictory::Settle; }))
                {
                    CheckCutscene(TEXT("Victory"), 3);
                    Host->ReturnPartyToLobby();
                    Next();
                }
                break;
            case 17:
                Waiting = TEXT("the guest is Mom next");
                if (Everywhere([](UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Lobby; }))
                {
                    if (!bPressed)
                    {
                        bPressed = true;
                        Host->LobbyAssignMom(First);
                    }
                    const AHousePlayerState* Chosen = Player(First)->GetPlayerState<AHousePlayerState>();
                    if (Chosen && Chosen->HouseRole == EHouseRole::Seeker)
                    {
                        State->GetChaos()->SetEventsEnabled(false);
                        State->SetIntro(EHouseIntro::Off);
                        Mode->ChaosSeconds = 1.f;
                        Host->LobbyStartRound();
                        Next();
                    }
                }
                break;
            case 18:
                Waiting = TEXT("the guest hunts");
                if (State->Round.Phase == EHousePhase::Hunt && Seeker(ClientOf(First)) && Seeker(ClientOf(First))->Slipper && Seeker(Server) && Kid(ClientOf(Second), Second))
                {
                    PlaceMom(Track);
                    // Out of the way: the host is a kid now.
                    Place(*CastChecked<ACharacter>(Host->GetPawn()), FVector(0, 800, 0));
                    PlaceKid(Second, FVector(0, 600, 0));
                    Next();
                }
                break;
            case 19:
                Waiting = TEXT("Mom sneaks back and forth");
                // She has only just been handed to the player, and a key pressed that very moment is lost.
                if (!bPressed && GetStepSeconds() > 0.4)
                {
                    bPressed = true;
                    Hold(EKeys::LeftControl);
                }
                if (GetStepSeconds() > 2.0) { Fastest = FMath::Max(Fastest, Seeker(ClientOf(First))->GetVelocity().Size2D()); }
                if (Run(4.0))
                {
                    Test->TestTrue(TEXT("Everybody saw Mom crouch"), Everywhere([](UWorld* World) { return Seeker(World)->IsCrouched(); }));
                    Test->TestTrue(FString::Printf(TEXT("She creeps at her own pace (%.0f cm/s)"), Fastest), FMath::IsNearlyEqual(Fastest, 300.0, 5.0));
                    Release(*Player(First), EKeys::W);
                    Release(*Player(First), EKeys::LeftControl);
                    CheckRun(TEXT("Mom's crouch-sneak"));
                    PlaceMom(Track);
                }
                break;
            case 20:
                Waiting = TEXT("three throws fly off the furniture, the last one from a crouch");
                {
                    AHouseSeeker* Thrower = Seeker(ClientOf(First));
                    // Her own slipper may have knocked her out. She crouches again once she is up, with the key still held.
                    if (GetStepSeconds() > 1.0 && Throws < 3 && Thrower->IsSlipperReady(State->GetServerWorldTimeSeconds()) && Seeker(Server)->IsSlipperReady(State->GetServerWorldTimeSeconds()) &&
                        !Thrower->Slipper->bInFlight && (Throws < 2 || Thrower->bIsCrouched))
                    {
                        const float Yaw = 90.f * Throws;
                        Player(First)->SetControlRotation(FRotator(-12.f, Yaw, 0.f));
                        Thrower->SetActorRotation(FRotator(0.f, Yaw, 0.f));
                        Thrower->RequestThrow();
                        Test->TestTrue(TEXT("The slipper leaves Mom's hand on her own screen at once"), Thrower->Slipper->bInFlight && !Seeker(Server)->Slipper->bInFlight);
                        ++Throws;
                        ThrownAt = FPlatformTime::Seconds();
                        if (Throws == 2) { Hold(EKeys::LeftControl); }
                    }
                    if (Throws == 3 && FPlatformTime::Seconds() - ThrownAt > 3.0)
                    {
                        CheckThrows();
                        Release(*Player(First), EKeys::LeftControl);
                        // A miss or two has knocked her about; the kid is what counts now.
                        Next();
                    }
                }
                break;
            case 21:
                Waiting = TEXT("the guest finds a kid in hiding");
                {
                    AHouseSeeker* Body = Seeker(ClientOf(First));
                    if (bPressed)
                    {
                        if (Everywhere([this](UWorld* World)
                        {
                            const AHouseSpot* Seen = Cast<AHouseSpot>(FindTwin(*Contested, World));
                            return Kid(World, Second)->Detention == EHouseDetention::Downed && !Kid(World, Second)->HideSpot && !Seen->GetOccupant() &&
                                Seen->GetSpotState() == Contested->GetSpotState();
                        }))
                        {
                            Next();
                        }
                    }
                    else if (Everywhere([this](UWorld* World) { return Kid(World, Second)->IsHiding(); }))
                    {
                        // A ricochet may have knocked her out.
                        if (GetStepSeconds() - LastPress < 0.6 || !Body->DetentionCheckAllowed() || !Seeker(Server)->DetentionCheckAllowed()) { break; }
                        if (FVector::Dist2D(Body->GetActorLocation(), Contested->GetExitLocation()) > 60.0)
                        {
                            LastPress = GetStepSeconds();
                            PlaceMom(FVector(Contested->GetExitLocation().X, Contested->GetExitLocation().Y, 0.0));
                            break;
                        }
                        bPressed = true;
                        Player(First)->RequestInteract(FindTwin(*Contested, ClientOf(First)));
                        Test->TestTrue(TEXT("Mom reaches in at once on her own screen"), Body->GetMesh()->GetAnimInstance()->IsAnyMontagePlaying() &&
                            Seeker(Server)->CheckBusyUntil < State->GetServerWorldTimeSeconds());
                    }
                    else if (GetStepSeconds() - LastPress > 1.0 || LastPress > GetStepSeconds())
                    {
                        LastPress = GetStepSeconds();
                        PlaceKid(Second, FVector(Contested->GetExitLocation().X, Contested->GetExitLocation().Y, 0.0));
                        Player(Second)->RequestInteract(FindTwin(*Contested, ClientOf(Second)));
                    }
                }
                break;
            case 22:
                Waiting = TEXT("the guest picks up a kid");
                if (AHouseSeeker* Body = Seeker(Server); Body->CarriedKid)
                {
                    if (Everywhere([this](UWorld* World) { return Kid(World, Second)->Detention == EHouseDetention::Carried; })) { Next(); }
                }
                else if (Body->DetentionCheckAllowed() && Seeker(ClientOf(First))->DetentionCheckAllowed())
                {
                    if (!bPressed)
                    {
                        bPressed = true;
                        PlaceMom(FVector(760, -750, 0));
                        Hold(EKeys::LeftControl);
                    }
                    else if (Body->bIsCrouched)
                    {
                        PlaceMom(FVector(760, -750, 0));
                        PlaceKid(Second, FVector(900, -750, 0));
                        Mode->Catch(Kid(Server, Second));
                        Body->HandleCarryInteraction();
                    }
                }
                break;
            case 23:
                Waiting = TEXT("carrying the kid about");
                if (GetStepSeconds() > 1.0)
                {
                    for (UWorld* World : {Server, ClientOf(First), ClientOf(Second)})
                    {
                        const AHouseHider* Body = Kid(World, Second);
                        const FVector InArms = Seeker(World)->GetActorTransform().InverseTransformPosition(Body->GetActorLocation());
                        Bounds.FindOrAdd(World, FBox(ForceInit)) += InArms;
                        bHeldRight &= Body->GetCharacterMovement()->MovementMode == MOVE_None && Body->GetAttachParentActor() == Seeker(World) &&
                            Body->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore &&
                            Body->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera) == ECR_Ignore;
                    }
                    bHeldRight &= !Kid(Server, Second)->IsReplicatingMovement();
                    Fastest = FMath::Max(Fastest, Seeker(Server)->GetVelocity().Size2D());
                }
                if (Run(5.0))
                {
                    Test->TestTrue(TEXT("The carried kid has no movement, no collision and no replicated movement of their own"), bHeldRight);
                    for (const TPair<const UWorld*, FBox>& Each : Bounds)
                    {
                        UE_LOG(LogTemp, Display, TEXT("Parity: the carried kid moves %.2f cm in Mom's arms on %s"), Each.Value.GetSize().Size(), Each.Key == Server ? TEXT("the host") : TEXT("a guest"));
                        Test->TestTrue(TEXT("The kid is steady in Mom's arms"), Each.Value.GetSize().GetMax() < 6.0);
                    }
                    Test->TestTrue(FString::Printf(TEXT("Mom stood up to carry, with the crouch key still held (%.0f cm/s)"), Fastest),
                        Fastest > 400.0 && Everywhere([](UWorld* World) { return !Seeker(World)->IsCrouched(); }));
                    CheckRun(TEXT("Carrying a kid"));
                    Release(*Player(First), EKeys::W);
                    Release(*Player(First), EKeys::LeftControl);
                    Mode->EndRound(EHouseEnding::TimeUp);
                }
                break;
            case 24:
                Waiting = TEXT("Play Again starts everybody afresh");
                if (!bPressed && Everywhere([](UWorld* World) { return Victory(World)->IsPlaying(); }))
                {
                    bPressed = true;
                    Host->ResultsPlayAgain();
                }
                if (bPressed && State->Round.Phase == EHousePhase::Chaos && Everywhere([this](UWorld* World)
                {
                    const AHouseHider* Body = Kid(World, Second);
                    return World->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Chaos && Body && Body->Detention == EHouseDetention::Free &&
                        !Victory(World)->IsPlaying() && Body->GetCharacterMovement()->MovementMode != MOVE_None;
                }))
                {
                    Test->TestTrue(TEXT("The kid moves for themselves again"), Kid(Server, Second)->IsReplicatingMovement());
                    return true;
                }
                break;
            default:
                break;
            }
            return false;
        }

    private:
        static UHouseIntroCutsceneDirector* Intro(const UWorld* World) { return World->GetSubsystem<UHouseIntroCutsceneDirector>(); }
        static UHouseVictoryCutsceneDirector* Victory(const UWorld* World) { return World->GetSubsystem<UHouseVictoryCutsceneDirector>(); }
        static AHouseSeeker* Seeker(const UWorld* World)
        {
            const TActorIterator<AHouseSeeker> Found(World);
            return Found ? *Found : nullptr;
        }

        void Next()
        {
            bPressed = false;
            StepBegan = FPlatformTime::Seconds();
            ++Step;
        }

        double GetStepSeconds() const { return FPlatformTime::Seconds() - StepBegan; }
        UHouseCharacterMovementComponent& Movement() const { return Player(First)->GetPawn<AHouseCharacter>()->GetHouseMovement(); }
        void Hold(const FKey& Key) const { Player(First)->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); }

        void PlaceMom(const FVector& Feet) const
        {
            for (UWorld* World : {Server, ClientOf(First)}) { Place(*Seeker(World), Feet); }
        }

        /** The same actor, placed in the level, in another world. */
        static AActor* FindTwin(const AActor& Placed, const UWorld* World)
        {
            for (TActorIterator<AActor> It(World, Placed.GetClass()); It; ++It)
            {
                if (It->GetFName() == Placed.GetFName()) { return *It; }
            }
            return nullptr;
        }

        /** Runs up and down with W held for that long, from a second after the step began, so that being put in place is not counted. */
        bool Run(const double Seconds)
        {
            const double Time = GetStepSeconds();
            const int32 Leg = FMath::FloorToInt32(Time / 0.9);
            if (Leg != LastLeg)
            {
                LastLeg = Leg;
                Player(First)->SetControlRotation(FRotator(0.f, (Leg % 2) ? 180.f : 0.f, 0.f));
                if (Leg == 0) { Hold(EKeys::W); }
            }
            if (Time < 1.0) { Movement().ResetCorrections(); }
            return Time > Seconds + 1.0;
        }

        void CheckRun(const TCHAR* What)
        {
            const double Apart = FVector::Dist(Player(First)->GetPawn()->GetActorLocation(), ServerBody()->GetActorLocation());
            UE_LOG(LogTemp, Display, TEXT("Parity: %s: %d corrections, worst %.1f cm, %.0f cm ahead of the host, ping %.0f ms"), What,
                Movement().GetCorrections(), Movement().GetWorstCorrection(), Apart, ServerBody()->GetPlayerState()->GetPingInMilliseconds());
            Test->TestEqual(FString::Printf(TEXT("%s: the server never puts the player back"), What), Movement().GetCorrections(), 0);
            LastLeg = INDEX_NONE;
            Fastest = 0.0;
            Next();
        }

        const APawn* ServerBody() const
        {
            for (const APlayerState* Each : State->PlayerArray) { if (Each->GetPlayerId() == First) { return Each->GetPawn(); } }
            return nullptr;
        }

        /** Puts both kids within reach of an empty spot, side by side. */
        AHouseSpot* FindSharedSpot() const
        {
            for (TActorIterator<AHouseSpot> It(Server); It; ++It)
            {
                if (It->GetSpotState() != EHidingSpotState::Empty || It->GetDecoy()) { continue; }
                const FVector Exit(It->GetExitLocation().X, It->GetExitLocation().Y, 0.0);
                const FVector Side = FVector::CrossProduct(It->GetOutwardDirection(), FVector::UpVector).GetSafeNormal2D() * 42.0;
                if (It->GetExitLocation().Z > 200.0) { continue; }
                PlaceKid(First, Exit + Side);
                PlaceKid(Second, Exit - Side);
                double Distance = 0.0;
                if (Kid(Server, First)->FindNearbySpot() == *It && Kid(Server, Second)->FindNearbySpot() == *It &&
                    Kid(Server, First)->CanReachSpot(**It, 0.f, Distance) && Kid(Server, Second)->CanReachSpot(**It, 0.f, Distance))
                {
                    return *It;
                }
            }
            return nullptr;
        }

        struct FLockView
        {
            int32 Generation = 0;
            EPlaypenLockState LockState = EPlaypenLockState::Idle;
            uint8 Step = 0;
            uint8 Prompt = 0;
            int32 Rescuer = INDEX_NONE;
            TArray<uint8> Sequence;
            bool operator==(const FLockView& Other) const
            {
                return Generation == Other.Generation && LockState == Other.LockState && Step == Other.Step && Prompt == Other.Prompt && Rescuer == Other.Rescuer && Sequence == Other.Sequence;
            }
        };

        struct FThrowView
        {
            FSlipperBounceState Bounce;
            /** Where it was at each server time, as this machine has it. */
            TArray<TPair<double, FVector>> Path;

            FVector At(const double Time) const
            {
                const int32 Next = Path.IndexOfByPredicate([Time](const TPair<double, FVector>& Point) { return Point.Key >= Time; });
                if (Next <= 0) { return Next == 0 ? Path[0].Value : Path.Last().Value; }
                const TPair<double, FVector>& Before = Path[Next - 1];
                return FMath::Lerp(Before.Value, Path[Next].Value, (Time - Before.Key) / FMath::Max(UE_DOUBLE_SMALL_NUMBER, Path[Next].Key - Before.Key));
            }
        };

        /** What every machine shows on every frame. */
        void Watch()
        {
            if (First == INDEX_NONE) { return; }
            TArray<UWorld*> Worlds(Clients);
            Worlds.Add(Server);
            double Least = MAX_dbl, Most = -MAX_dbl;
            for (const UWorld* World : Worlds)
            {
                if (!World->GetGameState<AHouseGameState>()) { continue; }
                if (const AHouseCage* Cage = AHouseCage::FindAny(World))
                {
                    const FLullabyLockRepState& Lock = Cage->GetLockData();
                    const APlayerState* Who = Lock.ActiveRescuerPlayerState;
                    Locks.FindOrAdd(World).AddUnique({Lock.SequenceGenerationId, Lock.State, Lock.CurrentStepIndex, Lock.CurrentPromptKey, Who ? Who->GetPlayerId() : INDEX_NONE, Lock.Sequence});
                }
                if (const AHouseSeeker* Body = Seeker(World); Body && Throws > 0 && Body->Slipper)
                {
                    // The last bounce may arrive together with the slipper's return.
                    FThrowView* Thrown = Flights.FindOrAdd(World).Find(Body->Slipper->GetBounce().ThrowId);
                    if (Thrown) { Thrown->Bounce = Body->Slipper->GetBounce(); }
                }
                if (const AHouseSeeker* Body = Seeker(World); Body && Throws > 0 && Body->Slipper && Body->Slipper->GetFlight().bInFlight)
                {
                    FThrowView& Seen = Flights.FindOrAdd(World).FindOrAdd(Body->Slipper->GetFlight().ThrowId);
                    if (Body->Slipper->GetBounce().ThrowId == Body->Slipper->GetFlight().ThrowId) { Seen.Bounce = Body->Slipper->GetBounce(); }
                    Seen.Path.Emplace(World->GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds(), Body->Slipper->GetActorLocation());
                }
                const bool bIntro = Intro(World)->IsPlaying();
                const double Time = bIntro ? Intro(World)->GetTime() : Victory(World)->IsPlaying() ? Victory(World)->GetTime() : -1.0;
                Least = FMath::Min(Least, Time);
                Most = FMath::Max(Most, Time);
                if (bIntro && Intro(World)->GetStage()) { Shown.FindOrAdd(World).Add(static_cast<uint8>(Intro(World)->GetStage()->GetShot())); }
                else if (Time >= 0.0 && Victory(World)->GetStage()) { Shown.FindOrAdd(World).Add(static_cast<uint8>(Victory(World)->GetStage()->GetShot())); }
                const int32 Id = World == Server ? First : LocalId(World);
                const AHouseHider* Body = Id == INDEX_NONE ? nullptr : Kid(World, Id);
                if (Step == 2 && Body && Body->GetCharacterMovement()->MovementMode == MOVE_None) { Held.Add(World); }
                if (Step == 2 && Body && Held.Contains(World) && !Loose.Contains(World) && Body->GetCharacterMovement()->MovementMode != MOVE_None) { Loose.Add(World, FPlatformTime::Seconds()); }
            }
            if (Least > 0.1 && Most < HouseVictory::Settle) {
                WorstSpread = FMath::Max(WorstSpread, Most - Least);
                ++Frames;
            }
        }

        void CheckCutscene(const TCHAR* What, const int32 Count)
        {
            UE_LOG(LogTemp, Display, TEXT("Parity: %s: the machines were never more than %.1f ms apart in %d frames"), What, WorstSpread * 1000.0, Frames);
            Test->TestTrue(TEXT("It was watched all through"), Frames > 60);
            Frames = 0;
            Test->TestTrue(FString::Printf(TEXT("%s: every machine shows the same moment"), What), WorstSpread < 0.1);
            Test->TestTrue(FString::Printf(TEXT("%s: every shot on every machine"), What), Everywhere([this, Count](UWorld* World)
            {
                TSet<uint8> Seen = Shown.FindRef(World);
                Seen.Remove(0);
                return Seen.Num() == Count;
            }));
        }

        void CheckLock() const
        {
            const TArray<FLockView>& Truth = Locks[Server];
            Test->TestTrue(TEXT("No machine ever saw a lock that the server never had"), Everywhere([&](UWorld* World)
            {
                for (const FLockView& Seen : Locks[World]) { if (!Truth.Contains(Seen)) { return false; } }
                return Locks[World].Num() > 3;
            }));
        }

        void CheckState() const
        {
            Test->TestTrue(TEXT("Colour, detention, darkness and the clock are the same everywhere"), Everywhere([this](UWorld* World)
            {
                const AHouseGameState* Seen = World->GetGameState<AHouseGameState>();
                bool bSame = FMath::IsNearlyEqual(UHouseChaosEventComponent::Get(World)->GetAppliedDarkness(), UHouseChaosEventComponent::Get(Server)->GetAppliedDarkness(), 0.05f) &&
                    FMath::IsNearlyEqual(Seen->Round.PhaseEndServerTime - Seen->GetServerWorldTimeSeconds(), State->Round.PhaseEndServerTime - State->GetServerWorldTimeSeconds(), 0.06);
                for (const int32 Id : {First, Second})
                {
                    const AHouseHider* Here = Kid(World, Id);
                    const AHouseHider* There = Kid(Server, Id);
                    bSame &= Here->Detention == There->Detention && Here->HideSpot == nullptr && There->HideSpot == nullptr &&
                        Here->GetPlayerState<AHousePlayerState>()->ColorIndex == There->GetPlayerState<AHousePlayerState>()->ColorIndex;
                }
                return bSame;
            }));
        }

        void CheckThrows() const
        {
            const TMap<uint8, FThrowView>& Truth = Flights[Server];
            Test->TestEqual(TEXT("The server threw all three"), Truth.Num(), 3);
            int32 Bounces = 0;
            for (const TPair<uint8, FThrowView>& Each : Truth) { Bounces += Each.Value.Bounce.Count; }
            Test->TestTrue(TEXT("Something was hit"), Bounces > 0);
            for (const UWorld* World : Clients)
            {
                for (const TPair<uint8, FThrowView>& Each : Truth)
                {
                    const FThrowView* Seen = Flights.FindRef(World).Find(Each.Key);
                    const double Apart = Seen ? FVector::Dist(Seen->At(Each.Value.Path.Last().Key), Each.Value.Path.Last().Value) : -1.0;
                    UE_LOG(LogTemp, Display, TEXT("Parity: throw %d on %s: %d of %d bounces, %.1f cm away at the end"), Each.Key, LocalId(World) == First ? TEXT("Mom's machine") : TEXT("the other guest's"),
                        Seen ? Seen->Bounce.Count : -1, Each.Value.Bounce.Count, Apart);
                    Test->TestTrue(TEXT("The same last bounce, off the same place"), Seen && Seen->Bounce.Count == Each.Value.Bounce.Count &&
                        FVector::Dist(Seen->Bounce.ImpactLocation, Each.Value.Bounce.ImpactLocation) < 1.0 && Seen->Bounce.Hit == Each.Value.Bounce.Hit);
                    Test->TestTrue(TEXT("and in the same place at the end"), Seen && Apart < 60.0);
                }
            }
        }

        /** A clear stretch of floor to run on. */
        const FVector Track = FVector(760, -750, 0);
        TMap<const UWorld*, TSet<uint8>> Shown;
        TMap<const UWorld*, double> Loose;
        TSet<const UWorld*> Held;
        TMap<const UWorld*, TArray<FLockView>> Locks;
        TMap<const UWorld*, TMap<uint8, FThrowView>> Flights;
        TMap<const UWorld*, FBox> Bounds;
        TObjectPtr<AHouseSpot> Contested;
        FVector Ledge = FVector::ZeroVector;
        double WorstSpread = 0.0;
        double StepBegan = 0.0;
        double LastPress = 0.0;
        double ThrownAt = 0.0;
        double Fastest = 0.0;
        int32 Frames = 0;
        int32 LastLeg = INDEX_NONE;
        int32 Rolls = 0;
        int32 Throws = 0;
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        bool bRolled = false;
        bool bHeldRight = true;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseParityTest, "MomsSlipper.Network.HostClientParity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseParityTest::RunTest(const FString& Parameters)
{
    // Three guests whose own clocks are nowhere near the host's, on lines that are slower one way than the other.
    constexpr double PhaseStart = 1000.0, PhaseEnd = 1180.0;
    FRandomStream Random(7);
    for (const double Offset : {-512.25, 0.0, 88123.5})
    {
        FHouseServerClock Clock;
        for (int32 Question = 0; Question < 12; ++Question)
        {
            const double Sent = PhaseStart - 12.0 + Question;
            const double Out = 0.04 + Random.FRandRange(0.f, 0.015f), Back = 0.04 + Random.FRandRange(0.f, 0.015f);
            Clock.AddAnswer(Sent, Sent + Out + Back, Sent + Out + Back + Offset, Sent + Out);
        }
        for (const double Elapsed : {0.5, 1.6, 2.2, 3.1, 4.1, 4.9, 90.4, 179.5})
        {
            const double Local = PhaseStart + Elapsed + Offset;
            const double Shown = Local + Clock.GetOffset();
            TestTrue(TEXT("The guest's clock is right to 10 ms"), FMath::Abs(Shown - (PhaseStart + Elapsed)) < 0.01);
            TestEqual(TEXT("The same seconds left"), FMath::CeilToInt32(PhaseEnd - Shown), FMath::CeilToInt32(PhaseEnd - PhaseStart - Elapsed));
            TestTrue(TEXT("The same shots"), HouseIntro::GetShot(Shown - PhaseStart) == HouseIntro::GetShot(Elapsed) && HouseVictory::GetShot(Shown - PhaseStart) == HouseVictory::GetShot(Elapsed));
        }
    }
    HousePlayTest::Play(MakeShared<HouseParityTest::FDriveParity>(this));
    return true;
}

#endif
