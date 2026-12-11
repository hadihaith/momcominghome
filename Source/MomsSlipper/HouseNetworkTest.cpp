#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HouseController.h"
#include "HouseCage.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"

namespace
{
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
            if (FPlatformTime::Seconds() - Started > 140)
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
                    Mode->HuntSeconds = 48.f;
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
                    Next(EStep::StartMantle);
                }
                break;
            case EStep::StartMantle:
                if (KidPawn && ServerKid && KidPawn->bUsedSabotage && ServerKid->bUsedSabotage)
                {
                    SendKey(Kid, EKeys::Q, IE_Released);
                    if (!Test->TestNotNull(TEXT("Playable baby has the mantle montage"), ServerKid->MantleMontage.Get()) ||
                        !Test->TestTrue(TEXT("The current house has an unobstructed mantle approach"),
                        PlaceNearMantle(KidPawn, ServerKid, ExpectedMantleFloor)))
                    {
                        return true;
                    }
                    InvokePawnAction(*ServerKid, TEXT("ServerTryMantle"));
                    if (!Test->TestEqual(TEXT("The mantle entered flying movement"),
                        ServerKid->GetCharacterMovement()->MovementMode.GetValue(), MOVE_Flying))
                    {
                        return true;
                    }
                    Next(EStep::Mantle);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 3.0)
                {
                    Test->AddError(TEXT("The sabotage action did not replicate to the owning client."));
                    return true;
                }
                break;
            case EStep::Mantle:
                if (KidPawn && ServerKid && ServerKid->GetCharacterMovement()->IsMovingOnGround() &&
                    FVector::DistSquared(ServerKid->GetActorLocation(), ExpectedMantleFloor +
                        FVector(0, 0, ServerKid->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) < FMath::Square(48.f))
                {
                    SendKey(Kid, EKeys::SpaceBar, IE_Released);
                    PlaceKid(KidPawn, ServerKid, FVector(-1325, 695, 51));
                    SendKey(Kid, EKeys::E, IE_Pressed);
                    Next(EStep::Sneeze);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 4)
                {
                    Test->AddError(FString::Printf(TEXT("Mantle did not reach the chosen ledge. Server kid position: %s"),
                        ServerKid ? *ServerKid->GetActorLocation().ToString() : TEXT("unavailable")));
                    return true;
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
                    PlaceKid(KidPawn, ServerKid, FVector(900, -750, 51));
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
                    PlaceKid(KidPawn, ServerKid, FVector(900, -750, 51));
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
                    Mom->SetActorLocation(Cage->GetActorTransform().TransformPosition({265, 0, 146}), false, nullptr, ETeleportType::TeleportPhysics);
                    Mom->HandleCarryInteraction();
                    Next(EStep::Caged);
                }
                break;
            case EStep::Caged:
                if (KidPawn && ServerKid && KidPawn->Detention == EHouseDetention::Caged && KidState->bCaught)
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
                    PlaceKid(Friend, Rescuer, Cage->GetActorTransform().TransformPosition({295, 65, 50}));
                    if (!Test->TestTrue(TEXT("Free baby starts the lock"), Cage->StartPuzzle(*Rescuer)))
                    {
                        return true;
                    }
                    PuzzleStartedAt = ServerState->GetServerWorldTimeSeconds();
                    for (int32 Index = 0; Index < 4; ++Index)
                    {
                        const FString Cue = Cage->PuzzlePrompt(*Rescuer, PuzzleStartedAt + 0.85 * (Index + 0.25));
                        Melody[Index] = Cue.EndsWith(TEXT("MOON")) ? 1 : Cue.EndsWith(TEXT("STAR")) ? 2 : 3;
                    }
                    Next(EStep::Rescue);
                }
                break;
            case EStep::Rescue:
                if (ServerState->GetServerWorldTimeSeconds() - PuzzleStartedAt >= 3.6)
                {
                    AHouseCage* Cage = *TActorIterator<AHouseCage>(Server);
                    APlayerController* FriendClient = Clients[1]->GetFirstPlayerController();
                    AHouseHider* Rescuer = FindHider(Server, FriendClient->GetPlayerState<AHousePlayerState>()->GetPlayerId());
                    for (uint8 Note : Melody)
                    {
                        Test->TestTrue(TEXT("The lock accepted puzzle input from its outside solver"), Cage->SubmitNote(*Rescuer, Note));
                    }
                    Test->TestEqual(TEXT("Correct sequence frees the captive"), ServerKid->Detention, EHouseDetention::Free);
                    if (ServerKid->Detention != EHouseDetention::Free)
                    {
                        Test->AddInfo(FString::Printf(TEXT("Rescue status: %s. Lock prompt: %s"), *ServerState->Round.LastEvent,
                            *Cage->PuzzlePrompt(*Rescuer, ServerState->GetServerWorldTimeSeconds())));
                    }
                    Test->TestEqual(TEXT("Rescue restores the uncaged count"), ServerState->Round.HidersRemaining, 2);
                    Next(EStep::Results);
                }
                break;
            case EStep::Results:
                if (AllInPhase(EHousePhase::Results))
                {
                    Test->TestTrue(TEXT("Hunt timeout is a kid win"),
                        ServerState->Round.Result.Contains(TEXT("KIDS WIN")));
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
            RagdollReplication, Stand, Sabotage, StartMantle, Mantle,
            Sneeze, Hunt, Miss, Catch, Hit, ReplicatedCatch, Recover, Caged, Rescue, Results, Reset
        };

        FString StepName() const
        {
            const TCHAR* Names[] = { TEXT("Lobby"), TEXT("role handoff to client"), TEXT("role handoff back to host"), TEXT("Glance"), TEXT("Movement"), TEXT("movement before roll"),
                TEXT("grounded roll"), TEXT("airborne dodge input"), TEXT("landing roll"),
                TEXT("ragdoll replication"), TEXT("standing"), TEXT("sabotage"), TEXT("starting mantle"), TEXT("mantle"), TEXT("sneeze"),
                TEXT("Hunt"), TEXT("projectile miss"), TEXT("wait to recover from stun"), TEXT("exit hiding/throw"),
                TEXT("knockdown replication"), TEXT("20-second recovery"), TEXT("cage deposit"), TEXT("lullaby rescue"), TEXT("Hunt timeout"), TEXT("reset") };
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

        static bool PlaceNearMantle(AHouseHider* Client, AHouseHider* Server, FVector& ExpectedFloor)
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
                if (!Actor->ActorHasTag(TEXT("MantleSurface"))) { continue; }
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
        uint8 Melody[4] = {};
        EStep Step = EStep::Lobby;
        double Started = FPlatformTime::Seconds();
        double StepStarted = Started;
        double PuzzleStartedAt = 0.0;
        FVector InitialLocation = FVector::ZeroVector;
        FVector RollStart = FVector::ZeroVector;
        FVector RollForward = FVector::ForwardVector;
        FVector ExpectedMantleFloor = FVector::ZeroVector;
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
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(850, 0, 51), FRotator::ZeroRotator) : nullptr;
    AHouseHider* Helper = World->SpawnActor<AHouseHider>(FVector(285, 65, 51), FRotator::ZeroRotator);
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(730, 0, 145), FRotator::ZeroRotator) : nullptr;
    if (!Cage || !Kid || !Helper || !Mom)
    {
        AddError(TEXT("Could not spawn the playpen test actors"));
        return false;
    }
    World->SetBegunPlay(true);
    Kid->DispatchBeginPlay();
    Mom->DispatchBeginPlay();
    Cage->DispatchBeginPlay();

    const UAnimSequence* Carry = LoadObject<UAnimSequence>(nullptr,
        TEXT("/Game/House/Animation/A_MomCarryUpperBody.A_MomCarryUpperBody"));
    TestTrue(TEXT("Mom's carry loop is a valid local-space additive pose"),
        Carry && Carry->IsValidAdditive() && Carry->GetAdditiveAnimType() == AAT_LocalSpaceBase);
    const UAnimSequence* Lift = LoadObject<UAnimSequence>(nullptr,
        TEXT("/Game/FreeSampleAnimationSet/Animations/LiftSet/Mannequin/InPlace/Lightweight/02/R/A_Lift_Light_PickUp_0cm_02_R.A_Lift_Light_PickUp_0cm_02_R"));
    TestTrue(TEXT("Mom can lift without moving her collision capsule"), Lift && !Lift->HasRootMotion());

    auto Advance = [World](int32 Steps, float Delta = .1f)
    {
        for (int32 Step = 0; Step < Steps; ++Step)
        {
            World->Tick(LEVELTICK_All, Delta);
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
    Kid->Crouch();
    TestTrue(TEXT("Crouch input requests the native networked crouch"), KidMovement->bWantsToCrouch);
    KidMovement->Crouch();
    TestTrue(TEXT("Crouch shrinks the capsule and limits walking speed"), Kid->bIsCrouched &&
        FMath::IsNearlyEqual(Kid->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 32.f) &&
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

    Kid->SetActorLocation({850, 0, 51}, false, nullptr, ETeleportType::TeleportPhysics);
    if (!TestTrue(TEXT("Recovered baby can be knocked down again"), Kid->KnockDown()))
    {
        return false;
    }
    Mom->HandleCarryInteraction();
    if (!TestTrue(TEXT("Mom picks up the downed baby"), Mom->CarriedKid == Kid && Kid->Detention == EHouseDetention::Carried))
    {
        return false;
    }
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
        const FVector Hands = (MomBody->GetSocketLocation(TEXT("LeftHand")) + MomBody->GetSocketLocation(TEXT("RightHand"))) * .5;
        const FVector Torso = (BabyBody->GetSocketLocation(BabySpine) + BabyBody->GetSocketLocation(BabyHips)) * .5;
        const FVector Support = Hands + Mom->GetActorForwardVector() * 15 + FVector(0, 0, 11);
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

    Mom->GetCharacterMovement()->StopMovementImmediately();
    Mom->SetActorLocationAndRotation({224, -60, 145}, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
    EvaluateCarry(1.f / 60.f);
    Mom->HandleCarryInteraction();
    if (!TestTrue(TEXT("Using the gate deposits the carried baby"),
        !Mom->CarriedKid && Kid->Detention == EHouseDetention::Caged && Cage->HasPrisoner()))
    {
        return false;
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
    uint8 Notes[4];
    const double StartedAt = State->GetServerWorldTimeSeconds();
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const double CueTime = StartedAt + 0.85 * (Index + 0.25);
        const FString Cue = Cage->PuzzlePrompt(*Helper, CueTime);
        Notes[Index] = Cue.EndsWith(TEXT("MOON")) ? 1 : Cue.EndsWith(TEXT("STAR")) ? 2 : 3;
        const FHouseLockVisual Visual = Cage->LockVisual(CueTime);
        TestTrue(TEXT("Each teaching note highlights its matching button"), Visual.Note == Notes[Index] && Visual.Pulse > .9f);
    }
    Advance(37);
    Cage->SubmitNote(*Helper, Notes[0] % 3 + 1);
    TestTrue(TEXT("An incorrect note keeps the cage locked and replays the cue"), Cage->HasPrisoner() &&
        Cage->PuzzlePrompt(*Helper, State->GetServerWorldTimeSeconds()).StartsWith(TEXT("Watch")));
    TestTrue(TEXT("The wrong button flashes and resets progress"), Cage->LockVisual(State->GetServerWorldTimeSeconds()).bWrong);
    Advance(37);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Notes); ++Index)
    {
        Cage->SubmitNote(*Helper, Notes[Index]);
        if (Index + 1 < UE_ARRAY_COUNT(Notes))
        {
            const FHouseLockVisual Visual = Cage->LockVisual(State->GetServerWorldTimeSeconds());
            TestTrue(TEXT("Correct notes depress their button and advance progress"),
                Visual.Note == Notes[Index] && !Visual.bWrong && Visual.Progress == Index + 1);
        }
    }
    TestEqual(TEXT("The correct melody frees the baby"), Kid->Detention, EHouseDetention::Free);
    TestTrue(TEXT("The freed baby emerges on the lock side"), Kid->GetActorLocation().X > 155);
    if (const USceneComponent* Gate = FindObject<USceneComponent>(Cage, TEXT("Gate")))
    {
        Advance(1);
        Cage->Tick(.1f);
        TestTrue(TEXT("The gate is partway up during the opening animation"),
            Gate->GetRelativeLocation().Z > 0 && Gate->GetRelativeLocation().Z < 165);
        Advance(3);
        Cage->Tick(.1f);
        TestTrue(TEXT("The gate clears the exit for the rescue hop"), Gate->GetRelativeLocation().Z >= 165);
        Advance(24);
        Cage->Tick(.1f);
        TestTrue(TEXT("The gate settles back into its closed position"), Gate->GetRelativeLocation().Z < .1);
    }
    else
    {
        AddError(TEXT("Could not find the animated gate component"));
    }
    Kid->SetActorLocation({850, 0, 51}, false, nullptr, ETeleportType::TeleportPhysics);
    Mom->SetActorLocationAndRotation({730, 0, 145}, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
    if (TestTrue(TEXT("A baby can be lifted again after rescue"), Kid->KnockDown()))
    {
        Mom->HandleCarryInteraction();
        Advance(8);
        Mom->SetActorLocationAndRotation({246, 62, 145}, FRotator(0, -150, 0), false, nullptr, ETeleportType::TeleportPhysics);
        EvaluateCarry(1.f / 60.f);
        if (TestTrue(TEXT("The front seat can receive a baby from an angled approach"), Kid->EnterCage({63, 0, 0}, Cage->GetActorTransform())))
        {
            const FString FrontIntersection = CheckSetDown();
            TestTrue(FString::Printf(TEXT("Front seat clears the playpen pieces at 60 Hz (%s)"), *FrontIntersection), FrontIntersection.IsEmpty());
        }
    }
    return true;
}

#endif
