#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/AllOf.h"
#include "Algo/NoneOf.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/WorldSettings.h"
#include "HouseBankShot.h"
#include "HouseChaosEvents.h"
#include "HouseControlSettings.h"
#include "HouseFeel.h"
#include "HouseHUD.h"
#include "HousePlayTest.h"
#include "HouseSenses.h"
#include "HouseSlipper.h"
#include "HouseSocialSettings.h"
#include "Sound/SoundAttenuation.h"

namespace HousePolishTest
{
    using namespace HousePlayTest;

    /** The host is Mom: one guest is stalked and bonked, the other bounces and lands, and Mom banks a shot off the real walls. */
    class FDriveFeel final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

        virtual ~FDriveFeel() override { FHouseSocialSettings::Get().bVisualSoundCues = bCuesBefore; }

    protected:
        virtual bool Advance() override
        {
            WatchClocks();
            switch (Step)
            {
            case 0:
                Waiting = TEXT("two guests connect");
                if (Clients.Num() == 2 && State->PlayerArray.Num() == 3 && LocalId(Clients[0]) != INDEX_NONE && LocalId(Clients[1]) != INDEX_NONE)
                {
                    Prey = LocalId(Clients[0]);
                    Jumper = LocalId(Clients[1]);
                    State->SetIntro(EHouseIntro::Off);
                    State->GetChaos()->SetEventsEnabled(false);
                    Mode->GlanceSeconds = 0.5f;
                    Mode->ChaosSeconds = 1.f;
                    Host->LobbyAssignMom(Host->PlayerState->GetPlayerId());
                    Host->LobbyStartRound();
                    Next();
                }
                break;
            case 1:
                Waiting = TEXT("the hunt begins with the host as Mom");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(Server, Prey) && Kid(ClientOf(Prey), Prey) && Kid(ClientOf(Jumper), Jumper) &&
                    Player(Prey)->GetPawn() && Player(Jumper)->GetPawn())
                {
                    FHouseSocialSettings::Get().bVisualSoundCues = true;
                    PlaceKid(Jumper, FVector(0, 800, 0));
                    PlaceKid(Prey, FVector(1000, -750, 0));
                    Stand(FVector(640, -750, 0), 0.0);
                    Next();
                }
                break;
            case 2:
                Waiting = TEXT("the hunted kid's heart is racing");
                if (GetStepSeconds() > 1.6)
                {
                    Test->TestTrue(FString::Printf(TEXT("Mom close by and in sight darkens their edges (%.2f)"), Tension(*Player(Prey))), Tension(*Player(Prey)) > 0.5f);
                    Test->TestEqual(TEXT("Not for a kid out of her reach"), Tension(*Player(Jumper)), 0.f);
                    Test->TestEqual(TEXT("and never for Mom"), Tension(*Host), 0.f);
                    Test->TestEqual(TEXT("Mom standing still makes no sound to show"), Cues(Prey).CountLive(), 0);
                    CheckEarshot();
                    Stand(FVector(300, -750, 0), 0.0);
                    PlaceKid(Jumper, FVector(900, -750, 0));
                    Player(Jumper)->SetControlRotation(FRotator(0.0, 180.0, 0.0));
                    Hold(*Player(Jumper), EKeys::LeftControl);
                    Next();
                }
                break;
            case 3:
                Waiting = TEXT("another kid creeps past them");
                if (GetStepSeconds() > 1.0 && !bPressed)
                {
                    bPressed = true;
                    From = Kid(Server, Jumper)->GetActorLocation();
                    Hold(*Player(Jumper), EKeys::W);
                }
                bGivenAway |= bPressed && Cues(Prey).CountLive() > 0;
                if (bPressed && FVector::Dist2D(Kid(Server, Jumper)->GetActorLocation(), From) > 220.0)
                {
                    Test->TestTrue(TEXT("Everybody sees them crouch"), Everywhere([this](UWorld* World) { return Kid(World, Jumper)->IsCrouched(); }));
                    Test->TestFalse(TEXT("A creeping kid is never given away"), bGivenAway);
                    Release(*Player(Jumper), EKeys::W);
                    Release(*Player(Jumper), EKeys::LeftControl);
                    PlaceKid(Jumper, FVector(0, 800, 0));
                    From = Mom->GetActorLocation();
                    Next();
                }
                break;
            case 4:
                Waiting = TEXT("Mom creeps up on them");
                if (GetStepSeconds() > 0.5 && !bPressed)
                {
                    bPressed = true;
                    Hold(*Host, EKeys::LeftControl);
                    Hold(*Host, EKeys::W);
                }
                bGivenAway |= CountCues(Prey, EHouseSoundCue::Footstep) > 0;
                if (FVector::Dist2D(Mom->GetActorLocation(), From) > 280.0)
                {
                    Test->TestTrue(TEXT("Everybody sees her crouch"), Everywhere([](UWorld* World)
                    {
                        const AHouseSeeker* Body = Seeker(World);
                        return Body->bIsCrouched && Body->GetMesh()->GetAnimInstance()->IsAnyMontagePlaying();
                    }));
                    Test->TestFalse(TEXT("Her creeping steps are not shown"), bGivenAway);
                    Test->TestTrue(FString::Printf(TEXT("She is slower for it (%.0f cm/s)"), Mom->GetVelocity().Size2D()),
                        Mom->GetVelocity().Size2D() < Mom->GetCharacterMovement()->MaxWalkSpeed * 0.5);
                    Release(*Host, EKeys::W);
                    Release(*Host, EKeys::LeftControl);
                    Stand(FVector(300, -750, 0), 0.0);
                    From = Mom->GetActorLocation();
                    Next();
                }
                break;
            case 5:
                Waiting = TEXT("Mom's heavy steps show, and she leans into the run");
                if (GetStepSeconds() > 0.5 && !bPressed)
                {
                    bPressed = true;
                    Hold(*Host, EKeys::W);
                }
                MostLean = FMath::Max(MostLean, FMath::RadiansToDegrees(FMath::Asin(Mom->GetMesh()->GetUpVector() | Mom->GetActorForwardVector())));
                bHeard |= CountCues(Prey, EHouseSoundCue::Footstep) > 0;
                if (FVector::Dist2D(Mom->GetActorLocation(), From) > 330.0)
                {
                    Release(*Host, EKeys::W);
                    Test->TestTrue(TEXT("She is back on her feet"), Everywhere([](UWorld* World) { return !Seeker(World)->IsCrouched(); }));
                    Test->TestTrue(TEXT("The kid is shown where she is stomping"), bHeard);
                    Test->TestEqual(TEXT("Mom is not shown her own steps"), Host->GetHUD<AHouseHUD>()->GetSoundCues().CountLive(), 0);
                    Test->TestTrue(FString::Printf(TEXT("She leans forwards, a little (%.1f degrees)"), MostLean), MostLean > 0.8 && MostLean < 8.0);
                    Kid(Server, Jumper)->Bounce(FVector(0, 0, 760), false);
                    Next();
                }
                break;
            case 6:
                Waiting = TEXT("a kid bounces and lands, and is their own size again");
                bSquashed |= Kid(Server, Jumper)->IsSquashed();
                bLanded |= GetStepSeconds() > 0.3 && Kid(Server, Jumper)->IsSquashed() && !Kid(Server, Jumper)->GetCharacterMovement()->IsFalling();
                if (bLanded && Everywhere([this](UWorld* World) { return !Kid(World, Jumper)->IsSquashed(); }))
                {
                    Test->TestTrue(TEXT("They squash as they take off"), bSquashed);
                    Test->TestTrue(TEXT("Everybody's copy of them is back to its usual scale"), Everywhere([this](UWorld* World)
                    {
                        return Kid(World, Jumper)->GetVisibleBody()->GetRelativeScale3D().Equals(Kid(World, Prey)->GetVisibleBody()->GetRelativeScale3D(), 1.e-6);
                    }));
                    Stand(FVector(640, -750, 0), 0.0);
                    PlaceKid(Prey, FVector(1000, -750, 0));
                    Next();
                }
                break;
            case 7:
                Waiting = TEXT("the slipper finds the kid");
                if (GetStepSeconds() > 0.4 && !bPressed)
                {
                    bPressed = true;
                    const FVector Hand = Mom->GetActorLocation() + FVector(70, 0, 0);
                    Mom->Slipper->Throw(Kid(Server, Prey)->GetActorLocation() - Hand, 0.f, &Hand);
                }
                if (Kid(Server, Prey)->Detention == EHouseDetention::Downed && Bonks.Num() == 3 && Algo::AllOf(Bonks, [](const FBonk& Bonk) { return Bonk.Took >= 0.0; }))
                {
                    CheckBonk();
                    PlaceKid(Jumper, FVector(-900, 800, 0));
                    Next();
                }
                break;
            case 8:
                Waiting = TEXT("Mom takes aim");
                if (Mom->IsSlipperReady(State->GetServerWorldTimeSeconds()) && !bPressed)
                {
                    bPressed = true;
                    Mom->BeginAimCharge();
                    StepBegan = FPlatformTime::Seconds();
                }
                if (bPressed && GetStepSeconds() > 0.9)
                {
                    const UHouseBankShotPreview& Preview = Mom->GetAimPreview();
                    Test->TestTrue(TEXT("Mom sees where it will go"), Preview.IsShown());
                    Test->TestTrue(TEXT("and nobody else does"), Algo::NoneOf(Clients, [](const UWorld* World) { return Seeker(World)->GetAimPreview().IsShown(); }));
                    const float Narrowed = FHouseControlSettings::Get().FieldOfView - Mom->Camera->FieldOfView;
                    Test->TestTrue(FString::Printf(TEXT("Her view narrows (by %.1f degrees)"), Narrowed), Narrowed > 4.f && Narrowed <= 6.01f);
                    Next();
                }
                break;
            case 9:
                Waiting = TEXT("she finds a shot off two walls");
                if (GetStepSeconds() > 0.2)
                {
                    const FHouseBankShot& Shot = Mom->GetAimPreview().GetShot();
                    if (Turned > 0 && Shot.TurnCount == HouseBankShotTuning::MaxBounces && Shot.Turns[0].bBank)
                    {
                        Foreseen = Shot;
                        Mom->RequestThrow();
                        Next();
                        break;
                    }
                    ++Turned;
                    Host->SetControlRotation(FRotator(2.0, 17.0 * Turned, 0.0));
                    StepBegan = FPlatformTime::Seconds();
                }
                break;
            case 10:
                Waiting = TEXT("the slipper goes where the dashes said");
                if (const FSlipperBounceState& Bounce = Mom->Slipper->GetBounce(); Bounce.ThrowId == Mom->Slipper->GetFlight().ThrowId &&
                    Bounce.Count > Real.Num() && Real.Num() < HouseBankShotTuning::MaxBounces)
                {
                    Real.Add(Bounce.ImpactLocation);
                }
                if (GetStepSeconds() > 0.1 && !bPressed)
                {
                    bPressed = true;
                    Test->TestFalse(TEXT("The dashes go with the throw"), Mom->GetAimPreview().IsShown());
                }
                if (Real.Num() == HouseBankShotTuning::MaxBounces)
                {
                    for (int32 Index = 0; Index < Real.Num(); ++Index)
                    {
                        const double Off = FVector::Dist(Real[Index], Foreseen.Turns[Index].Location);
                        Test->TestTrue(FString::Printf(TEXT("Bounce %d is where it was foretold (%.1f cm off)"), Index + 1, Off), Off < 14.0 * (Index + 1));
                    }
                    return true;
                }
                break;
            default:
                return true;
            }
            return false;
        }

    private:
        struct FBonk
        {
            const UWorld* World = nullptr;
            double BeganAt = 0.0;
            double Took = -1.0;
            double LongestFrame = 0.0;
            int32 Stars = 0;
            double FarthestStar = 0.0;
        };

        void Next()
        {
            bPressed = false;
            StepBegan = FPlatformTime::Seconds();
            ++Step;
        }
        double GetStepSeconds() const { return FPlatformTime::Seconds() - StepBegan; }
        static void Hold(APlayerController& Who, const FKey& Key) { Who.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); }
        static AHouseSeeker* Seeker(const UWorld* World) { return *TActorIterator<AHouseSeeker>(World); }
        static float Tension(const AHouseController& Who) { return Who.GetHUD<AHouseHUD>()->GetTension().GetAmount(); }
        const FHouseSoundCues& Cues(const int32 Id) const { return Player(Id)->GetHUD<AHouseHUD>()->GetSoundCues(); }
        int32 CountCues(const int32 Id, const EHouseSoundCue Kind) const
        {
            int32 Found = 0;
            for (const FHouseSoundCues::FCue& Cue : Cues(Id).GetCues()) { Found += Cue.IsLive() && Cue.Kind == Kind ? 1 : 0; }
            return Found;
        }

        void Stand(const FVector& Feet, const double Yaw) const
        {
            Place(*Mom, Feet);
            Host->SetControlRotation(FRotator(0.0, Yaw, 0.0));
        }

        /** A sound beyond its own falloff is no cue at all, and neither is anything with the setting off. */
        void CheckEarshot() const
        {
            const AHouseSeeker& Source = *Seeker(ClientOf(Prey));
            USoundAttenuation* Attenuation = NewObject<USoundAttenuation>();
            Attenuation->Attenuation.AttenuationShapeExtents = FVector(250, 0, 0);
            Attenuation->Attenuation.FalloffDistance = 1000.f;
            FVector Ear, Front, Right;
            Player(Prey)->GetAudioListenerPosition(Ear, Front, Right);
            FHouseSoundCues::Report(Source, EHouseSoundCue::Sneeze, Ear + FVector(1251, 0, 0), 1.f, Attenuation);
            Test->TestEqual(TEXT("A sneeze out of earshot is not shown"), Cues(Prey).CountLive(), 0);
            FHouseSocialSettings::Get().bVisualSoundCues = false;
            FHouseSoundCues::Report(Source, EHouseSoundCue::Sneeze, Ear + FVector(200, 0, 0), 1.f, Attenuation);
            Test->TestEqual(TEXT("With the setting off nothing is"), Cues(Prey).CountLive(), 0);
            FHouseSocialSettings::Get().bVisualSoundCues = true;
            FHouseSoundCues::Report(Source, EHouseSoundCue::Sneeze, Ear + FVector(200, 0, 0), 1.f, Attenuation);
            Test->TestEqual(TEXT("One within earshot is"), CountCues(Prey, EHouseSoundCue::Sneeze), 1);
        }

        /** The world's clock runs at its own speed throughout, and every machine's copy of the kid gets theirs back. */
        void WatchClocks()
        {
            for (UWorld* World : Clients) { WatchClock(*World); }
            WatchClock(*Server);
        }

        void WatchClock(const UWorld& World)
        {
            if (World.GetWorldSettings()->TimeDilation != 1.f && !bWorldSlowed)
            {
                bWorldSlowed = true;
                Test->AddError(TEXT("A hit must never slow the whole world down"));
            }
            const AHouseHider* Struck = Prey != INDEX_NONE ? Kid(&World, Prey) : nullptr;
            if (!Struck)
            {
                return;
            }
            FBonk* Bonk = Bonks.FindByPredicate([&World](const FBonk& Each) { return Each.World == &World; });
            if (Struck->CustomTimeDilation < 1.f)
            {
                if (!Bonk)
                {
                    Bonk = &Bonks.Add_GetRef({&World, World.GetRealTimeSeconds()});
                }
                Bonk->LongestFrame = FMath::Max(Bonk->LongestFrame, static_cast<double>(World.DeltaRealTimeSeconds));
            }
            else if (Bonk && Bonk->Took < 0.0)
            {
                Bonk->LongestFrame = FMath::Max(Bonk->LongestFrame, static_cast<double>(World.DeltaRealTimeSeconds));
                Bonk->Took = World.GetRealTimeSeconds() - Bonk->BeganAt;
                const FVector Head = Struck->GetVisibleBody()->GetSocketLocation(TEXT("head"));
                Struck->ForEachComponent<UInstancedStaticMeshComponent>(false, [Bonk, &Head](const UInstancedStaticMeshComponent* Star)
                {
                    if (!Star->IsVisible()) { return; }
                    ++Bonk->Stars;
                    Bonk->FarthestStar = FMath::Max(Bonk->FarthestStar, FVector::Dist(Star->GetComponentLocation(), Head));
                });
            }
        }

        void CheckBonk()
        {
            for (const FBonk& Bonk : Bonks)
            {
                const TCHAR* Where = Bonk.World == Server ? TEXT("host") : TEXT("guest");
                Test->TestTrue(FString::Printf(TEXT("On the %s the kid is back to full speed after %.0f ms"), Where, Bonk.Took * 1000.0),
                    Bonk.Took <= FMath::Max(0.1, HouseFeel::HitStopSeconds + Bonk.LongestFrame));
                Test->TestEqual(FString::Printf(TEXT("On the %s they see stars"), Where), Bonk.Stars, 5);
                // The body flies on for the rest of the frame the stars were placed in.
                Test->TestTrue(FString::Printf(TEXT("On the %s those go round their head (%.0f cm away, longest frame %.0f ms)"), Where, Bonk.FarthestStar, Bonk.LongestFrame * 1000.0),
                    Bonk.FarthestStar < 60.0 + FlungSpeed * Bonk.LongestFrame);
                Test->TestEqual(FString::Printf(TEXT("On the %s so is the slipper"), Where), Seeker(Bonk.World)->Slipper->CustomTimeDilation, 1.f);
            }
        }

        static constexpr double FlungSpeed = 1500.0;
        const bool bCuesBefore = FHouseSocialSettings::Get().bVisualSoundCues;
        int32 Prey = INDEX_NONE;
        int32 Jumper = INDEX_NONE;
        int32 Turned = 0;
        double StepBegan = FPlatformTime::Seconds();
        double MostLean = 0.0;
        bool bGivenAway = false;
        bool bHeard = false;
        bool bSquashed = false;
        bool bLanded = false;
        bool bWorldSlowed = false;
        FVector From = FVector::ZeroVector;
        TArray<FBonk> Bonks;
        TArray<FVector> Real;
        FHouseBankShot Foreseen;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHousePolishTest, "MomsSlipper.Polish.JuiceAndAccessibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHousePolishTest::RunTest(const FString& Parameters)
{
    // Off one flat wall and then another, with nothing pulling it down.
    const FPlane Walls[] = {FPlane(FVector(500, 0, 0), FVector(-1, 0, 0)), FPlane(FVector(0, 400, 0), FVector(0, -1, 0))};
    const auto Sweep = [&Walls](FHitResult& Hit, const FVector& From, const FVector& To) -> bool
    {
        for (const FPlane& Wall : Walls)
        {
            const double Before = Wall.PlaneDot(From), After = Wall.PlaneDot(To);
            if (Before > 0.0 && After <= 0.0 && (!Hit.bBlockingHit || Before / (Before - After) < Hit.Time))
            {
                Hit.bBlockingHit = true;
                Hit.Time = static_cast<float>(Before / (Before - After));
                Hit.Normal = Hit.ImpactNormal = Wall.GetNormal();
                Hit.Location = Hit.ImpactPoint = FMath::Lerp(From, To, static_cast<double>(Hit.Time));
            }
        }
        return Hit.bBlockingHit;
    };
    FHouseBankShot::FThrow Throw;
    Throw.Velocity = FVector(1500, 900, 0);
    FHouseBankShot Shot;
    Shot.Trace(Throw, Sweep);
    TestEqual(TEXT("Two bounces, and no more"), Shot.TurnCount, 2);
    TestTrue(TEXT("Both count as bank shots"), Shot.Turns[0].bBank && Shot.Turns[1].bBank);
    TestTrue(TEXT("The first is where the straight line meets the wall"), Shot.Turns[0].Location.Equals(FVector(500, 300, 0), 0.1));
    const FVector Once(-1500 * 0.56, 900 * 0.76, 0), Twice(Once.X * 0.76, -Once.Y * 0.56, 0);
    TestTrue(TEXT("The second follows from the reflection"), Shot.Turns[1].Location.Equals(FVector(500 + Once.X * 100 / Once.Y, 400, 0), 1.5));
    TestTrue(TEXT("Reflect keeps the slide and gives back part of the push"),
        FHouseBankShot::Reflect(Throw.Velocity, Walls[0].GetNormal(), Throw.Bounciness, Throw.Friction).Equals(Once, 0.01) &&
        FHouseBankShot::Reflect(Once, Walls[1].GetNormal(), Throw.Bounciness, Throw.Friction).Equals(Twice, 0.01));
    TestTrue(TEXT("Moving away already, it is left alone"), FHouseBankShot::Reflect(Once, Walls[0].GetNormal(), 0.56f, 0.24f).Equals(Once));
    TestTrue(TEXT("It flies off along the last reflection"), Shot.PointCount > 3 && Shot.Legs[Shot.PointCount - 2] == 2 &&
        ((Shot.Points[Shot.PointCount - 1] - Shot.Points[Shot.PointCount - 2]).GetSafeNormal() | Twice.GetSafeNormal()) > 0.9999);

    for (float Age = 0.f; Age < 0.15f; Age += 0.005f)
    {
        const FVector Scale = HouseFeel::GetSquash(Age);
        TestTrue(TEXT("A squashed body keeps its volume"), FMath::IsNearlyEqual(Scale.X * Scale.Y * Scale.Z, 1.0, 0.001) && Scale.Z > 0.879 && Scale.Z < 1.061);
    }
    TestTrue(TEXT("Flat first, tall after, and then exactly itself"), HouseFeel::GetSquash(0.f).Z < 0.881 && HouseFeel::GetSquash(0.06f).Z > 1.059 &&
        HouseFeel::GetSquash(HouseFeel::SquashSeconds) == FVector::OneVector);
    TestTrue(TEXT("Every ricochet sounds higher"), HouseFeel::GetRicochetPitch(1) == 1.f && HouseFeel::GetRicochetPitch(2) == 1.12f && HouseFeel::GetRicochetPitch(3) == 1.25f);

    HousePlayTest::Play(MakeShared<HousePolishTest::FDriveFeel>(this));
    return true;
}

#endif
