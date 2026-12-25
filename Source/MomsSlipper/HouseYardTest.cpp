#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/StaticMeshActor.h"
#include "Algo/AnyOf.h"
#include "HouseContraptions.h"
#include "HousePlayTest.h"
#include "HouseSpot.h"

/** The backyard, garage, balcony and basement from Scripts/build_yard_and_basement.py, with a host and two laggy clients. */
namespace HouseYard
{
    using namespace HousePlayTest;

    const FName ZoneTag(TEXT("YardAndBasement"));
    constexpr double Basement = -640.0, Deck = 420.0, Upstairs = 700.0;

    template <class T>
    T* FindOne(UWorld* World)
    {
        TActorIterator<T> It(World);
        return It ? *It : nullptr;
    }

    AHouseSpot* FindSpot(UWorld* World, const TCHAR* Name)
    {
        for (TActorIterator<AHouseSpot> It(World); It; ++It)
        {
            if (It->SpotName == Name) { return *It; }
        }
        return nullptr;
    }

    double FeetZ(const ACharacter& Body) { return Body.GetActorLocation().Z - Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }

    class FDriveYard final : public FRoundDriver
    {
    public:
        using FRoundDriver::FRoundDriver;

    private:
        struct FRoute { const TCHAR* Name; TArray<FVector> Points; };

        virtual bool Advance() override
        {
            const int32 Before = Step;
            const bool bDone = Step < 10 ? PlayStart() : Step < 20 ? PlayTrampoline() : Step < 30 ? PlayChuteAndBush() : PlayRoutes();
            if (Step != Before)
            {
                bPressed = false;
                RoutePoint = 0;
            }
            return bDone;
        }

