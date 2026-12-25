#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "HouseAchievements.h"
#include "HouseBankShot.h"
#include "HouseCharacterMovement.h"
#include "HouseMatchRules.h"
#include "HousePlayTest.h"
#include "HouseRulesConfig.h"
#include "HouseSlipper.h"
#include "HouseTattletale.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

namespace HouseRulesTest
{
    using namespace HousePlayTest;

    constexpr EHouseRulesPreset AllPresets[] = {EHouseRulesPreset::PinballChancla, EHouseRulesPreset::TurboToddlers, EHouseRulesPreset::LightsOutHorror,
        EHouseRulesPreset::GassyAnarchy, EHouseRulesPreset::Standard};

    /**
     * A listen server and two guests, 80 ms away each way. The host goes through every preset in the lobby, then three of
     * them are played: ricochets with the host as Mom, a turbo round with a guest as Mom, and one in the dark.
     */
    class FDriveRules final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    protected:
        virtual bool Advance() override
        {
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE &&
                    Everywhere([](UWorld* World) { return World->GetGameState()->PlayerArray.Num() == 3; }))
                {
                    First = LocalId(Clients[0]);
                    Second = LocalId(Clients[1]);
                    AddLag({TEXT("Net PktLag=80")});
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    CheckWhoMayChange();
                    Next();
                }
                break;
            case 1:
                Waiting = TEXT("every preset reaches every machine whole");
                if (!bPressed)
                {
                    bPressed = true;
                    Host->LobbyApplyHouseRules(FHouseRulesConfig::GetPreset(AllPresets[Seen]));
                }
                if (SameEverywhere())
                {
                    CheckSpeeds();
                    bPressed = false;
                    StepStarted = FPlatformTime::Seconds();
                    if (++Seen == UE_ARRAY_COUNT(AllPresets)) { Next(); }
                }
                break;

