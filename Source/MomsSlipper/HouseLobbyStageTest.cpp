#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseKidColors.h"
#include "HouseLobbyStage.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseLobbyStageTest, "MomsSlipper.Lobby.LivingRoomShow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseLobbyStageTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient stage world"), World))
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
    World->InitializeActorsForPlay(FURL());
    World->SetBegunPlay(true);
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    World->SetGameState(State);
    AActor* Owner = World->SpawnActor<AActor>();
    UClass* KidClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    if (!TestTrue(TEXT("Role blueprints load"), KidClass && MomClass))
    {
        return false;
    }
    const AHouseHider& KidRole = *KidClass->GetDefaultObject<AHouseHider>();
    const AHouseSeeker& MomRole = *MomClass->GetDefaultObject<AHouseSeeker>();

    // The palette.
    for (int32 A = 0; A < HouseKidColors::Count; ++A)
    {
        for (int32 B = A + 1; B < HouseKidColors::Count; ++B)
        {
            const FLinearColor Gap = HouseKidColors::Get(A) - HouseKidColors::Get(B);
            TestTrue(FString::Printf(TEXT("%s and %s can be told apart"), HouseKidColors::GetName(A), HouseKidColors::GetName(B)),
                FMath::Abs(Gap.R) + FMath::Abs(Gap.G) + FMath::Abs(Gap.B) > 0.25f);
        }
    }

    // The title's show.
    constexpr float Step = 1.f / 30.f;
    const auto Advance = [World]
    {
        // The whole test runs inside one engine frame, and nothing ticks twice in a frame.
        ++GFrameCounter;
        World->Tick(LEVELTICK_All, Step);
    };
    AHouseLobbyStage* Stage = AHouseLobbyStage::Open(*World, *Owner, MomRole, KidRole, false);
    if (!TestNotNull(TEXT("The title stage opens"), Stage))
    {
        return false;
    }
    TestEqual(TEXT("Mom and three kids are on"), Stage->CountTroupe(), 4);
    float HighestPeek = 0.f, WidestDoor = 0.f;
    int32 Puffs = 0, CaughtPeeking = 0, CaughtDancing = 0, CaughtAjar = 0, LampSeconds = 0;
    for (double Time = 0.0; Time < HouseStageShow::LoopSeconds * 3.0; Time += Step)
    {
        Advance();
        const double Now = Stage->GetShowTime();
        HighestPeek = FMath::Max(HighestPeek, Stage->GetPeek());
        WidestDoor = FMath::Max(WidestDoor, Stage->GetDoorAngle());
        Puffs = FMath::Max(Puffs, Stage->CountPuffs());
        LampSeconds += Stage->IsPretendingToBeALamp();
        // From a little before her eyes arrive until they leave.
        if (HouseStageShow::Covers(HouseStageShow::SofaLooks, Now, 0.1))
        {
            CaughtPeeking += Stage->GetPeek() > 0.2f;
            CaughtDancing += !Stage->IsPretendingToBeALamp();
        }
        if (HouseStageShow::Covers(HouseStageShow::PlaypenLooks, Now, 0.1))
        {
            CaughtAjar += Stage->GetDoorAngle() > 4.f;
        }
    }
    TestTrue(TEXT("The kid behind the sofa pops right up"), HighestPeek > 0.95f);
    TestEqual(TEXT("He is always down before Mom looks"), CaughtPeeking, 0);
    TestTrue(TEXT("The kid on the table turns into a lamp"), LampSeconds > 0);
    TestEqual(TEXT("Mom never catches him dancing"), CaughtDancing, 0);
    TestTrue(TEXT("The cupboard creaks open"), WidestDoor > 25.f);
    TestEqual(TEXT("It is shut whenever Mom looks that way"), CaughtAjar, 0);
    TestTrue(TEXT("A puff comes out of it"), Puffs > 0);

    // The easter egg.
    TestEqual(TEXT("Nobody is startled yet"), Stage->CountStartled(), 0);
    Stage->Startle();
    Advance();
    TestEqual(TEXT("Poking the title makes every kid jump, and not Mom"), Stage->CountStartled(), 3);
    TestTrue(TEXT("Confetti flies"), Stage->CountConfetti() > 20);
    for (int32 Frame = 0; Frame < 90; ++Frame) { Advance(); }
    TestEqual(TEXT("The kids calm down again"), Stage->CountStartled(), 0);
    TestEqual(TEXT("The confetti is swept up"), Stage->CountConfetti(), 0);
    TestEqual(TEXT("The show goes on with everyone"), Stage->CountTroupe(), 4);
    Stage->Destroy();

    // The connected lobby, with a full house.
    TArray<AHousePlayerState*> Players;
    for (int32 Index = 0; Index < HouseKidColors::Count; ++Index)
    {
        AHousePlayerState* Player = World->SpawnActor<AHousePlayerState>();
        Player->SetPlayerId(100 + Index);
        Player->HouseRole = Index == 0 ? EHouseRole::Seeker : EHouseRole::Hider;
        State->AddPlayerState(Player);
        Player->AssignColor();
        Players.Add(Player);
    }
    TSet<uint8> Worn;
    for (const AHousePlayerState* Player : Players) { Worn.Add(Player->ColorIndex); }
    TestEqual(TEXT("Eight players get eight different colours"), Worn.Num(), HouseKidColors::Count);
    Stage = AHouseLobbyStage::Open(*World, *Owner, MomRole, KidRole, true);
    const auto Run = [&Advance](const float Seconds)
    {
        for (float Time = 0.f; Time < Seconds; Time += Step) { Advance(); }
    };
    Run(0.2f);
    TestEqual(TEXT("Everyone in the house is on stage"), Stage->CountTroupe(), 8);
    TestTrue(TEXT("The Mom player is Mom"), Stage->IsMomOnStage(Players[0]));
    TestEqual(TEXT("A kid wears their own colour"), Stage->GetShownColor(Players[3]), static_cast<int32>(Players[3]->ColorIndex));

    Players[2]->TriggerEmote(EHouseEmote::VictoryDance);
    Players[5]->TriggerEmote(EHouseEmote::Toot);
    Run(0.1f);
    TestEqual(TEXT("Two players act out their emotes"), Stage->CountActing(), 2);
    Run(0.6f);
    TestTrue(TEXT("A toot leaves a cloud"), Stage->CountPuffs() > 0);
    TestFalse(TEXT("Toots have a short cooldown"), Players[5]->TriggerEmote(EHouseEmote::Toot));
    Run(4.5f);
    TestEqual(TEXT("Emotes end by themselves"), Stage->CountActing(), 0);

    // Handing Mom over, and somebody leaving.
    Players[0]->HouseRole = EHouseRole::Hider;
    Players[4]->HouseRole = EHouseRole::Seeker;
    Run(0.1f);
    TestTrue(TEXT("The new Mom takes the slipper"), Stage->IsMomOnStage(Players[4]) && !Stage->IsMomOnStage(Players[0]));
    TestEqual(TEXT("The old Mom is back in pajamas"), Stage->GetShownColor(Players[0]), static_cast<int32>(Players[0]->ColorIndex));
    TestEqual(TEXT("Still one character each"), Stage->CountTroupe(), 8);
    Players[6]->Destroy();
    Run(0.1f);
    TestEqual(TEXT("A player who leaves goes off stage"), Stage->CountTroupe(), 7);

    // A freed colour goes to the next one in.
    const uint8 Freed = Players[6]->ColorIndex;
    AHousePlayerState* Late = World->SpawnActor<AHousePlayerState>();
    Late->SetPlayerId(200);
    State->AddPlayerState(Late);
    Late->AssignColor();
    TestEqual(TEXT("A latecomer takes the free colour"), Late->ColorIndex, Freed);

    // The dye, on a real kid.
    AHouseHider* Kid = World->SpawnActor<AHouseHider>(KidClass, FVector(0, 0, 400), FRotator::ZeroRotator);
    if (TestNotNull(TEXT("A kid spawns"), Kid))
    {
        Kid->SetPlayerState(Players[3]);
        Kid->OnRep_PlayerState();
        USkeletalMeshComponent* Body = Kid->GetVisibleBody();
        UMaterialInstanceDynamic* Dye = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Body->GetMaterialIndex(TEXT("Material_0"))));
        TestTrue(TEXT("The kid wears their colour in the round too"),
            Dye && Dye->K2_GetVectorParameterValue(TEXT("Color")).Equals(HouseKidColors::Get(Players[3]->ColorIndex), 0.01f));
    }

    Stage->Destroy();
    int32 Left = 0;
    for (TActorIterator<AHouseLobbyStage> It(World); It; ++It) { ++Left; }
    TestEqual(TEXT("Nothing of the stage is left"), Left, 0);
    return true;
}
#endif
