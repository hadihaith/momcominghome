#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseSlapstick.h"
#include "HouseSpot.h"
#include "HouseTestWorld.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseSlapstickTest, "MomsSlipper.Slapstick.SugarDecoysAndTumbles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseSlapstickTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient slapstick test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        HouseTestWorld::Destroy(*World);
    };
    AActor* House = World->SpawnActor<AActor>();
    House->SetRootComponent(NewObject<USceneComponent>(House));
    House->GetRootComponent()->RegisterComponent();
    auto Solid = [House](const FVector& Center, const FVector& Half, const FRotator& Turn = FRotator::ZeroRotator)
    {
        UBoxComponent* Box = NewObject<UBoxComponent>(House);
        Box->SetupAttachment(House->GetRootComponent());
        Box->SetRelativeLocationAndRotation(Center, Turn);
        Box->InitBoxExtent(Half);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
    };
    // Wide enough that nobody tumbles off the edge of the world.
    Solid({0, 0, -20}, {6000, 6000, 20});
    // An upper floor 200 up, and a ramp running down from its edge at X 1000 to the floor at X 1550.
    Solid({600, 2000, 190}, {400, 300, 10});
    const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(200.0, 550.0));
    const FRotator Slope(-Pitch, 0, 0);
    Solid(FVector(1275, 2000, 100) - Slope.Quaternion().GetUpVector() * 10.0, FVector(FMath::Sqrt(200.0 * 200.0 + 550.0 * 550.0) * 0.5, 300, 10), Slope);

    // Hollow stairs as steep as the house's, tall enough to stand under, with a wall across them halfway down.
    Solid({600, -2000, 315}, {400, 300, 10});
    const FRotator Steps(-FMath::RadiansToDegrees(FMath::Atan2(325.0, 500.0)), 0, 0);
    Solid(FVector(1250, -2000, 162.5) - Steps.Quaternion().GetUpVector() * 10.0, FVector(FMath::Sqrt(325.0 * 325.0 + 500.0 * 500.0) * 0.5, 300, 10), Steps);
    Solid({1230, -2000, 400}, {10, 300, 400});
    for (const double Side : {-2310.0, -1690.0}) { Solid({950, Side, 400}, {750, 10, 400}); }
    Solid({190, -2000, 400}, {10, 300, 400});

    World->InitializeActorsForPlay(FURL());
    World->SetBegunPlay(true);
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    World->SetGameState(State);
    State->Round.Phase = EHousePhase::Hunt;

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    const FVector KidUp(0, 0, GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    const FVector MomUp(0, 0, GetDefault<AHouseSeeker>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, KidUp, FRotator::ZeroRotator) : nullptr;
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(-1500, -1500, 0) + MomUp, FRotator::ZeroRotator) : nullptr;
    if (!Kid || !Mom)
    {
        AddError(TEXT("Could not spawn the slapstick test actors"));
        return false;
    }
    for (const AHouseCharacter* Character : {static_cast<AHouseCharacter*>(Kid), static_cast<AHouseCharacter*>(Mom)})
    {
        Character->GetCharacterMovement()->bRunPhysicsWithNoController = true;
        Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    auto Advance = [World](const double Seconds)
    {
        constexpr float Delta = 1.f / 40.f;
        for (int32 Index = FMath::RoundToInt32(Seconds / Delta); Index > 0; --Index)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, Delta);
        }
    };
    auto Put = [](AHouseCharacter* Who, const FVector& Where)
    {
        Who->GetCharacterMovement()->StopMovementImmediately();
        Who->SetActorLocation(Where, false, nullptr, ETeleportType::TeleportPhysics);
    };
    auto Speed = [Kid] { return Kid->GetCharacterMovement()->MaxWalkSpeed; };
    Advance(0.3);
    const float Walk = Speed();

    // Sugar Rush, then the crash.
    AHouseSnack* Bar = World->SpawnActor<AHouseSnack>(FVector(90, 0, 70), FRotator::ZeroRotator);
    AHouseSnack* FarBar = World->SpawnActor<AHouseSnack>(FVector(900, 0, 0), FRotator::ZeroRotator);
    Advance(0.05);
    TestTrue(TEXT("E offers it"), Kid->FindNearbyMischief() == Bar && FString(Bar->GetKidPrompt()) == TEXT("Eat"));
    TestFalse(TEXT("The stash is secret: no marker on screen"), Bar->ShowsWaypoint());
    TestFalse(TEXT("The server refuses a snack out of reach"), Kid->UseMischief(FarBar));
    TestTrue(TEXT("The kid eats it, and it is gone"), Kid->UseMischief(Bar) && !IsValid(Bar));
    Advance(0.6);
    TestTrue(TEXT("Sugar Rush is 35% faster"), FMath::IsNearlyEqual(Speed(), Walk * 1.35f, 0.5f));
    TestTrue(TEXT("It giggles and sparkles"), Kid->GetSugarFx()->IsGiggling() && Kid->GetSugarFx()->CountSparkles() > 0);
    Advance(5.3);
    TestTrue(TEXT("It lasts 6 seconds"), Kid->IsSugarRushing() && Speed() > Walk);
    Advance(0.3);
    TestTrue(TEXT("The crash follows at once: 25% slower"), FMath::IsNearlyEqual(Speed(), Walk * 0.75f, 0.5f));
    TestTrue(TEXT("It pants instead of giggling"), Kid->GetSugarFx()->IsPanting() && !Kid->GetSugarFx()->IsGiggling());
    Advance(1.5);
    TestTrue(TEXT("It lasts 2 seconds"), Kid->GetSugarCrashRemaining() > 0.f);
    Advance(0.6);
    TestTrue(TEXT("Then everything is back to normal"), Speed() == Walk && !Kid->GetSugarFx()->IsPanting() && Kid->GetSugarFx()->CountSparkles() == 0);
    FarBar->Destroy();

    // Decoy on the floor.
    AHouseDecoy* Loose = World->SpawnActor<AHouseDecoy>(FVector(80, 0, 0), FRotator::ZeroRotator);
    Advance(0.05);
    TestFalse(TEXT("There is nothing to place without a decoy"), Kid->PlaceDecoyAuthority(nullptr));
    TestTrue(TEXT("The kid grabs it"), Kid->UseMischief(Loose) && Kid->bHasDecoy && !IsValid(Loose));
    TestTrue(TEXT("The kid stands it up ahead"), Kid->PlaceDecoyAuthority(nullptr) && !Kid->bHasDecoy);
    AHouseDecoy* Standing = nullptr;
    for (TActorIterator<AHouseDecoy> It(World); It; ++It) { if (It->IsPlaced()) { Standing = *It; } }
    if (!TestNotNull(TEXT("The standing decoy"), Standing))
    {
        return false;
    }
    TestTrue(TEXT("It stands on the floor, an arm's length away"), FMath::Abs(Standing->GetActorLocation().Z) < 3.0 &&
        FMath::IsNearlyEqual(Standing->GetActorLocation().Size2D(), 75.0, 5.0));
    Advance(0.05);
    TestNull(TEXT("A placed decoy is not offered back"), Kid->FindNearbyMischief());
    const FVector Chest = Standing->GetActorLocation() + FVector(0, 0, 45);
    FHitResult Hit;
    const FCollisionResponseParams Everything(ECR_Block);
    FCollisionQueryParams NoKid;
    NoKid.AddIgnoredActor(Kid);
    TestTrue(TEXT("The slipper's sweep meets it"), World->SweepSingleByChannel(Hit, Chest + FVector(300, 0, 0), Chest, FQuat::Identity, ECC_WorldDynamic,
        FCollisionShape::MakeSphere(16.f), NoKid, Everything) && Hit.GetActor() == Standing);
    TestFalse(TEXT("Players walk straight through it"), World->LineTraceTestByChannel(Chest + FVector(300, 0, 0), Chest, ECC_Pawn, NoKid));
    TestTrue(TEXT("It bursts and bamboozles Mom"), Standing->Pop(Mom) && Standing->IsBursting() && Mom->BamboozledUntil > World->GetTimeSeconds());
    TestFalse(TEXT("Only once"), Standing->Pop(Mom));
    Advance(HouseSlapstickTuning::BurstSeconds + 0.5);
    TestFalse(TEXT("The feathers are tidied away"), IsValid(Standing));

    // Decoy in a hiding spot.
    AHouseSpot* Spot = World->SpawnActor<AHouseSpot>(FVector(0, 200, 65), FRotator(0, 90, 0));
    Spot->SpotName = TEXT("Test closet");
    Advance(0.05);
    for (const bool bSlipper : {false, true})
    {
        Put(Kid, KidUp);
        Kid->SetHasDecoy(true);
        TestTrue(TEXT("The spot is free"), Spot->CanEnter(*Kid));
        TestTrue(TEXT("The decoy goes in the spot"), Kid->PlaceDecoyAuthority(Spot) && Spot->GetDecoy() && Spot->GetDecoy()->IsPlaced());
        AHouseDecoy* Tucked = Spot->GetDecoy();
        if (!Tucked)
        {
            return false;
        }
        Kid->SetHasDecoy(true);
        TestFalse(TEXT("The spot is taken: no kid"), Spot->CanEnter(*Kid));
        TestFalse(TEXT("And no second decoy"), Kid->PlaceDecoyAuthority(Spot));
        Kid->SetHasDecoy(false);
        const int32 Events = Spot->GetRepState().EventId;
        Advance(HouseSlapstickTuning::RustleMaxSeconds + 0.5);
        TestTrue(TEXT("It rustles like a restless kid"), Spot->GetRepState().EventId > Events);
        Mom->BamboozledUntil = 0.0;
        if (bSlipper)
        {
            TestFalse(TEXT("A slipper on the spot is still a miss"), Spot->HandleSlipperImpact(Spot->GetActorLocation(), Mom));
        }
        else
        {
            Put(Mom, FVector(0, 60, 0) + MomUp);
            TestTrue(TEXT("Mom checks the spot"), Spot->BeginManualCheck(*Mom));
            TestFalse(TEXT("The surprise waits for the door"), Tucked->IsPopped());
            Advance(HouseHidingTiming::MomCheckWindup + 0.1);
        }
        TestTrue(TEXT("Feathers everywhere"), Tucked->IsPopped() && Tucked->IsBursting() && !Spot->GetDecoy() && Mom->BamboozledUntil > World->GetTimeSeconds());
        Put(Mom, FVector(-1500, -1500, 0) + MomUp);
        Advance(HouseHidingTiming::EmptyCheckFlashDuration + 1.5);
        TestTrue(TEXT("The spot works again afterwards"), Spot->CanEnter(*Kid));
    }

    // Tumbles. A kid can roll a long way, so nothing may be left standing for Mom to look around.
    Spot->Destroy();
    const struct { const TCHAR* Name; FVector Feet; FVector Way; double MinFall; } Bonks[] = {
        {TEXT("Flat floor"), FVector(-900, 0, 0), FVector(1, 0, 0), -25.0},
        {TEXT("Top of the stairs, hit towards them"), FVector(900, 2000, 200), FVector(1, 0, 0), 60.0},
        {TEXT("Top of the stairs, hit sideways"), FVector(900, 2000, 200), FVector(0, 1, 0), 60.0},
        {TEXT("On the stairs"), FVector(1200, 2000, 130), FVector(0, 1, 0), 40.0},
        {TEXT("Hollow stairs with a wall across"), FVector(930, -2000, 325), FVector(1, 0, 0), -25.0},
    };
    for (const auto& Bonk : Bonks)
    {
        const FString Name = Bonk.Name;
        Put(Mom, FVector(-1500, -1500, 0) + MomUp);
        Put(Kid, Bonk.Feet + KidUp);
        Advance(0.2);
        Kid->GiveSpeedBoost(EHouseBoost::SugarRush);
        const FVector Push = Bonk.Way * 390.0 + FVector(0, 0, 210);
        TestTrue(Name + TEXT(": knocked down"), Kid->KnockDown(&Push) && Kid->IsTumbling());
        TestFalse(Name + TEXT(": a slipper cures a sugar rush"), Kid->IsSugarRushing() || Kid->GetSugarCrashRemaining() > 0.f);
        const FVector Start = Kid->GetActorLocation();
        double Farthest = 0.0;
        for (int32 Step = 0; Step < 11; ++Step)
        {
            Advance(0.1);
            Farthest = FMath::Max(Farthest, FVector::Distance(Start, Kid->GetActorLocation()));
        }
        TestTrue(Name + TEXT(": still going at 1.1 s"), Kid->IsTumbling());
        TestTrue(FString::Printf(TEXT("%s: it really travels (%.0f cm)"), *Name, Farthest), Farthest > 90.0);
        Advance(2.6);
        const FVector Rest = Kid->GetActorLocation();
        AddInfo(FString::Printf(TEXT("%s: %s to %s"), *Name, *Bonk.Feet.ToCompactString(), *Rest.ToCompactString()));
        TestTrue(Name + TEXT(": settled"), Kid->bRagdoll && !Kid->IsTumbling() && Kid->Detention == EHouseDetention::Downed);
        TestTrue(FString::Printf(TEXT("%s: fell %.0f cm"), *Name, Bonk.Feet.Z - Rest.Z), Bonk.Feet.Z - Rest.Z >= Bonk.MinFall);
        Advance(1.0);
        const double Off = FVector::Distance(Kid->GetMesh()->GetSocketLocation(TEXT("pelvis")), Rest);
        TestFalse(Name + TEXT(": never ends up under the stairs"), World->LineTraceTestByChannel(Rest, Rest + FVector(0, 0, 1000), ECC_WorldStatic, NoKid));
        TestTrue(FString::Printf(TEXT("%s: stays put (%.0f cm off)"), *Name, Off), Kid->GetActorLocation().Equals(Rest, 1.0) && Off < 75.0);
        TestTrue(Name + TEXT(": lies on the floor"), World->LineTraceSingleByChannel(Hit, Rest, Rest - FVector(0, 0, 30), ECC_WorldStatic, NoKid));
        // Mom walks up to the kid, standing on whatever floor is there.
        const FVector Beside = Rest + FVector(0, -95, 60);
        TestTrue(Name + TEXT(": there is floor beside them"), World->LineTraceSingleByChannel(Hit, Beside, Beside - FVector(0, 0, 200), ECC_WorldStatic, NoKid));
        Put(Mom, Hit.ImpactPoint + MomUp);
        TestTrue(FString::Printf(TEXT("%s: Mom is in reach (%.0f cm)"), *Name, FVector::Distance(Mom->GetActorLocation(), Rest + FVector(0, 0, 15))), Mom->FindDownedKid() == Kid);
        TestTrue(Name + TEXT(": Mom picks them up"), Kid->PickUp(*Mom) && Kid->Detention == EHouseDetention::Carried);
        Kid->RecoverFromBonk();
        TestTrue(Name + TEXT(": and they get away"), Kid->Detention == EHouseDetention::Free && !Kid->bRagdoll);
        Advance(0.5);
    }

    World->SpawnActor<AHouseSnack>();
    World->SpawnActor<AHouseDecoy>();
    HouseMischief::ClearRound(*World);
    Advance(0.1);
    TestTrue(TEXT("Clearing the round removes snacks and decoys"), !TActorIterator<AHouseSnack>(World) && !TActorIterator<AHouseDecoy>(World));
    return true;
}

#endif
