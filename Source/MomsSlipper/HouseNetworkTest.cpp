#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseController.h"
#include "HouseCage.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseRoundEndWidget.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseSpotAnimatorComponent.h"
#include "HouseSpringArmComponent.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "TimerManager.h"

namespace
{
    double KidFloorZ()
    {
        return GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0;
    }

    double MomFloorZ()
    {
        return GetDefault<AHouseSeeker>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0;
    }

    void SendKey(APlayerController* Player, const FKey& Key, EInputEvent Event)
    {
        Player->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.f : 1.f));
    }

    DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
        FRestoreHousePIE, EPlayNetMode, NetMode, int32, Players, bool, bOneProcess);

    bool FRestoreHousePIE::Update()
    {
        ULevelEditorPlaySettings* Settings = GetMutableDefault<ULevelEditorPlaySettings>();
        Settings->SetPlayNetMode(NetMode);
        Settings->SetPlayNumberOfClients(Players);
        Settings->SetRunUnderOneProcess(bOneProcess);
        return true;
    }

    class FDriveHouseRound final : public IAutomationLatentCommand
    {
    public:
        explicit FDriveHouseRound(FAutomationTestBase* InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() - Started > 230)
            {
                Test->AddError(FString::Printf(TEXT("Listen-server round timed out during %s"), *StepName()));
                return true;
            }

            UWorld* Server = nullptr;
            TArray<UWorld*> Clients;
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                UWorld* World = Context.World();
                if (Context.WorldType != EWorldType::PIE || !World)
                {
                    continue;
                }
                if (World->GetNetMode() == NM_ListenServer)
                {
                    Server = World;
                }
                else if (World->GetNetMode() == NM_Client)
                {
                    Clients.Add(World);
                }
            }

            if (!Server || Clients.Num() != 2)
            {
                return false;
            }
            AHouseGameMode* Mode = Server->GetAuthGameMode<AHouseGameMode>();
            AHouseGameState* ServerState = Server->GetGameState<AHouseGameState>();
            AHouseController* Host = Cast<AHouseController>(Server->GetFirstPlayerController());
            AHousePlayerState* HostState = Host ? Host->GetPlayerState<AHousePlayerState>() : nullptr;
            APlayerController* Kid = Clients[0]->GetFirstPlayerController();
            const AHousePlayerState* KidState = Kid ? Kid->GetPlayerState<AHousePlayerState>() : nullptr;
            if (!Mode || !ServerState || !Host || !HostState || !KidState || ServerState->PlayerArray.Num() != 3)
            {
                return false;
            }

            auto AllInPhase = [&Clients](EHousePhase Phase)
            {
                for (UWorld* Client : Clients)
                {
                    const AHouseGameState* State = Client->GetGameState<AHouseGameState>();
                    if (!State || State->Round.Phase != Phase)
                    {
                        return false;
                    }
                }
                return true;
            };

            AHouseHider* KidPawn = Cast<AHouseHider>(Kid->GetPawn());
            AHouseHider* ServerKid = FindHider(Server, KidState->GetPlayerId());
            AHouseHider* OtherClientKid = FindHider(Clients[1], KidState->GetPlayerId());
            AHouseSeeker* Mom = Cast<AHouseSeeker>(Host->GetPawn());

            switch (Step)
            {
            case EStep::Lobby:
                Test->TestEqual(TEXT("Host is Mom"), HostState->HouseRole, EHouseRole::Seeker);
                Test->TestEqual(TEXT("Joined player is a kid"), KidState->HouseRole, EHouseRole::Hider);
                Host->LobbyAssignMom(KidState->GetPlayerId());
                Next(EStep::RoleHandoffToClient);
                break;
            case EStep::RoleHandoffToClient:
                if (HostState->HouseRole == EHouseRole::Hider && KidState->HouseRole == EHouseRole::Seeker)
                {
                    Test->TestTrue(TEXT("Lobby callout announced new Mom"),
                        ServerState->Round.Result.Contains(TEXT("is now Mom!")));
                    if (AHouseController* KidController = Cast<AHouseController>(Kid))
                    {
                        KidController->LobbyAssignMom(HostState->GetPlayerId());
                        Next(EStep::RoleHandoffBackToHost);
                    }
                    else
                    {
                        Test->AddError(TEXT("Client controller was not AHouseController"));
                        return true;
                    }
                }
                break;
            case EStep::RoleHandoffBackToHost:
                if (HostState->HouseRole == EHouseRole::Seeker && KidState->HouseRole == EHouseRole::Hider)
                {
                    Mode->GlanceSeconds = 2.f;
                    Mode->ChaosSeconds = 21.f;
                    Mode->HuntSeconds = 140.f;
                    Host->LobbyStartRound();
                    Next(EStep::Glance);
                }
                break;
            case EStep::Glance:
                if (AllInPhase(EHousePhase::Glance))
                {
                    Test->TestNull(TEXT("Kids have no pawn in Glance"), Kid->GetPawn());
                    Test->TestNull(TEXT("Mom uses a camera in Glance"), Host->GetPawn());
                    Next(EStep::Movement);
                }
                break;
            case EStep::Movement:
                if (AllInPhase(EHousePhase::Chaos) && KidPawn && ServerKid && OtherClientKid)
                {
                    Test->TestEqual(TEXT("Two kids spawned"), ServerState->Round.HidersRemaining, 2);
                    Test->TestNull(TEXT("Mom is held out of the room during Chaos"), Host->GetPawn());
                    USkeletalMeshComponent* Visual = OtherClientKid->GetVisibleBody();
                    Test->TestTrue(TEXT("The other client sees the rigged baby and its hidden animation driver"),
                        Visual != OtherClientKid->GetMesh() && Visual->IsVisible() &&
                        Visual->GetSkeletalMeshAsset() && Visual->GetSkeletalMeshAsset()->GetFName() == TEXT("BabyDiapered") &&
                        !OtherClientKid->GetMesh()->IsVisible());
                    // Null RHI never reports a rendered frame. Evaluate the proxy's visible retarget anyway.
                    Visual->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
                    Visual->TickAnimation(0.f, false);
                    Visual->RefreshBoneTransforms();
                    KidArmLength = FVector::Distance(Visual->GetSocketTransform(TEXT("LeftArm"), RTS_Component).GetLocation(),
                        Visual->GetSocketTransform(TEXT("LeftForeArm"), RTS_Component).GetLocation());
                    InitialLocation = ServerKid->GetActorLocation();
                    SendKey(Kid, EKeys::W, IE_Pressed);
                    Next(EStep::StartGroundedRoll);
                }
                break;
            case EStep::StartGroundedRoll:
                if (ServerKid && FVector::DistSquared2D(InitialLocation, ServerKid->GetActorLocation()) > FMath::Square(50.0))
                {
                    SendKey(Kid, EKeys::W, IE_Released);
                    RollStart = ServerKid->GetActorLocation();
                    RollForward = ServerKid->GetActorForwardVector();
                    KidIdleHand = OtherClientKid->GetVisibleBody()->GetSocketLocation(TEXT("LeftHand"));
                    SendKey(Kid, EKeys::C, IE_Pressed);
                    Next(EStep::GroundedRoll);
                }
                break;
            case EStep::GroundedRoll:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    const bool bServerRolling = ServerKid->IsPlayingNetworkedRootMotionMontage();
                    bSawServerRoll |= bServerRolling;
                    bSawOwnerRoll |= KidPawn->IsPlayingNetworkedRootMotionMontage();
                    bSawProxyRoll |= OtherClientKid->IsPlayingNetworkedRootMotionMontage();
                    bStayedGrounded &= ServerKid->GetCharacterMovement()->IsMovingOnGround();
                    const double Distance = FVector::DotProduct(ServerKid->GetActorLocation() - RollStart, RollForward);
                    LongestRollDistance = FMath::Max(LongestRollDistance, Distance);
                    if (FPlatformTime::Seconds() - StepStarted >= 2.2 && !bServerRolling)
                    {
                        SendKey(Kid, EKeys::C, IE_Released);
                        Test->TestTrue(TEXT("Root-motion dodge played on the server, owner, and simulated proxy"),
                            bSawServerRoll && bSawOwnerRoll && bSawProxyRoll);
                        Test->TestTrue(TEXT("The capsule remained grounded throughout a flat-floor dodge"), bStayedGrounded);
                        Test->TestTrue(TEXT("Roll moved the capsule forward and kept its displacement"),
                            Distance > 25.0 && Distance >= LongestRollDistance - 12.0);
                        Test->TestTrue(TEXT("The retargeted baby's hand moved with the replicated roll on the other client"), bKidPoseChanged);
                        Test->TestTrue(TEXT("The animation driver preserved the baby's upper arm length"), bKidArmLengthPreserved);

                        const FVector DropLocation = RollStart + FVector(0, 0, 215);
                        PlaceKid(KidPawn, ServerKid, DropLocation);
                        for (AHouseHider* Hider : { KidPawn, ServerKid })
                        {
                            UCharacterMovementComponent* Movement = Hider->GetCharacterMovement();
                            Movement->SetMovementMode(MOVE_Falling);
                            Movement->Velocity.Z = -800.f;
                        }
                        Next(EStep::BufferLandingRoll);
                    }
                    USkeletalMeshComponent* Visual = OtherClientKid->GetVisibleBody();
                    if (Visual->DoesSocketExist(TEXT("LeftForeArm")))
                    {
                        OtherClientKid->GetMesh()->TickAnimation(0.f, false);
                        OtherClientKid->GetMesh()->RefreshBoneTransforms();
                        Visual->TickAnimation(0.f, false);
                        Visual->RefreshBoneTransforms();
                        const FVector Hand = Visual->GetSocketLocation(TEXT("LeftHand"));
                        bKidPoseChanged |= bSawProxyRoll && FVector::DistSquared(Hand, KidIdleHand) > FMath::Square(8.0);
                        const FVector Arm = Visual->GetSocketTransform(TEXT("LeftArm"), RTS_Component).GetLocation();
                        const FVector Elbow = Visual->GetSocketTransform(TEXT("LeftForeArm"), RTS_Component).GetLocation();
                        bKidArmLengthPreserved &= KidArmLength > 0.0 &&
                            FMath::IsNearlyEqual(FVector::Distance(Arm, Elbow), KidArmLength, .35);
                    }
                }
                break;
            case EStep::BufferLandingRoll:
                if (ServerKid && ServerKid->GetCharacterMovement()->IsFalling() &&
                    ServerKid->GetActorLocation().Z <= RollStart.Z + 115)
                {
                    InvokePawnAction(*ServerKid, TEXT("ServerDodgeRoll"));
                    Next(EStep::LandingRoll);
                }
                break;
            case EStep::LandingRoll:
                if (ServerKid)
                {
                    bSawLandingRoll |= ServerKid->IsPlayingNetworkedRootMotionMontage();
                    bRagdolledDuringLanding |= ServerKid->bRagdoll;
                    if (FPlatformTime::Seconds() - StepStarted >= 1.0)
                    {
                        SendKey(Kid, EKeys::C, IE_Released);
                        Test->TestTrue(TEXT("A dodge pressed just before hard touchdown started a roll"), bSawLandingRoll);
                        Test->TestFalse(TEXT("A buffered landing roll did not also trigger ragdoll"), bRagdolledDuringLanding);
                        SendKey(Kid, EKeys::R, IE_Pressed);
                        Next(EStep::RagdollReplication);
                    }
                }
                break;
            case EStep::RagdollReplication:
                if (KidPawn && ServerKid && OtherClientKid && KidPawn->bRagdoll && ServerKid->bRagdoll && OtherClientKid->bRagdoll)
                {
                    SendKey(Kid, EKeys::R, IE_Released);
                    Test->TestTrue(TEXT("Other client is simulating the ragdoll"), OtherClientKid->GetMesh()->IsSimulatingPhysics(TEXT("pelvis")));
                    Next(EStep::Stand);
                }
                break;
            case EStep::Stand:
                if (FPlatformTime::Seconds() - StepStarted >= .65)
                {
                    SendKey(Kid, EKeys::R, IE_Pressed);
                    Next(EStep::Sabotage);
                }
                break;
            case EStep::Sabotage:
                if (KidPawn && ServerKid && !KidPawn->bRagdoll && !ServerKid->bRagdoll)
                {
                    SendKey(Kid, EKeys::R, IE_Released);
                    AHouseProp* Prop = PlaceNearProp(KidPawn, ServerKid);
                    if (!Test->TestNotNull(TEXT("Both peers can reach the same movable prop"), Prop))
                    {
                        return true;
                    }
                    struct FPropArgs { AHouseProp* Target; } Args{Prop};
                    InvokePawnAction(*ServerKid, TEXT("ServerSabotage"), &Args);
                    if (!Test->TestTrue(TEXT("The thrown prop simulates on the authority"), Prop->Mesh->IsSimulatingPhysics()))
                    {
                        return true;
                    }
                    Next(EStep::StartMantle);
                }
                break;
            case EStep::StartMantle:
                if (KidPawn && ServerKid && KidPawn->bUsedSabotage && ServerKid->bUsedSabotage)
                {
                    SendKey(Kid, EKeys::Q, IE_Released);
                    if (!Test->TestNotNull(TEXT("Playable baby has the mantle montage"), ServerKid->MantleMontage.Get()) ||
                        !Test->TestTrue(TEXT("The living room sofa has an unobstructed mantle approach"),
                        PlaceNearMantle(KidPawn, ServerKid, TEXT("Living sofa | seat collision"), ExpectedMantleFloor)))
                    {
                        return true;
                    }
                    Next(EStep::MantleReady);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 3.0)
                {
                    Test->AddError(TEXT("The sabotage action did not replicate to the owning client."));
                    return true;
                }
                break;
            case EStep::MantleReady:
                if (ServerKid && FPlatformTime::Seconds() - StepStarted >= .15)
                {
                    InvokePawnAction(*ServerKid, TEXT("ServerTryMantle"));
                    if (!Test->TestEqual(TEXT("The mantle entered flying movement"),
                        ServerKid->GetCharacterMovement()->MovementMode.GetValue(), MOVE_Flying))
                    {
                        return true;
                    }
                    Next(EStep::Mantle);
                }
                break;
            case EStep::Mantle:
                if (KidPawn && ServerKid && ServerKid->GetCharacterMovement()->IsMovingOnGround() &&
                    FVector::DistSquared(ServerKid->GetActorLocation(), ExpectedMantleFloor +
                        FVector(0, 0, ServerKid->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) < FMath::Square(48.f))
                {
                    SendKey(Kid, EKeys::SpaceBar, IE_Released);
                    if (!bCompletedSofaMantle)
                    {
                        bCompletedSofaMantle = true;
                        if (!Test->TestTrue(TEXT("The living room coffee table has an unobstructed mantle approach"),
                            PlaceNearMantle(KidPawn, ServerKid, TEXT("Living coffee table | top"), ExpectedMantleFloor)))
                        {
                            return true;
                        }
                        Next(EStep::MantleReady);
                    }
                    else
                    {
                        Next(EStep::LivingRoomHiding);
                    }
                }
                else if (FPlatformTime::Seconds() - StepStarted > 4)
                {
                    Test->AddError(FString::Printf(TEXT("Mantle did not reach the chosen ledge. Server kid position: %s"),
                        ServerKid ? *ServerKid->GetActorLocation().ToString() : TEXT("unavailable")));
                    return true;
                }
                break;
            case EStep::LivingRoomHiding:
                if (KidPawn && ServerKid)
                {
                    static const TCHAR* Spots[] = {TEXT("Storage ottoman"), TEXT("Behind the curtains"), TEXT("Under the couch")};
                    const FString Name(Spots[LivingRoomSpotIndex]);
                    if (!bPressedHide)
                    {
                        if (!Test->TestTrue(FString::Printf(TEXT("Both peers can reach %s"), *Name),
                            PlaceNearHide(KidPawn, ServerKid, Name)))
                        {
                            return true;
                        }
                        SendKey(Kid, EKeys::E, IE_Pressed);
                        bPressedHide = true;
                    }
                    else if (!bPressedHideExit && KidPawn->HideSpot && ServerKid->HideSpot)
                    {
                        Test->TestEqual(TEXT("The chosen hiding spot replicated"), KidPawn->HideSpot->SpotName, Name);
                        if (LivingRoomSpotIndex == UE_ARRAY_COUNT(Spots) - 1)
                        {
                            Next(EStep::Sneeze);
                            break;
                        }
                        SendKey(Kid, EKeys::E, IE_Released);
                        SendKey(Kid, EKeys::E, IE_Pressed);
                        bPressedHideExit = true;
                    }
                    else if (bPressedHideExit && !KidPawn->HideSpot && !ServerKid->HideSpot)
                    {
                        SendKey(Kid, EKeys::E, IE_Released);
                        ++LivingRoomSpotIndex;
                        bPressedHide = false;
                        bPressedHideExit = false;
                        Next(EStep::LivingRoomHiding);
                    }
                    if (FPlatformTime::Seconds() - StepStarted > 4.0)
                    {
                        Test->AddError(FString::Printf(TEXT("Could not enter or exit living room hiding spot %s"), *Name));
                        return true;
                    }
                }
                break;
            case EStep::Sneeze:
                if (KidPawn && ServerKid && ServerKid->HideSpot && KidPawn->HideSpot && KidPawn->SneezeKey &&
                    (FPlatformTime::Seconds() - StepStarted > 1.0 || (OtherClientKid && !OtherClientKid->GetVisibleBody()->IsVisible())))
                {
                    SendKey(Kid, EKeys::E, IE_Released);
                    Test->TestTrue(TEXT("Dust prompt is active in a dusty spot"), KidPawn->HideSpot->bDusty);
                    Test->TestTrue(TEXT("Other players see no body inside the spot"), OtherClientKid && !OtherClientKid->GetVisibleBody()->IsVisible());
                    const FKey Keys[] = { EKeys::F, EKeys::G, EKeys::H };
                    SendKey(Kid, Keys[FMath::Clamp<int32>(KidPawn->SneezeKey, 1, 3) - 1], IE_Pressed);
                    Next(EStep::Hunt);
                }
                break;
            case EStep::Hunt:
                if (AllInPhase(EHousePhase::Hunt) && Mom && Mom->Slipper && ServerKid && !ServerKid->SneezeKey)
                {
                    Test->TestEqual(TEXT("Mom spawns with a speed advantage"), Mom->GetCharacterMovement()->MaxWalkSpeed,
                        ServerKid->GetCharacterMovement()->MaxWalkSpeed * 1.5f);
                    Host->SetControlRotation(FRotator(0, -90, 0));
                    SendKey(Host, EKeys::LeftMouseButton, IE_Pressed);
                    Next(EStep::Miss);
                }
                break;
            case EStep::Miss:
                if (Mom && Mom->Slipper && Mom->StunnedUntil > ServerState->GetServerWorldTimeSeconds())
                {
                    SendKey(Host, EKeys::LeftMouseButton, IE_Released);
                    Test->TestFalse(TEXT("Slipper returned on environment collision"), Mom->Slipper->bInFlight);
                    Next(EStep::Catch);
                }
                break;
            case EStep::Catch:
                if (Mom && Mom->Slipper && Mom->StunnedUntil <= ServerState->GetServerWorldTimeSeconds() && ServerKid && KidPawn)
                {
                    SendKey(Kid, EKeys::E, IE_Pressed);
                    Next(EStep::Hit);
                }
                break;
            case EStep::Hit:
                if (Mom && Mom->Slipper && ServerKid && KidPawn && !ServerKid->HideSpot && !KidPawn->HideSpot)
                {
                    PlaceKid(KidPawn, ServerKid, FVector(900, -750, KidFloorZ()));
                    const FVector Direction = (ServerKid->GetActorLocation() - Mom->Slipper->GetActorLocation()).GetSafeNormal();
                    Mom->Slipper->Throw(Direction);
                    Next(EStep::ReplicatedCatch);
                }
                break;
            case EStep::ReplicatedCatch:
                if (KidPawn && ServerKid && KidPawn->Detention == EHouseDetention::Downed && KidPawn->bRagdoll)
                {
                    const double Remaining = ServerKid->KnockdownEndsAt - ServerState->GetServerWorldTimeSeconds();
                    Test->TestTrue(TEXT("First hit starts the 20-second recovery clock"), Remaining > 18.0 && Remaining <= 20.0);
                    Test->TestFalse(TEXT("A knockdown does not cage the baby"), KidState->bCaught);
                    Test->TestEqual(TEXT("Both babies are still outside"), ServerState->Round.HidersRemaining, 2);
                    Test->TestFalse(TEXT("Slipper returned after the catch"), Mom->Slipper->bInFlight);
                    Test->TestTrue(TEXT("The returned slipper is attached to Mom's visible rig"),
                        Mom->Slipper->GetRootComponent()->GetAttachParent() == Mom->GetVisibleBody() &&
                        Mom->Slipper->GetRootComponent()->GetAttachSocketName() == TEXT("WeaponR"));
                    Next(EStep::Recover);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 3)
                {
                    Test->AddError(TEXT("The slipper did not catch the target in the open kitchen lane."));
                    return true;
                }
                break;
            case EStep::Recover:
                if (KidPawn && ServerKid && KidPawn->Detention == EHouseDetention::Free && !KidPawn->bRagdoll)
                {
                    Test->TestTrue(TEXT("The original pawn gets up when the timer expires"),
                        FPlatformTime::Seconds() - StepStarted > 18.0);
                    Mom->SetActorLocation(FVector(760, -750, 146), false, nullptr, ETeleportType::TeleportPhysics);
                    PlaceKid(KidPawn, ServerKid, FVector(900, -750, KidFloorZ()));
                    Test->TestTrue(TEXT("Baby can be bonked again after recovery"), Mode->Catch(ServerKid));
                    Mom->HandleCarryInteraction();
                    if (!Test->TestTrue(TEXT("Mom picked up the bonked baby"), Mom->CarriedKid == ServerKid))
                    {
                        return true;
                    }
                    const TActorIterator<AHouseCage> FoundCage(Server);
                    if (!FoundCage)
                    {
                        Test->AddError(TEXT("The house lacks a playpen"));
                        return true;
                    }
                    AHouseCage* Cage = *FoundCage;
                    Mom->SetActorLocation(Cage->GetActorTransform().TransformPosition({265, 0, MomFloorZ()}), false, nullptr, ETeleportType::TeleportPhysics);
                    Mom->HandleCarryInteraction();
                    Next(EStep::Caged);
                }
                break;
            case EStep::Caged:
                if (KidPawn && ServerKid && OtherClientKid &&
                    KidPawn->Detention == EHouseDetention::Caged &&
                    OtherClientKid->Detention == EHouseDetention::Caged &&
                    KidState->bCaught)
                {
                    Test->TestEqual(TEXT("Only the deposited baby counts as caged"), ServerState->Round.HidersRemaining, 1);
                    Test->TestFalse(TEXT("A caged baby cannot jump out"), ServerKid->CanJump());
                    const TActorIterator<AHouseCage> FoundCage(Server);
                    AHouseCage* Cage = *FoundCage;
                    Test->TestFalse(TEXT("The captive cannot operate the lock"), Cage->StartPuzzle(*ServerKid));
                    Mom->SetActorLocation(Cage->GetActorTransform().TransformPosition({500, 180, 146}), false, nullptr, ETeleportType::TeleportPhysics);
                    APlayerController* FriendClient = Clients[1]->GetFirstPlayerController();
                    AHouseHider* Friend = Cast<AHouseHider>(FriendClient ? FriendClient->GetPawn() : nullptr);
                    AHouseHider* Rescuer = Friend ? FindHider(Server, Friend->GetPlayerState()->GetPlayerId()) : nullptr;
                    if (!Test->TestNotNull(TEXT("A free baby can reach the gate"), Rescuer))
                    {
                        return true;
                    }
                    PlaceKid(Friend, Rescuer, Cage->GetActorTransform().TransformPosition({295, 65, KidFloorZ()}));
                    SendKey(FriendClient, EKeys::E, IE_Pressed);
                    Next(EStep::RescueWaitCues);
                }
                break;
            case EStep::RescueWaitCues:
                {
                    const AHouseCage* ClientCage = AHouseCage::FindAny(Clients[1]);
                    APlayerController* FriendClient = Clients[1]->GetFirstPlayerController();
                    const AHouseHider* Friend = Cast<AHouseHider>(FriendClient ? FriendClient->GetPawn() : nullptr);
                    if (ClientCage && Friend)
                    {
                        const FHousePlaypenLockData& Data = ClientCage->GetLockData();
                        if (Data.State == EPlaypenLockState::ShowingCues && Data.ActiveRescuer == Friend)
                        {
                            bSawClientShowingCues = true;
                        }
                        if (Data.State == EPlaypenLockState::AwaitingInput && Data.ActiveRescuer == Friend && Data.Sequence.Num() == 3)
                        {
                            SendKey(FriendClient, EKeys::E, IE_Released);
                            Test->TestTrue(TEXT("Remote client observed ShowingCues phase before AwaitingInput"), bSawClientShowingCues);
                            WrongSequenceGeneration = Data.SequenceGenerationId;
                            const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three };
                            const uint8 WrongNote = Data.Sequence[0] % 3 + 1;
                            SendKey(FriendClient, Keys[WrongNote - 1], IE_Pressed);
                            SendKey(FriendClient, Keys[WrongNote - 1], IE_Released);
                            Next(EStep::RescueWaitPenalty);
                        }
                    }
                    if (FPlatformTime::Seconds() - StepStarted > 10.0)
                    {
                        Test->AddError(TEXT("Remote client did not start and replicate Lullaby Lock cues via E key."));
                        return true;
                    }
                }
                break;
            case EStep::RescueWaitPenalty:
                {
                    const AHouseCage* ClientCage = AHouseCage::FindAny(Clients[1]);
                    if (ClientCage && ClientCage->GetLockData().State == EPlaypenLockState::CooldownPenalty &&
                        ClientCage->GetLockData().LastPressResult == 2)
                    {
                        Test->TestTrue(TEXT("Remote wrong note triggered CooldownPenalty on client"), true);
                        Next(EStep::RescueWaitRetry);
                    }
                    else if (FPlatformTime::Seconds() - StepStarted > 6.0)
                    {
                        Test->AddError(TEXT("Remote wrong note did not replicate CooldownPenalty."));
                        return true;
                    }
                }
                break;
            case EStep::RescueWaitRetry:
                {
                    const AHouseCage* ClientCage = AHouseCage::FindAny(Clients[1]);
                    APlayerController* FriendClient = Clients[1]->GetFirstPlayerController();
                    const AHouseHider* Friend = Cast<AHouseHider>(FriendClient ? FriendClient->GetPawn() : nullptr);
                    if (ClientCage && Friend)
                    {
                        const FHousePlaypenLockData& Data = ClientCage->GetLockData();
                        if (Data.SequenceGenerationId > WrongSequenceGeneration &&
                            Data.State == EPlaypenLockState::AwaitingInput &&
                            Data.ActiveRescuer == Friend && Data.Sequence.Num() == 3)
                        {
                            const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three };
                            for (uint8 Note : Data.Sequence)
                            {
                                SendKey(FriendClient, Keys[FMath::Clamp<int32>(Note, 1, 3) - 1], IE_Pressed);
                                SendKey(FriendClient, Keys[FMath::Clamp<int32>(Note, 1, 3) - 1], IE_Released);
                            }
                            Next(EStep::RescueVerify);
                        }
                    }
                    if (FPlatformTime::Seconds() - StepStarted > 10.0)
                    {
                        Test->AddError(TEXT("Lullaby Lock did not recover from cooldown into fresh AwaitingInput on remote client."));
                        return true;
                    }
                }
                break;
            case EStep::RescueVerify:
                if (ServerKid && KidPawn && ServerKid->Detention == EHouseDetention::Free && KidPawn->Detention == EHouseDetention::Free)
                {
                    const AHouseCage* ServerCage = AHouseCage::FindAny(Server);
                    Test->TestFalse(TEXT("Caught status cleared after remote client rescue"), KidState->bCaught);
                    Test->TestEqual(TEXT("Rescue restores the uncaged count"), ServerState->Round.HidersRemaining, 2);
                    Test->TestTrue(TEXT("Freed baby was placed outside the playpen rails"),
                        ServerCage && ServerCage->GetActorTransform().InverseTransformPosition(ServerKid->GetActorLocation()).X > 155.0);
                    Test->TestTrue(TEXT("Freed baby movement and capsule collision restored on owning client"),
                        KidPawn->GetCharacterMovement()->MovementMode != MOVE_None &&
                        KidPawn->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics);
                    if (!Mom)
                    {
                        Test->AddError(TEXT("Mom was not possessed at the start of the room traversal"));
                        return true;
                    }
                    PlaceKid(KidPawn, ServerKid, FVector(-920, -910, KidFloorZ()));
                    const FVector FriendParking(-1510, -1110, KidFloorZ());
                    if (APlayerController* FriendController = Clients[1]->GetFirstPlayerController())
                    {
                        if (AHouseHider* FriendPawn = Cast<AHouseHider>(FriendController->GetPawn()))
                        {
                            if (AHouseHider* ServerFriend = FindHider(Server, FriendPawn->GetPlayerState()->GetPlayerId()))
                            {
                                PlaceKid(FriendPawn, ServerFriend, FriendParking);
                            }
                        }
                    }
                    Mom->GetCharacterMovement()->StopMovementImmediately();
                    Mom->SetActorLocation(FVector(520, -520, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
                    Next(EStep::MomLivingRoomRoute);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 6.0)
                {
                    Test->AddError(TEXT("Correct remote 1/2/3 sequence did not free the captive across server and client."));
                    return true;
                }
                break;
            case EStep::MomLivingRoomRoute:
                if (Mom && KidPawn && ServerKid && DriveRoute(*Mom, *Mom, LivingRoomRoute))
                {
                    Mom->GetCharacterMovement()->StopMovementImmediately();
                    Mom->SetActorLocation(FVector(900, -920, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
                    PlaceKid(KidPawn, ServerKid, FVector(520, -520, KidFloorZ()));
                    RoutePoint = 0;
                    Next(EStep::KidLivingRoomRoute);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 15.0)
                {
                    Test->AddError(FString::Printf(TEXT("Mom stopped at living room route point %d"), RoutePoint));
                    return true;
                }
                break;
            case EStep::KidLivingRoomRoute:
                if (KidPawn && ServerKid && DriveRoute(*KidPawn, *ServerKid, LivingRoomRoute))
                {
                    int32 UpstairsSpots = 0;
                    TSet<FString> SpotNames;
                    bool bUniqueSpotNames = true;
                    for (TActorIterator<AHouseSpot> Spot(Server); Spot; ++Spot)
                    {
                        bool bAlreadyNamed = false;
                        SpotNames.Add(Spot->SpotName, &bAlreadyNamed);
                        bUniqueSpotNames &= !bAlreadyNamed;
                        UpstairsSpots += Spot->GetActorLocation().Z > SecondFloorZ ? 1 : 0;
                    }
                    Test->TestEqual(TEXT("Second floor registers seven upstairs hiding spots"), UpstairsSpots, 7);
                    Test->TestTrue(TEXT("Every hiding spot in L_House has a unique name"), bUniqueSpotNames);
                    // Park the kid in the master suite, clear of Mom's carry route.
                    PlaceKid(KidPawn, ServerKid, FVector(1760, 3250, SecondFloorZ + KidFloorZ()));
                    Mom->GetCharacterMovement()->StopMovementImmediately();
                    Mom->SetActorLocation(FVector(1300, 3000, SecondFloorZ + MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
                    RoutePoint = 0;
                    RouteStartedAt = ServerState->GetServerWorldTimeSeconds();
                    Next(EStep::MomUpstairsCarryRoute);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 21.0)
                {
                    Test->AddError(FString::Printf(TEXT("The remote kid stopped at living room route point %d"), RoutePoint));
                    return true;
                }
                break;
            case EStep::MomUpstairsCarryRoute:
                if (Mom && KidPawn && ServerKid && DriveRoute(*Mom, *Mom, MomCarryRoute, true))
                {
                    const double Seconds = ServerState->GetServerWorldTimeSeconds() - RouteStartedAt;
                    UE_LOG(LogTemp, Display, TEXT("Mom walked the master suite to the playpen in %.1f s"), Seconds);
                    Test->TestTrue(TEXT("Mom reaches the playpen from the master suite well within the 20 s knockdown"), Seconds < 16.0);
                    Test->TestTrue(TEXT("Mom came down the stairs to the living room floor"), Mom->GetActorLocation().Z < 300.0);
                    Mom->GetCharacterMovement()->StopMovementImmediately();
                    Mom->SetActorLocation(FVector(900, -920, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
                    PlaceKid(KidPawn, ServerKid, FVector(-1700, 1780, KidFloorZ()));
                    RoutePoint = 0;
                    HighestRouteZ = 0.0;
                    Next(EStep::KidUpstairsLoopRoute);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 25.0)
                {
                    Test->AddError(FString::Printf(TEXT("Mom stopped at upstairs carry route point %d"), RoutePoint));
                    return true;
                }
                break;
            case EStep::KidUpstairsLoopRoute:
                HighestRouteZ = ServerKid ? FMath::Max(HighestRouteZ, ServerKid->GetActorLocation().Z) : HighestRouteZ;
                if (KidPawn && ServerKid && DriveRoute(*KidPawn, *ServerKid, KidUpstairsLoop))
                {
                    Test->TestTrue(TEXT("The remote kid climbed both flights onto the second floor"),
                        HighestRouteZ > SecondFloorZ + KidFloorZ() - 10.0);
                    Next(EStep::Results);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 50.0)
                {
                    Test->AddError(FString::Printf(TEXT("The remote kid stopped at upstairs loop point %d"), RoutePoint));
                    return true;
                }
                break;
            case EStep::Results:
                if (AllInPhase(EHousePhase::Results))
                {
                    Test->TestTrue(TEXT("Hunt timeout is a kid win"),
                        ServerState->Round.Result.Contains(TEXT("KIDS WIN")));
                    Test->TestFalse(TEXT("bMomWon is false on Hunt timeout"), ServerState->Round.bMomWon);
                    Test->TestEqual(TEXT("ClimaxBanner matches timeout"), ServerState->Round.ClimaxBanner, FString(TEXT("TIME'S UP!")));
                    Test->TestTrue(TEXT("Server generated 2-3 House Awards"),
                        ServerState->Round.Awards.Num() >= 2 && ServerState->Round.Awards.Num() <= 3);
                    Test->TestEqual(TEXT("RosterSummary captured all 3 players"), ServerState->Round.RosterSummary.Num(), 3);
                    Test->TestTrue(TEXT("RoundDurationSeconds recorded positive match time"), ServerState->Round.RoundDurationSeconds > 0);
                    const AHouseGameState* Client0State = Clients[0]->GetGameState<AHouseGameState>();
                    Test->TestTrue(TEXT("Remote client received replicated House Awards"),
                        Client0State && Client0State->Round.Awards.Num() == ServerState->Round.Awards.Num());
                    Test->TestEqual(TEXT("Kids scored the timeout win"), ServerState->Round.KidsWins, 1);
                    Test->TestEqual(TEXT("Round number advanced"), ServerState->Round.RoundNumber, 1);
                    Next(EStep::Reset);
                }
                break;
            case EStep::Reset:
                if (AllInPhase(EHousePhase::Lobby))
                {
                    Test->TestFalse(TEXT("Caught status was cleared for the next round"), KidState->bCaught);
                    Test->TestEqual(TEXT("Score persists into the lobby"), ServerState->Round.KidsWins, 1);
                    Test->TestEqual(TEXT("Server time dilation restored cleanly to 1.0"),
                        UGameplayStatics::GetGlobalTimeDilation(Server), 1.0f);
                    Test->TestEqual(TEXT("Client time dilation is 1.0 in Lobby"),
                        UGameplayStatics::GetGlobalTimeDilation(Clients[0]), 1.0f);
                    return true;
                }
                break;
            }
            return false;
        }

    private:
        FVector KidIdleHand = FVector::ZeroVector;
        double KidArmLength = 0.0;
        bool bKidPoseChanged = false;
        bool bKidArmLengthPreserved = true;

        enum class EStep : uint8
        {
            Lobby, RoleHandoffToClient, RoleHandoffBackToHost, Glance, Movement, StartGroundedRoll, GroundedRoll, BufferLandingRoll, LandingRoll,
            RagdollReplication, Stand, Sabotage, StartMantle, MantleReady, Mantle, LivingRoomHiding,
            Sneeze, Hunt, Miss, Catch, Hit, ReplicatedCatch, Recover, Caged, RescueWaitCues, RescueWaitPenalty,
            RescueWaitRetry, RescueVerify, MomLivingRoomRoute, KidLivingRoomRoute, MomUpstairsCarryRoute, KidUpstairsLoopRoute,
            Results, Reset
        };

        FString StepName() const
        {
            const TCHAR* Names[] = { TEXT("Lobby"), TEXT("role handoff to client"), TEXT("role handoff back to host"), TEXT("Glance"), TEXT("Movement"), TEXT("movement before roll"),
                TEXT("grounded roll"), TEXT("airborne dodge input"), TEXT("landing roll"),
                TEXT("ragdoll replication"), TEXT("standing"), TEXT("sabotage"), TEXT("mantle approach"), TEXT("starting mantle"), TEXT("mantle"), TEXT("living room hiding"), TEXT("sneeze"),
                TEXT("Hunt"), TEXT("projectile miss"), TEXT("wait to recover from stun"), TEXT("exit hiding/throw"),
                TEXT("knockdown replication"), TEXT("20-second recovery"), TEXT("cage deposit"), TEXT("lullaby wait cues"), TEXT("lullaby wrong penalty"), TEXT("lullaby retry cues"), TEXT("lullaby rescue verify"),
                TEXT("Mom living room loop and doors"), TEXT("remote kid living room loop and doors"),
                TEXT("Mom upstairs carry route"), TEXT("remote kid second-floor loop"), TEXT("Hunt timeout"), TEXT("reset") };
            return Names[static_cast<int32>(Step)];
        }

        void Next(EStep NewStep)
        {
            UE_LOG(LogTemp, Display, TEXT("House network test passed %s"), *StepName());
            Step = NewStep;
            StepStarted = FPlatformTime::Seconds();
        }

        static AHouseHider* FindHider(UWorld* World, int32 PlayerId)
        {
            for (TActorIterator<AHouseHider> It(World); It; ++It)
            {
                const APlayerState* State = It->GetPlayerState();
                if (State && State->GetPlayerId() == PlayerId)
                {
                    return *It;
                }
            }
            return nullptr;
        }

        static void PlaceKid(AHouseHider* Client, AHouseHider* Server, const FVector& Location)
        {
            for (AHouseHider* Hider : { Client, Server })
            {
                Hider->GetCharacterMovement()->StopMovementImmediately();
                Hider->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
            }
        }

        static constexpr double SecondFloorZ = 700.0;
        static inline const FVector LivingRoomRoute[] = {
            {-267, -520, 0}, {-267, -170, 0}, {-1340, -170, 0}, {-1340, 865, 0},
            {-267, 865, 0}, {-267, -170, 0}, {-267, 865, 0}, {-230, 1585, 0}
        };
        // Master suite -> gallery -> both flights -> ground hallway -> living room -> playpen (Scripts/build_second_floor.py).
        static inline const FVector MomCarryRoute[] = {
            {1300, 2250, 0}, {1300, 1700, 0}, {-1800, 1700, 0}, {-2190, 1705, 0}, {-3060, 1705, 0}, {-3060, 2175, 0},
            {-2190, 2175, 0}, {-2190, 1790, 0}, {-1700, 1785, 0}, {-230, 1785, 0}, {-230, 1585, 0}, {-267, 865, 0},
            {-1340, 865, 0}
        };
        // Ground hallway -> stairs -> gallery -> playroom -> bathroom -> master -> gallery: the upstairs chase loop.
        static inline const FVector KidUpstairsLoop[] = {
            {-2190, 1790, 0}, {-2190, 2175, 0}, {-2990, 2175, 0}, {-3060, 1705, 0}, {-2190, 1705, 0}, {-1800, 1705, 0},
            {-1250, 1750, 0}, {-1250, 2250, 0}, {-1150, 3610, 0}, {-300, 3610, 0}, {900, 3610, 0}, {1300, 3000, 0},
            {1300, 2250, 0}, {1300, 1700, 0}, {-1800, 1700, 0}
        };

        // bSteerThrough keeps momentum at each waypoint, the way a player rounds a corner, for timed routes.
        bool DriveRoute(ACharacter& Driver, const ACharacter& Authority, const TConstArrayView<FVector> Route,
            const bool bSteerThrough = false)
        {
            if (FVector::DistSquared2D(Authority.GetActorLocation(), Route[RoutePoint]) < FMath::Square(42.0))
            {
                ++RoutePoint;
                if (RoutePoint == Route.Num())
                {
                    return true;
                }
                if (!bSteerThrough)
                {
                    Driver.GetCharacterMovement()->StopMovementImmediately();
                }
            }
            Driver.AddMovementInput((Route[RoutePoint] - Driver.GetActorLocation()).GetSafeNormal2D());
            return false;
        }

        static void InvokePawnAction(AHouseHider& Pawn, const FName Name, void* Args = nullptr)
        {
            // Keep the action on the chosen physics frame in one-process PIE.
            if (UFunction* Function = Pawn.FindFunction(Name))
            {
                Pawn.ProcessEvent(Function, Args);
            }
        }

        static AHouseProp* PlaceNearProp(AHouseHider* Client, AHouseHider* Server)
        {
            UWorld* World = Server->GetWorld();
            const UCapsuleComponent* Capsule = Server->GetCapsuleComponent();
            const FCollisionShape Shape = FCollisionShape::MakeCapsule(
                Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
            const FVector Sides[] = {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector};
            for (TActorIterator<AHouseProp> Actor(World); Actor; ++Actor)
            {
                for (const FVector& Side : Sides)
                {
                    const FVector Approach = Actor->GetActorLocation() + Side * 135.f;
                    FHitResult Floor;
                    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTestSabotage), false, Server);
                    Query.AddIgnoredActor(*Actor);
                    if (!World->LineTraceSingleByChannel(Floor, Approach + FVector(0, 0, 120), Approach - FVector(0, 0, 140),
                        ECC_Visibility, Query) || Floor.ImpactNormal.Z < .8)
                    {
                        continue;
                    }
                    const FVector Location = Floor.ImpactPoint + FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight() + 3);
                    if (World->OverlapBlockingTestByProfile(Location, FQuat::Identity, FName(TEXT("Pawn")), Shape, Query))
                    {
                        continue;
                    }
                    PlaceKid(Client, Server, Location);
                    const AHouseProp* ClientProp = Client->FindNearbyProp();
                    if (ClientProp && ClientProp->PropName == Actor->PropName && Server->FindNearbyProp() == *Actor)
                    {
                        return *Actor;
                    }
                }
            }
            return nullptr;
        }

        static bool PlaceNearHide(AHouseHider* Client, AHouseHider* Server, const FString& SpotName)
        {
            for (TActorIterator<AHouseSpot> It(Server->GetWorld()); It; ++It)
            {
                if (It->SpotName == SpotName)
                {
                    const FVector Exit = It->GetExitLocation();
                    PlaceKid(Client, Server, FVector(Exit.X, Exit.Y, KidFloorZ()));
                    const AHouseSpot* ClientSpot = Client->FindNearbySpot();
                    return ClientSpot && ClientSpot->SpotName == SpotName && Server->FindNearbySpot() == *It;
                }
            }
            return false;
        }

        static bool PlaceNearMantle(AHouseHider* Client, AHouseHider* Server, const FString& Label, FVector& ExpectedFloor)
        {
            UWorld* World = Server->GetWorld();
            const FVector Up = FVector::UpVector;
            const UCapsuleComponent* Capsule = Server->GetCapsuleComponent();
            const float Height = Capsule->GetScaledCapsuleHalfHeight();
            const float Radius = Capsule->GetScaledCapsuleRadius();
            const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, Height);
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTestMantle), false, Server);
            const FVector Sides[] = {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector};
            for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
            {
                if (Actor->GetActorLabel() != Label || !Actor->ActorHasTag(TEXT("MantleSurface"))) { continue; }
                FVector Origin, Extent;
                Actor->GetActorBounds(true, Origin, Extent);
                for (const FVector& Side : Sides)
                {
                    const FVector Facing = -Side;
                    const FVector Approach = Origin + Side * (FVector::DotProduct(Side.GetAbs(), Extent) + 67.f);
                    FHitResult Ground, Wall, Top;
                    if (!World->LineTraceSingleByChannel(Ground, Approach + Up * 100, Approach - Up * 300, ECC_Visibility, Query) ||
                        Ground.ImpactNormal.Z < .8)
                    {
                        continue;
                    }
                    const FVector Feet = Ground.ImpactPoint + Up * 2.5;
                    if (World->OverlapBlockingTestByProfile(Feet + Up * Height, FQuat::Identity, TEXT("Pawn"), Shape, Query) ||
                        !World->LineTraceSingleByChannel(Wall, Feet + Up * 35, Feet + Up * 35 + Facing * 135, ECC_Visibility, Query) ||
                        Wall.GetActor() != *Actor || FMath::Abs(Wall.ImpactNormal.Z) > .28)
                    {
                        continue;
                    }
                    const FVector Edge = Wall.ImpactPoint + Facing * (Radius + 24);
                    if (!World->LineTraceSingleByChannel(Top, FVector(Edge.X, Edge.Y, Feet.Z + 170),
                        FVector(Edge.X, Edge.Y, Feet.Z + 38), ECC_Visibility, Query) ||
                        Top.GetComponent() != Wall.GetComponent() || Top.ImpactNormal.Z < .8)
                    {
                        continue;
                    }
                    const FVector Floor = Top.ImpactPoint + Up * 3;
                    if (World->OverlapBlockingTestByProfile(Floor + Up * Height, FQuat::Identity, TEXT("Pawn"), Shape, Query))
                    {
                        continue;
                    }
                    PlaceKid(Client, Server, Feet + Up * Height);
                    const FRotator Rotation = Facing.Rotation();
                    for (AHouseHider* Hider : {Client, Server})
                    {
                        Hider->SetActorRotation(Rotation);
                        Hider->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                        if (AController* Controller = Hider->GetController()) { Controller->SetControlRotation(Rotation); }
                    }
                    ExpectedFloor = Floor;
                    return true;
                }
            }
            return false;
        }

        FAutomationTestBase* Test;
        EStep Step = EStep::Lobby;
        double Started = FPlatformTime::Seconds();
        double StepStarted = Started;
        int32 WrongSequenceGeneration = 0;
        bool bSawClientShowingCues = false;
        FVector InitialLocation = FVector::ZeroVector;
        FVector RollStart = FVector::ZeroVector;
        FVector RollForward = FVector::ForwardVector;
        FVector ExpectedMantleFloor = FVector::ZeroVector;
        int32 LivingRoomSpotIndex = 0;
        int32 RoutePoint = 0;
        double RouteStartedAt = 0.0;
        double HighestRouteZ = 0.0;
        bool bCompletedSofaMantle = false;
        bool bPressedHide = false;
        bool bPressedHideExit = false;
        double LongestRollDistance = 0.0;
        bool bSawServerRoll = false;
        bool bSawOwnerRoll = false;
        bool bSawProxyRoll = false;
        bool bStayedGrounded = true;
        bool bSawLandingRoll = false;
        bool bRagdolledDuringLanding = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseListenServerTest, "MomsSlipper.ListenServer.Round",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseListenServerTest::RunTest(const FString& Parameters)
{
    ULevelEditorPlaySettings* Settings = GetMutableDefault<ULevelEditorPlaySettings>();
    EPlayNetMode PriorMode;
    bool bPriorOneProcess;
    int32 PriorPlayers;
    Settings->GetPlayNetMode(PriorMode);
    Settings->GetRunUnderOneProcess(bPriorOneProcess);
    Settings->GetPlayNumberOfClients(PriorPlayers);
    Settings->SetPlayNetMode(PIE_ListenServer);
    Settings->SetPlayNumberOfClients(3);
    Settings->SetRunUnderOneProcess(true);

    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/House/L_House")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FDriveHouseRound(this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    ADD_LATENT_AUTOMATION_COMMAND(FRestoreHousePIE(PriorMode, PriorPlayers, bPriorOneProcess));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHousePlaypenTest, "MomsSlipper.Playpen.Authority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHousePlaypenTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient test world"), World))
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
    Floor->InitBoxExtent({2000, 1600, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();
    AHouseCage* Cage = World->SpawnActor<AHouseCage>();
    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(850, 0, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseHider* Helper = World->SpawnActor<AHouseHider>(FVector(285, 65, KidFloorZ()), FRotator::ZeroRotator);
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(730, 0, MomFloorZ()), FRotator::ZeroRotator) : nullptr;
    if (!Cage || !Kid || !Helper || !Mom)
    {
        AddError(TEXT("Could not spawn the playpen test actors"));
        return false;
    }
    World->SetBegunPlay(true);
    Kid->DispatchBeginPlay();
    Helper->DispatchBeginPlay();
    Mom->DispatchBeginPlay();
    Cage->DispatchBeginPlay();

    const UAnimSequence* Carry = LoadObject<UAnimSequence>(nullptr,
        TEXT("/Game/House/Animation/A_MomCarryUpperBody.A_MomCarryUpperBody"));
    TestTrue(TEXT("Mom's carry loop is a valid local-space additive pose"),
        Carry && Carry->IsValidAdditive() && Carry->GetAdditiveAnimType() == AAT_LocalSpaceBase);
    const UAnimSequence* Lift = LoadObject<UAnimSequence>(nullptr,
        TEXT("/Game/FreeSampleAnimationSet/Animations/LiftSet/Mannequin/InPlace/Lightweight/02/R/A_Lift_Light_PickUp_0cm_02_R.A_Lift_Light_PickUp_0cm_02_R"));
    TestTrue(TEXT("Mom can lift without moving her collision capsule"), Lift && !Lift->HasRootMotion());

    auto Advance = [World, Cage](int32 Steps, float Delta = .1f)
    {
        for (int32 Step = 0; Step < Steps; ++Step)
        {
            World->Tick(LEVELTICK_All, Delta);
            if (IsValid(Cage))
            {
                Cage->Tick(Delta);
            }
        }
    };
    USkeletalMeshComponent* BabyBody = Kid->GetVisibleBody();
    const USkeletalMesh* BabyAsset = BabyBody->GetSkeletalMeshAsset();
    if (!TestTrue(TEXT("Playable baby uses the imported skinned model and hides the mannequin"),
        Kid->HasRetargetedBody() && BabyAsset && BabyAsset->GetFName() == TEXT("BabyDiapered") &&
            BabyBody->DoesSocketExist(TEXT("Hips")) && BabyBody->DoesSocketExist(TEXT("Spine01")) && !Kid->GetMesh()->IsVisible()))
    {
        return false;
    }
    TestTrue(TEXT("Baby uses both diaper materials"), BabyBody->GetMaterialIndex(TEXT("Diaper_Cotton")) != INDEX_NONE &&
        BabyBody->GetMaterialIndex(TEXT("Diaper_Waistband")) != INDEX_NONE);
    UCharacterMovementComponent* KidMovement = Kid->GetCharacterMovement();
    KidMovement->SetMovementMode(MOVE_Walking);
    TestTrue(TEXT("Scaled kid stands at 103.68cm half-height"),
        FMath::IsNearlyEqual(Kid->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 103.68f, 0.1f));
    Kid->Crouch();
    TestTrue(TEXT("Crouch input requests the native networked crouch"), KidMovement->bWantsToCrouch);
    KidMovement->Crouch();
    TestTrue(TEXT("Crouch shrinks the capsule and limits walking speed"), Kid->bIsCrouched &&
        FMath::IsNearlyEqual(Kid->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 54.f) &&
        FMath::IsNearlyEqual(KidMovement->GetMaxSpeed(), 190.f));
    Kid->UnCrouch();
    KidMovement->UnCrouch();
    TestFalse(TEXT("Releasing crouch restores the standing capsule"), Kid->bIsCrouched);
    if (!TestTrue(TEXT("A hit enters knockdown"), Kid->KnockDown()))
    {
        return false;
    }
    TestTrue(TEXT("The clock starts at 20 seconds"),
        FMath::IsNearlyEqual(Kid->KnockdownEndsAt - State->GetServerWorldTimeSeconds(), 20.0, 0.001));
    TestFalse(TEXT("A repeat hit cannot extend the recovery clock"), Kid->KnockDown());
    Advance(191);
    TestEqual(TEXT("Still down before the deadline"), Kid->Detention, EHouseDetention::Downed);
    Advance(16);
    Kid->RecoverFromBonk();
    TestEqual(TEXT("Recovery returns the same pawn to Free"), Kid->Detention, EHouseDetention::Free);

    Kid->SetActorLocation({850, 0, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
    if (!TestTrue(TEXT("Recovered baby can be knocked down again"), Kid->KnockDown()))
    {
        return false;
    }
    Mom->HandleCarryInteraction();
    if (!TestTrue(TEXT("Mom picks up the downed baby"), Mom->CarriedKid == Kid && Kid->Detention == EHouseDetention::Carried))
    {
        return false;
    }
    auto KidBlocksCameraOrSight = [Kid]()
    {
        TArray<UPrimitiveComponent*> Parts;
        Kid->GetComponents<UPrimitiveComponent>(Parts);
        for (const UPrimitiveComponent* Part : Parts)
        {
            if (Part->GetCollisionResponseToChannel(ECC_Camera) != ECR_Ignore ||
                Part->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Ignore)
            {
                return true;
            }
        }
        return false;
    };
    TestFalse(TEXT("A carried baby ignores Mom's camera probe and visibility traces"), KidBlocksCameraOrSight());
    TestFalse(TEXT("A carried baby's movement component stops ticking under the attachment"),
        Kid->GetCharacterMovement()->IsComponentTickEnabled());
    UHouseSpringArmComponent* MomBoom = Mom->FindComponentByClass<UHouseSpringArmComponent>();
    TestNotNull(TEXT("Mom uses the house camera boom"), MomBoom);
    float MinArmFraction = 1.f;
    float MaxArmFraction = 0.f;
    bool bNeverAutoCried = true;
    bool bNoTearsWithoutCry = true;

    USkeletalMeshComponent* MomBody = Mom->GetVisibleBody();
    TestTrue(TEXT("Carry is checked against the imported Mom hands"), Mom->HasRetargetedBody() &&
        MomBody->DoesSocketExist(TEXT("LeftHand")) && MomBody->DoesSocketExist(TEXT("RightHand")));
    const FName BabySpine(TEXT("Spine01"));
    const FName BabyHips(TEXT("Hips"));
    auto EvaluateMesh = [](USkeletalMeshComponent* Body, float Delta)
    {
        Body->TickAnimation(Delta, false);
        Body->RefreshBoneTransforms();
    };
    auto EvaluateCarry = [&](float Delta)
    {
        static_cast<AActor*>(Mom)->Tick(Delta);
        EvaluateMesh(Mom->GetMesh(), Delta);
        EvaluateMesh(MomBody, Delta);
        EvaluateMesh(Kid->GetMesh(), Delta);
        EvaluateMesh(BabyBody, Delta);
        static_cast<AActor*>(Kid)->Tick(Delta);
    };
    double MaxLiftGap = 0.0;
    double MaxCarryGap = 0.0;
    float MomHoldPosition = -1.f;
    float BabyHoldPosition = -1.f;
    bool bHoldStayedFixed = true;
    for (int32 Frame = 1; Frame <= 540; ++Frame)
    {
        constexpr float Delta = 1.f / 60.f;
        Advance(1, Delta);
        if (Frame >= 42 && Frame <= 72)
        {
            Mom->AddActorWorldOffset({-2, 1, 0}, false);
            Mom->AddActorWorldRotation({0, 2, 0});
            Mom->GetCharacterMovement()->Velocity = {-120, 60, 0};
        }
        else
        {
            Mom->GetCharacterMovement()->StopMovementImmediately();
        }
        EvaluateCarry(Delta);
        if (MomBoom && Frame >= 24)
        {
            // Orbit the camera around Mom's front, where the boom passes straight through the held baby.
            const float Orbit = Frame * Delta;
            MomBoom->bUsePawnControlRotation = false;
            MomBoom->SetWorldRotation(FRotator(-12.f + 10.f * FMath::Sin(Orbit * 1.7f),
                Mom->GetActorRotation().Yaw + 180.f + 80.f * FMath::Sin(Orbit * 0.9f), 0.f));
            MomBoom->TickComponent(Delta, LEVELTICK_All, nullptr);
            MinArmFraction = FMath::Min(MinArmFraction, MomBoom->GetCurrentArmFraction());
            MaxArmFraction = FMath::Max(MaxArmFraction, MomBoom->GetCurrentArmFraction());
        }
        bNeverAutoCried &= !Kid->IsCrying();
        for (const UStaticMeshComponent* Tear : Kid->TearDrops)
        {
            bNoTearsWithoutCry &= !(Tear && Tear->IsVisible());
        }
        const FVector Hands = (MomBody->GetSocketLocation(TEXT("LeftHand")) + MomBody->GetSocketLocation(TEXT("RightHand"))) * .5;
        const FVector Torso = (BabyBody->GetSocketLocation(BabySpine) + BabyBody->GetSocketLocation(BabyHips)) * .5;
        const FVector Support = Hands + Mom->GetActorForwardVector() * HousePlaypenTiming::CarryForward + FVector(0, 0, HousePlaypenTiming::CarryUp);
        if (Frame >= 24 && Frame < 42)
        {
            MaxLiftGap = FMath::Max(MaxLiftGap, FVector::Distance(Torso, Support));
        }
        else if (Frame >= 42)
        {
            MaxCarryGap = FMath::Max(MaxCarryGap, FVector::Distance(Torso, Support));
        }
        if (Frame >= 60)
        {
            const UAnimInstance* MomAnim = Mom->GetMesh()->GetAnimInstance();
            const UAnimInstance* BabyAnim = Kid->GetMesh()->GetAnimInstance();
            const UAnimMontage* MomHold = MomAnim->GetCurrentActiveMontage();
            const UAnimMontage* BabyHold = BabyAnim->GetCurrentActiveMontage();
            if (Frame == 60)
            {
                MomHoldPosition = MomAnim->Montage_GetPosition(MomHold);
                BabyHoldPosition = BabyAnim->Montage_GetPosition(BabyHold);
            }
            bHoldStayedFixed &= MomHold && BabyHold &&
                FMath::IsNearlyEqual(MomAnim->Montage_GetPosition(MomHold), MomHoldPosition) &&
                FMath::IsNearlyEqual(BabyAnim->Montage_GetPosition(BabyHold), BabyHoldPosition);
        }
    }
    AddInfo(FString::Printf(TEXT("Maximum torso-to-cradle drift at 60 Hz: lift %.2f cm, walking/turning %.2f cm"),
        MaxLiftGap, MaxCarryGap));
    TestTrue(TEXT("The torso follows the palms after pickup contact"), MaxLiftGap < 2.0);
    TestTrue(TEXT("The torso follows the palms as Mom walks and turns"), MaxCarryGap < 2.0);
    TestTrue(TEXT("Both carry poses hold continuously for eight seconds without looping"), bHoldStayedFixed);
    AddInfo(FString::Printf(TEXT("Mom's camera arm fraction while carrying: min %.3f, max %.3f"), MinArmFraction, MaxArmFraction));
    TestTrue(TEXT("Mom's camera arm stays fully extended in open space while carrying (no close-far pumping)"),
        MomBoom && MinArmFraction > 0.99f);
    if (MomBoom)
    {
        MomBoom->bUsePawnControlRotation = true;
    }
    TestTrue(TEXT("A carried baby never cries on its own"), bNeverAutoCried);
    TestTrue(TEXT("No tears without a cry"), bNoTearsWithoutCry);

    // Click-to-cry: a burst of sound and tears per press, with a cooldown, only while carried.
    {
        TestTrue(TEXT("A carried baby can cry"), Kid->CanCryNow());
        const uint8 CriesBefore = Kid->CryBurstSequence;
        TestTrue(TEXT("The server starts a cry burst"), Kid->TriggerCryAuthority());
        TestEqual(TEXT("The cry burst replicates as a new sequence"), static_cast<int32>(Kid->CryBurstSequence), CriesBefore + 1);
        EvaluateCarry(1.f / 60.f);
        TestTrue(TEXT("The carried baby cries after the click"), Kid->IsCrying());
        bool bAnyTear = false;
        for (const UStaticMeshComponent* Tear : Kid->TearDrops)
        {
            bAnyTear |= Tear && Tear->IsVisible();
        }
        TestTrue(TEXT("A burst of tears springs from the baby's face"), bAnyTear);
        TestFalse(TEXT("The server rejects a cry during the cooldown"), Kid->TriggerCryAuthority());
        TestTrue(TEXT("Cry cooldown is 1.5 s"),
            FMath::IsNearlyEqual(Kid->GetCryCooldownRemaining(), HouseCryTuning::BurstCooldownSeconds, 0.05f));
        for (int32 Frame = 0; Frame < FMath::CeilToInt(HouseCryTuning::BurstSeconds * 60.f) + 2; ++Frame)
        {
            Advance(1, 1.f / 60.f);
            EvaluateCarry(1.f / 60.f);
        }
        TestFalse(TEXT("The cry burst ends on its own"), Kid->IsCrying());
        TestFalse(TEXT("The cooldown outlasts the burst"), Kid->CanCryNow());
        for (int32 Frame = 0; Frame < FMath::CeilToInt((HouseCryTuning::BurstCooldownSeconds - HouseCryTuning::BurstSeconds) * 60.f) + 2; ++Frame)
        {
            Advance(1, 1.f / 60.f);
            EvaluateCarry(1.f / 60.f);
        }
        TestTrue(TEXT("The baby can cry again after the cooldown"), Kid->CanCryNow());
        TestTrue(TEXT("A second burst starts after the cooldown"), Kid->TriggerCryAuthority());
        EvaluateCarry(1.f / 60.f);
        TestTrue(TEXT("The second burst plays"), Kid->IsCrying());
    }

    // Fart while carried: Mom gets a face full, is briefly slowed, and keeps hold of the baby.
    const float MomBaseSpeed = GetDefault<AHouseSeeker>(Mom->GetClass())->GetCharacterMovement()->MaxWalkSpeed;
    const uint8 FartsBefore = Kid->FartEvent.Sequence;
    Kid->TriggerFartAuthority();
    TestEqual(TEXT("A carried baby can fart"), static_cast<int32>(Kid->FartEvent.Sequence), FartsBefore + 1);
    TestTrue(TEXT("A carried fart goes off in Mom's face"), Kid->FartEvent.Context == EHouseFartContext::Carried);
    TestTrue(TEXT("Mom is stink-slowed"), Mom->IsStinkSlowed());
    const AHouseGameState* StinkClock = World->GetGameState<AHouseGameState>();
    TestTrue(TEXT("The stink stagger lasts 2 s"), FMath::IsNearlyEqual(
        static_cast<float>(Mom->StinkSlowUntil - StinkClock->GetServerWorldTimeSeconds()), HouseFartTuning::MomSlowSeconds, 0.05f));
    TestTrue(TEXT("Mom fumbles the slipper at the start of a stagger"), Mom->IsStinkFumbling(StinkClock->GetServerWorldTimeSeconds()));
    TestFalse(TEXT("Mom cannot throw while fumbling"), Mom->IsSlipperReady(StinkClock->GetServerWorldTimeSeconds()));
    TestFalse(TEXT("A stagger cancels the slipper charge"), Mom->bIsChargingSlipper);
    TestFalse(TEXT("A second fart cannot re-stagger Mom mid-stagger"), Mom->ReactToStink());
    static_cast<AActor*>(Mom)->Tick(1.f / 60.f);
    TestTrue(TEXT("Stink slows Mom's walk by 30%"),
        FMath::IsNearlyEqual(Mom->GetCharacterMovement()->MaxWalkSpeed, MomBaseSpeed * HouseFartTuning::MomSlowMultiplier, 0.5f));
    TestTrue(TEXT("A fart never makes Mom drop the baby"), Mom->CarriedKid == Kid && Kid->Detention == EHouseDetention::Carried);
    TestTrue(TEXT("Fart cooldown starts on the server"),
        FMath::IsNearlyEqual(Kid->GetFartCooldownRemaining(), HouseFartTuning::CooldownSeconds, 0.05f));
    Kid->TriggerFartAuthority();
    TestEqual(TEXT("The server rejects a fart during cooldown"), static_cast<int32>(Kid->FartEvent.Sequence), FartsBefore + 1);
    Advance(FMath::CeilToInt(HouseFartTuning::ThrowFumbleSeconds / .1f) + 1);
    TestFalse(TEXT("The slipper fumble wears off after 0.8 s"), Mom->IsStinkFumbling(StinkClock->GetServerWorldTimeSeconds()));
    TestTrue(TEXT("Mom is still staggered after the fumble"), Mom->IsStinkSlowed());
    Advance(FMath::CeilToInt((HouseFartTuning::MomSlowSeconds - HouseFartTuning::ThrowFumbleSeconds) / .1f) + 1);
    static_cast<AActor*>(Mom)->Tick(1.f / 60.f);
    TestTrue(TEXT("Mom's speed recovers after the stink wears off"),
        !Mom->IsStinkSlowed() && FMath::IsNearlyEqual(Mom->GetCharacterMovement()->MaxWalkSpeed, MomBaseSpeed));
    TestTrue(TEXT("Mom is briefly immune to stink after recovering"), Mom->IsStinkImmune(StinkClock->GetServerWorldTimeSeconds()));
    TestFalse(TEXT("Stink during the immunity window is ignored"), Mom->ReactToStink());

    Mom->GetCharacterMovement()->StopMovementImmediately();
    Mom->SetActorLocationAndRotation({235, -60, MomFloorZ()}, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
    EvaluateCarry(1.f / 60.f);
    Mom->HandleCarryInteraction();
    if (!TestTrue(TEXT("Using the gate deposits the carried baby"),
        !Mom->CarriedKid && Kid->Detention == EHouseDetention::Caged && Cage->HasPrisoner()))
    {
        return false;
    }
    static_cast<AActor*>(Kid)->Tick(1.f / 60.f);
    TestFalse(TEXT("The baby stops crying once deposited"), Kid->IsCrying());
    TestFalse(TEXT("A deposited baby cannot cry"), Kid->CanCryNow());
    TestFalse(TEXT("The server rejects a cry from a deposited baby"), Kid->TriggerCryAuthority());
    {
        const AHouseHider* KidDefaults = GetDefault<AHouseHider>(Kid->GetClass());
        TestTrue(TEXT("Deposit restores the baby's camera and visibility responses"),
            Kid->GetMesh()->GetCollisionResponseToChannel(ECC_Camera) == KidDefaults->GetMesh()->GetCollisionResponseToChannel(ECC_Camera) &&
            Kid->GetMesh()->GetCollisionResponseToChannel(ECC_Visibility) == KidDefaults->GetMesh()->GetCollisionResponseToChannel(ECC_Visibility) &&
            Kid->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera) == KidDefaults->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera));
        TestTrue(TEXT("Deposit re-enables the baby's movement component"), Kid->GetCharacterMovement()->IsComponentTickEnabled());
        TestFalse(TEXT("A caged baby cannot fart"), Kid->CanFartNow());
    }

    // On-foot fart: the cloud lingers, and Mom walking into it reacts once.
    {
        Mom->StinkSlowUntil = 0.0; // Clear the immunity left by the carried fart.
        const AHouseGameState* Clock = World->GetGameState<AHouseGameState>();
        const FTransform HelperSpotTransform = Helper->GetActorTransform();
        const FTransform MomTransform = Mom->GetActorTransform();
        const FVector HelperSpot = HelperSpotTransform.GetLocation();
        Mom->SetActorLocation(HelperSpot + FVector(-900, 0, MomFloorZ() - KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
        Helper->TriggerFartAuthority();
        TestTrue(TEXT("A free baby farts on foot"), Helper->FartEvent.Context == EHouseFartContext::OnFoot);
        TestFalse(TEXT("Mom far from the cloud does not react"), Mom->IsStinkSlowed());
        Advance(10);
        Mom->SetActorLocation(Helper->StinkCloudOrigin + FVector(-60, 0, 40), false, nullptr, ETeleportType::TeleportPhysics);
        static_cast<AActor*>(Helper)->Tick(1.f / 60.f);
        TestTrue(TEXT("Mom walking into the lingering cloud coughs and slows"), Mom->IsStinkSlowed());
        TestTrue(TEXT("The cloud is spent after one reaction"), Helper->bStinkCloudSpent);
        TestTrue(TEXT("The cloud only lasts its configured time"),
            Helper->StinkCloudUntil - Clock->GetServerWorldTimeSeconds() < HouseFartTuning::StinkCloudSeconds);
        Mom->StinkSlowUntil = 0.0;
        Helper->SetActorTransform(HelperSpotTransform, false, nullptr, ETeleportType::TeleportPhysics);
        Helper->GetCharacterMovement()->StopMovementImmediately();
        Helper->FartReadyAt = 0.0;
        Mom->SetActorTransform(MomTransform, false, nullptr, ETeleportType::TeleportPhysics);
        Mom->GetCharacterMovement()->StopMovementImmediately();
    }
    TArray<UStaticMeshComponent*> Rails;
    Cage->GetComponents(Rails);
    Rails.RemoveAll([](const UStaticMeshComponent* Piece)
    {
        const FString Name = Piece->GetName();
        return !Name.Contains(TEXT("Rail")) && !Name.Contains(TEXT("Spindle")) && !Name.StartsWith(TEXT("TopSlat"));
    });
    TestTrue(TEXT("The clearance check covers the playpen's rendered rails and slats"), Rails.Num() > 30);
    auto CheckSetDown = [&]()
    {
        for (int32 Frame = 0; Frame <= 42; ++Frame)
        {
            constexpr float Delta = 1.f / 60.f;
            if (Frame > 0)
            {
                Advance(1, Delta);
            }
            EvaluateCarry(Delta);
            const FSkeletalMeshLODRenderData& LOD = BabyAsset->GetResourceForRendering()->LODRenderData[0];
            TArray<FMatrix44f> RefToLocals;
            TArray<FVector3f> Positions;
            BabyBody->CacheRefToLocalMatrices(RefToLocals);
            USkinnedMeshComponent::ComputeSkinnedPositions(BabyBody, Positions, RefToLocals, LOD,
                *BabyBody->GetSkinWeightBuffer(0));
            TArray<FBox> RailBounds;
            for (const UStaticMeshComponent* Rail : Rails)
            {
                RailBounds.Add(Rail->CalcBounds(Rail->GetComponentTransform()).GetBox());
            }
            for (const FVector3f& Position : Positions)
            {
                const FVector Point = BabyBody->GetComponentTransform().TransformPosition(FVector(Position));
                for (int32 Rail = 0; Rail < RailBounds.Num(); ++Rail)
                {
                    if (RailBounds[Rail].IsInside(Point))
                    {
                        return FString::Printf(TEXT("frame %d against %s"), Frame, *Rails[Rail]->GetName());
                    }
                }
            }
        }
        return FString();
    };
    const FString Intersection = CheckSetDown();
    TestTrue(FString::Printf(TEXT("Back-side seat clears the playpen pieces at 60 Hz (%s)"), *Intersection), Intersection.IsEmpty());
    TestFalse(TEXT("The captive cannot solve the lock"), Cage->StartPuzzle(*Kid));
    if (!TestTrue(TEXT("The outside baby can start the puzzle"), Cage->StartPuzzle(*Helper)))
    {
        return false;
    }
    TestEqual(TEXT("Single prisoner starts a 3-note sequence"), Cage->GetLockData().Sequence.Num(), 3);
    Cage->ForceSequenceForTest({ 2, 2, 1 });
    {
        const FHouseLockVisual FirstCue = Cage->LockVisual(World->GetTimeSeconds());
        TestTrue(TEXT("Cue 0 illuminates Star"),
            Cage->GetLockData().State == EPlaypenLockState::ShowingCues &&
            Cage->GetLockData().CurrentHighlightIndex == 0 && FirstCue.ActiveNote == 2 && FirstCue.bShowingCue);
    }
    Advance(5);
    {
        const FHouseLockVisual GapVisual = Cage->LockVisual(World->GetTimeSeconds());
        TestTrue(TEXT("Identical consecutive cues separate cleanly with a dark gap"),
            Cage->GetLockData().CurrentHighlightIndex == INDEX_NONE && GapVisual.ActiveNote == 0 && !GapVisual.bShowingCue);
    }
    Advance(2);
    {
        const FHouseLockVisual RepeatCue = Cage->LockVisual(World->GetTimeSeconds());
        TestTrue(TEXT("Cue 1 illuminates the repeated Star cleanly"),
            Cage->GetLockData().CurrentHighlightIndex == 1 && RepeatCue.ActiveNote == 2 && RepeatCue.bShowingCue);
    }
    Advance(13);
    TestEqual(TEXT("Lock advances to AwaitingInput after cue playback"),
        Cage->GetLockData().State, EPlaypenLockState::AwaitingInput);

    Cage->SubmitNote(*Helper, 3);
    TestTrue(TEXT("Wrong note locks into CooldownPenalty, alerts Mom, and preserves prisoner"),
        Cage->HasPrisoner() &&
        Cage->GetLockData().State == EPlaypenLockState::CooldownPenalty &&
        Cage->GetLockData().LastPressResult == 2 &&
        Cage->HasActiveMomAlert(World->GetTimeSeconds()) &&
        Cage->LockVisual(World->GetTimeSeconds()).bWrong);
    const int32 CooldownGenId = Cage->GetLockData().SequenceGenerationId;
    Advance(16);
    TestTrue(TEXT("Lock automatically generates a fresh sequence after jam cooldown"),
        Cage->GetLockData().State == EPlaypenLockState::ShowingCues &&
        Cage->GetLockData().SequenceGenerationId > CooldownGenId);

    Helper->SetActorLocation({ 1200, 0, 51 }, false, nullptr, ETeleportType::TeleportPhysics);
    Advance(1);
    TestTrue(TEXT("Moving outside grace range cancels lock cleanly to Idle"),
        Cage->GetLockData().State == EPlaypenLockState::Idle && Cage->GetLockData().ActiveRescuer == nullptr);

    Helper->SetActorLocation({285, 65, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
    TestTrue(TEXT("Another baby can immediately re-start after cancel"), Cage->StartPuzzle(*Helper));
    Cage->CancelPuzzle(Helper);
    TestTrue(TEXT("Explicit cancel resets lock to Idle"),
        Cage->GetLockData().State == EPlaypenLockState::Idle && Cage->GetLockData().ActiveRescuer == nullptr);

    TestTrue(TEXT("Re-starting after cancel succeeds"), Cage->StartPuzzle(*Helper));
    Cage->ForceSequenceForTest({ 2, 2, 1 });
    Advance(20);
    const uint8 Solution[3] = { 2, 2, 1 };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Solution); ++Index)
    {
        TestTrue(TEXT("Lock accepts note submission"), Cage->SubmitNote(*Helper, Solution[Index]));
        if (Index + 1 < UE_ARRAY_COUNT(Solution))
        {
            const FHouseLockVisual Visual = Cage->LockVisual(World->GetTimeSeconds());
            TestTrue(TEXT("Correct notes advance progress cleanly"),
                Visual.ActiveNote == Solution[Index] && !Visual.bWrong && Visual.Progress == Index + 1);
        }
    }
    TestEqual(TEXT("Correct melody frees the baby"), Kid->Detention, EHouseDetention::Free);
    TestTrue(TEXT("Freed baby emerges on the lock side"), Kid->GetActorLocation().X > 155);
    TestTrue(TEXT("Freed baby receives Jailbreak Grace speed boost and bonk immunity"),
        Kid->HasJailbreakGrace() && Kid->GetCharacterMovement()->MaxWalkSpeed > 520.f && !Kid->KnockDown());
    if (const USceneComponent* Gate = FindObject<USceneComponent>(Cage, TEXT("Gate")))
    {
        Advance(1);
        Cage->Tick(.1f);
        TestTrue(TEXT("The gate is partway up during the opening animation"),
            Gate->GetRelativeLocation().Z > 0 && Gate->GetRelativeLocation().Z < HousePlaypenGeometry::RailTop);
        Advance(3);
        Cage->Tick(.1f);
        TestTrue(TEXT("The gate clears the exit for the rescue hop"), Gate->GetRelativeLocation().Z >= HousePlaypenGeometry::RailTop);
        Advance(24);
        Cage->Tick(.1f);
        TestTrue(TEXT("The gate settles back into its closed position"), Gate->GetRelativeLocation().Z < .1);
    }
    else
    {
        AddError(TEXT("Could not find the animated gate component"));
    }
    static_cast<AActor*>(Kid)->Tick(.1f);
    TestFalse(TEXT("Jailbreak Grace expires cleanly"), Kid->HasJailbreakGrace());
    TestTrue(FString::Printf(TEXT("Base speed is restored after Jailbreak Grace expires (%.2f)"), Kid->GetCharacterMovement()->MaxWalkSpeed),
        FMath::IsNearlyEqual(Kid->GetCharacterMovement()->MaxWalkSpeed, 520.f));

    Kid->SetActorLocation({850, 0, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorLocationAndRotation({730, 0, MomFloorZ()}, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
    if (TestTrue(TEXT("A baby can be lifted again after rescue"), Kid->KnockDown()))
    {
        Mom->HandleCarryInteraction();
        Advance(8);
        Mom->SetActorLocationAndRotation({246, 62, MomFloorZ()}, FRotator(0, -150, 0), false, nullptr, ETeleportType::TeleportPhysics);
        EvaluateCarry(1.f / 60.f);
        if (TestTrue(TEXT("The front seat can receive a baby from an angled approach"), Kid->EnterCage({63, 0, 0}, Cage->GetActorTransform())))
        {
            const FString FrontIntersection = CheckSetDown();
            TestTrue(FString::Printf(TEXT("Front seat clears the playpen pieces at 60 Hz (%s)"), *FrontIntersection), FrontIntersection.IsEmpty());
        }
    }

    if (AHouseHider* Kid2 = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(820, 40, KidFloorZ()), FRotator::ZeroRotator) : nullptr)
    {
        Kid2->DispatchBeginPlay();
        Mom->SetActorLocationAndRotation({730, 0, MomFloorZ()}, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
        if (TestTrue(TEXT("Second baby can be downed and carried"), Kid2->KnockDown()))
        {
            Mom->HandleCarryInteraction();
            Mom->SetActorLocationAndRotation({235, -60, MomFloorZ()}, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
            TestTrue(TEXT("Second baby deposits into playpen"), Cage->Deposit(*Mom));
            TestEqual(TEXT("Playpen reports 2 detained babies"), Cage->GetPrisonerCount(), 2);
            Advance(24);
            TestTrue(TEXT("Helper starts 2-prisoner puzzle"), Cage->StartPuzzle(*Helper));
            TestEqual(TEXT("2+ detained babies scale sequence length to 4 notes"), Cage->GetLockData().Sequence.Num(), 4);
            const TArray<uint8> Seq4 = Cage->GetLockData().Sequence;
            Advance(28);
            for (uint8 Note : Seq4)
            {
                Cage->SubmitNote(*Helper, Note);
            }
            TestTrue(TEXT("Solving unlocks and frees ALL detained babies cleanly outside"),
                Kid->Detention == EHouseDetention::Free && Kid2->Detention == EHouseDetention::Free &&
                Kid->GetActorLocation().X > 155 && Kid2->GetActorLocation().X > 155);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseBugFixRegressionTest, "MomsSlipper.Gameplay.BugFixRegressions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseBugFixRegressionTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient test world"), World))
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
    Floor->InitBoxExtent({2000, 1600, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();

    AActor* MantleBoxActor = World->SpawnActor<AActor>();
    UBoxComponent* MantleBox = NewObject<UBoxComponent>(MantleBoxActor);
    MantleBoxActor->SetRootComponent(MantleBox);
    MantleBoxActor->Tags.Add(TEXT("MantleSurface"));
    MantleBox->SetRelativeLocation({1000, 500, 45});
    MantleBox->InitBoxExtent({50, 80, 45});
    MantleBox->SetCollisionProfileName(TEXT("BlockAll"));
    MantleBox->RegisterComponent();

    AHouseCage* Cage = World->SpawnActor<AHouseCage>();
    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(850, 0, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseHider* Helper = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(285, 65, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(730, 0, MomFloorZ()), FRotator::ZeroRotator) : nullptr;
    if (!Cage || !Kid || !Helper || !Mom)
    {
        AddError(TEXT("Could not spawn bug-fix regression actors"));
        return false;
    }
    World->SetBegunPlay(true);
    Kid->DispatchBeginPlay();
    Helper->DispatchBeginPlay();
    Mom->DispatchBeginPlay();
    Cage->DispatchBeginPlay();

    if (!TestTrue(TEXT("Kid enters knockdown"), Kid->KnockDown()))
    {
        return false;
    }
    Mom->HandleCarryInteraction();
    Mom->SetActorLocationAndRotation({235, -60, MomFloorZ()}, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
    Mom->HandleCarryInteraction();
    if (!TestTrue(TEXT("Kid is caged"), Kid->Detention == EHouseDetention::Caged && Cage->HasPrisoner()))
    {
        return false;
    }
    if (!TestTrue(TEXT("Helper starts lock puzzle"), Cage->StartPuzzle(*Helper)))
    {
        return false;
    }
    TestTrue(TEXT("Lock puzzle is active"), Cage->PuzzlePrompt(*Helper, State->GetServerWorldTimeSeconds()).StartsWith(TEXT("Watch")));
    Kid->Destroy();
    World->Tick(LEVELTICK_All, 0.05f);
    TestFalse(TEXT("Cage has no prisoner after captive leaves"), Cage->HasPrisoner());
    TestEqual(TEXT("Lock puzzle resets to Idle when all prisoners leave"),
        Cage->GetLockData().State, EPlaypenLockState::Idle);
    TestEqual(TEXT("Lock prompt resets when all prisoners leave"),
        Cage->PuzzlePrompt(*Helper, State->GetServerWorldTimeSeconds()), FString(TEXT("E  Pick Lullaby Lock")));

    Mom->Stun();
    TestTrue(TEXT("Mom passed out on stun"), Mom->bPassedOut);
    TestEqual(TEXT("Mom movement disabled while passed out"), Mom->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
    const double FirstStunUntil = Mom->StunnedUntil;
    World->Tick(LEVELTICK_All, 0.2f);
    Mom->Stun();
    TestEqual(TEXT("Repeated stun while passed out is ignored"), Mom->StunnedUntil, FirstStunUntil);
    Mom->bPassedOut = false;
    Mom->OnRep_PassedOut();
    TestTrue(TEXT("OnRep_PassedOut restores movement mode out of MOVE_None"),
        Mom->GetCharacterMovement()->MovementMode != MOVE_None);

    Helper->SetActorLocationAndRotation(FVector(880, 500, KidFloorZ()), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
    UCharacterMovementComponent* HelperMove = Helper->GetCharacterMovement();
    HelperMove->SetMovementMode(MOVE_Walking);
    Helper->Crouch();
    HelperMove->Crouch();
    TestTrue(TEXT("Helper is crouched before mantle check"), Helper->bIsCrouched);
    if (UFunction* TryMantle = Helper->FindFunction(TEXT("ServerTryMantle")))
    {
        Helper->ProcessEvent(TryMantle, nullptr);
    }
    TestTrue(TEXT("Mantle is rejected while crouched"), HelperMove->MovementMode != MOVE_Flying);
    const FVector FaintOrigin(-500, -500, Helper->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);
    Helper->SetActorLocation(FaintOrigin, false, nullptr, ETeleportType::TeleportPhysics);
    Helper->GetMesh()->RefreshBoneTransforms();
    TestTrue(TEXT("Helper enters knockdown"), Helper->KnockDown());
    TestFalse(TEXT("Knockdown clears crouch state"), Helper->bIsCrouched);
    if (!TestTrue(TEXT("Knockdown activated the recovery ragdoll"), Helper->bRagdoll))
    {
        return false;
    }
    const FVector PelvisAtRest = Helper->GetMesh()->GetSocketLocation(TEXT("pelvis"));
    for (const FVector& Location : {FaintOrigin, PelvisAtRest})
    {
        AActor* BlockerActor = World->SpawnActor<AActor>();
        UBoxComponent* Blocker = NewObject<UBoxComponent>(BlockerActor);
        BlockerActor->SetRootComponent(Blocker);
        Blocker->SetRelativeLocation(FVector(Location.X, Location.Y, 85));
        Blocker->InitBoxExtent({14, 14, 78});
        Blocker->SetCollisionProfileName(TEXT("BlockAll"));
        Blocker->RegisterComponent();
    }
    Helper->RecoverFromBonk();
    TestFalse(TEXT("Kid stands even when the pelvis and original stand positions are blocked"), Helper->bRagdoll);
    const UCapsuleComponent* KidCapsule = Helper->GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTestFaintClearance), false, Helper);
    const FCollisionShape StandingShape = FCollisionShape::MakeCapsule(KidCapsule->GetScaledCapsuleRadius(), KidCapsule->GetScaledCapsuleHalfHeight());
    TestFalse(TEXT("Recovered capsule does not intersect blocking geometry"), World->OverlapBlockingTestByProfile(
        Helper->GetActorLocation(), FQuat::Identity, TEXT("Pawn"), StandingShape, Query));
    const FVector Feet = Helper->GetActorLocation() - FVector(0, 0, KidCapsule->GetScaledCapsuleHalfHeight());
    FHitResult Ground;
    TestTrue(FString::Printf(TEXT("Recovered feet sit just above the floor (%s)"), *Feet.ToString()),
        World->LineTraceSingleByChannel(Ground, Feet + FVector(0, 0, 5), Feet - FVector(0, 0, 7), ECC_Visibility, Query) &&
        HelperMove->IsWalkable(Ground) && FMath::IsNearlyEqual(Feet.Z - Ground.ImpactPoint.Z, 3.0, 1.5));
    TestTrue(TEXT("Kid regains movement after getting up"), HelperMove->MovementMode != MOVE_None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseHidingTest, "MomsSlipper.Hiding.StateMachineAndExposure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHouseHidingTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Closet resolves to HingedDoor"),
        UHouseSpotAnimatorComponent::ResolveArchetype(TEXT("Kids closet"), TEXT("Kids closet"), EHidingSpotArchetype::Auto),
        EHidingSpotArchetype::HingedDoor);
    TestEqual(TEXT("Curtains resolve to SlidingCurtain"),
        UHouseSpotAnimatorComponent::ResolveArchetype(TEXT("Behind the curtains"), TEXT("Teddy bear"), EHidingSpotArchetype::Auto),
        EHidingSpotArchetype::SlidingCurtain);
    TestEqual(TEXT("Ottoman resolves to LiftLid"),
        UHouseSpotAnimatorComponent::ResolveArchetype(TEXT("Storage ottoman"), TEXT("Toy chest"), EHidingSpotArchetype::Auto),
        EHidingSpotArchetype::LiftLid);
    TestEqual(TEXT("Sofa resolves to UnderCover"),
        UHouseSpotAnimatorComponent::ResolveArchetype(TEXT("Under the couch"), TEXT("Under the couch"), EHidingSpotArchetype::Auto),
        EHidingSpotArchetype::UnderCover);

    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient hiding test world"), World))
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
    Floor->InitBoxExtent({2000, 1600, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();

    AHouseSpot* Spot = World->SpawnActor<AHouseSpot>(FVector(0, 0, 72), FRotator::ZeroRotator);
    Spot->SpotName = TEXT("Hallway cabinet");
    Spot->bDusty = true;
    Spot->ExitOffset = FVector(-120, 0, -40);

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    AHouseHider* Kid1 = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(-130, 0, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseHider* Kid2 = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(-130, 60, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(-130, -15, MomFloorZ()), FRotator::ZeroRotator) : nullptr;
    if (!Spot || !Kid1 || !Kid2 || !Mom)
    {
        AddError(TEXT("Could not spawn hiding test actors"));
        return false;
    }
    World->SetBegunPlay(true);
    Spot->DispatchBeginPlay();
    Kid1->DispatchBeginPlay();
    Kid2->DispatchBeginPlay();
    Mom->DispatchBeginPlay();

    auto Advance = [World](int32 Steps, float Delta = 0.05f)
    {
        for (int32 i = 0; i < Steps; ++i)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, Delta);
        }
    };

    const FTransform PeekXform = Spot->GetPeekCameraTransform();
    TestFalse(TEXT("Peek camera is positioned outside the spot origin"), PeekXform.GetLocation().Equals(Spot->GetActorLocation(), 5.0));

    const int32 InitialEventId = Spot->GetRepState().EventId;
    Mom->HandleCheckSpotRequest(Spot);
    TestTrue(TEXT("Mom manual check sets CheckingSeeker and increments EventId"),
        Spot->GetRepState().CheckingSeeker == Mom &&
        Spot->GetRepState().EventId > InitialEventId &&
        Mom->CheckBusyUntil > World->GetTimeSeconds());
    Advance(9);
    TestEqual(TEXT("Checking an empty spot resolves to CheckedEmpty"), Spot->GetSpotState(), EHidingSpotState::CheckedEmpty);
    Advance(14);
    TestEqual(TEXT("Empty spot returns cleanly to Empty after check flash"), Spot->GetSpotState(), EHidingSpotState::Empty);

    Kid1->SetActorLocation(FVector(-125, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid2->SetActorLocation(FVector(-125, 25, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid1->HandleHideInteractRequest(Spot);
    TestTrue(TEXT("First kid enters spot smoothly in Entering state"),
        Spot->GetSpotState() == EHidingSpotState::Entering && Spot->GetOccupant() == Kid1 && Kid1->HideSpot == Spot);
    TestFalse(TEXT("Second kid cannot enter an occupied spot"), Spot->CanEnter(*Kid2));
    Kid2->HandleHideInteractRequest(Spot);
    TestTrue(TEXT("Second kid remains outside when spot is taken"), Kid2->HideSpot == nullptr && Spot->GetOccupant() == Kid1);

    Advance(8);
    TestEqual(TEXT("Spot transitions to Occupied after EnterDuration"), Spot->GetSpotState(), EHidingSpotState::Occupied);

    const int32 PreTellEvent = Spot->GetRepState().EventId;
    Advance(260, 0.05f);
    TestTrue(TEXT("Dust builds up to a sneeze prompt in a dusty spot"), Kid1->SneezeKey != 0);
    Advance(45, 0.05f);
    TestEqual(TEXT("Failing a sneeze triggers SneezeFail event"), Spot->GetRepState().LastEvent, EHidingSpotEvent::SneezeFail);
    TestTrue(TEXT("Failed sneeze activates Mom sneeze alert"), Spot->HasActiveSneezeAlert(World->GetTimeSeconds()));
    TestTrue(TEXT("Stay/dust tells advance Spot EventId while hidden"), Spot->GetRepState().EventId > PreTellEvent);
    TestTrue(TEXT("Failed sneeze keeps the kid inside until Mom acts"), Kid1->HideSpot == Spot);

    Spot->NotifyRestlessTell();
    TestEqual(TEXT("Restless tell emits RestlessTell event"), Spot->GetRepState().LastEvent, EHidingSpotEvent::RestlessTell);

    Mom->SetActorLocation(FVector(-120, 0, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(15);
    Mom->HandleCheckSpotRequest(Spot);
    TestTrue(TEXT("Manual check opens door and reveals occupant before flush"),
        Spot->GetRepState().CheckingSeeker == Mom && Spot->IsDoorVisuallyOpen());
    Advance(9);
    TestEqual(TEXT("Manual check flushes occupied spot to FlushedOpen"), Spot->GetSpotState(), EHidingSpotState::FlushedOpen);
    TestTrue(TEXT("Manually busted kid is knocked down and cleared from spot"),
        Kid1->HideSpot == nullptr && Kid1->Detention == EHouseDetention::Downed && Kid1->bRagdoll);
    Kid1->Destroy();

    Advance(35);
    TestEqual(TEXT("Flushed spot resets cleanly to Empty"), Spot->GetSpotState(), EHidingSpotState::Empty);

    TestFalse(TEXT("Slipper impact on empty spot returns false and flashes CheckedEmpty"),
        Spot->HandleSlipperImpact(Spot->GetActorLocation()));
    TestEqual(TEXT("Empty slipper impact sets CheckedEmpty"), Spot->GetSpotState(), EHidingSpotState::CheckedEmpty);
    Advance(14);
    TestEqual(TEXT("Empty slipper flash clears back to Empty"), Spot->GetSpotState(), EHidingSpotState::Empty);

    Kid2->SetActorLocation(FVector(-125, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid2->HandleHideInteractRequest(Spot);
    Advance(8);
    TestTrue(TEXT("Second kid is now hiding inside"), Spot->GetOccupant() == Kid2 && Spot->GetSpotState() == EHidingSpotState::Occupied);
    TestTrue(TEXT("Slipper impact on occupied spot flushes kid and returns true"),
        Spot->HandleSlipperImpact(Spot->GetActorLocation()));
    TestTrue(TEXT("Slipper-flushed kid enters Downed ragdoll"),
        Kid2->HideSpot == nullptr && Kid2->Detention == EHouseDetention::Downed && Kid2->bRagdoll);

    Spot->ResetForNewRound();
    TestEqual(TEXT("ResetForNewRound returns spot cleanly to Empty"), Spot->GetSpotState(), EHidingSpotState::Empty);

    Kid2->RecoverFromBonk();
    Kid2->SetActorLocation(FVector(-125, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid2->HandleHideInteractRequest(Spot);
    Advance(8);
    TestTrue(TEXT("Second kid re-entered spot before disconnect test"),
        Spot->GetOccupant() == Kid2 && Spot->GetSpotState() == EHidingSpotState::Occupied);
    Kid2->Destroy();
    ++GFrameCounter;
    World->Tick(LEVELTICK_All, 0.05f);
    TestTrue(TEXT("Disconnecting or destroying hidden kid clears spot occupancy to Empty"),
        Spot->GetSpotState() == EHidingSpotState::Empty && Spot->GetOccupant() == nullptr);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseRoundEndTest, "MomsSlipper.RoundEnd.FlowAndAwards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseRoundEndTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient round-end test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
        World->EndPlay(EEndPlayReason::RemovedFromWorld);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    AHouseGameMode* Mode = World->SpawnActor<AHouseGameMode>();
    if (!State || !Mode)
    {
        AddError(TEXT("Could not spawn GameState/GameMode for round-end test"));
        return false;
    }
    World->SetGameState(State);
    Mode->GameState = State;
    World->SetBegunPlay(true);
    State->DispatchBeginPlay();
    Mode->DispatchBeginPlay();

    FActorSpawnParameters CtrlParams;
    CtrlParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AHouseController* Host = World->SpawnActor<AHouseController>(CtrlParams);
    AHouseController* Kid1Ctrl = World->SpawnActor<AHouseController>(CtrlParams);
    AHouseController* Kid2Ctrl = World->SpawnActor<AHouseController>(CtrlParams);
    if (!Host || !Kid1Ctrl || !Kid2Ctrl)
    {
        AddError(TEXT("Could not spawn test controllers"));
        return false;
    }

    auto SetupController = [World, State](AHouseController* Ctrl, const FString& Name) -> AHousePlayerState*
    {
        World->AddController(Ctrl);
        AHousePlayerState* PS = World->SpawnActor<AHousePlayerState>();
        Ctrl->PlayerState = PS;
        if (PS)
        {
            PS->SetOwner(Ctrl);
            PS->SetPlayerName(Name);
            State->AddPlayerState(PS);
        }
        Ctrl->DispatchBeginPlay();
        return PS;
    };

    AHousePlayerState* HostPS = SetupController(Host, TEXT("MomPlayer"));
    AHousePlayerState* Kid1PS = SetupController(Kid1Ctrl, TEXT("ScoutKid"));
    AHousePlayerState* Kid2PS = SetupController(Kid2Ctrl, TEXT("SneakyKid"));
    if (!HostPS || !Kid1PS || !Kid2PS)
    {
        AddError(TEXT("Could not spawn player states"));
        return false;
    }

    Mode->Host = Host;
    Mode->SeekerPlayer = Host;
    Mode->ApplyLobbyRoles();
    TestEqual(TEXT("Setup registered 3 player states on GameState"), State->PlayerArray.Num(), 3);
    TestEqual(TEXT("Host assigned Seeker role"), HostPS->HouseRole, EHouseRole::Seeker);
    TestEqual(TEXT("Kid1 assigned Hider role"), Kid1PS->HouseRole, EHouseRole::Hider);

    auto Advance = [World](int32 Steps, float Delta = 0.05f)
    {
        for (int32 i = 0; i < Steps; ++i)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, Delta);
        }
    };

    Mode->RoundStartedAt = State->GetServerWorldTimeSeconds() - 12.0;
    Mode->HuntStartedAt = State->GetServerWorldTimeSeconds() - 4.0;
    State->Round.RoundNumber = 1;
    State->Round.Phase = EHousePhase::Hunt;
    Mode->Finish(TEXT("KIDS WIN! Fast round fallback check."), false);
    TestFalse(TEXT("Fast round kids win sets bMomWon=false"), State->Round.bMomWon);
    TestEqual(TEXT("Fast round kids win sets TIME'S UP banner"), State->Round.ClimaxBanner, FString(TEXT("TIME'S UP!")));
    TestEqual(TEXT("Fast round generates 2 fallback awards"), State->Round.Awards.Num(), 2);
    TestEqual(TEXT("RosterSummary includes all 3 players"), State->Round.RosterSummary.Num(), 3);
    TestTrue(TEXT("Beat 1 sets slow-mo time dilation"), UGameplayStatics::GetGlobalTimeDilation(World) < 0.5f);

    Advance(30, 0.05f);
    TestEqual(TEXT("Global time dilation restores cleanly to 1.0 after Beat 1"),
        UGameplayStatics::GetGlobalTimeDilation(World), 1.0f);

    Mode->ReturnToLobby(FString());
    TestEqual(TEXT("ReturnToLobby resets phase to Lobby"), State->Round.Phase, EHousePhase::Lobby);

    State->Round.Phase = EHousePhase::Hunt;
    Mode->HuntStartedAt = State->GetServerWorldTimeSeconds() - 45.0;
    ++State->Round.RoundNumber;
    HostPS->SlipperBonks = 3;
    HostPS->FirstBonkSeconds = 11.2f;
    Kid1PS->KidsRescued = 2;
    Kid1PS->bCaught = true;
    Kid2PS->TimeHiddenSeconds = 24.f;
    Kid2PS->PropsYeeted = 4;
    Kid2PS->SneezesSuppressed = 3;
    Kid2PS->bCaught = true;

    Mode->Finish(TEXT("MOM WINS! Every baby is in the time-out playpen."), true);
    TestTrue(TEXT("Mom win sets bMomWon=true"), State->Round.bMomWon);
    TestEqual(TEXT("Mom win sets ALL CAUGHT banner"), State->Round.ClimaxBanner, FString(TEXT("ALL CAUGHT!")));
    TestEqual(TEXT("Rich stats cap awards cleanly at 3 cards"), State->Round.Awards.Num(), 3);
    if (State->Round.Awards.Num() > 0)
    {
        TestEqual(TEXT("Mom win prioritizes Mom's Slipper Sniper award first"),
            State->Round.Awards[0].Id, EHouseAwardId::SlipperSniper);
        TestTrue(TEXT("Slipper Sniper stat line reports bonks and 1st takedown timing"),
            State->Round.Awards[0].StatLine.Contains(TEXT("3 Bonks")) &&
            State->Round.Awards[0].StatLine.Contains(TEXT("11s")));
    }

    Mode->RequestToggleAutoReturn(Host);
    TestTrue(TEXT("Host can pause auto-return"), State->Round.bAutoReturnPaused && State->Round.EndsAt == 0.0);
    Mode->RequestToggleAutoReturn(Host);
    TestTrue(TEXT("Host can resume auto-return"), !State->Round.bAutoReturnPaused && State->Round.EndsAt > 0.0);

    Mode->RequestToggleAutoRotateMom(Host);
    TestTrue(TEXT("Host can toggle Mom auto-rotation"), State->Round.bAutoRotateMom);
    Mode->RequestPlayAgain(Host);
    TestEqual(TEXT("Play Again enters Glance phase"), State->Round.Phase, EHousePhase::Glance);
    TestEqual(TEXT("Play Again restores time dilation to 1.0"), UGameplayStatics::GetGlobalTimeDilation(World), 1.0f);
    TestTrue(TEXT("Auto-rotate Mom reassigns seeker to another player"), Mode->SeekerPlayer.Get() != Host);
    TestTrue(TEXT("Play Again resets round stats cleanly"),
        HostPS->SlipperBonks == 0 && HostPS->FirstBonkSeconds < 0.f && Kid1PS->KidsRescued == 0 && Kid2PS->PropsYeeted == 0);

    Mode->RequestReturnToLobby(Host);
    TestEqual(TEXT("RequestReturnToLobby is ignored outside Results phase"), State->Round.Phase, EHousePhase::Glance);

    State->Round.Phase = EHousePhase::Hunt;
    Mode->Finish(TEXT("MOM WINS!"), true);
    Mode->RequestReturnToLobby(Host);
    TestEqual(TEXT("Host can return from Results directly to Lobby"), State->Round.Phase, EHousePhase::Lobby);
    TestEqual(TEXT("Return from Results restores time dilation to 1.0"), UGameplayStatics::GetGlobalTimeDilation(World), 1.0f);

    const TSharedRef<SHouseRoundEndWidget> Widget = SNew(SHouseRoundEndWidget);
    Widget->Show();
    Widget->SlatePrepass(1.f);
    Widget->Tick(FGeometry(), 0.5, 0.016f);
    Widget->Hide();
    TestEqual(TEXT("RoundEnd widget hides to Collapsed cleanly"), Widget->GetVisibility(), EVisibility::Collapsed);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseSlipperTest, "MomsSlipper.Slipper.PhysicsAndCombat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseSlipperTest::RunTest(const FString& Parameters)
{
    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient slipper test world"), World))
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

    AActor* Room = World->SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Room, TEXT("FloorBox"));
    Room->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({2400, 2400, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();

    UBoxComponent* Wall = NewObject<UBoxComponent>(Room, TEXT("TestWall"));
    Wall->SetupAttachment(Floor);
    Wall->SetWorldLocation({500, 0, 140});
    Wall->InitBoxExtent({20, 600, 160});
    Wall->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->RegisterComponent();

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(0, 0, MomFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseHider* Kid1 = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(450, 0, KidFloorZ()), FRotator(0, 180, 0)) : nullptr;
    AHouseHider* Kid2 = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(-350, 0, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseSpot* Spot = World->SpawnActor<AHouseSpot>(FVector(0, 420, 72), FRotator(0, -90, 0));
    AHouseProp* Prop = World->SpawnActor<AHouseProp>(FVector(-250, -350, 25), FRotator::ZeroRotator);
    if (!Mom || !Kid1 || !Kid2 || !Spot || !Prop)
    {
        AddError(TEXT("Could not spawn slipper test actors"));
        return false;
    }
    if (UStaticMesh* BoxMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")))
    {
        Prop->Mesh->SetStaticMesh(BoxMesh);
    }

    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    if (!State->HasActorBegunPlay()) { State->DispatchBeginPlay(); }
    if (!Spot->HasActorBegunPlay()) { Spot->DispatchBeginPlay(); }
    if (!Prop->HasActorBegunPlay()) { Prop->DispatchBeginPlay(); }
    if (!Kid1->HasActorBegunPlay()) { Kid1->DispatchBeginPlay(); }
    if (!Kid2->HasActorBegunPlay()) { Kid2->DispatchBeginPlay(); }
    if (!Mom->HasActorBegunPlay()) { Mom->DispatchBeginPlay(); }

    if (!TestNotNull(TEXT("Mom spawns with a Slipper"), Mom->Slipper.Get()))
    {
        return false;
    }

    auto Advance = [World, Mom, Prop](int32 Steps, float Delta = 0.02f)
    {
        for (int32 i = 0; i < Steps; ++i)
        {
            ++GFrameCounter;
            const FVector PrevSlipperLoc = (IsValid(Mom) && IsValid(Mom->Slipper)) ? Mom->Slipper->GetActorLocation() : FVector::ZeroVector;
            World->Tick(LEVELTICK_All, Delta);
            if (IsValid(Mom) && IsValid(Mom->Slipper) && Mom->Slipper->bInFlight &&
                Mom->Slipper->GetActorLocation().Equals(PrevSlipperLoc, 0.01))
            {
                if (Mom->Slipper->Projectile && Mom->Slipper->Projectile->IsActive())
                {
                    Mom->Slipper->Projectile->TickComponent(Delta, LEVELTICK_All, nullptr);
                }
                if (Mom->Slipper->IsActorTickEnabled())
                {
                    Mom->Slipper->Tick(Delta);
                }
            }
            if (IsValid(Prop) && Prop->IsActorTickEnabled())
            {
                Prop->Tick(Delta);
            }
        }
    };

    Mom->SetActorLocation(FVector(462, -25, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorRotation(FRotator(0, 0, 0));
    Advance(1);
    FVector SafeSpawn, LaunchVel;
    float GravScale = 0.f;
    Mom->ComputeThrowTrajectory(0.5f, SafeSpawn, LaunchVel, GravScale);
    TestTrue(TEXT("Anti-wall sweep pulls spawn point cleanly in front of the wall"), SafeSpawn.X < 480.f);
    TestTrue(TEXT("Charged throw increases launch velocity magnitude"), LaunchVel.Size() > HouseSlipperTuning::BaseThrowSpeed);

    Mom->SetActorLocation(FVector(120, 0, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorRotation(FRotator::ZeroRotator);
    Kid1->SetActorLocation(FVector(360, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(1);
    const FVector DirectSpawn = Mom->GetActorLocation() + FVector(65.f, 0.f, 15.f);
    const FVector DirectDir = (Kid1->GetActorLocation() - DirectSpawn).GetSafeNormal();
    Mom->Slipper->Throw(DirectDir, 0.f, &DirectSpawn);
    Advance(15);
    TestTrue(FString::Printf(TEXT("Direct throw knocks standing kid down (Detention=%d SlipperLoc=%s InFlight=%d)"),
        static_cast<int32>(Kid1->Detention), *Mom->Slipper->GetActorLocation().ToCompactString(), Mom->Slipper->bInFlight ? 1 : 0),
        Kid1->Detention == EHouseDetention::Downed && Kid1->bRagdoll);
    TestFalse(FString::Printf(TEXT("Slipper leaves flight immediately on catch (InFlight=%d Bounce=%d)"),
        Mom->Slipper->bInFlight ? 1 : 0, Mom->Slipper->BounceCount), Mom->Slipper->bInFlight);
    TestTrue(TEXT("Slipper hides in hand during post-hit cooldown"), Mom->Slipper->bHandHidden);
    Advance(35);
    TestFalse(TEXT("Slipper re-equips visibly after cooldown expires"), Mom->Slipper->bHandHidden);

    Kid1->RecoverFromBonk();
    Kid1->SetActorLocation(FVector(1200, 1200, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);

    Kid2->SetActorLocation(FVector(360, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid2->JailbreakGraceEndsAt = World->GetTimeSeconds() + 3.0;
    const FVector GraceDir = (Kid2->GetActorLocation() - DirectSpawn).GetSafeNormal();
    Mom->Slipper->Throw(GraceDir, 0.f, &DirectSpawn);
    Advance(30);
    TestEqual(TEXT("Jailbreak Grace protects kid from slipper knockdown"), Kid2->Detention, EHouseDetention::Free);
    if (Mom->Slipper->bInFlight)
    {
        Mom->Slipper->ReturnToHand(false);
    }
    Mom->StunnedUntil = 0.0;
    Mom->bPassedOut = false;

    Kid2->JailbreakGraceEndsAt = 0.0;
    Kid2->SetActorLocation(FVector(360, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    if (Kid2->StartDodgeRoll())
    {
        TestTrue(TEXT("Active Dodge Roll grants brief i-frame window"), Kid2->HasDodgeRollInvulnerability());
        Mom->Slipper->Throw((Kid2->GetActorLocation() - DirectSpawn).GetSafeNormal(), 0.f, &DirectSpawn);
        Advance(8);
        TestEqual(TEXT("Dodge Roll i-frames evade incoming slipper"), Kid2->Detention, EHouseDetention::Free);
        if (Mom->Slipper->bInFlight)
        {
            Mom->Slipper->ReturnToHand(false);
        }
        Advance(45);
    }

    Mom->GetWorldTimerManager().ClearAllTimersForObject(Mom);
    Mom->StunnedUntil = 0.0;
    Mom->bPassedOut = false;
    Mom->SlipperCooldownUntil = 0.0;
    Mom->SetActorLocation(FVector(0, 180, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorRotation(FRotator(0, 90, 0));
    Kid2->SetActorLocation(Spot->GetExitLocation(), false, nullptr, ETeleportType::TeleportPhysics);
    Kid2->HandleHideInteractRequest(Spot);
    Advance(20);
    TestTrue(TEXT("Kid is occupied inside spot before slipper flush"),
        Spot->GetSpotState() == EHidingSpotState::Occupied && Kid2->HideSpot == Spot);
    const FVector SpotSpawn = Mom->GetActorLocation() + FVector(0.f, 75.f, -20.f);
    Mom->Slipper->Throw((Spot->GetActorLocation() - SpotSpawn).GetSafeNormal(), 0.f, &SpotSpawn);
    Advance(25);
    TestEqual(FString::Printf(TEXT("Slipper impact flushes occupied spot open (SlipperLoc=%s InFlight=%d)"),
        *Mom->Slipper->GetActorLocation().ToCompactString(), Mom->Slipper->bInFlight ? 1 : 0),
        Spot->GetSpotState(), EHidingSpotState::FlushedOpen);
    TestTrue(TEXT("Flushed kid enters downed ragdoll"), Kid2->Detention == EHouseDetention::Downed && Kid2->bRagdoll);
    Advance(30);

    Mom->GetWorldTimerManager().ClearAllTimersForObject(Mom);
    if (Mom->Slipper->bInFlight)
    {
        Mom->Slipper->ReturnToHand(false);
    }
    Mom->StunnedUntil = 0.0;
    Mom->SlipperCooldownUntil = 0.0;
    if (Mom->bPassedOut)
    {
        Mom->bPassedOut = false;
        Mom->OnRep_PassedOut();
    }
    Prop->SetActorLocation(FVector(-250, -350, 52), false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorLocation(FVector(-250, -120, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorRotation(FRotator(0, -90, 0));
    Advance(1);
    const FVector PropSpawn = Mom->GetActorLocation() + FVector(0.f, -80.f, -55.f);
    Mom->Slipper->Throw((Prop->GetActorLocation() - PropSpawn).GetSafeNormal(), 0.f, &PropSpawn);
    Advance(15);
    TestTrue(FString::Printf(TEXT("Slipper impact activates physics on throwable prop (PropSim=%d SlipperLoc=%s)"),
        Prop->Mesh->IsSimulatingPhysics() ? 1 : 0, *Mom->Slipper->GetActorLocation().ToCompactString()),
        Prop->Mesh->IsSimulatingPhysics());
    if (Mom->Slipper->bInFlight)
    {
        Mom->Slipper->ReturnToHand(false);
    }

    Mom->StunnedUntil = 0.0;
    Mom->SlipperCooldownUntil = 0.0;
    if (Mom->bPassedOut)
    {
        Mom->bPassedOut = false;
        Mom->OnRep_PassedOut();
    }
    Mom->SetActorLocation(FVector(250, 0, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(1);
    const FVector WallSpawn = Mom->GetActorLocation() + FVector(65.f, 0.f, 0.f);
    Mom->Slipper->Throw(FVector(1.f, 0.15f, -0.35f).GetSafeNormal(), 0.f, &WallSpawn);
    Advance(5);
    TestTrue(TEXT("Ricochet throw launches cleanly"), Mom->Slipper->bInFlight);
    Advance(100);
    TestFalse(FString::Printf(TEXT("Slipper returns cleanly after max bounces on miss (InFlight=%d Bounce=%d Loc=%s)"),
        Mom->Slipper->bInFlight ? 1 : 0, Mom->Slipper->BounceCount, *Mom->Slipper->GetActorLocation().ToCompactString()),
        Mom->Slipper->bInFlight);
    TestTrue(TEXT("Returned slipper reattaches to Mom WeaponR"),
        Mom->Slipper->GetRootComponent()->GetAttachParent() == Mom->GetVisibleBody() &&
        Mom->Slipper->GetRootComponent()->GetAttachSocketName() == TEXT("WeaponR"));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseMovementTest, "MomsSlipper.Movement.LocomotionMantleAndRoll",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseMovementTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Created movement test world"), World))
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

    AActor* Room = World->SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Room, TEXT("FloorBox"));
    Room->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({3000, 3000, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();

    UBoxComponent* LowLedge = NewObject<UBoxComponent>(Room, TEXT("LowLedge"));
    LowLedge->SetupAttachment(Floor);
    LowLedge->SetWorldLocation({320, 0, 22});
    LowLedge->InitBoxExtent({80, 140, 22});
    LowLedge->SetCollisionProfileName(TEXT("BlockAll"));
    LowLedge->RegisterComponent();

    UBoxComponent* HighLedge = NewObject<UBoxComponent>(Room, TEXT("HighLedge"));
    HighLedge->SetupAttachment(Floor);
    HighLedge->SetWorldLocation({0, 360, 54});
    HighLedge->InitBoxExtent({140, 80, 54});
    HighLedge->SetCollisionProfileName(TEXT("BlockAll"));
    HighLedge->RegisterComponent();

    UBoxComponent* LowCeilingLedge = NewObject<UBoxComponent>(Room, TEXT("LowCeilingLedge"));
    LowCeilingLedge->SetupAttachment(Floor);
    LowCeilingLedge->SetWorldLocation({-360, 0, 24});
    LowCeilingLedge->InitBoxExtent({120, 120, 24});
    LowCeilingLedge->SetCollisionProfileName(TEXT("BlockAll"));
    LowCeilingLedge->RegisterComponent();

    UBoxComponent* LowCeilingRoof = NewObject<UBoxComponent>(Room, TEXT("LowCeilingRoof"));
    LowCeilingRoof->SetupAttachment(Floor);
    LowCeilingRoof->SetWorldLocation({-360, 0, 206});
    LowCeilingRoof->InitBoxExtent({140, 140, 18});
    LowCeilingRoof->SetCollisionProfileName(TEXT("BlockAll"));
    LowCeilingRoof->RegisterComponent();

    UBoxComponent* BlockedLedge = NewObject<UBoxComponent>(Room, TEXT("BlockedLedge"));
    BlockedLedge->SetupAttachment(Floor);
    BlockedLedge->SetWorldLocation({0, -380, 24});
    BlockedLedge->InitBoxExtent({120, 120, 24});
    BlockedLedge->SetCollisionProfileName(TEXT("BlockAll"));
    BlockedLedge->RegisterComponent();

    UBoxComponent* BlockedRoof = NewObject<UBoxComponent>(Room, TEXT("BlockedRoof"));
    BlockedRoof->SetupAttachment(Floor);
    BlockedRoof->SetWorldLocation({0, -380, 108});
    BlockedRoof->InitBoxExtent({140, 140, 14});
    BlockedRoof->SetCollisionProfileName(TEXT("BlockAll"));
    BlockedRoof->RegisterComponent();

    UBoxComponent* RollWall = NewObject<UBoxComponent>(Room, TEXT("RollWall"));
    RollWall->SetupAttachment(Floor);
    RollWall->SetWorldLocation({920, 620, 140});
    RollWall->InitBoxExtent({24, 300, 140});
    RollWall->SetCollisionProfileName(TEXT("BlockAll"));
    RollWall->RegisterComponent();

    UBoxComponent* RollLowTable = NewObject<UBoxComponent>(Room, TEXT("RollLowTable"));
    RollLowTable->SetupAttachment(Floor);
    RollLowTable->SetWorldLocation({820, -450, 152});
    RollLowTable->InitBoxExtent({220, 160, 20});
    RollLowTable->SetCollisionProfileName(TEXT("BlockAll"));
    RollLowTable->RegisterComponent();

    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(0, 0, KidFloorZ()), FRotator::ZeroRotator) : nullptr;
    AHouseCage* Cage = World->SpawnActor<AHouseCage>(FVector(-1200, 1200, 0), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Spawned Kid for movement test"), Kid) ||
        !TestNotNull(TEXT("Spawned Cage for movement test"), Cage))
    {
        return false;
    }

    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    if (!State->HasActorBegunPlay()) { State->DispatchBeginPlay(); }
    if (!Cage->HasActorBegunPlay()) { Cage->DispatchBeginPlay(); }
    if (!Kid->HasActorBegunPlay()) { Kid->DispatchBeginPlay(); }

    auto Advance = [World](int32 Steps, float Delta = 0.02f)
    {
        for (int32 i = 0; i < Steps; ++i)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, Delta);
        }
    };

    UCharacterMovementComponent* Move = Kid->GetCharacterMovement();
    Move->bRunPhysicsWithNoController = true;
    Advance(5);
    TestEqual(TEXT("Kid standing MaxWalkSpeed stays 520"), Move->MaxWalkSpeed, 520.f);
    TestEqual(TEXT("Kid crouched MaxWalkSpeed stays 190"), Move->MaxWalkSpeedCrouched, 190.f);
    TestTrue(TEXT("Kid AirControl tuned for nimble air corrections"), Move->AirControl >= 0.45f && Move->AirControl <= 0.65f);

    Kid->StartCrouch();
    Advance(1);
    TestTrue(TEXT("Kid crouches smoothly and applies Boom vertical lag"), Kid->bIsCrouched && Kid->CameraCrouchLagZ > 10.f);
    Advance(25);
    TestTrue(TEXT("Camera crouch lag decays smoothly to rest"), FMath::Abs(Kid->CameraCrouchLagZ) < 3.f);
    Kid->StopCrouch();
    Advance(20);
    TestFalse(TEXT("Kid uncrouches cleanly when unobstructed"), Kid->bIsCrouched);

    const double NowGrounded = World->GetTimeSeconds();
    Kid->LastGroundedTime = NowGrounded;
    Kid->bJumpedSinceGrounded = false;
    Kid->SetActorLocation(FVector(550, 550, KidFloorZ() + 80.f), false, nullptr, ETeleportType::TeleportPhysics);
    Move->SetMovementMode(MOVE_Falling);
    Advance(3);
    TestTrue(TEXT("Coyote time allows jump shortly after leaving ledge"), Kid->CanCoyoteJump() && Kid->CanJump());
    Advance(6);
    TestFalse(TEXT("Coyote time expires after 0.12s"), Kid->CanCoyoteJump());

    Kid->BufferedJumpUntil = World->GetTimeSeconds() + HouseMovementTuning::JumpBufferTime;
    Kid->SetActorLocation(FVector(550, 550, KidFloorZ() + 4.f), false, nullptr, ETeleportType::TeleportPhysics);
    Move->Velocity = FVector(0.f, 0.f, -220.f);
    Advance(4);
    TestTrue(TEXT("Buffered jump fires automatically on touchdown"), Move->Velocity.Z > 300.f);
    Advance(55);

    Kid->SetActorLocation(FVector(175, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, 0, 0));
    Move->SetMovementMode(MOVE_Walking);
    Advance(3);
    FHouseMantlePlan LowPlan;
    TestTrue(TEXT("Finds LowVault on 44 cm ledge"), Kid->FindMantle(LowPlan) && LowPlan.Tier == EHouseMantleTier::LowVault && !LowPlan.bEndCrouched);
    Kid->ServerTryMantle();
    TestEqual(TEXT("LowVault enters MOVE_Flying"), Move->MovementMode.GetValue(), MOVE_Flying);
    Advance(20);
    TestTrue(TEXT("LowVault completes onto 44 cm ledge"), !Kid->bMantling && Kid->GetActorLocation().Z > 44.f + 90.f);

    Kid->SetActorLocation(FVector(0, 215, KidFloorZ() + 16.f), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, 90, 0));
    Move->SetMovementMode(MOVE_Falling);
    Advance(1);
    FHouseMantlePlan HighPlan;
    TestTrue(TEXT("Finds HighMantle from mid-air onto 108 cm ledge"), Kid->FindMantle(HighPlan) && HighPlan.Tier == EHouseMantleTier::HighMantle);
    Kid->ServerTryMantle();
    TestEqual(TEXT("HighMantle enters MOVE_Flying"), Move->MovementMode.GetValue(), MOVE_Flying);
    Advance(28);
    TestTrue(TEXT("HighMantle lands cleanly on 108 cm ledge"), !Kid->bMantling && Kid->GetActorLocation().Z > 108.f + 90.f);

    Kid->SetActorLocation(FVector(-175, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, 180, 0));
    Move->SetMovementMode(MOVE_Walking);
    Advance(3);
    FHouseMantlePlan CrouchPlan;
    TestTrue(TEXT("Low-ceiling ledge falls back to crouched landing"), Kid->FindMantle(CrouchPlan) && CrouchPlan.bEndCrouched);
    Kid->ServerTryMantle();
    Advance(22);
    TestTrue(TEXT("Kid auto-crouches when mantling under low clearance"), Kid->bIsCrouched);
    Kid->StopCrouch();
    Advance(5);
    TestTrue(TEXT("Kid remains crouched while overhead clearance is blocked"), Kid->bIsCrouched);
    Kid->SetActorLocation(FVector(620, 620, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(5);
    TestFalse(TEXT("Kid stands up cleanly once clear of low ceiling"), Kid->bIsCrouched);

    Kid->SetActorLocation(FVector(0, -195, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, -90, 0));
    Move->SetMovementMode(MOVE_Walking);
    Advance(3);
    FHouseMantlePlan BlockedPlan;
    TestFalse(TEXT("Blocked ceiling ledge rejects mantle cleanly"), Kid->FindMantle(BlockedPlan));

    Kid->SetActorLocation(FVector(620, 620, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, 90, 0));
    Move->SetMovementMode(MOVE_Walking);
    Advance(3);
    const FVector RollDir(1.f, 0.f, 0.f);
    TestTrue(TEXT("Directional DodgeRoll starts with explicit input direction"), Kid->StartDodgeRoll(&RollDir));
    TestTrue(TEXT("DodgeRoll rotates kid into roll direction and shrinks capsule"),
        FMath::Abs(Kid->GetActorForwardVector().X - 1.f) < 0.05f &&
        Kid->bIsCrouched &&
        FMath::IsNearlyEqual(Kid->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 54.f, 0.5f));
    TestTrue(TEXT("DodgeRoll cooldown synced to HouseMovementTuning"), Kid->GetDodgeRollCooldownRemaining() > 2.0f);
    Advance(8);
    TestFalse(TEXT("Early cancel disabled before 75 percent of roll"), Kid->CanCancelDodgeRoll());
    Advance(13);
    TestTrue(TEXT("Early cancel enabled at >= 75 percent of roll"), Kid->CanCancelDodgeRoll());
    Advance(12);
    TestTrue(TEXT("DodgeRoll stops cleanly at blocking wall without clipping through"),
        Kid->GetActorLocation().X > 660.f && Kid->GetActorLocation().X < 885.f && !Kid->bDodgeRolling);

    Kid->DodgeRollUntil = 0.0;
    Kid->LocalDodgeRollUntil = 0.0;
    Kid->SetActorLocation(FVector(540, -450, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Move->SetMovementMode(MOVE_Walking);
    Advance(3);
    TestTrue(TEXT("Starts dodge roll heading under low table"), Kid->StartDodgeRoll(&RollDir));
    Advance(30);
    TestTrue(TEXT("Kid stays crouched after rolling under low overhead obstacle"), !Kid->bDodgeRolling && Kid->bIsCrouched);
    Kid->StopCrouch();
    Kid->SetActorLocation(FVector(500, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(5);
    TestFalse(TEXT("Kid stands up after moving out from under low table"), Kid->bIsCrouched);

    const FVector CageFloor = Cage->GetActorLocation();
    Kid->Detention = EHouseDetention::Caged;
    Kid->OnRep_Detention();
    Kid->SetActorLocation(CageFloor + FVector(0, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(2);
    FHouseMantlePlan CagePlan;
    TestFalse(TEXT("Caged kid cannot jump"), Kid->CanJump());
    TestFalse(TEXT("Caged kid cannot mantle over playpen rails"), Kid->FindMantle(CagePlan));
    TestFalse(TEXT("Caged kid cannot dodge roll out of playpen"), Kid->StartDodgeRoll(&RollDir));

    return true;
}

#endif