            case 2:
                Waiting = TEXT("PINBALL CHANCLA starts");
                if (Begin(EHouseRulesPreset::PinballChancla, 14.f)) { Next(); }
                break;
            case 3:
                Waiting = TEXT("a kid runs, and rolls twice as often");
                if (GetStepSeconds() > 1.5 + Rolls * 1.45 && Rolls < 3)
                {
                    ++Rolls;
                    Press(*Player(First), EKeys::C);
                }
                if (const float Left = Kid(Server, First)->GetDodgeRollCooldownRemaining(); Left > LongestRoll) { LongestRoll = Left; }
                if (Run(5.0))
                {
                    const float Usual = HouseMovementTuning::DodgeRollCooldown;
                    Test->TestTrue(FString::Printf(TEXT("A roll takes half as long to come back (%.2f s)"), LongestRoll), LongestRoll > 0.4f * Usual && LongestRoll <= 0.5f * Usual + 0.01f);
                    CheckRun(TEXT("PINBALL CHANCLA"), 1.f);
                }
                break;
            case 4:
                Waiting = TEXT("Mom finds a shot off two walls");
                if (State->Round.Phase != EHousePhase::Hunt || !Mom || !Mom->Slipper || !Mom->IsSlipperReady(State->GetServerWorldTimeSeconds()))
                {
                    StepBegan = FPlatformTime::Seconds();
                    break;
                }
                if (!bPressed)
                {
                    bPressed = true;
                    // Nobody in the way.
                    PlaceKid(First, FVector(-900, 800, 0));
                    PlaceKid(Second, FVector(-900, 900, 0));
                    Place(*Mom, FVector(640, -750, 0));
                    Mom->BeginAimCharge();
                    StepBegan = FPlatformTime::Seconds() + 0.7;
                }
                else if (GetStepSeconds() > 0.2)
                {
                    const FHouseBankShot& Shot = Mom->GetAimPreview().GetShot();
                    if (Turned > 0 && Shot.TurnCount == HouseBankShotTuning::MaxBounces && Shot.Turns[0].bBank)
                    {
                        Foreseen = Shot;
                        Test->TestEqual(TEXT("Ten bounces to come, and three legs of dashes"), Shot.TurnCount, 2);
                        Mom->RequestThrow();
                        Test->TestTrue(TEXT("It leaves her hand at 1.4 times the speed"), FMath::IsNearlyEqual(Mom->Slipper->GetFlight().Velocity.Size(),
                            HouseSlipperTuning::ChargedThrowSpeed * 1.4, 60.0));
                        Next();
                        break;
                    }
                    ++Turned;
                    Host->SetControlRotation(FRotator(2.0, 17.0 * Turned, 0.0));
                    StepBegan = FPlatformTime::Seconds();
                }
                break;
            case 5:
                Waiting = TEXT("the slipper bounces off ten things");
                {
                    const FSlipperBounceState& Bounce = Mom->Slipper->GetBounce();
                    if (Bounce.ThrowId == Mom->Slipper->GetFlight().ThrowId && Bounce.Count > Bounces)
                    {
                        Bounces = Bounce.Count;
                        if (Bounces <= HouseBankShotTuning::MaxBounces)
                        {
                            const double Off = FVector::Dist(FVector(Bounce.ImpactLocation), Foreseen.Turns[Bounces - 1].Location);
                            Test->TestTrue(FString::Printf(TEXT("Bounce %d is where it was foretold (%.1f cm off)"), Bounces, Off), Off < 14.0 * Bounces);
                        }
                    }
                }
                Highest = FMath::Max(Highest, Mom->Slipper->GetActorLocation().Z);
                if (GetStepSeconds() > 0.5 && !Mom->Slipper->bInFlight)
                {
                    UE_LOG(LogTemp, Display, TEXT("House rules: the slipper bounced %d times in %.1f s"), Bounces, GetStepSeconds());
                    Test->TestTrue(FString::Printf(TEXT("It used all its bounces, and not one more (%d)"), Bounces), Bounces >= 9 && Bounces <= HouseRulesTuning::MaxRicochets + 1);
                    Test->TestTrue(FString::Printf(TEXT("It never left the house (%.0f cm up)"), Highest), Highest < 1400.0);
                    Next();
                }
                break;
            case 6:
                Waiting = TEXT("the guests counted the same bounces");
                if (Everywhere([this](UWorld* World)
                {
                    const AHouseSeeker* Body = Seeker(World);
                    return Body && Body->Slipper && !Body->Slipper->bInFlight && Body->Slipper->GetBounce().Count == Bounces;
                }))
                {
                    FinishRound();
                    Next();
                }
                break;

            case 7:
                Waiting = TEXT("TURBO TODDLERS starts");
                if (Begin(EHouseRulesPreset::TurboToddlers, 7.f, First)) { Next(); }
                break;
            case 8:
                Waiting = TEXT("a turbo toddler runs and rolls");
                if (GetStepSeconds() > 2.0 && Rolls < 1)
                {
                    ++Rolls;
                    Press(*Player(Second), EKeys::C);
                }
                if (Run(4.0)) { CheckRun(TEXT("TURBO TODDLERS, the kid"), 1.45f); }
                break;
            case 9:
                Waiting = TEXT("a turbo Mom runs");
                if (State->Round.Phase != EHousePhase::Hunt || !Seeker(ClientOf(First)) || !Seeker(Server))
                {
                    StepBegan = FPlatformTime::Seconds();
                    break;
                }
                if (!bPressed)
                {
                    bPressed = true;
                    Runner = First;
                    Test->TestTrue(TEXT("The hunt takes two minutes"), FMath::IsNearlyEqual(State->Round.PhaseEndServerTime - State->Round.PhaseStartServerTime, 120.0, 0.01));
                    PlaceKid(Second, FVector(0, 600, 0));
                    Place(*CastChecked<ACharacter>(Host->GetPawn()), FVector(0, 800, 0));
                    for (UWorld* World : {Server, ClientOf(First)}) { Place(*Seeker(World), Track); }
                }
                if (Run(4.0))
                {
                    CheckRun(TEXT("TURBO TODDLERS, Mom"), 1.3f);
                    FinishRound();
                }
                break;

