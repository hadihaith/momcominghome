#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseChaosEvents.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseTestWorld.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseChaosTest, "MomsSlipper.Chaos.EventsAndOverdrive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseChaosTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient chaos test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        HouseTestWorld::Destroy(*World);
    };
    AActor* Foundation = World->SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Foundation);
    Foundation->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({4000, 4000, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();
    auto Mark = [World](const FName Tag, const FVector& Where) { World->SpawnActor<ATargetPoint>(Where, FRotator::ZeroRotator)->Tags.Add(Tag); };
    for (int32 Index = 0; Index < 8; ++Index) { Mark(UHouseChaosEventComponent::LegoPointTag, FVector(-2800 + Index * 800, 3000, 0)); }
    Mark(UHouseChaosEventComponent::LandingPointTag, FVector(3000, -3000, 0));
    Mark(UHouseChaosEventComponent::CandyPointTag, FVector(0, 0, 0));
    Mark(UHouseChaosEventComponent::PhonePointTag, FVector(0, -600, 0));

    World->InitializeActorsForPlay(FURL());
    World->SetBegunPlay(true);
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    World->SetGameState(State);
    UHouseChaosEventComponent* Chaos = State->GetChaos();
    Chaos->SetEventsEnabled(true);

    APointLight* Lamp = World->SpawnActor<APointLight>(FVector(0, 0, 250), FRotator::ZeroRotator);
    ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
    ASkyLight* Sky = World->SpawnActor<ASkyLight>();
    const FLinearColor Evening(0.6f, 0.4f, 0.42f);
    UExponentialHeightFogComponent* Haze = World->SpawnActor<AExponentialHeightFog>()->GetComponent();
    Haze->SetFogInscatteringColor(Evening);
    ULightComponentBase* const Lights[] = {Lamp->GetLightComponent(), Sun->GetLightComponent(), Sky->GetLightComponent()};
    for (ULightComponentBase* Light : Lights) { Light->SetMobility(EComponentMobility::Movable); }
    Lamp->GetLightComponent()->SetIntensity(1234.5f);
    Sun->GetLightComponent()->SetIntensity(3.8f);
    Sky->GetLightComponent()->SetIntensity(1.05f);

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    const FVector KidUp(0, 0, GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    const FVector MomUp(0, 0, GetDefault<AHouseSeeker>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    const FVector KidHome(-1500, -1500, 0), MomHome(1500, -1500, 0);
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, KidHome + KidUp, FRotator::ZeroRotator) : nullptr;
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, MomHome + MomUp, FRotator::ZeroRotator) : nullptr;
    if (!Kid || !Mom)
    {
        AddError(TEXT("Could not spawn the chaos test actors"));
        return false;
    }
    if (!Mom->Slipper)
    {
        Mom->Slipper = World->SpawnActor<AHouseSlipper>(MomHome + FVector(0, 300, 100), FRotator::ZeroRotator);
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
    auto Now = [State] { return State->GetServerWorldTimeSeconds(); };
    auto StartHunt = [&](const double Seconds)
    {
        State->Round.Phase = EHousePhase::Hunt;
        State->Round.PhaseEndServerTime = Now() + Seconds;
        State->Round.HidersRemaining = 1;
        Chaos->BeginHunt();
    };
    auto EndHunt = [&](const EHousePhase Phase)
    {
        State->Round.Phase = Phase;
        State->Round.PhaseEndServerTime = 0.0;
        Chaos->EndHunt();
    };
    auto SkipTo = [&](const double SecondsLeft) { State->Round.PhaseEndServerTime = Now() + SecondsLeft; };
    auto Speed = [](const AHouseCharacter* Who) { return Who->GetCharacterMovement()->MaxWalkSpeed; };
    APostProcessVolume* Grade = World->SpawnActor<APostProcessVolume>();
    Grade->bUnbound = true;
    // Bounced light has to keep up with the lamps: at its everyday pace a room stays lit for seven seconds of an outage.
    auto IsHurrying = [Grade]
    {
        const FPostProcessSettings& Look = Grade->Settings;
        return Look.bOverride_LumenSceneLightingUpdateSpeed && Look.LumenSceneLightingUpdateSpeed > 1.f &&
            Look.bOverride_LumenFinalGatherLightingUpdateSpeed && Look.LumenFinalGatherLightingUpdateSpeed > 1.f;
    };
    auto IsCalm = [&]
    {
        return Lights[0]->Intensity == 1234.5f && Lights[1]->Intensity == 3.8f && Lights[2]->Intensity == 1.05f && Haze->FogInscatteringLuminance.Equals(Evening) &&
            !Mom->IsFlashlightOn() &&
            Kid->GetClothGlow() == 0.f && !Kid->GetVisibleBody()->GetOverlayMaterial() && !Mom->Slipper->IsFiery();
    };
    auto Count = [World](UClass* Class)
    {
        int32 Found = 0;
        for (TActorIterator<AActor> It(World, Class); It; ++It) { Found += It->IsActorBeingDestroyed() ? 0 : 1; }
        return Found;
    };
    Advance(0.3);
    const float KidSpeed = Speed(Kid);
    const float MomSpeed = Speed(Mom);

    // When the event happens.
    float Earliest = 0.f, Latest = 1000.f;
    for (int32 Round = 0; Round < 60; ++Round)
    {
        StartHunt(180.0);
        Earliest = FMath::Max(Earliest, Chaos->GetScheduledSecondsLeft());
        Latest = FMath::Min(Latest, Chaos->GetScheduledSecondsLeft());
    }
    TestTrue(FString::Printf(TEXT("Every event lands between 1:45 and 1:15 left (%.1f to %.1f)"), Earliest, Latest), Earliest <= 105.f && Latest >= 75.f);
    TestTrue(TEXT("The moment is not predictable"), Earliest - Latest > 15.f);
    StartHunt(60.0);
    TestEqual(TEXT("A short custom round skips the event"), Chaos->GetScheduledSecondsLeft(), 0.f);

    // One event a round, all four before a repeat.
    TSet<EHouseChaosEvent> Seen;
    for (int32 Round = 0; Round < 4; ++Round)
    {
        StartHunt(180.0);
        Advance(0.1);
        TestEqual(TEXT("Nothing happens early"), Chaos->GetActiveEvent(), EHouseChaosEvent::None);
        SkipTo(Chaos->GetScheduledSecondsLeft() + 0.1);
        Advance(0.3);
        TestNotEqual(TEXT("The event starts on time by itself"), Chaos->GetActiveEvent(), EHouseChaosEvent::None);
        TestEqual(TEXT("There is one event per round"), Chaos->GetScheduledSecondsLeft(), 0.f);
        Seen.Add(Chaos->GetActiveEvent());
        EndHunt(EHousePhase::Results);
    }
    TestEqual(TEXT("Four rounds show all four events"), Seen.Num(), 4);

    // The house rules can change while there is still a power outage to come.
    const auto PlayRound = [&]
    {
        StartHunt(180.0);
        SkipTo(Chaos->GetScheduledSecondsLeft() + 0.1);
        Advance(0.3);
        const EHouseChaosEvent Event = Chaos->GetActiveEvent();
        EndHunt(EHousePhase::Lobby);
        return Event;
    };
    for (int32 Try = 0; Try < 30 && PlayRound() == EHouseChaosEvent::PowerOutage; ++Try)
    {
        for (int32 Round = 0; Round < 3; ++Round) { PlayRound(); }
    }
    FHouseRulesConfig Dark;
    Dark.bLightsOut = true;
    TestTrue(TEXT("The host turns the lights off"), State->SetHouseRules(Dark));
    int32 Outages = 0;
    for (int32 Round = 0; Round < 7; ++Round) { Outages += PlayRound() == EHouseChaosEvent::PowerOutage ? 1 : 0; }
    TestEqual(TEXT("With the lights off for good there is no power outage"), Outages, 0);
    State->SetHouseRules(FHouseRulesConfig());
    Advance(0.1);
    TestTrue(TEXT("Everything is calm between rounds"), IsCalm());

    // Power outage.
    TestFalse(TEXT("No event outside the Hunt"), Chaos->StartEvent(EHouseChaosEvent::PowerOutage));
    StartHunt(170.0);
    Chaos->StartEvent(EHouseChaosEvent::PowerOutage);
    int32 Changes = 0;
    float Last = 0.f;
    for (int32 Frame = 0; Frame < 24; ++Frame)
    {
        Advance(0.05);
        Changes += FMath::Abs(Chaos->GetAppliedDarkness() - Last) > 0.4f ? 1 : 0;
        Last = Chaos->GetAppliedDarkness();
    }
    TestTrue(FString::Printf(TEXT("The lights flicker before they go (%d times)"), Changes), Changes >= 3);
    TestFalse(TEXT("The flashlight waits for the dark"), Mom->IsFlashlightOn());
    Advance(0.4);
    TestTrue(TEXT("Lamps are out"), Lights[0]->Intensity == 0.f);
    TestTrue(TEXT("Bounced light hurries after them"), IsHurrying());
    TestTrue(TEXT("Moonlight and a little sky are left, so nobody is blind"), Lights[1]->Intensity > 0.f && Lights[1]->Intensity < 0.2f &&
        Lights[2]->Intensity > 0.f && Lights[2]->Intensity < 0.2f);
    TestTrue(TEXT("The haze outside does not glow in the dark"), Haze->FogInscatteringLuminance.GetLuminance() < Evening.GetLuminance() * 0.1f);
    TestTrue(TEXT("Mom clicks her flashlight on"), Mom->IsFlashlightOn());
    TestTrue(TEXT("The kid's clothes glow"), Kid->GetClothGlow() == 1.f && Kid->GetVisibleBody()->GetOverlayMaterial());
    Mom->SetActorRotation(FRotator(0, 120, 0));
    Advance(0.1);
    if (const USpotLightComponent* Beam = Mom->FindComponentByClass<USpotLightComponent>(); TestNotNull(TEXT("Mom has a beam"), Beam))
    {
        TestTrue(TEXT("The beam follows Mom's view"), FVector::DotProduct(Beam->GetForwardVector(), Mom->GetBaseAimRotation().Vector()) > 0.999);
    }
    Advance(15.9);
    TestTrue(TEXT("It is still dark just before 18 seconds"), Chaos->GetAppliedDarkness() == 1.f && Mom->IsFlashlightOn());
    TestFalse(TEXT("The hurry is over long before that"), IsHurrying());
    Advance(1.2);
    TestTrue(TEXT("The lights are on their way back"), Chaos->GetAppliedDarkness() < 1.f && Chaos->GetAppliedDarkness() > 0.f && !Mom->IsFlashlightOn());
    TestTrue(TEXT("Bounced light hurries back with them"), IsHurrying());
    Advance(1.5);
    TestTrue(TEXT("Then everything is exactly as before"), IsCalm());
    Chaos->StartEvent(EHouseChaosEvent::PowerOutage);
    Advance(3.0);
    TestTrue(TEXT("It is dark again"), Lights[0]->Intensity == 0.f);
    EndHunt(EHousePhase::Lobby);
    Advance(0.05);
    TestTrue(TEXT("Leaving for the lobby mid-blackout resets everything at once"), IsCalm());

    // The floor is Lego.
    StartHunt(170.0);
    Chaos->StartEvent(EHouseChaosEvent::FloorIsLego);
    Advance(0.5);
    int32 Patches = Count(AHouseLegoPatch::StaticClass());
    TestTrue(FString::Printf(TEXT("5-6 patches (%d)"), Patches), Patches >= 5 && Patches <= 6);
    bool bLanding = false;
    for (TActorIterator<AHouseLegoPatch> It(World); It; ++It) { bLanding |= FVector::Dist2D(It->GetActorLocation(), FVector(3000, -3000, 0)) < 5.0 && It->IsGlowing(); }
    TestTrue(TEXT("One always covers the stair landing, glowing"), bLanding);
    Advance(17.0);
    TestEqual(TEXT("They stay for the whole event"), Count(AHouseLegoPatch::StaticClass()), Patches);
    Advance(1.0);
    TestEqual(TEXT("Then they are gone"), Count(AHouseLegoPatch::StaticClass()), 0);

    // Candy delivery.
    Chaos->StartEvent(EHouseChaosEvent::CandyDelivery);
    Advance(1.0);
    TestTrue(TEXT("The piñata swings first"), Count(AHousePinata::StaticClass()) == 1 && Count(AHouseSugarCandy::StaticClass()) == 0);
    Advance(1.0);
    TestEqual(TEXT("It drops three candies"), Count(AHouseSugarCandy::StaticClass()), 3);
    AHouseSugarCandy* Candy = *TActorIterator<AHouseSugarCandy>(World);
    TestFalse(TEXT("A candy across the room is out of reach"), Kid->UseMischief(Candy));
    Put(Kid, Candy->GetActorLocation() + KidUp);
    Advance(0.1);
    TestTrue(TEXT("E offers the candy"), Kid->FindNearbyMischief() == Candy);
    TestTrue(TEXT("The kid eats it"), Kid->UseMischief(Candy) && Count(AHouseSugarCandy::StaticClass()) == 2);
    TestTrue(TEXT("Sugar Rush is 35% faster"), FMath::IsNearlyEqual(Speed(Kid), KidSpeed * 1.35f, 0.5f));
    Advance(5.8);
    TestTrue(TEXT("It lasts 6 seconds"), Speed(Kid) > KidSpeed);
    Advance(0.4);
    TestTrue(TEXT("Then comes the crash"), FMath::IsNearlyEqual(Speed(Kid), KidSpeed * 0.75f, 0.5f));
    Advance(2.0);
    TestEqual(TEXT("Then the kid is back to normal"), Speed(Kid), KidSpeed);
    Advance(10.5);
    TestEqual(TEXT("Leftover candy goes after 20 seconds"), Count(AHouseEventPickup::StaticClass()) + Count(AHousePinata::StaticClass()), 0);

    // Phone: a kid gets there first.
    Chaos->StartEvent(EHouseChaosEvent::PhoneCall);
    Advance(0.2);
    AHouseEventPhone* Phone = *TActorIterator<AHouseEventPhone>(World);
    Put(Kid, FVector(90, -600, 0) + KidUp);
    Advance(0.1);
    TestFalse(TEXT("Mom cannot answer from across the house"), Mom->AnswerPhone(Phone));
    TestTrue(TEXT("The kid prank-hangs-up"), Kid->UseMischief(Phone));
    TestTrue(TEXT("It gives a boost and ends the event"), FMath::IsNearlyEqual(Speed(Kid), KidSpeed * HouseChaosTuning::PhonePrankMultiplier, 0.5f) &&
        Chaos->GetActiveEvent() == EHouseChaosEvent::None);
    Put(Mom, FVector(-90, -600, 0) + MomUp);
    Advance(0.1);
    TestTrue(TEXT("Mom is too late"), !Mom->FindRingingPhone() && !Mom->AnswerPhone(Phone) && Mom->SonarRoom.IsEmpty());
    Advance(2.7);
    TestTrue(TEXT("The boost lasts 3 seconds"), Speed(Kid) > KidSpeed);
    Advance(0.4);
    TestTrue(TEXT("Then it is over, and the phone is gone"), Speed(Kid) == KidSpeed && Count(AHouseEventPhone::StaticClass()) == 0);

    // Phone: Mom gets there first.
    Put(Kid, FVector(-1000, 900, 0) + KidUp);
    Chaos->StartEvent(EHouseChaosEvent::PhoneCall);
    Advance(0.2);
    Phone = *TActorIterator<AHouseEventPhone>(World);
    TestTrue(TEXT("Mom is offered the phone"), Mom->FindRingingPhone() == Phone);
    TestTrue(TEXT("Mom answers"), Mom->AnswerPhone(Phone));
    TestEqual(TEXT("She learns the kid's room, not the exact place"), Mom->SonarRoom, FString(TEXT("LIVING ROOM")));
    TestTrue(TEXT("The ping lasts 4 seconds"), FMath::IsNearlyEqual(Mom->SonarUntil - World->GetTimeSeconds(), 4.0, 0.01));
    TestFalse(TEXT("The kid cannot hang up any more"), Kid->UseMischief(Phone));
    Chaos->StartEvent(EHouseChaosEvent::PhoneCall);
    Put(Mom, MomHome + MomUp);
    Advance(15.2);
    TestTrue(TEXT("An ignored phone stops after 15 seconds"), Chaos->GetActiveEvent() == EHouseChaosEvent::None && Count(AHouseEventPhone::StaticClass()) == 0);

    TestEqual(TEXT("Upstairs rooms are told apart from the ones below"), FString(HouseRooms::Find(FVector(-1200, 3000, 800)).Name), FString(TEXT("PLAYROOM")));
    TestEqual(TEXT("And the ones below"), FString(HouseRooms::Find(FVector(-1200, 3000, 100)).Name), FString(TEXT("KIDS' BEDROOM")));
    TestEqual(TEXT("The stairs count as a room"), FString(HouseRooms::Find(FVector(-3060, 1940, 450)).Name), FString(TEXT("STAIRS")));

    // Bedtime Overdrive.
    StartHunt(170.0);
    SkipTo(46.0);
    Chaos->FinishEvent();
    Advance(0.2);
    Chaos->FinishEvent();
    TestFalse(TEXT("No Overdrive before 0:45"), Chaos->IsOverdrive());
    State->Round.HidersRemaining = 0;
    Advance(1.5);
    TestFalse(TEXT("No Overdrive with every kid caught"), Chaos->IsOverdrive());
    State->Round.HidersRemaining = 1;
    Advance(0.15);
    TestTrue(TEXT("Overdrive starts with one kid still free"), Chaos->IsOverdrive());
    TestTrue(TEXT("Free kids run 10% faster"), FMath::IsNearlyEqual(Speed(Kid), KidSpeed * 1.1f, 0.5f));
    TestEqual(TEXT("Mom's own speed is unchanged"), Speed(Mom), MomSpeed);
    TestTrue(TEXT("The slipper glows gold"), Mom->Slipper->IsFiery());
    const double StartedAt = Chaos->GetState().OverdriveTriggerServerTime;
    Mom->NotifySlipperOutcome(EHouseSlipperImpact::KidBonk);
    TestTrue(FString::Printf(TEXT("The slipper recovers 20%% faster (%.2f s)"), Mom->SlipperCooldownDuration),
        FMath::IsNearlyEqual(Mom->SlipperCooldownDuration, HouseSlipperTuning::HitCooldownSeconds * 0.8f, 0.001f));
    State->Round.HidersRemaining = 0;
    Advance(0.2);
    State->Round.HidersRemaining = 1;
    Advance(0.2);
    TestEqual(TEXT("It starts once a round"), Chaos->GetState().OverdriveTriggerServerTime, StartedAt);
    EndHunt(EHousePhase::Results);
    Advance(0.1);
    TestTrue(TEXT("Overdrive leaves nothing behind"), IsCalm() && Speed(Kid) == KidSpeed && !Chaos->IsOverdrive());

    // Host's toggle.
    Chaos->SetEventsEnabled(false);
    StartHunt(180.0);
    TestEqual(TEXT("Events off schedules nothing"), Chaos->GetScheduledSecondsLeft(), 0.f);
    SkipTo(40.0);
    Advance(0.2);
    TestTrue(TEXT("Events off means no Overdrive either"), !Chaos->IsOverdrive() && Speed(Kid) == KidSpeed);
    return true;
}

#endif
