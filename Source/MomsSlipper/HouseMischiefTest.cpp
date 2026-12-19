#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseMischief.h"
#include "HouseSeeker.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseMischiefTest, "MomsSlipper.Mischief.TrapsAppliancesAndToys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseMischiefTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient mischief test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::RemovedFromWorld);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    World->SetGameState(State);
    State->Round.Phase = EHousePhase::Hunt;
    AActor* Foundation = World->SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Foundation);
    Foundation->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({3000, 3000, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();

    // Spills spawn their own actors, so the world has to start them itself.
    World->InitializeActorsForPlay(FURL());
    World->SetBegunPlay(true);

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    const FVector KidUp(0, 0, GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    const FVector MomUp(0, 0, GetDefault<AHouseSeeker>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    const FVector KidHome(-1500, -1500, 0), MomHome(1500, 1500, 0);
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, KidUp, FRotator::ZeroRotator) : nullptr;
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, MomHome + MomUp, FRotator::ZeroRotator) : nullptr;
    if (!Kid || !Mom)
    {
        AddError(TEXT("Could not spawn the mischief test actors"));
        return false;
    }
    for (const AHouseCharacter* Character : {static_cast<AHouseCharacter*>(Kid), static_cast<AHouseCharacter*>(Mom)})
    {
        Character->GetCharacterMovement()->bRunPhysicsWithNoController = true;
        Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    auto Advance = [World](const double Seconds)
    {
        constexpr float Delta = 0.05f;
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
    auto FindPatch = [World]() -> AHouseLegoPatch*
    {
        for (TActorIterator<AHouseLegoPatch> It(World); It; ++It)
        {
            if (!It->IsActorBeingDestroyed()) { return *It; }
        }
        return nullptr;
    };
    auto Now = [World] { return HouseMischief::ServerNow(World); };
    Advance(0.3);
    const float MomSpeed = Mom->GetCharacterMovement()->MaxWalkSpeed;

    // Lego bucket: grabbed once, by a kid in reach.
    AHouseLegoBucket* Bucket = World->SpawnActor<AHouseLegoBucket>(FVector(120, 0, 0), FRotator::ZeroRotator);
    AHouseLegoBucket* Spare = World->SpawnActor<AHouseLegoBucket>(FVector(0, 130, 0), FRotator::ZeroRotator);
    AHouseLegoBucket* Far = World->SpawnActor<AHouseLegoBucket>(FVector(-700, 0, 0), FRotator::ZeroRotator);
    Advance(0.1);
    TestTrue(TEXT("E offers the nearest bucket"), Kid->FindNearbyMischief() == Bucket);
    TestFalse(TEXT("The server refuses a bucket out of reach"), Kid->UseMischief(Far));
    TestFalse(TEXT("There is nothing to spill without a bucket"), Kid->DropLegosAuthority());
    TestTrue(TEXT("The kid grabs the bucket"), Kid->UseMischief(Bucket) && Kid->bHasLegos);
    TestFalse(TEXT("The grabbed bucket is gone"), IsValid(Bucket));
    TestFalse(TEXT("A kid carries one bucket at a time"), Kid->UseMischief(Spare));
    TestNull(TEXT("A full-handed kid is not offered another bucket"), Kid->FindNearbyMischief());
    State->Round.Phase = EHousePhase::Results;
    TestFalse(TEXT("Lego cannot be spilled after the round"), Kid->DropLegosAuthority());
    State->Round.Phase = EHousePhase::Hunt;
    TestTrue(TEXT("The kid spills the Lego"), Kid->DropLegosAuthority() && !Kid->bHasLegos);
    AHouseLegoPatch* Patch = FindPatch();
    if (!TestNotNull(TEXT("The spill leaves a patch"), Patch))
    {
        return false;
    }
    TestTrue(TEXT("The patch lies on the floor under the kid"), FMath::Abs(Patch->GetActorLocation().Z) < 3.0 &&
        Patch->GetActorLocation().Size2D() < 60.0);
    TestTrue(FString::Printf(TEXT("The patch is thick with bricks (%d)"), Patch->GetBrickCount()), Patch->GetBrickCount() > 40);
    Advance(1.0);
    TestFalse(TEXT("Kids are immune to Lego"), Patch->HasScattered());

    // Mom treads on it.
    Put(Kid, KidHome + KidUp);
    Put(Mom, FVector(HouseMischiefTuning::LegoRadius + 40.0, 0, 0) + MomUp);
    Advance(0.3);
    TestFalse(TEXT("Lego past its edge does not hurt"), Patch->HasScattered());
    Put(Mom, FVector(HouseMischiefTuning::LegoRadius - 20.0, 0, 0) + MomUp);
    Advance(0.15);
    TestTrue(TEXT("Mom treads on the Lego and it scatters"), Patch->HasScattered() && Mom->IsLegoHopping(Now()));
    TestTrue(TEXT("Mom is 45% slower while she hops"),
        FMath::IsNearlyEqual(Mom->GetCharacterMovement()->MaxWalkSpeed, MomSpeed * 0.55f, 1.f));
    TestTrue(TEXT("Mom fumbles the slipper"), Mom->IsLegoFumbling(Now()) && !Mom->IsSlipperReady(Now()));
    TestNotNull(TEXT("Mom has her hop animation"), Mom->LegoHopAnim.Get());
    TestNotNull(TEXT("Mom has her OWWW"), Mom->LegoOwSound.Get());
    Advance(1.1);
    TestTrue(TEXT("The slipper is back after a second, while she still limps"),
        Mom->IsLegoHopping(Now()) && !Mom->IsLegoFumbling(Now()) && Mom->IsSlipperReady(Now()));
    Advance(1.0);
    TestFalse(TEXT("The hop is over after two seconds"), Mom->IsLegoHopping(Now()));
    TestEqual(TEXT("Mom is back to full speed"), Mom->GetCharacterMovement()->MaxWalkSpeed, MomSpeed);
    TestNull(TEXT("The scattered Lego is gone"), FindPatch());

    // Straight into a second patch: a moment of mercy, then it hurts again.
    Put(Kid, KidUp);
    Put(Mom, MomHome + MomUp);
    Advance(0.1);
    TestTrue(TEXT("The kid grabs a second bucket and spills it"), Kid->UseMischief(Spare) && Kid->DropLegosAuthority());
    Put(Kid, KidHome + KidUp);
    Put(Mom, MomUp);
    Advance(0.8);
    TestTrue(TEXT("Mom cannot be hop-locked"), FindPatch() && !FindPatch()->HasScattered() && Mom->IsLegoImmune(Now()));
    Put(Mom, MomHome + MomUp);
    Advance(HouseMischiefTuning::LegoSeconds - 2.0);
    TestNotNull(TEXT("Lego nobody treads on stays for its 25 seconds"), FindPatch());
    Advance(1.5);
    TestNull(TEXT("Then it is tidied away"), FindPatch());

    // Appliances.
    AHouseAppliance* Radio = World->SpawnActorDeferred<AHouseAppliance>(AHouseAppliance::StaticClass(), FTransform(FVector(0, 0, 100)));
    Radio->Kind = EHouseApplianceKind::Radio;
    Radio->ApplianceName = TEXT("Boombox");
    Radio->FinishSpawning(FTransform(FVector(0, 0, 100)));
    Advance(0.1);
    TestFalse(TEXT("A kid across the house cannot switch it on"), Kid->UseMischief(Radio));
    Put(Kid, FVector(120, 0, 0) + KidUp);
    Put(Mom, FVector(-130, 0, 0) + MomUp);
    Advance(0.1);
    TestNull(TEXT("Mom is not offered a silent appliance"), Mom->FindNoisyAppliance());
    TestTrue(TEXT("E offers the appliance"), Kid->FindNearbyMischief() == Radio);
    TestTrue(TEXT("The kid switches it on"), Kid->UseMischief(Radio) && Radio->IsRunning());
    TestTrue(TEXT("It lights up"), Radio->IsShowingRunning());
    TestFalse(TEXT("It cannot be switched on twice"), Kid->UseMischief(Radio));
    TestTrue(TEXT("Mom is offered the noise"), Mom->FindNoisyAppliance() == Radio);
    Advance(1.0);
    TestTrue(TEXT("Mom switches it off"), Mom->SilenceAppliance(Radio) && !Radio->IsRunning() && !Radio->IsShowingRunning());
    TestFalse(TEXT("It cannot be switched straight back on"), Radio->CanTurnOn());
    Advance(HouseMischiefTuning::ApplianceCooldownSeconds - 1.5);
    TestFalse(TEXT("It is still cooling down just before 20 seconds"), Radio->CanTurnOn());
    Advance(1.0);
    TestTrue(TEXT("It is ready 20 seconds after it was switched on"), Kid->UseMischief(Radio));
    Advance(HouseMischiefTuning::ApplianceRunSeconds - 0.5);
    TestTrue(TEXT("Left alone, it runs for 10 seconds"), Radio->IsRunning());
    Advance(1.0);
    TestFalse(TEXT("Then it stops by itself"), Radio->IsRunning());
    Radio->ResetForNewRound();
    TestTrue(TEXT("A new round clears the cooldown"), Radio->CanTurnOn());

    // Squeaky toys, under anyone's feet.
    AHouseSqueakyToy* Toy = World->SpawnActor<AHouseSqueakyToy>(FVector(600, 600, 0), FRotator::ZeroRotator);
    Advance(0.5);
    TestEqual(TEXT("A toy nobody touches is silent"), static_cast<int32>(Toy->GetSqueakCount()), 0);
    Put(Kid, Toy->GetActorLocation() + KidUp);
    Advance(0.1);
    TestEqual(TEXT("A kid sets it off"), static_cast<int32>(Toy->GetSqueakCount()), 1);
    TestTrue(TEXT("It squashes underfoot"), Toy->GetSquash() > 0.5f);
    Advance(1.5);
    TestEqual(TEXT("Standing on it squeaks once"), static_cast<int32>(Toy->GetSqueakCount()), 1);
    Put(Kid, KidHome + KidUp);
    Advance(0.5);
    Put(Mom, Toy->GetActorLocation() + MomUp);
    Advance(0.1);
    TestEqual(TEXT("Mom sets it off too"), static_cast<int32>(Toy->GetSqueakCount()), 2);

    Radio->TurnOn(*Kid);
    HouseMischief::ClearRound(*World);
    Advance(0.1);
    TestTrue(TEXT("Clearing the round removes the toys and buckets and stops the noise"), !IsValid(Toy) && !IsValid(Far) && !Radio->IsRunning());
    return true;
}

#endif