        bool PlayStart()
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
                    State->GetChaos()->SetEventsEnabled(false);
                    State->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 1.f;
                    Mode->ChaosSeconds = 2.f;
                    Mode->HuntSeconds = 600.f;
                    Host->LobbyStartRound();
                    ++Step;
                }
                break;
            case 1:
                Waiting = TEXT("the hunt is on and everyone has a body");
                if (State->Round.Phase == EHousePhase::Hunt && Mom && Kid(Server, First) && Kid(Server, Second) && Kid(ClientOf(First), First) &&
                    Kid(ClientOf(Second), Second))
                {
                    CheckSpots();
                    CheckFence();
                    CheckSolidProps();
                    CheckSurfaces();
                    Test->TestTrue(TEXT("Every machine has the trampoline, the chute and the breaker box"), Everywhere([](UWorld* World)
                    {
                        return FindOne<AHouseTrampoline>(World) && FindOne<AHouseLaundryChute>(World) && FindOne<AHouseBreakerBox>(World);
                    }));
                    // Out of the way of everything below.
                    Place(*Mom, FVector(-267, -520, 0));
                    PlaceKid(Second, FVector(-1500, -900, 0));
                    Step = 10;
                }
                break;
            }
            return false;
        }

        // -----------------------------------------------------------------------------------------------------------
        // The level as it stands
        // -----------------------------------------------------------------------------------------------------------

        bool CanStand(const FVector& Feet, const ACharacter& Who) const
        {
            const UCapsuleComponent* Capsule = Who.GetCapsuleComponent();
            FCollisionQueryParams Query;
            for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Query.AddIgnoredActor(*Body); }
            FHitResult Floor;
            return Server->LineTraceSingleByChannel(Floor, Feet + FVector(0, 0, 60), Feet - FVector(0, 0, 30), ECC_Pawn, Query) &&
                !Server->OverlapBlockingTestByChannel(Feet + FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight() + 5.0), FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()), Query);
        }

        void CheckSpots() const
        {
            int32 Count = 0, Leafy = 0;
            for (TActorIterator<AHouseSpot> It(Server); It; ++It)
            {
                if (!It->ActorHasTag(ZoneTag)) { continue; }
                ++Count;
                Leafy += It->bLeafy ? 1 : 0;
                const FVector Exit = It->GetExitLocation();
                FHitResult Floor;
                Server->LineTraceSingleByChannel(Floor, Exit + FVector(0, 0, 40), Exit - FVector(0, 0, 200), ECC_Pawn);
                const FVector Feet = Floor.ImpactPoint;
                Test->TestTrue(FString::Printf(TEXT("A kid can step out of '%s'"), *It->SpotName), Floor.bBlockingHit && CanStand(Feet, *Kid(Server, First)));
                const FVector Out = It->GetOutwardDirection();
                int32 Places = 0;
                for (const double Turn : {-50.0, 0.0, 50.0})
                {
                    Places += CanStand(FVector(FVector2D(It->GetActorLocation() + Out.RotateAngleAxis(Turn, FVector::UpVector) * 150.0), Feet.Z), *Mom) ? 1 : 0;
                }
                Test->TestTrue(FString::Printf(TEXT("Mom can stand in front of '%s'"), *It->SpotName), Places > 0);
            }
            Test->TestEqual(TEXT("New hiding spots"), Count, 10);
            Test->TestEqual(TEXT("Three of them are bushes"), Leafy, 3);
        }

        /** Nobody walks, jumps, bounces or is thrown out of the yard. */
        void CheckFence() const
        {
            int32 Holes = 0;
            const auto Check = [&](const FVector2D& Inside, const FVector2D& Outside, const double Lowest)
            {
                for (double Z = Lowest; Z < 1700.0; Z += 110.0)
                {
                    FCollisionQueryParams Query;
                    for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Query.AddIgnoredActor(*Body); }
                    if (!Server->SweepTestByChannel(FVector(Inside, Z), FVector(Outside, Z), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(20.f), Query))
                    {
                        if (++Holes < 6) { Test->AddError(FString::Printf(TEXT("Way out at %s, %.0f up"), *Inside.ToString(), Z)); }
                    }
                }
            };
            for (double Along = 2100.0; Along < 5360.0; Along += 60.0)
            {
                Check({Along, -1440.0}, {Along, -1700.0}, 60.0);
                if (Along > 4480.0) { Check({Along, 1390.0}, {Along, 1700.0}, 60.0); }
            }
            for (double Along = -1440.0; Along < 1400.0; Along += 60.0) { Check({5360.0, Along}, {5600.0, Along}, 60.0); }
            // The balcony: its north and east rails, and over the kitchen roof.
            for (double Along = 2100.0; Along < 4420.0; Along += 60.0) { Check({Along, 2060.0}, {Along, 2300.0}, 760.0); }
            for (double Along = 1480.0; Along < 2060.0; Along += 60.0) { Check({4410.0, Along}, {4600.0, Along}, 760.0); }
            for (double Along = -1440.0; Along < 1400.0; Along += 60.0) { Check({2100.0, Along}, {1900.0, Along}, 680.0); }
            Test->TestEqual(TEXT("Ways out of the yard"), Holes, 0);
        }

        /** Anything knee-high or bigger that can be seen at floor level can also be bumped into. */
        void CheckSolidProps() const
        {
            static const TCHAR* Soft[] = {TEXT("Beyond the fence"), TEXT("Washing pile"), TEXT("Kiddie pool"), TEXT("Flowers"), TEXT("planter"), TEXT("Curtain"),
                TEXT("Casing"), TEXT("Panel"), TEXT("siding"), TEXT("Dark"), TEXT("Old tree"), TEXT("telescope"), TEXT("Bowl"),
                // A slope: solid, but not where its middle is.
                TEXT("ramp")};
            int32 Checked = 0;
            for (TActorIterator<AStaticMeshActor> It(Server); It; ++It)
            {
                const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
                const FString Label = It->GetActorLabel();
                if (!It->ActorHasTag(ZoneTag) || It->IsHidden() || !Mesh->GetStaticMesh() ||
                    Algo::AnyOf(Soft, [&Label](const TCHAR* Word) { return Label.Contains(Word); }))
                {
                    continue;
                }
                const FBox Box = Mesh->Bounds.GetBox();
                const FVector Size = Box.GetSize();
                const double Floor = Box.Min.Z < Basement + 60.0 && Box.Min.Z > Basement - 30.0 ? Basement : Box.Min.Z > -30.0 && Box.Min.Z < 60.0 ? 0.0 :
                    Box.Min.Z > Deck - 5.0 && Box.Min.Z < Deck + 60.0 ? Deck : Box.Min.Z > Upstairs - 5.0 && Box.Min.Z < Upstairs + 60.0 ? Upstairs : -10000.0;
                if (Floor < -9000.0 || Size.Z < 45.0 || FMath::Min(Size.X, Size.Y) < 30.0) { continue; }
                ++Checked;
                FCollisionQueryParams Query;
                for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Query.AddIgnoredActor(*Body); }
                const FVector Middle(Box.GetCenter().X, Box.GetCenter().Y, Floor + FMath::Min(Size.Z * 0.5, 60.0));
                const FVector Half(Size.X * 0.22, Size.Y * 0.22, 10.0);
                if (!Server->OverlapBlockingTestByChannel(Middle, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(Half), Query))
                {
                    Test->AddError(FString::Printf(TEXT("'%s' at %s can be walked through"), *Label, *Box.GetCenter().ToCompactString()));
                }
            }
            Test->TestTrue(FString::Printf(TEXT("Looked at enough furniture (%d)"), Checked), Checked > 25);
        }

        void CheckSurfaces() const
        {
            static const struct { const TCHAR* Where; FVector Feet; EHouseStepSurface Surface; } Cases[] = {
                {TEXT("lawn"), FVector(3600, -800, 0), EHouseStepSurface::Grass}, {TEXT("patio"), FVector(2250, 700, 0), EHouseStepSurface::Concrete},
                {TEXT("paddling pool"), FVector(3300, -420, 0), EHouseStepSurface::Water}, {TEXT("garage"), FVector(3950, 2900, 0), EHouseStepSurface::Concrete},
                {TEXT("laundry room"), FVector(1800, 2300, Basement), EHouseStepSurface::Concrete}, {TEXT("laundry rug"), FVector(1380, 3000, Basement), EHouseStepSurface::Carpet},
                {TEXT("creaky stairs"), FVector(2625, 3450, -300), EHouseStepSurface::Stairs}, {TEXT("treehouse"), FVector(4700, 600, Deck), EHouseStepSurface::Wood},
                {TEXT("balcony"), FVector(3300, 1650, Upstairs), EHouseStepSurface::Wood}, {TEXT("bulkhead steps"), FVector(3275, 900, -300), EHouseStepSurface::Concrete},
            };
            AHouseHider& Walker = *Kid(Server, First);
            for (const auto& Case : Cases)
            {
                Place(Walker, Case.Feet);
                FVector Foot;
                Test->TestEqual(FString::Printf(TEXT("Footsteps on the %s"), Case.Where), Walker.FindStepSurface(Foot), Case.Surface);
            }
        }

        // -----------------------------------------------------------------------------------------------------------
        // Trampoline
        // -----------------------------------------------------------------------------------------------------------

        /** Drops someone on the mat while they steer for a landing, and waits until every machine has them on it. */
        bool FlyTo(ACharacter& Driver, const ACharacter& Authority, const FVector& Landing)
        {
            AHouseTrampoline* Trampoline = FindOne<AHouseTrampoline>(Server);
            if (!bPressed)
            {
                BouncesBefore = Trampoline->GetBouncesShown();
                bPressed = true;
                const FVector Mat = Trampoline->GetActorLocation() + FVector(0, 0, 190);
                if (&Driver == &Authority) { Place(Driver, Mat); }
                else { PlaceKid(First, Mat); }
            }
            const FVector Way = Landing - Driver.GetActorLocation();
            if (Trampoline->GetBouncesShown() > BouncesBefore || Driver.GetVelocity().Z < 0.0)
            {
                Driver.AddMovementInput(Way.GetSafeNormal2D(), Way.Size2D() > 60.0 && !Authority.GetCharacterMovement()->IsMovingOnGround() ? 1.f : 0.f);
            }
            return FMath::Abs(FeetZ(Authority) - Landing.Z) < 12.0 && FMath::Abs(FeetZ(Driver) - Landing.Z) < 12.0 && Authority.GetCharacterMovement()->IsMovingOnGround();
        }

        bool PlayTrampoline()
        {
            AHouseHider* Here = Kid(ClientOf(First), First);
            AHouseHider* There = Kid(Server, First);
            switch (Step)
            {
            case 10:
                Waiting = TEXT("a remote kid bounces up to the balcony");
                if (FlyTo(*Here, *There, FVector(4150, 1580, Upstairs)))
                {
                    Test->TestTrue(TEXT("Everybody saw the trampoline bounce"), Everywhere([](UWorld* World) { return FindOne<AHouseTrampoline>(World)->GetBouncesShown() > 0; }));
                    ++Step;
                }
                break;
            case 11:
                Waiting = TEXT("the kid bounces across to the treehouse");
                if (FlyTo(*Here, *There, FVector(4740, 640, Deck))) { ++Step; }
                break;
            case 12:
                Waiting = TEXT("Mom bounces up to the balcony");
                if (FlyTo(*Mom, *Mom, FVector(4150, 1580, Upstairs))) { ++Step; }
                break;
            case 13:
                Waiting = TEXT("Mom bounces across to the treehouse");
                if (FlyTo(*Mom, *Mom, FVector(4740, 640, Deck)))
                {
                    Place(*Mom, FVector(-267, -520, 0));
                    ++Step;
                }
                break;
            case 14:
                Waiting = TEXT("a kid who jumps off the balcony onto the mat bounces instead of flopping");
                if (!bPressed)
                {
                    BouncesBefore = FindOne<AHouseTrampoline>(Server)->GetBouncesShown();
                    PlaceKid(First, FindOne<AHouseTrampoline>(Server)->GetActorLocation() + FVector(0, 0, Upstairs));
                    bPressed = true;
                }
                if (There->bRagdoll)
                {
                    Test->AddError(TEXT("The kid flopped on the trampoline"));
                    return true;
                }
                if (FindOne<AHouseTrampoline>(Server)->GetBouncesShown() > BouncesBefore + 1)
                {
                    PlaceKid(First, FVector(3600, -800, 0));
                    Step = 20;
                }
                break;
            }
            return false;
        }

        // -----------------------------------------------------------------------------------------------------------
        // Laundry chute, bushes, fuse box
        // -----------------------------------------------------------------------------------------------------------

        bool PlayChuteAndBush()
        {
            AHouseHider* Here = Kid(ClientOf(First), First);
            AHouseHider* There = Kid(Server, First);
            AHouseLaundryChute* Chute = FindOne<AHouseLaundryChute>(Server);
            switch (Step)
            {
            case 20:
                Waiting = TEXT("the kid stands at the chute and is offered a ride");
                if (!bPressed)
                {
                    PlaceKid(First, FVector(490, 2640, Upstairs));
                    bPressed = true;
                }
                // The kid was in the middle of a bounce, and the server hears about it later than the guest.
                else if (Cast<AHouseLaundryChute>(Here->FindNearbyMischief()) && There->IsFreeOnFoot() && There->GetCharacterMovement()->IsMovingOnGround() &&
                    Here->GetCharacterMovement()->IsMovingOnGround() && FVector::Dist(Here->GetActorLocation(), There->GetActorLocation()) < 20.0)
                {
                    Place(*Mom, FVector(450, 2560, Upstairs));
                    Test->TestTrue(TEXT("Mom finds the chute, for what it is worth"), Mom->FindChute() == Chute);
                    Place(*Mom, FVector(-267, -520, 0));
                    Press(*Player(First));
                    ++Step;
                }
                break;
            case 21:
                Waiting = TEXT("every machine sees the kid inside the wall");
                if (Everywhere([this](UWorld* World) { return Kid(World, First) && Kid(World, First)->IsRidingChute(); }))
                {
                    Release(*Player(First));
                    Test->TestFalse(TEXT("Nobody is bonked inside a wall"), Mode->Catch(There));
                    ++Step;
                }
                break;
            case 22:
                Waiting = TEXT("the kid lands in the washing on every machine");
                if (Everywhere([this](UWorld* World)
                {
                    const AHouseHider* Rider = Kid(World, First);
                    return Rider && !Rider->IsRidingChute() && FMath::Abs(FeetZ(*Rider) - Basement) < 12.0;
                }) && There->IsFreeOnFoot() && There->GetCharacterMovement()->IsMovingOnGround())
                {
                    Test->TestTrue(TEXT("The kid is in the laundry room"), FVector::Dist2D(There->GetActorLocation(), FVector(950, 2640, 0)) < 150.0);
                    ++Step;
                }
                break;
            case 23:
                Waiting = TEXT("the kid dives into the bush");
                {
                    const AHouseSpot* Bush = FindSpot(Server, TEXT("Rustling bush"));
                    if (Here->HideSpot && There->HideSpot == Bush && Bush->GetSpotState() == EHidingSpotState::Occupied)
                    {
                        Release(*Player(First));
                        Test->TestTrue(TEXT("The bush is a leafy one"), Here->HideSpot->bLeafy);
                        ++Step;
                    }
                    else if (!bPressed)
                    {
                        PlaceKid(First, FVector(FVector2D(Bush->GetExitLocation()), 0));
                        bPressed = true;
                    }
                    else if (!There->HideSpot && Here->FindNearbySpot() && State->GetServerWorldTimeSeconds() > NextPress)
                    {
                        NextPress = State->GetServerWorldTimeSeconds() + 1.0;
                        Press(*Player(First));
                    }
                }
                break;
            case 24:
                Waiting = TEXT("shuffling about in the bush shakes it for everyone");
                if (!bPressed)
                {
                    Press(*Player(First), EKeys::W);
                    bPressed = true;
                }
                if (Everywhere([](UWorld* World) { return FindSpot(World, TEXT("Rustling bush"))->GetRepState().LastEvent == EHidingSpotEvent::RestlessTell; }))
                {
                    Release(*Player(First), EKeys::W);
                    Test->TestTrue(TEXT("The kid is still in there"), There->HideSpot != nullptr);
                    Test->TestTrue(TEXT("The power goes out"), State->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                    ++Step;
                }
                break;
            case 25:
                Waiting = TEXT("the breaker box sparks on every machine");
                if (Everywhere([](UWorld* World) { return FindOne<AHouseBreakerBox>(World)->IsShowingOutage(); })) { ++Step; }
                break;
            case 26:
                Waiting = TEXT("the lights and the breaker box recover");
                if (Everywhere([](UWorld* World) { return !FindOne<AHouseBreakerBox>(World)->IsShowingOutage(); }))
                {
                    Press(*Player(First));
                    ++Step;
                }
                break;
            case 27:
                Waiting = TEXT("the kid climbs out of the bush");
                if (!There->HideSpot && There->IsFreeOnFoot() && Here->IsFreeOnFoot())
                {
                    Release(*Player(First));
                    Step = 30;
                }
                break;
            }
            return false;
        }

        // -----------------------------------------------------------------------------------------------------------
        // Chase loops and carry times
        // -----------------------------------------------------------------------------------------------------------

        bool Walk(ACharacter& Driver, const ACharacter& Authority, const TConstArrayView<FVector> Points)
        {
            const FVector Goal = Points[RoutePoint];
            Waiting = FString::Printf(TEXT("%s reaches route point %d of %d"), *Waiting, RoutePoint + 1, Points.Num());
            if (FVector::DistSquared2D(Authority.GetActorLocation(), Goal) < FMath::Square(60.0) && ++RoutePoint == Points.Num()) { return true; }
            Driver.AddMovementInput((Points[RoutePoint] - Driver.GetActorLocation()).GetSafeNormal2D());
            return false;
        }

        bool PlayRoutes()
        {
            static const TArray<FVector> Home = {FVector(1700, 1790, 0), FVector(-230, 1785, 0), FVector(-230, 1585, 0), FVector(-267, 865, 0), FVector(-1340, 865, 0)};
            static const TArray<FVector> BackDoor = {FVector(2330, 250, 0), FVector(2160, 800, 0), FVector(1850, 800, 0), FVector(760, 890, 0), FVector(500, 1250, 0), FVector(500, 1700, 0),
                FVector(-230, 1785, 0), FVector(-230, 1585, 0), FVector(-267, 865, 0), FVector(-1340, 865, 0)};
            static const TArray<FVector> Garage = {FVector(3950, 2900, 0), FVector(2550, 2850, 0), FVector(2300, 1750, 0), FVector(2000, 1750, 0)};
            static const TArray<FVector> Stairs = {FVector(1700, 3360, Basement), FVector(1980, 3450, Basement), FVector(3260, 3450, 0), FVector(3280, 3050, 0),
                FVector(2500, 2850, 0), FVector(2300, 1750, 0), FVector(2000, 1750, 0)};
            switch (Step)
            {
            case 30:
                Waiting = TEXT("Remote kid, round the basement loop,");
                {
                    AHouseHider* Here = Kid(ClientOf(First), First);
                    AHouseHider* There = Kid(Server, First);
                    // Down the bulkhead, through the kid-sized hole in the wall, up the creaky stairs and out through the garage.
                    static const TArray<FVector> Loop = {FVector(3275, 330, 0), FVector(3275, 1380, Basement), FVector(3275, 1750, Basement), FVector(2300, 2950, Basement),
                        FVector(1850, 2950, Basement), FVector(1700, 3360, Basement), FVector(1980, 3450, Basement), FVector(3260, 3450, 0), FVector(3280, 3050, 0),
                        FVector(2500, 2850, 0), FVector(2300, 1750, 0), FVector(1700, 1790, 0)};
                    if (!bPressed)
                    {
                        PlaceKid(First, FVector(3275, 100, 0));
                        bPressed = true;
                    }
                    if (RoutePoint == 4) { Here->Crouch(); }
                    else { Here->UnCrouch(); }
                    if (Walk(*Here, *There, Loop))
                    {
                        PlaceKid(First, FVector(-1500, -700, 0));
                        ++Step;
                    }
                }
                break;
            case 31:
                Waiting = TEXT("Mom, from the far corner of the yard,");
                if (CarryHome({FVector(5220, -860, 0)}, {FVector(4650, -680, 0), FVector(2800, 200, 0)}, BackDoor, nullptr)) { ++Step; }
                break;
            case 32:
                Waiting = TEXT("Mom, from the far corner of the garage,");
                if (CarryHome({FVector(4220, 3350, 0)}, Garage, Home, nullptr)) { ++Step; }
                break;
            case 33:
                Waiting = TEXT("Mom, from the storage room,");
                if (CarryHome({FVector(3420, 2900, Basement)}, {FVector(3300, 2750, Basement), FVector(3275, 1400, Basement), FVector(3275, 320, 0)}, BackDoor, nullptr)) { ++Step; }
                break;
            case 34:
                Waiting = TEXT("Mom, with a bonked kid from the far end of the laundry room,");
                if (CarryHome({FVector(850, 3380, Basement)}, Stairs, Home, Kid(Server, First))) { ++Step; }
                break;
            case 35:
                Waiting = TEXT("the kid sits in the playpen");
                if (AHouseCage::FindAny(Server)->HasPrisoner()) { return true; }
                break;
            }
            return false;
        }

        /** Walks Mom all the way to the playpen, with a kid in her arms if one is given, and times it against the knockdown. */
        bool CarryHome(const FVector& Start, TArray<FVector> Way, const TArray<FVector>& Rest, AHouseHider* Loot)
        {
            Way.Append(Rest);
            Way.Add(AHouseCage::FindAny(Server)->GetActorTransform().TransformPosition(FVector(265, 0, 0)));
            if (!bPressed)
            {
                Place(*Mom, Start);
                if (Loot)
                {
                    PlaceKid(First, Start + FVector(120, 0, 0));
                    Test->TestTrue(TEXT("Mom bonks the kid in the basement"), Mode->Catch(Loot));
                    Mom->HandleCarryInteraction();
                    Test->TestTrue(TEXT("Mom picks the kid up"), Mom->CarriedKid == Loot);
                }
                SetOffAt = State->GetServerWorldTimeSeconds();
                bPressed = true;
            }
            const FString Who = Waiting;
            if (!Walk(*Mom, *Mom, Way)) { return false; }
            // Lifting and setting down take time as well; with a kid in her arms the lift is already in the clock.
            const double Seconds = State->GetServerWorldTimeSeconds() - SetOffAt + (Loot ? 0.0 : HousePlaypenTiming::Lift) + HousePlaypenTiming::Place;
            UE_LOG(LogTemp, Display, TEXT("%s needs %.1f s to the playpen"), *Who, Seconds);
            Test->TestTrue(FString::Printf(TEXT("%s makes it within the 20 s knockdown (%.1f s)"), *Who, Seconds), Seconds < 17.0);
            Test->TestTrue(FString::Printf(TEXT("%s ends up at the playpen"), *Who), AHouseCage::FindReachable(*Mom) != nullptr);
            if (Loot)
            {
                Test->TestTrue(TEXT("The kid never got away"), Mom->CarriedKid == Loot);
                Mom->HandleCarryInteraction();
            }
            return true;
        }

        int32 First = INDEX_NONE;
        int32 Second = INDEX_NONE;
        int32 BouncesBefore = 0;
        int32 RoutePoint = 0;
        double NextPress = 0.0;
        double SetOffAt = 0.0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseYardTest, "MomsSlipper.ListenServer.YardAndBasement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseYardTest::RunTest(const FString& Parameters)
{
    HousePlayTest::Play(MakeShared<HouseYard::FDriveYard>(this));
    return true;
}

#endif