            case 10:
                Waiting = TEXT("LIGHTS-OUT HORROR starts");
                if (Begin(EHouseRulesPreset::LightsOutHorror, 7.f)) { Next(); }
                break;
            case 11:
                Waiting = TEXT("a kid runs in the dark");
                if (Run(4.0))
                {
                    CheckDark(TEXT("before Mom is home"));
                    CheckRun(TEXT("LIGHTS-OUT HORROR"), 0.9f);
                }
                break;
            case 12:
                Waiting = TEXT("Mom comes home to a dark house");
                if (State->Round.Phase != EHousePhase::Hunt || !Mom || !Everywhere([](UWorld* World) { return Seeker(World) && Phase(World) == EHousePhase::Hunt; }))
                {
                    StepBegan = FPlatformTime::Seconds();
                }
                else if (GetStepSeconds() > 0.5)
                {
                    CheckDark(TEXT("in the hunt"));
                    FinishRound();
                    Next();
                }
                break;
            default:
                Waiting = TEXT("back in the lobby, with the lights on and the rules kept");
                if (Everywhere([](UWorld* World) { return Phase(World) == EHousePhase::Lobby && Darkness(World) <= 0.f; }))
                {
                    Test->TestTrue(TEXT("The rules stay for the next round"), State->GetHouseRules().FindPreset() == EHouseRulesPreset::LightsOutHorror && SameEverywhere());
                    return true;
                }
                break;
            }
            return false;
        }

    private:
        static AHouseSeeker* Seeker(const UWorld* World)
        {
            const TActorIterator<AHouseSeeker> Found(World);
            return Found ? *Found : nullptr;
        }
        static EHousePhase Phase(const UWorld* World) { return World->GetGameState<AHouseGameState>()->Round.Phase; }
        static float Darkness(const UWorld* World) { return World->GetGameState<AHouseGameState>()->GetChaos()->GetAppliedDarkness(); }

        void Next()
        {
            bPressed = false;
            StepBegan = FPlatformTime::Seconds();
            ++Step;
        }
        double GetStepSeconds() const { return FPlatformTime::Seconds() - StepBegan; }

        bool SameEverywhere() const
        {
            return Everywhere([this](UWorld* World) { return HouseRules::Get(World) == State->GetHouseRules(); });
        }

        void CheckWhoMayChange()
        {
            FHouseRulesConfig Wild;
            Wild.RoundSeconds = 1;
            Wild.MomSpeedScale = 40.f;
            Wild.SlipperRicochets = 200;
            AHouseController* Guest = nullptr;
            for (FConstPlayerControllerIterator It = Server->GetPlayerControllerIterator(); It; ++It)
            {
                if (It->Get() != Host) { Guest = Cast<AHouseController>(It->Get()); }
            }
            Mode->RequestSetHouseRules(Guest, Wild);
            Player(First)->LobbyApplyHouseRules(Wild);
            Test->TestTrue(TEXT("A guest cannot change the rules"), State->GetHouseRules().IsStandard());
            Host->LobbyApplyHouseRules(Wild);
            const FHouseRulesConfig& Now = State->GetHouseRules();
            Test->TestTrue(TEXT("The host can, as far as they go"), Now.RoundSeconds == 90 && Now.MomSpeedScale == HouseRulesTuning::MaxMomSpeed &&
                Now.SlipperRicochets == HouseRulesTuning::MaxRicochets && Now.CountChanges() == 3);
            Host->LobbyChangeHouseRule(EHouseRule::Ricochets, -1);
            Test->TestEqual(TEXT("One step at a time"), State->GetHouseRules().SlipperRicochets, HouseRulesTuning::MaxRicochets - 1);
        }

        /** The same bodies, put into every machine's own world and gone again before they are sent anywhere, come to the very same speeds. */
        void CheckSpeeds() const
        {
            const FHouseRulesConfig& Rules = State->GetHouseRules();
            const TCHAR* Name = FHouseRulesConfig::GetPresetName(Rules.FindPreset());
            struct FBody { TSubclassOf<AHouseCharacter> Class; float Scale; };
            for (const FBody& Body : {FBody{AHouseHider::StaticClass(), Rules.KidSpeedScale}, FBody{AHouseSeeker::StaticClass(), Rules.MomSpeedScale}, FBody{AHouseTattletale::StaticClass(), Rules.MomSpeedScale}})
            {
                TArray<UWorld*> Worlds(Clients);
                Worlds.Add(Server);
                for (UWorld* World : Worlds)
                {
                    FActorSpawnParameters Params;
                    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                    AHouseCharacter* Actor = World->SpawnActor<AHouseCharacter>(Body.Class, FVector(0, 0, 3000), FRotator::ZeroRotator, Params);
                    UHouseCharacterMovementComponent& Movement = Actor->GetHouseMovement();
                    Movement.SetMovementMode(MOVE_Falling);
                    const float Usual = Body.Class->GetDefaultObject<AHouseCharacter>()->GetCharacterMovement()->MaxWalkSpeed;
                    Test->TestTrue(FString::Printf(TEXT("%s: %s runs at %.0f on %s"), Name, *Body.Class->GetName(), Usual * Body.Scale, World == Server ? TEXT("the server") : TEXT("a guest")),
                        Usual > 0.f && Movement.GetMaxSpeed() == Usual * Body.Scale);
                    Actor->Destroy();
                }
            }
            UE_LOG(LogTemp, Display, TEXT("House rules: %s is the same on the host and both guests"), Name);
        }

        /** From the lobby into the house with this preset, and the first guest or the host as Mom. True once the runner stands ready. */
        bool Begin(const EHouseRulesPreset Preset, const float ChaosSeconds, const int32 GuestMom = INDEX_NONE)
        {
            if (!bPressed)
            {
                if (!Everywhere([](UWorld* World) { return Phase(World) == EHousePhase::Lobby; })) { return false; }
                const int32 MomId = GuestMom != INDEX_NONE ? GuestMom : LocalId(Server);
                if (!bAsked)
                {
                    bAsked = true;
                    Host->LobbyAssignMom(MomId);
                    Host->LobbyApplyHouseRules(FHouseRulesConfig::GetPreset(Preset));
                }
                const TObjectPtr<APlayerState>* Chosen = State->PlayerArray.FindByPredicate([MomId](const APlayerState* Each) { return Each->GetPlayerId() == MomId; });
                if (!Chosen || CastChecked<AHousePlayerState>(Chosen->Get())->HouseRole != EHouseRole::Seeker || !SameEverywhere()) { return false; }
                bPressed = true;
                Mode->ChaosSeconds = ChaosSeconds;
                Mode->HuntSeconds = 100.f;
                Rolls = 0;
                LongestRoll = 0.f;
                Host->LobbyStartRound();
                Test->TestFalse(TEXT("Nobody changes the rules in the middle of a round"), State->SetHouseRules(FHouseRulesConfig()));
            }
            Runner = GuestMom == First ? Second : First;
            if (State->Round.Phase != EHousePhase::Chaos || !Kid(Server, Runner) || !Kid(ClientOf(Runner), Runner)) { return false; }
            const int32 Other = Runner == First ? Second : First;
            if (GuestMom == INDEX_NONE && (!Kid(Server, Other) || !Kid(ClientOf(Other), Other))) { return false; }
            PlaceKid(Runner, Track);
            if (GuestMom == INDEX_NONE) { PlaceKid(Other, FVector(0, 600, 0)); }
            bAsked = false;
            return true;
        }

        void FinishRound()
        {
            Release(*Player(Runner), EKeys::W);
            Mode->EndRound(EHouseEnding::TimeUp);
            Host->ReturnPartyToLobby();
        }

        UHouseCharacterMovementComponent& Movement() const { return Player(Runner)->GetPawn<AHouseCharacter>()->GetHouseMovement(); }

        UCharacterMovementComponent& ServerMovement() const { return *CastChecked<ACharacter>(ServerBody())->GetCharacterMovement(); }

        /** Up and down with W held for that long, from a second after the step began, so that being put in place is not counted. */
        bool Run(const double Seconds)
        {
            const double Time = GetStepSeconds();
            const int32 Leg = FMath::FloorToInt32(Time / 0.8);
            if (Leg != LastLeg)
            {
                LastLeg = Leg;
                Player(Runner)->SetControlRotation(FRotator(0.f, (Leg % 2) ? 180.f : 0.f, 0.f));
                if (Leg == 0) { Player(Runner)->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::W, IE_Pressed, 1.f)); }
            }
            if (Time < 1.0) { Movement().ResetCorrections(); }
            // A roll has a speed of its own.
            else if (!ServerMovement().CurrentRootMotion.HasActiveRootMotionSources()) { Fastest = FMath::Max(Fastest, ServerBody()->GetVelocity().Size2D()); }
            return Time > Seconds + 1.0;
        }

        void CheckRun(const TCHAR* What, const float Scale)
        {
            const float Usual = CastChecked<ACharacter>(ServerBody())->GetClass()->GetDefaultObject<ACharacter>()->GetCharacterMovement()->MaxWalkSpeed;
            UE_LOG(LogTemp, Display, TEXT("House rules: %s: top speed %.0f of %.0f, %d corrections, worst %.1f cm, ping %.0f ms"), What, Fastest, Usual * Scale,
                Movement().GetCorrections(), Movement().GetWorstCorrection(), ServerBody()->GetPlayerState()->GetPingInMilliseconds());
            Test->TestEqual(FString::Printf(TEXT("%s: the server never puts the player back"), What), Movement().GetCorrections(), 0);
            Test->TestTrue(FString::Printf(TEXT("%s: the server moves them at the new speed (%.0f of %.0f)"), What, Fastest, Usual * Scale), FMath::IsNearlyEqual(Fastest, Usual * Scale, 0.04 * Usual));
            Release(*Player(Runner), EKeys::W);
            LastLeg = INDEX_NONE;
            Fastest = 0.0;
            Next();
        }

        void CheckDark(const TCHAR* When) const
        {
            Test->TestTrue(FString::Printf(TEXT("The house is dark on every machine %s"), When), Everywhere([](UWorld* World)
            {
                return Darkness(World) >= 1.f && World->GetGameState<AHouseGameState>()->GetChaos()->IsBlackout();
            }));
        }

        const APawn* ServerBody() const
        {
            const TObjectPtr<APlayerState>* Found = State->PlayerArray.FindByPredicate([this](const APlayerState* Each) { return Each->GetPlayerId() == Runner; });
            return Found ? (*Found)->GetPawn() : nullptr;
        }

        const FVector Track = FVector(760, -750, 0);
        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        int32 Runner = INDEX_NONE;
        int32 Seen = 0;
        int32 Rolls = 0;
        int32 Turned = 0;
        int32 Bounces = 0;
        int32 LastLeg = INDEX_NONE;
        float LongestRoll = 0.f;
        double Fastest = 0.0;
        double Highest = 0.0;
        double StepBegan = FPlatformTime::Seconds();
        bool bAsked = false;
        FHouseBankShot Foreseen;
    };

    TArray<uint8> Pack(FHouseRulesConfig Rules, int64& OutBits)
    {
        FBitWriter Writer(0, true);
        bool bGood = false;
        Rules.NetSerialize(Writer, nullptr, bGood);
        OutBits = Writer.GetNumBits();
        return *Writer.GetBuffer();
    }

    FHouseRulesConfig Unpack(TArray<uint8> Bytes, const int64 Bits)
    {
        FBitReader Reader(Bytes.GetData(), Bits);
        FHouseRulesConfig Rules;
        bool bGood = false;
        Rules.NetSerialize(Reader, nullptr, bGood);
        return Rules;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseRulesTest, "MomsSlipper.Lobby.HouseRulesSyncAndCMC",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseRulesTest::RunTest(const FString& Parameters)
{
    using namespace HouseRulesTest;
    const FHouseRulesConfig Usual;
    TestTrue(TEXT("The usual rules are what the game was before there were any"), Usual.IsStandard() && Usual.CountChanges() == 0 && Usual.RoundSeconds == 180 &&
        Usual.SlipperRicochets == HouseSlipperTuning::MaxTotalBounces && Usual.GetLethalRicochets() == HouseSlipperTuning::MaxLethalBounces &&
        Usual.GetSlipperBounciness(0.56f) == 0.56f && Usual.GetSlipperFriction(0.24f) == 0.24f && Usual.GetFlightLimit(5.f) == 5.f &&
        Usual.GetSugarCrashMultiplier() == HouseSlapstickTuning::SugarCrashMultiplier && Usual.ScaleCandy(3) == 3 && Usual.GetExtraCues() == 0);
    TestEqual(TEXT("They are called standard"), Usual.DescribeButton(), FString(TEXT("HOUSE RULES: STANDARD")));
    TestTrue(TEXT("and need no word about them"), Usual.DescribeTag().IsEmpty());

    const FHouseRulesConfig& Pinball = FHouseRulesConfig::GetPreset(EHouseRulesPreset::PinballChancla);
    TestTrue(TEXT("PINBALL CHANCLA"), Pinball.SlipperRicochets == 10 && Pinball.SlipperFlightSpeedScale == 1.4f && Pinball.CooldownScale == 0.5f && Pinball.CountChanges() == 3);
    const FHouseRulesConfig& Turbo = FHouseRulesConfig::GetPreset(EHouseRulesPreset::TurboToddlers);
    TestTrue(TEXT("TURBO TODDLERS"), Turbo.KidSpeedScale == 1.45f && Turbo.MomSpeedScale == 1.3f && Turbo.bSugarOverload && Turbo.RoundSeconds == 120 && Turbo.CountChanges() == 4);
    const FHouseRulesConfig& Horror = FHouseRulesConfig::GetPreset(EHouseRulesPreset::LightsOutHorror);
    TestTrue(TEXT("LIGHTS-OUT HORROR"), Horror.bLightsOut && Horror.KidSpeedScale == 0.9f && Horror.MomSpeedScale == 0.9f && Horror.CountChanges() == 3);
    const FHouseRulesConfig& Gassy = FHouseRulesConfig::GetPreset(EHouseRulesPreset::GassyAnarchy);
    TestTrue(TEXT("GASSY ANARCHY"), Gassy.CooldownScale == 0.25f && Gassy.bSugarOverload && Gassy.CountChanges() == 2);
    TestEqual(TEXT("The button names the preset"), Pinball.DescribeButton(), FString(TEXT("PRESET: PINBALL CHANCLA")));
    TestEqual(TEXT("and the intro says what it does"), Pinball.DescribeTag(), FString(TEXT("PINBALL CHANCLA · 10x Ricochets")));

    for (const EHouseRulesPreset Preset : AllPresets)
    {
        const FHouseRulesConfig& Rules = FHouseRulesConfig::GetPreset(Preset);
        const TCHAR* Name = FHouseRulesConfig::GetPresetName(Preset);
        FHouseRulesConfig Clamped = Rules;
        Clamped.Clamp();
        TestTrue(FString::Printf(TEXT("%s is made of values there are"), Name), Clamped == Rules && Rules.FindPreset() == Preset);
        int64 Bits = 0;
        const TArray<uint8> Bytes = Pack(Rules, Bits);
        TestTrue(FString::Printf(TEXT("%s crosses the wire whole, in %lld bits"), Name, Bits), Unpack(Bytes, Bits) == Rules && Bits <= 40);
    }

    FHouseRulesConfig Wild;
    Wild.RoundSeconds = MAX_int32;
    Wild.MomSpeedScale = 9.f;
    Wild.KidSpeedScale = -3.f;
    Wild.SlipperRicochets = -4;
    Wild.SlipperFlightSpeedScale = std::numeric_limits<float>::quiet_NaN();
    Wild.CooldownScale = 0.f;
    Wild.Clamp();
    TestTrue(TEXT("Anything out of range goes to the nearest there is"), Wild.RoundSeconds == 300 && Wild.MomSpeedScale == 1.5f && Wild.KidSpeedScale == 0.8f &&
        Wild.SlipperRicochets == 0 && Wild.SlipperFlightSpeedScale == 1.f && Wild.CooldownScale == 0.25f);
    Wild.KidSpeedScale = 1.13f;
    Wild.CooldownScale = 1.4f;
    Wild.Clamp();
    TestTrue(TEXT("and anything in between to the nearest step"), Wild.KidSpeedScale == 1.15f && Wild.CooldownScale == 1.5f);
    FRandomStream Random(7);
    for (int32 Round = 0; Round < 200; ++Round)
    {
        TArray<uint8> Noise;
        for (int32 Index = 0; Index < 8; ++Index) { Noise.Add(static_cast<uint8>(Random.RandHelper(256))); }
        const FHouseRulesConfig Got = Unpack(Noise, 64);
        FHouseRulesConfig Clamped = Got;
        Clamped.Clamp();
        if (!(Got == Clamped)) { AddError(TEXT("Noise on the wire must still come out as rules there are")); break; }
    }

    for (int32 Index = 0; Index < HouseRulesTuning::RuleCount; ++Index)
    {
        const EHouseRule Rule = static_cast<EHouseRule>(Index);
        FHouseRulesConfig Rules;
        Rules.Step(Rule, 1);
        TestTrue(FString::Printf(TEXT("%s goes up and comes back"), FHouseRulesConfig::GetRuleName(Rule)), Rules.IsChanged(Rule) && Rules.CountChanges() == 1 && !Rules.DescribeRule(Rule).IsEmpty());
        if (Index == 0) { TestEqual(TEXT("One change is counted on the button"), Rules.DescribeButton(), FString(TEXT("HOUSE RULES: CUSTOM (1)"))); }
        Rules.Step(Rule, -1);
        TestTrue(TEXT("to the usual rules"), Rules.IsStandard());
    }

    FHouseRulesConfig None;
    None.SlipperRicochets = 0;
    TestTrue(TEXT("Without ricochets only a straight throw hits"), None.GetLethalRicochets() == 0 && Pinball.GetLethalRicochets() == 9);
    TestTrue(TEXT("Ten of them need rubber"), FMath::IsNearlyEqual(Pinball.GetSlipperBounciness(0.56f), HouseRulesTuning::RubberBounciness) && FMath::IsNearlyEqual(Pinball.GetSlipperFriction(0.24f), HouseRulesTuning::RubberFriction));
    TestTrue(TEXT("A sugar overload halves the crash and doubles the candy"), FMath::IsNearlyEqual(1.f - Gassy.GetSugarCrashMultiplier(), 0.5f * (1.f - HouseSlapstickTuning::SugarCrashMultiplier)) && Gassy.ScaleCandy(3) == 6);

    FHouseRulesConfig Cheese;
    Cheese.RoundSeconds = 90;
    Cheese.MomSpeedScale = 1.5f;
    FHouseRulesConfig HardMom;
    HardMom.MomSpeedScale = 0.9f;
    HardMom.bLightsOut = true;
    TestTrue(TEXT("The usual rules earn everything"), Usual.IsStandardOrHarderForMom() && Usual.IsStandardOrHarderForKids());
    TestTrue(TEXT("A short clock and a fast Mom make it too easy for her"), !Cheese.IsStandardOrHarderForMom() && !HouseAchievements::IsEarnedUnder(EHouseAchievement::FlawlessMom, Cheese));
    TestTrue(TEXT("A slow Mom in the dark has earned it"), HouseAchievements::IsEarnedUnder(EHouseAchievement::FlawlessMom, HardMom));
    TestTrue(TEXT("Those rules are easy on the kids"), !HardMom.IsStandardOrHarderForKids() && !HouseAchievements::IsEarnedUnder(EHouseAchievement::PropSurvivor, HardMom));
    for (const EHouseRulesPreset Preset : AllPresets)
    {
        const FHouseRulesConfig& Rules = FHouseRulesConfig::GetPreset(Preset);
        const bool bUsual = Preset == EHouseRulesPreset::Standard;
        TestTrue(TEXT("No party preset gives a challenge away"), HouseAchievements::IsEarnedUnder(EHouseAchievement::FlawlessMom, Rules) == bUsual &&
            HouseAchievements::IsEarnedUnder(EHouseAchievement::DodgeMaster, Rules) == bUsual);
        TestTrue(TEXT("and tricks count under all of them"), HouseAchievements::IsEarnedUnder(EHouseAchievement::BankShot, Rules) && HouseAchievements::IsEarnedUnder(EHouseAchievement::FaceFart, Rules));
    }

    // Moving at every speed there is stays within what the server allows.
    Play(MakeShared<FDriveRules>(this));
    return true;
}

#endif
