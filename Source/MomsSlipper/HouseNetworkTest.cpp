#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/LightComponentBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Light.h"
#include "Engine/SkyLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseController.h"
#include "HouseLobbyStage.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseDisguise.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseGameplayHud.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseMischief.h"
#include "HousePlayTest.h"
#include "HousePlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HouseProp.h"
#include "HouseRoundEndWidget.h"
#include "HouseSeeker.h"
#include "HouseSlapstick.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseSpotAnimatorComponent.h"
#include "HouseSpringArmComponent.h"
#include "HouseTalker.h"
#include "HouseTestWorld.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/AutomationEditorCommon.h"
#include "TimerManager.h"

/** Leaves a running round the way a quitting Mom does, without dropping a test client. */
struct FHouseNetworkTestAccess
{
    static void ReturnToLobby(AHouseGameMode& Mode) { Mode.ReturnToLobby(FString()); }
};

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

    class FDriveHouseRound final : public IAutomationLatentCommand
    {
    public:
        explicit FDriveHouseRound(FAutomationTestBase* InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() - Started > 540)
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
            auto EveryHud = [Server, &Clients](TFunctionRef<bool(const SHouseGameplayHUD&)> Check)
            {
                for (UWorld* World : {Server, Clients[0], Clients[1]})
                {
                    const APlayerController* Player = World->GetFirstPlayerController();
                    const AHouseHUD* HUD = Player ? Cast<AHouseHUD>(Player->GetHUD()) : nullptr;
                    if (!HUD || !HUD->GetGameplayWidget()) { return false; }
                    HUD->GetGameplayWidget()->Refresh(0.001f);
                    if (!Check(*HUD->GetGameplayWidget())) { return false; }
                }
                return true;
            };
            auto PipEverywhere = [&EveryHud, KidState](const EHouseKidStatus Status)
            {
                return EveryHud([KidState, Status](const SHouseGameplayHUD& Shown)
                {
                    const FHouseKidPip* Pip = Shown.GetView().FindKid(KidState->GetPlayerId());
                    return Shown.GetView().bVisible && Shown.GetView().Kids.Num() == 2 && Pip && Pip->Status == Status;
                });
            };
            auto NewsEverywhere = [&EveryHud](const TCHAR* Words)
            {
                return EveryHud([Words](const SHouseGameplayHUD& Shown)
                {
                    return Shown.GetEventPill().GetLine() == Words;
                });
            };
            AHouseSeeker* Mom = Cast<AHouseSeeker>(Host->GetPawn());

            switch (Step)
            {
            case EStep::Lobby:
                Test->TestEqual(TEXT("Host is Mom"), HostState->HouseRole, EHouseRole::Seeker);
                Test->TestEqual(TEXT("Joined player is a kid"), KidState->HouseRole, EHouseRole::Hider);
                bBabyVoice = !ServerState->bBabyVoicePitch;
                Host->LobbyToggleBabyVoice();
                bChaosWasOn = ServerState->GetChaos()->AreEventsEnabled();
                CastChecked<AHouseController>(Kid)->LobbyToggleChaosEvents();
                Test->TestEqual(TEXT("Only the host can toggle chaos events"), Clients[0]->GetGameState<AHouseGameState>()->GetChaos()->AreEventsEnabled(), bChaosWasOn);
                Host->LobbyToggleChaosEvents();
                Next(EStep::LobbyEmote);
                break;
            case EStep::LobbyEmote:
                if (!bPressedEmote && FPlatformTime::Seconds() - StepStarted > 1.0)
                {
                    CastChecked<AHouseController>(Kid)->RequestEmote(EHouseEmote::VictoryDance);
                    bPressedEmote = true;
                }
                if (bPressedEmote && AllPosersEmote(Server, Clients))
                {
                    Test->TestTrue(TEXT("A client's lobby emote reached everyone"), true);
                    Test->TestEqual(TEXT("The host's baby voice setting reached the client"),
                        Clients[0]->GetGameState<AHouseGameState>()->bBabyVoicePitch, bBabyVoice);
                    for (UWorld* Client : Clients)
                    {
                        Test->TestEqual(TEXT("The host's chaos events setting reached the client"),
                            UHouseChaosEventComponent::Get(Client)->AreEventsEnabled(), !bChaosWasOn);
                    }
                    bPressedEmote = false;
                    CheckLobbyStages(Server, Clients);
                    Host->LobbyToggleBabyVoice();
                    Host->LobbyToggleChaosEvents();
                    // Off for now, so a random event cannot land in the middle of the other steps.
                    ServerState->GetChaos()->SetEventsEnabled(false);
                    Next(EStep::LobbyToot);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 8.0)
                {
                    Test->AddError(TEXT("A client's lobby emote did not show for everyone."));
                    return true;
                }
                break;
            case EStep::LobbyToot:
                if (!bPressedEmote && FPlatformTime::Seconds() - StepStarted > HouseEmoteTuning::TootIntervalSeconds + 0.2)
                {
                    CastChecked<AHouseController>(Kid)->RequestEmote(EHouseEmote::Toot);
                    bPressedEmote = true;
                }
                // The cupboard makes puffs of its own a few seconds in, so the player's emote has to have arrived too.
                if (AllStages(Server, Clients, [KidId = KidState->GetPlayerId()](const AHouseLobbyStage& Stage)
                    {
                        const AHousePlayerState* Player = FindPlayer(*Stage.GetWorld(), KidId);
                        return Player && Player->EmoteEvent.Emote == EHouseEmote::Toot && Stage.CountPuffs() > 0;
                    }))
                {
                    Test->TestTrue(TEXT("A client's lobby toot leaves a cloud on everyone's stage"), true);
                    bPressedEmote = false;
                    Host->LobbyAssignMom(KidState->GetPlayerId());
                    Next(EStep::RoleHandoffToClient);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 4.0)
                {
                    Test->AddError(TEXT("A client's lobby toot did not show for everyone."));
                    return true;
                }
                break;
            case EStep::RoleHandoffToClient:
                if (HostState->HouseRole == EHouseRole::Hider && KidState->HouseRole == EHouseRole::Seeker &&
                    AllStages(Server, Clients, [KidId = KidState->GetPlayerId()](const AHouseLobbyStage& Stage)
                    {
                        return Stage.CountTroupe() == 3 && Stage.IsMomOnStage(FindPlayer(*Stage.GetWorld(), KidId));
                    }))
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
                    ServerState->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 2.f;
                    Mode->ChaosSeconds = 26.f;
                    Mode->HuntSeconds = 232.f;
                    Host->LobbyStartRound();
                    Next(EStep::Glance);
                }
                break;
            case EStep::Glance:
                if (AllInPhase(EHousePhase::Glance))
                {
                    Test->TestNull(TEXT("Kids have no pawn in Glance"), Kid->GetPawn());
                    Test->TestNull(TEXT("Mom uses a camera in Glance"), Host->GetPawn());
                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        Test->TestEqual(TEXT("The lobby stage is struck when the round starts"), CountActors<AHouseLobbyStage>(World), 0);
                        Test->TestTrue(TEXT("Only Mom looks into the house from above, without its roof"), IsLidOn(World) == (World != Server));
                    }
                    Next(EStep::Movement);
                }
                break;
            case EStep::Movement:
                // The roof comes back together with Mom's camera, up to a frame after the phase.
                if (AllInPhase(EHousePhase::Chaos) && KidPawn && ServerKid && OtherClientKid && IsLidOn(Server))
                {
                    Test->TestEqual(TEXT("Two kids spawned"), ServerState->Round.HidersRemaining, 2);
                    Test->TestNull(TEXT("Mom is held out of the room during Chaos"), Host->GetPawn());
                    CastChecked<AHouseController>(Kid)->RequestEmote(EHouseEmote::Toot);
                    for (const AHouseHider* Seen : {KidPawn, ServerKid, OtherClientKid})
                    {
                        const USkeletalMeshComponent* Body = Seen->GetVisibleBody();
                        UMaterialInstanceDynamic* Dye = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Body->GetMaterialIndex(TEXT("Material_0"))));
                        Test->TestTrue(TEXT("The kid wears their lobby colour in the round, on every machine"),
                            Dye && Dye->K2_GetVectorParameterValue(TEXT("Color")).Equals(HouseKidColors::Get(KidState->ColorIndex), 0.01f));
                    }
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
                    Next(EStep::Emotes);
                }
                break;
            case EStep::Emotes:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    const FKey Keys[] = {EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven};
                    const FKey Key = Keys[EmoteIndex];
                    const EHouseEmote Emote = AHouseController::EmoteForKey(Key);
                    const double Elapsed = FPlatformTime::Seconds() - StepStarted;
                    if (!bPressedEmote && Elapsed > .35 && KidPawn->CanEmote())
                    {
                        SendKey(Kid, Key, IE_Pressed);
                        SendKey(Kid, Key, IE_Released);
                        bPressedEmote = true;
                    }
                    else if (bPressedEmote && KidPawn->GetActiveEmote() == Emote && ServerKid->GetActiveEmote() == Emote &&
                        OtherClientKid->GetActiveEmote() == Emote)
                    {
                        Test->TestTrue(FString::Printf(TEXT("Emote key %s plays on the owner, the host and another client"), *Key.ToString()), true);
                        bPressedEmote = false;
                        if (++EmoteIndex < UE_ARRAY_COUNT(Keys))
                        {
                            Next(EStep::Emotes);
                            break;
                        }
                        InitialLocation = ServerKid->GetActorLocation();
                        SendKey(Kid, EKeys::W, IE_Pressed);
                        Next(EStep::EmoteCancel);
                    }
                    else if (Elapsed > 4.0)
                    {
                        Test->AddError(FString::Printf(TEXT("Emote key %s did not play everywhere"), *Key.ToString()));
                        return true;
                    }
                }
                break;
            case EStep::EmoteCancel:
                if (KidPawn && ServerKid && OtherClientKid && KidPawn->GetActiveEmote() == EHouseEmote::None &&
                    ServerKid->GetActiveEmote() == EHouseEmote::None && OtherClientKid->GetActiveEmote() == EHouseEmote::None)
                {
                    const double Travelled = FVector::Dist2D(InitialLocation, OtherClientKid->GetActorLocation());
                    Test->TestTrue(FString::Printf(TEXT("Walking drops the T-pose on every machine within a step (%.0f cm)"), Travelled),
                        Travelled < 90.0);
                    Next(EStep::StartGroundedRoll);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 2.0)
                {
                    Test->AddError(TEXT("The T-pose kept playing while the kid walked."));
                    return true;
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
                    SendKey(Kid, EKeys::C, IE_Pressed);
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
                        HousePlayTest::PlaceNearMantle(KidPawn, ServerKid, TEXT("Living sofa | seat collision"), ExpectedMantleFloor)))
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
                    KidPawn->SetActorRotation((ExpectedMantleFloor - KidPawn->GetActorLocation()).GetSafeNormal2D().Rotation());
                    if (!Test->TestTrue(TEXT("The mantle starts at once on the kid's own machine"), KidPawn->TryMantle()) ||
                        !Test->TestEqual(TEXT("The mantle entered flying movement"), KidPawn->GetCharacterMovement()->MovementMode.GetValue(), MOVE_Flying))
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
                            HousePlayTest::PlaceNearMantle(KidPawn, ServerKid, TEXT("Living coffee table | top"), ExpectedMantleFloor)))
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
                    if (!Test->TestNotNull(TEXT("The other client has the hidden kid's talker"), OtherClientKid ? OtherClientKid->GetTalker() : nullptr))
                    {
                        return true;
                    }
                    // Automation has no microphone, so stand in for the amplitude the voice packets carry.
                    OtherClientKid->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
                    Next(EStep::HiddenVoice);
                }
                break;
            case EStep::HiddenVoice:
                if (OtherClientKid && OtherClientKid->HideSpot && OtherClientKid->HideSpot->SpotAnimator->GetVoiceShake() > .6f)
                {
                    Test->TestNotEqual(TEXT("The other client hears the hidden kid muffled"),
                        OtherClientKid->GetTalker()->GetVoiceSpace(), EHouseVoice::Open);
                    OtherClientKid->GetTalker()->TestAmplitude.Reset();
                    Next(EStep::Hunt);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 4.0)
                {
                    Test->AddError(TEXT("The hiding spot did not rattle with the hidden kid's voice on the other client."));
                    return true;
                }
                break;
            case EStep::Hunt:
                if (AllInPhase(EHousePhase::Hunt) && Mom && Mom->Slipper && ServerKid && !ServerKid->SneezeKey)
                {
                    Test->TestEqual(TEXT("Mom spawns with a speed advantage"), Mom->GetCharacterMovement()->MaxWalkSpeed,
                        ServerKid->GetCharacterMovement()->MaxWalkSpeed * 1.5f);
                    Host->SetControlRotation(FRotator(0, -90, 0));
                    Next(EStep::MomEmote);
                }
                break;
            case EStep::MomEmote:
                if (Mom && !bPressedEmote && Mom->CanEmote())
                {
                    SendKey(Host, EKeys::Five, IE_Pressed);
                    SendKey(Host, EKeys::Five, IE_Released);
                    bPressedEmote = true;
                }
                else if (Mom && bPressedEmote)
                {
                    const TActorIterator<AHouseSeeker> ClientMom(Clients[0]);
                    if (ClientMom && ClientMom->GetActiveEmote() == EHouseEmote::FloorFlop && Mom->GetActiveEmote() == EHouseEmote::FloorFlop)
                    {
                        Test->TestTrue(TEXT("Mom's finger-wag plays for the kids"), true);
                        bPressedEmote = false;
                        SendKey(Host, EKeys::LeftMouseButton, IE_Pressed);
                        Next(EStep::Miss);
                        break;
                    }
                }
                if (FPlatformTime::Seconds() - StepStarted > 5.0)
                {
                    Test->AddError(TEXT("Mom's finger-wag did not play during the hunt."));
                    return true;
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
                if (KidPawn && ServerKid && KidPawn->Detention == EHouseDetention::Downed && KidPawn->bRagdoll &&
                    PipEverywhere(EHouseKidStatus::Down))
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
                    KidState->bCaught && PipEverywhere(EHouseKidStatus::Caged))
                {
                    if (!bPressedEmote && KidPawn->CanEmote() && ServerKid->CanEmote())
                    {
                        SendKey(Kid, EKeys::Four, IE_Pressed);
                        SendKey(Kid, EKeys::Four, IE_Released);
                        bPressedEmote = true;
                    }
                    if (OtherClientKid->GetActiveEmote() != EHouseEmote::PointAndLaugh)
                    {
                        if (FPlatformTime::Seconds() - StepStarted > 12.0)
                        {
                            Test->AddError(TEXT("The caged baby could not laugh from inside the playpen."));
                            return true;
                        }
                        break;
                    }
                    bPressedEmote = false;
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
                        const FLullabyLockRepState& Data = ClientCage->GetLockData();
                        if (Data.State == EPlaypenLockState::ShowingCues && ClientCage->GetActiveRescuer() == Friend)
                        {
                            bSawClientShowingCues = true;
                        }
                        if (Data.State == EPlaypenLockState::AwaitingInput && ClientCage->GetActiveRescuer() == Friend && Data.Sequence.Num() == 3)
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
                        const FLullabyLockRepState& Data = ClientCage->GetLockData();
                        if (Data.SequenceGenerationId > WrongSequenceGeneration &&
                            Data.State == EPlaypenLockState::AwaitingInput &&
                            ClientCage->GetActiveRescuer() == Friend && Data.Sequence.Num() == 3)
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
                if (ServerKid && KidPawn && ServerKid->Detention == EHouseDetention::Free && KidPawn->Detention == EHouseDetention::Free &&
                    PipEverywhere(EHouseKidStatus::Free) && NewsEverywhere(TEXT("PLAYPEN UNLOCKED!")))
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
                    PlaceKid(KidPawn, ServerKid, LegoPlace + FVector(0, -80, KidFloorZ()));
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
                    PlaceMom(Mom, FVector(520, -520, MomFloorZ()));

                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        const int32 Buckets = CountActors<AHouseLegoBucket>(World);
                        const int32 Toys = CountActors<AHouseSqueakyToy>(World);
                        Test->TestTrue(FString::Printf(TEXT("3-4 Lego buckets are out on every machine (%d)"), Buckets), Buckets >= 3 && Buckets <= 4);
                        Test->TestTrue(FString::Printf(TEXT("3-4 squeaky toys are out on every machine (%d)"), Toys), Toys >= 3 && Toys <= 4);
                        const int32 Snacks = CountActors<AHouseSnack>(World), Decoys = CountActors<AHouseDecoy>(World);
                        Test->TestTrue(FString::Printf(TEXT("3-4 snacks and 1-2 decoys are out on every machine (%d, %d)"), Snacks, Decoys),
                            Snacks >= 3 && Snacks <= 4 && Decoys >= 1 && Decoys <= 2);
                        Test->TestEqual(TEXT("Six noisy appliances on every machine"), CountActors<AHouseAppliance>(World), 6);
                    }
                    bool bUp = false, bDown = false;
                    for (TActorIterator<AHouseLegoBucket> It(Server); It; ++It)
                    {
                        (It->GetActorLocation().Z > SecondFloorZ - 50.0 ? bUp : bDown) = true;
                    }
                    Test->TestTrue(TEXT("Lego buckets are out on both floors"), bUp && bDown);
                    CheckMischiefPlacement(Server, *ServerKid, *Mom);
                    // A bucket in a known place, so the rest of the test does not depend on the shuffle.
                    Server->SpawnActor<AHouseLegoBucket>(LegoPlace, FRotator::ZeroRotator);
                    bPressedMischief = false;
                    Next(EStep::MischiefGrab);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 6.0)
                {
                    Test->AddError(TEXT("Correct remote 1/2/3 sequence did not free the captive across server and client."));
                    return true;
                }
                break;
            case EStep::MischiefGrab:
                if (KidPawn && !bPressedMischief && KidPawn->FindNearbyMischief() == FindAt<AHouseLegoBucket>(Clients[0], LegoPlace) &&
                    KidPawn->FindNearbyMischief())
                {
                    TapKey(Kid, EKeys::E);
                    bPressedMischief = true;
                }
                if (KidPawn && OtherClientKid && ServerKid && ServerKid->bHasLegos && KidPawn->bHasLegos && OtherClientKid->bHasLegos &&
                    !FindAt<AHouseLegoBucket>(Clients[1], LegoPlace))
                {
                    Test->TestTrue(TEXT("A remote kid's Lego bucket pickup reached everyone"), true);
                    TapKey(Kid, EKeys::G);
                    Next(EStep::MischiefSpill);
                }
                else if (MischiefTimedOut(TEXT("E did not pick up the Lego bucket on every machine."))) { return true; }
                break;
            case EStep::MischiefSpill:
                {
                    const AHouseLegoPatch* Here = FindAt<AHouseLegoPatch>(Clients[0], LegoPlace, 200.0);
                    const AHouseLegoPatch* There = FindAt<AHouseLegoPatch>(Clients[1], LegoPlace, 200.0);
                    // Long enough for the bricks to be live under the kid who spilled them.
                    if (Here && There && KidPawn && FPlatformTime::Seconds() - StepStarted > 1.2)
                    {
                        Test->TestTrue(FString::Printf(TEXT("The spill is bright with bricks on both clients (%d and %d)"), Here->GetBrickCount(), There->GetBrickCount()),
                            Here->GetBrickCount() > 25 && Here->GetBrickCount() == There->GetBrickCount());
                        Test->TestFalse(TEXT("G emptied the bucket"), KidPawn->bHasLegos);
                        Test->TestFalse(TEXT("Kids are immune to the Lego they stand in"), Here->HasScattered());
                        MomBaseSpeed = Mom->GetCharacterMovement()->MaxWalkSpeed;
                        PlaceMom(Mom, Here->GetActorLocation() + FVector(60, 0, MomFloorZ()));
                        bSawScatter = false;
                        Next(EStep::MischiefHop);
                    }
                    else if (MischiefTimedOut(TEXT("G did not spill the Lego on every client."))) { return true; }
                }
                break;
            case EStep::MischiefHop:
                {
                    int32 Hopping = 0;
                    int32 Scattered = 0;
                    for (UWorld* Client : Clients)
                    {
                        const AHouseSeeker* Seen = FindMom(Client);
                        const AHouseLegoPatch* Patch = FindAt<AHouseLegoPatch>(Client, LegoPlace, 200.0);
                        Hopping += Seen && Seen->IsLegoHopping(HouseMischief::ServerNow(Client)) ? 1 : 0;
                        Scattered += Patch && Patch->HasScattered() ? 1 : 0;
                    }
                    bSawScatter |= Scattered == 2;
                    if (Hopping == 2 && bSawScatter)
                    {
                        const double Now = HouseMischief::ServerNow(Server);
                        Test->TestTrue(TEXT("Mom's Lego hop reached both clients"), Mom->IsLegoHopping(Now));
                        Test->TestTrue(TEXT("Mom fumbles the slipper while she hops"), Mom->IsLegoFumbling(Now) && !Mom->IsSlipperReady(Now));
                        Test->TestTrue(TEXT("The hop slows Mom by 45%"), FMath::IsNearlyEqual(Mom->GetCharacterMovement()->MaxWalkSpeed,
                            MomBaseSpeed * HouseMischiefTuning::LegoSlowMultiplier, 1.f));
                        if (const AHouseAppliance* Tv = FindAt<AHouseAppliance>(Server, TelevisionPlace))
                        {
                            PlaceKid(KidPawn, ServerKid, FVector(Tv->GetInteractPoint().X, Tv->GetInteractPoint().Y - 90.0, KidFloorZ()));
                            PlaceMom(Mom, FVector(520, -520, MomFloorZ()));
                            bPressedMischief = false;
                            Next(EStep::MischiefTurnOn);
                        }
                        else
                        {
                            Test->AddError(TEXT("The living room TV is missing. Run Scripts/place_mischief.py."));
                            return true;
                        }
                    }
                    else if (MischiefTimedOut(TEXT("Mom's Lego hop did not reach both clients."))) { return true; }
                }
                break;
            case EStep::MischiefTurnOn:
            case EStep::MischiefTurnOff:
                {
                    const bool bTurningOn = Step == EStep::MischiefTurnOn;
                    int32 Running = 0;
                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        const AHouseAppliance* Tv = FindAt<AHouseAppliance>(World, TelevisionPlace);
                        Running += Tv && Tv->IsRunning() && Tv->IsShowingRunning() ? 1 : 0;
                    }
                    if (bTurningOn)
                    {
                        if (KidPawn && !bPressedMischief && KidPawn->FindNearbyMischief() == FindAt<AHouseAppliance>(Clients[0], TelevisionPlace))
                        {
                            TapKey(Kid, EKeys::E);
                            bPressedMischief = true;
                        }
                        if (Running == 3)
                        {
                            Test->TestTrue(TEXT("The TV a remote kid switched on runs, lit, on every machine"), true);
                            AHouseAppliance* Tv = FindAt<AHouseAppliance>(Server, TelevisionPlace);
                            PlaceKid(KidPawn, ServerKid, LegoPlace + FVector(0, -80, KidFloorZ()));
                            PlaceMom(Mom, FVector(Tv->GetInteractPoint().X, Tv->GetInteractPoint().Y - 110.0, MomFloorZ()));
                            Test->TestTrue(TEXT("Mom is offered the running TV"), Mom->FindNoisyAppliance() == Tv);
                            TapKey(Host, EKeys::E);
                            Next(EStep::MischiefTurnOff);
                            break;
                        }
                    }
                    else if (Running == 0)
                    {
                        const AHouseAppliance* Tv = FindAt<AHouseAppliance>(Clients[0], TelevisionPlace);
                        Test->TestTrue(TEXT("Mom silenced the TV on every machine, and it is still cooling down"), Tv && !Tv->CanTurnOn());
                        TActorIterator<AHouseSqueakyToy> Toy(Server);
                        if (!Toy)
                        {
                            Test->AddError(TEXT("There is no squeaky toy to tread on."));
                            return true;
                        }
                        ToyPlace = Toy->GetActorLocation();
                        ToySqueaks = Toy->GetSqueakCount();
                        PlaceKid(KidPawn, ServerKid, ToyPlace + FVector(0, 0, KidFloorZ()));
                        Next(EStep::MischiefToy);
                        break;
                    }
                    if (MischiefTimedOut(bTurningOn ? TEXT("E did not switch the TV on for every machine.") : TEXT("Mom's E did not switch the TV off for every machine.")))
                    {
                        return true;
                    }
                }
                break;
            case EStep::MischiefToy:
                {
                    const AHouseSqueakyToy* Here = FindAt<AHouseSqueakyToy>(Clients[0], ToyPlace);
                    const AHouseSqueakyToy* There = FindAt<AHouseSqueakyToy>(Clients[1], ToyPlace);
                    if (Here && There && Mom && Here->GetSqueakCount() != ToySqueaks && There->GetSqueakCount() != ToySqueaks)
                    {
                        Test->TestTrue(TEXT("A squeaky toy squeaked on both clients under a kid's foot"), true);
                        PlaceKid(KidPawn, ServerKid, FVector(-920, -910, KidFloorZ()));
                        PlaceMom(Mom, FVector(520, -520, MomFloorZ()));
                        Next(EStep::MomLivingRoomRoute);
                    }
                    else if (MischiefTimedOut(TEXT("The squeaky toy did not squeak on both clients."))) { return true; }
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
                        UpstairsSpots += Spot->GetActorLocation().Z > SecondFloorZ && !Spot->IsBed() ? 1 : 0;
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
                    UHouseChaosEventComponent* Chaos = ServerState->GetChaos();
                    Test->TestTrue(TEXT("With chaos events off, no event is scheduled"), Chaos->GetScheduledSecondsLeft() <= 0.f &&
                        Chaos->GetState().Event == EHouseChaosEvent::None);
                    for (UWorld* World : {Server, Clients[0], Clients[1]}) { HouseLights.Add(MeasureLights(World)); }
                    PlaceKid(KidPawn, ServerKid, FVector(-920, -910, KidFloorZ()));
                    PlaceMom(Mom, FVector(-267, -170, MomFloorZ()));
                    Test->TestTrue(TEXT("The power goes out"), Chaos->StartEvent(EHouseChaosEvent::PowerOutage));
                    Test->TestFalse(TEXT("Only one event runs at a time"), Chaos->StartEvent(EHouseChaosEvent::PhoneCall));
                    Next(EStep::ChaosOutage);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 50.0)
                {
                    Test->AddError(FString::Printf(TEXT("The remote kid stopped at upstairs loop point %d"), RoutePoint));
                    return true;
                }
                break;
            case EStep::ChaosOutage:
                {
                    int32 Dark = 0;
                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        const AHouseSeeker* Seen = FindMom(World);
                        Dark += UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() >= 1.f && Seen && Seen->IsFlashlightOn() && KidsGlow(World, 1.f) ? 1 : 0;
                    }
                    if (Dark == 3)
                    {
                        for (int32 Index = 0; Index < 3; ++Index)
                        {
                            UWorld* World = Index == 0 ? Server : Clients[Index - 1];
                            const FHouseLights Lights = MeasureLights(World);
                            Test->TestTrue(FString::Printf(TEXT("Machine %d: every lamp is out and only moonlight is left (%d of %d lit, %.0f%%)"),
                                Index, Lights.Lit, HouseLights[Index].Lit, 100.0 * Lights.Total / HouseLights[Index].Total),
                                HouseLights[Index].Lit > 20 && Lights.Lit <= 2 && Lights.Total < HouseLights[Index].Total * 0.02 && Lights.Bulbs == 0.f);
                        }
                        Test->TestTrue(TEXT("The blackout lasts 18 seconds"), ServerState->GetChaos()->GetEventSecondsLeft() > 12.f &&
                            ServerState->GetChaos()->GetEventSecondsLeft() < 17.f);
                        ServerState->GetChaos()->FinishEvent();
                        Next(EStep::ChaosOutageOver);
                    }
                    else if (MischiefTimedOut(TEXT("The blackout, flashlight and pajama glow did not show on every machine."))) { return true; }
                }
                break;
            case EStep::ChaosOutageOver:
                {
                    int32 Restored = 0;
                    for (int32 Index = 0; Index < 3; ++Index) { Restored += IsLitNormally(Index == 0 ? Server : Clients[Index - 1], HouseLights[Index]) ? 1 : 0; }
                    if (Restored == 3)
                    {
                        Test->TestTrue(TEXT("Every light came back exactly as it was, on every machine"), true);
                        Test->TestTrue(TEXT("The floor turns to Lego"), ServerState->GetChaos()->StartEvent(EHouseChaosEvent::FloorIsLego));
                        bPressedMischief = false;
                        Next(EStep::ChaosLego);
                    }
                    else if (MischiefTimedOut(TEXT("The lights, flashlight or glow did not reset after the blackout."))) { return true; }
                }
                break;
            case EStep::ChaosLego:
                {
                    const int32 Here = CountActors<AHouseLegoPatch>(Clients[0]);
                    if (!bPressedMischief && Here >= 5 && CountActors<AHouseLegoPatch>(Clients[1]) == Here && FPlatformTime::Seconds() - StepStarted > 1.2)
                    {
                        Test->TestTrue(FString::Printf(TEXT("5-6 patches cover the hallways (%d)"), Here), Here <= 6 && CountActors<AHouseLegoPatch>(Server) == Here);
                        bool bUp = false, bDown = false, bLanding = false, bGlow = true;
                        const AHouseLegoPatch* Under = nullptr;
                        for (TActorIterator<AHouseLegoPatch> It(Clients[1]); It; ++It)
                        {
                            const FVector Place = It->GetActorLocation();
                            bUp |= Place.Z > SecondFloorZ - 50.0;
                            bDown |= Place.Z < 50.0;
                            bLanding |= FMath::Abs(Place.Z - 350.0) < 20.0;
                            bGlow &= It->IsGlowing();
                            if (Place.Z < 50.0) { Under = *It; }
                        }
                        Test->TestTrue(TEXT("Lego is on both floors and the stair landing, and it glows"), bUp && bDown && bLanding && bGlow && Under);
                        if (!Under) { return true; }
                        PlaceMom(Mom, Under->GetActorLocation() + FVector(0, 0, MomFloorZ()));
                        bPressedMischief = true;
                    }
                    const AHouseSeeker* Seen = FindMom(Clients[1]);
                    if (bPressedMischief && Seen && Seen->IsLegoHopping(HouseMischief::ServerNow(Clients[1])))
                    {
                        Test->TestTrue(TEXT("Mom hops on the event's Lego"), true);
                        ServerState->GetChaos()->FinishEvent();
                        PlaceMom(Mom, FVector(520, -520, MomFloorZ()));
                        Next(EStep::ChaosLegoOver);
                    }
                    else if (MischiefTimedOut(TEXT("The Lego floor did not appear and trip Mom on every machine."))) { return true; }
                }
                break;
            case EStep::ChaosLegoOver:
                if (CountActors<AHouseLegoPatch>(Server) + CountActors<AHouseLegoPatch>(Clients[0]) + CountActors<AHouseLegoPatch>(Clients[1]) == 0)
                {
                    Test->TestTrue(TEXT("A piñata arrives"), ServerState->GetChaos()->StartEvent(EHouseChaosEvent::CandyDelivery));
                    bPressedMischief = false;
                    Next(EStep::ChaosCandy);
                }
                else if (MischiefTimedOut(TEXT("The Lego stayed after its event."))) { return true; }
                break;
            case EStep::ChaosCandy:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    if (!bPressedMischief && CountActors<AHouseSugarCandy>(Clients[0]) == 3 && CountActors<AHouseSugarCandy>(Clients[1]) == 3)
                    {
                        const AHouseSugarCandy* Candy = *TActorIterator<AHouseSugarCandy>(Server);
                        const AHouseCage* ServerCage = AHouseCage::FindAny(Server);
                        Test->TestTrue(TEXT("The candies land near the playpen"), ServerCage && FVector::Dist2D(Candy->GetActorLocation(), ServerCage->GetActorLocation()) < 700.0);
                        Test->TestEqual(TEXT("The piñata hangs on both clients"), CountActors<AHousePinata>(Clients[0]) + CountActors<AHousePinata>(Clients[1]), 2);
                        if (FVector::Dist2D(ServerKid->GetActorLocation(), Candy->GetActorLocation()) > 120.0)
                        {
                            PlaceKid(KidPawn, ServerKid, Candy->GetActorLocation() + FVector(0, -70, KidFloorZ()));
                        }
                        if (Cast<AHouseSugarCandy>(KidPawn->FindNearbyMischief()))
                        {
                            TapKey(Kid, EKeys::E);
                            bPressedMischief = true;
                        }
                    }
                    if (HasBoost(*KidPawn, EHouseBoost::SugarRush) && HasBoost(*ServerKid, EHouseBoost::SugarRush) && HasBoost(*OtherClientKid, EHouseBoost::SugarRush) &&
                        CountActors<AHouseSugarCandy>(Clients[1]) == 2 && IsNearSpeed(*KidPawn, 520.f * HouseChaosTuning::SugarRushMultiplier) &&
                        IsNearSpeed(*ServerKid, 520.f * HouseChaosTuning::SugarRushMultiplier))
                    {
                        Test->TestTrue(TEXT("A remote kid's Sugar Rush is 35% faster and everyone knows about it"), true);
                        ServerState->GetChaos()->FinishEvent();
                        Next(EStep::ChaosCandyOver);
                    }
                    else if (MischiefTimedOut(TEXT("E did not eat the candy on every machine."))) { return true; }
                }
                break;
            case EStep::ChaosCandyOver:
                if (CountEventProps(Server) + CountEventProps(Clients[0]) + CountEventProps(Clients[1]) == 0)
                {
                    Test->TestTrue(TEXT("The phone rings"), ServerState->GetChaos()->StartEvent(EHouseChaosEvent::PhoneCall));
                    bPressedMischief = false;
                    Next(EStep::ChaosPhoneKid);
                }
                else if (MischiefTimedOut(TEXT("Candy or piñata stayed after the event."))) { return true; }
                break;
            case EStep::ChaosPhoneKid:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    const TActorIterator<AHouseEventPhone> Phone(Server);
                    if (!bPressedMischief && Phone && CountActors<AHouseEventPhone>(Clients[0]) == 1 && CountActors<AHouseEventPhone>(Clients[1]) == 1)
                    {
                        if (FVector::Dist2D(ServerKid->GetActorLocation(), Phone->GetActorLocation()) > 5.0)
                        {
                            PlaceKid(KidPawn, ServerKid, Phone->GetActorLocation() + FVector(0, 0, KidFloorZ()));
                        }
                        else if (Cast<AHouseEventPhone>(KidPawn->FindNearbyMischief()))
                        {
                            TapKey(Kid, EKeys::E);
                            bPressedMischief = true;
                        }
                    }
                    if (HasBoost(*KidPawn, EHouseBoost::PhonePrank) && HasBoost(*ServerKid, EHouseBoost::PhonePrank) && HasBoost(*OtherClientKid, EHouseBoost::PhonePrank) &&
                        UHouseChaosEventComponent::Get(Clients[1])->GetActiveEvent() == EHouseChaosEvent::None)
                    {
                        Test->TestTrue(TEXT("The prank hang-up gives a 3 s boost and ends the call everywhere"), ServerKid->GetSpeedBoostRemaining() <= 3.f);
                        Test->TestTrue(TEXT("Mom did not hear anything"), Mom->SonarRoom.IsEmpty());
                        PlaceMom(Mom, FVector(520, -520, MomFloorZ()));
                        PlaceKid(KidPawn, ServerKid, LegoPlace + FVector(0, -80, KidFloorZ()));
                        Server->SpawnActor<AHouseSnack>(LegoPlace, FRotator::ZeroRotator);
                        bPressedMischief = false;
                        Next(EStep::SugarRush);
                    }
                    else if (MischiefTimedOut(TEXT("E did not hang up the phone on every machine."))) { return true; }
                }
                break;
            case EStep::SugarRush:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    if (!bPressedMischief && Cast<AHouseSnack>(KidPawn->FindNearbyMischief()) && KidPawn->GetSpeedBoostRemaining() <= 0.f)
                    {
                        TapKey(Kid, EKeys::E);
                        bPressedMischief = true;
                    }
                    if (bPressedMischief)
                    {
                        KidPawn->AddMovementInput(FVector(0, FMath::Sin(FPlatformTime::Seconds() * 4.0) > 0.0 ? 1.0 : -1.0, 0));
                    }
                    if (KidPawn->IsSugarRushing() && ServerKid->IsSugarRushing() && OtherClientKid->IsSugarRushing() && IsNearSpeed(*KidPawn, 702.f) &&
                        IsNearSpeed(*ServerKid, 702.f) && OtherClientKid->GetSugarFx()->IsGiggling() && OtherClientKid->GetSugarFx()->CountSparkles() > 5 &&
                        Kid->PlayerCameraManager->GetFOVAngle() > 97.f)
                    {
                        Test->TestTrue(TEXT("A remote kid's snack gives 35% speed, giggles and sparkles on another client, and +8 degrees of view"),
                            Kid->PlayerCameraManager->GetFOVAngle() < 98.5f);
                        Next(EStep::SugarCrash);
                    }
                    else if (MischiefTimedOut(TEXT("E did not start a Sugar Rush on every machine."))) { return true; }
                }
                break;
            case EStep::SugarCrash:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    const bool bCrashed = KidPawn->GetSugarCrashRemaining() > 0.f && ServerKid->GetSugarCrashRemaining() > 0.f && OtherClientKid->GetSugarCrashRemaining() > 0.f;
                    bSawCrash |= bCrashed && IsNearSpeed(*KidPawn, 390.f) && IsNearSpeed(*ServerKid, 390.f) &&
                        OtherClientKid->GetSugarFx()->IsPanting() && !OtherClientKid->GetSugarFx()->IsGiggling();
                    if (bSawCrash && ServerKid->GetSugarCrashRemaining() <= 0.f && IsNearSpeed(*KidPawn, 520.f) && IsNearSpeed(*ServerKid, 520.f))
                    {
                        Test->TestTrue(TEXT("The Sugar Crash slows the kid by 25% everywhere, then wears off"), true);
                        PlaceKid(KidPawn, ServerKid, LegoPlace + FVector(0, -80, KidFloorZ()));
                        Server->SpawnActor<AHouseDecoy>(LegoPlace, FRotator::ZeroRotator);
                        bPressedMischief = false;
                        Next(EStep::DecoyGrab);
                    }
                    else if (FPlatformTime::Seconds() - StepStarted > 14.0)
                    {
                        Test->AddError(TEXT("The Sugar Crash did not follow the rush on every machine."));
                        return true;
                    }
                }
                break;
            case EStep::DecoyGrab:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    if (!bPressedMischief && Cast<AHouseDecoy>(KidPawn->FindNearbyMischief()))
                    {
                        TapKey(Kid, EKeys::E);
                        bPressedMischief = true;
                    }
                    if (KidPawn->bHasDecoy && ServerKid->bHasDecoy && OtherClientKid->bHasDecoy)
                    {
                        const AHouseSpot* Spot = FindSpot(Server, DecoySpotName);
                        if (!Test->TestNotNull(TEXT("The decoy's hiding spot"), Spot)) { return true; }
                        const FVector Exit = Spot->GetExitLocation();
                        PlaceKid(KidPawn, ServerKid, FVector(Exit.X, Exit.Y, KidFloorZ()));
                        bPressedMischief = false;
                        Next(EStep::DecoyTuckedIn);
                    }
                    else if (MischiefTimedOut(TEXT("E did not pick up the decoy on every machine."))) { return true; }
                }
                break;
            case EStep::DecoyTuckedIn:
                if (KidPawn && ServerKid)
                {
                    const AHouseSpot* Here = FindSpot(Clients[0], DecoySpotName);
                    const AHouseSpot* There = FindSpot(Clients[1], DecoySpotName);
                    if (!bPressedMischief && Here && KidPawn->FindNearbySpot() == Here)
                    {
                        TapKey(Kid, EKeys::E);
                        bPressedMischief = true;
                    }
                    if (Here && There && Here->GetDecoy() && There->GetDecoy() && !KidPawn->bHasDecoy)
                    {
                        Test->TestTrue(TEXT("E tucks the decoy into the spot instead of the kid"), !KidPawn->HideSpot && !ServerKid->HideSpot && There->GetDecoy()->IsPlaced());
                        Test->TestFalse(TEXT("Nobody can hide where the decoy is"), Here->CanEnter(*KidPawn));
                        const AHouseSpot* Spot = FindSpot(Server, DecoySpotName);
                        const FVector Exit = Spot->GetExitLocation();
                        PlaceKid(KidPawn, ServerKid, LegoPlace + FVector(0, -80, KidFloorZ()));
                        PlaceMom(Mom, FVector(Exit.X, Exit.Y, MomFloorZ()));
                        bPressedMischief = false;
                        Next(EStep::DecoyChecked);
                    }
                    else if (MischiefTimedOut(TEXT("E did not place the decoy in the hiding spot on both clients."))) { return true; }
                }
                break;
            case EStep::DecoyChecked:
                {
                    if (!bPressedMischief && Mom->FindNearbySpot() == FindSpot(Server, DecoySpotName))
                    {
                        TapKey(Host, EKeys::E);
                        bPressedMischief = true;
                    }
                    if (CountBursts(Server) == 1 && CountBursts(Clients[0]) == 1 && CountBursts(Clients[1]) == 1)
                    {
                        Test->TestTrue(TEXT("Mom checks the spot, gets a face full of feathers everywhere and is BAMBOOZLED"), Mom->BamboozledUntil > Server->GetTimeSeconds());
                        Test->TestTrue(TEXT("The spot is empty again"), !FindSpot(Server, DecoySpotName)->GetDecoy());
                        Test->TestEqual(TEXT("Nobody was caught"), ServerState->Round.HidersRemaining, 2);
                        Mom->BamboozledUntil = 0.0;
                        ServerKid->SetHasDecoy(true);
                        bPressedMischief = false;
                        Next(EStep::DecoyStanding);
                    }
                    else if (MischiefTimedOut(TEXT("Checking the spot did not burst the decoy on every machine."))) { return true; }
                }
                break;
            case EStep::DecoyStanding:
                if (KidPawn && ServerKid)
                {
                    AHouseDecoy* Standing = nullptr;
                    for (TActorIterator<AHouseDecoy> It(Server); It; ++It) { if (It->IsPlaced() && !It->IsPopped()) { Standing = *It; } }
                    const bool bClientSees = CountActors<AHouseDecoy>(Clients[1]) > CountLooseDecoys(Clients[1]) && CountBursts(Clients[1]) == 0;
                    if (!bPressedMischief && KidPawn->CanPlaceDecoy() && !KidPawn->FindNearbySpot() && !KidPawn->FindNearbyMischief() && CountBursts(Server) + CountBursts(Clients[1]) == 0)
                    {
                        TapKey(Kid, EKeys::E);
                        bPressedMischief = true;
                    }
                    if (Standing && bClientSees && Mom->IsSlipperReady(ServerState->GetServerWorldTimeSeconds()))
                    {
                        PlaceKid(KidPawn, ServerKid, FVector(-1500, -900, KidFloorZ()));
                        PlaceMom(Mom, Standing->GetActorLocation() + FVector(0, 350, MomFloorZ()));
                        Mom->Slipper->Throw((Standing->GetActorLocation() + FVector(0, 0, 50) - Mom->Slipper->GetActorLocation()).GetSafeNormal());
                        Next(EStep::DecoySlippered);
                    }
                    else if (FPlatformTime::Seconds() - StepStarted > 16.0)
                    {
                        Test->AddError(TEXT("E did not stand the decoy on the floor."));
                        return true;
                    }
                }
                break;
            case EStep::DecoySlippered:
                if (CountBursts(Clients[0]) == 1 && CountBursts(Clients[1]) == 1 && Mom->StunnedUntil > ServerState->GetServerWorldTimeSeconds())
                {
                    Test->TestTrue(TEXT("The slipper bursts a standing decoy, and it counts as a miss"), Mom->BamboozledUntil > Server->GetTimeSeconds());
                    TumbleCase = 0;
                    bTumbling = false;
                    Next(EStep::Tumbles);
                }
                else if (MischiefTimedOut(TEXT("The slipper did not burst the decoy on both clients."))) { return true; }
                break;
            case EStep::Tumbles:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    const FTumbleCase& Case = TumbleCases[TumbleCase];
                    const double Now = ServerState->GetServerWorldTimeSeconds();
                    UHouseTalker* Talker = OtherClientKid->GetTalker();
                    if (!bTumbling)
                    {
                        if (Mom->StunnedUntil > Now || ServerKid->Detention != EHouseDetention::Free || KidPawn->Detention != EHouseDetention::Free || KidPawn->bRagdoll || OtherClientKid->bRagdoll)
                        {
                            if (MischiefTimedOut(TEXT("The kid was not ready for the next bonk."))) { return true; }
                            break;
                        }
                        PlaceKid(KidPawn, ServerKid, Case.Feet + FVector(0, 0, KidFloorZ()));
                        if (Talker) { Talker->TestAmplitude = HouseVoiceTuning::LoudAmplitude; }
                        bSawTumble[0] = bSawTumble[1] = bSawTumble[2] = false;
                        LoudestTumble = 0.f;
                        const FVector Impulse = Case.Way * 390.0 + FVector(0, 0, 210);
                        if (!Test->TestTrue(FString::Printf(TEXT("%s: the bonk lands"), Case.Name), Mode->Catch(ServerKid, &Impulse))) { return true; }
                        bTumbling = true;
                        StepStarted = FPlatformTime::Seconds();
                        break;
                    }
                    const AHouseHider* Copies[] = {ServerKid, KidPawn, OtherClientKid};
                    for (int32 Index = 0; Index < 3; ++Index) { bSawTumble[Index] |= Copies[Index]->IsTumbling(); }
                    if (OtherClientKid->IsTumbling()) { LoudestTumble = FMath::Max(LoudestTumble, OtherClientKid->GetVoiceLevel()); }
                    const double Age = Now - (ServerKid->KnockdownEndsAt - HousePlaypenTiming::Knockdown);
                    if (SettledFor < 0.0 && ServerKid->bRagdoll && !ServerKid->IsTumbling() && bSawTumble[1] && !KidPawn->IsTumbling() && bSawTumble[2] && !OtherClientKid->IsTumbling())
                    {
                        SettledFor = FPlatformTime::Seconds();
                        SettledAge = Age;
                    }
                    if (SettledFor > 0.0 && FPlatformTime::Seconds() - SettledFor > 0.6)
                    {
                        const FVector Rest = ServerKid->GetActorLocation();
                        UE_LOG(LogTemp, Display, TEXT("Tumble '%s': %s to %s, settled by %.1f s"), Case.Name, *Case.Feet.ToCompactString(), *Rest.ToCompactString(), SettledAge);
                        Test->TestTrue(FString::Printf(TEXT("%s: it lasts at least 1.2 s and not much over 3.4 s (%.1f)"), Case.Name, SettledAge), SettledAge > 1.15 && SettledAge < 4.2);
                        Test->TestTrue(FString::Printf(TEXT("%s: fell %.0f cm, at least %.0f"), Case.Name, Case.Feet.Z - Rest.Z, Case.MinFall), Case.Feet.Z - Rest.Z >= Case.MinFall);
                        Test->TestTrue(FString::Printf(TEXT("%s: rests on clear floor at %s"), Case.Name, *Rest.ToCompactString()),
                            HasFloor(Server, Rest) && CanStand(Server, Rest - FVector(0, 0, HouseSlapstickTuning::LyingHeight - 3.0), *ServerKid));
                        FHitResult Under;
                        FCollisionQueryParams Bodies;
                        for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Bodies.AddIgnoredActor(*Body); }
                        Test->TestFalse(FString::Printf(TEXT("%s: not under the stairs"), Case.Name),
                            Server->LineTraceSingleByChannel(Under, Rest, Rest + FVector(0, 0, 240), ECC_Pawn, Bodies));
                        for (const AHouseHider* Copy : Copies)
                        {
                            const double Off = FVector::Distance(Copy->GetMesh()->GetSocketLocation(TEXT("pelvis")), Rest);
                            Test->TestTrue(FString::Printf(TEXT("%s: the body lies where the server says (%.0f cm off)"), Case.Name, Off), Off < 75.0);
                        }
                        if (Talker)
                        {
                            Test->TestTrue(FString::Printf(TEXT("%s: a teammate hears the scream all the way down (%.2f)"), Case.Name, LoudestTumble), LoudestTumble > 0.5f);
                            Test->TestTrue(TEXT("And after landing, unmuffled"), OtherClientKid->GetVoiceLevel() > 0.5f && Talker->GetVoiceSpace() == EHouseVoice::Open);
                        }
                        else { Test->AddError(TEXT("The other client has no proximity talker for the kid.")); }
                        FVector Reach;
                        if (!Test->TestTrue(FString::Printf(TEXT("%s: Mom can walk up to the kid"), Case.Name), FindPickupPlace(*Mom, Rest, Reach))) { return true; }
                        PlaceMom(Mom, Reach);
                        bTumbling = false;
                        SettledFor = -1.0;
                        Next(EStep::TumblePickup);
                    }
                    else if (MischiefTimedOut(TEXT("The bonked kid never settled on every machine."))) { return true; }
                }
                break;
            case EStep::TumblePickup:
                if (KidPawn && ServerKid && OtherClientKid)
                {
                    if (ServerKid->Detention == EHouseDetention::Downed && FPlatformTime::Seconds() - StepStarted > 0.2 && !bTumbling)
                    {
                        TapKey(Host, EKeys::E);
                        bTumbling = true;
                    }
                    if (ServerKid->Detention == EHouseDetention::Carried && KidPawn->Detention == EHouseDetention::Carried && OtherClientKid->Detention == EHouseDetention::Carried &&
                        PipEverywhere(EHouseKidStatus::Carried))
                    {
                        Test->TestTrue(FString::Printf(TEXT("%s: Mom picks the kid up with E"), TumbleCases[TumbleCase].Name), Mom->CarriedKid == ServerKid);
                        if (OtherClientKid->GetTalker()) { OtherClientKid->GetTalker()->TestAmplitude.Reset(); }
                        PlaceMom(Mom, FVector(520, -520, MomFloorZ()));
                        ServerKid->RecoverFromBonk();
                        bTumbling = false;
                        if (++TumbleCase < UE_ARRAY_COUNT(TumbleCases))
                        {
                            Next(EStep::Tumbles);
                            break;
                        }
                        ServerState->GetChaos()->SetEventsEnabled(true);
                        Next(EStep::Overdrive);
                    }
                    else if (MischiefTimedOut(TEXT("E did not pick up the kid who had tumbled."))) { return true; }
                }
                break;
            case EStep::Overdrive:
                {
                    int32 Ready = 0;
                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        const AHouseSeeker* Seen = FindMom(World);
                        Ready += UHouseChaosEventComponent::Get(World)->IsOverdrive() && Seen && Seen->Slipper && Seen->Slipper->IsFiery() ? 1 : 0;
                    }
                    if (Ready == 3 && KidPawn && ServerKid && IsNearSpeed(*KidPawn, 572.f) && IsNearSpeed(*ServerKid, 572.f))
                    {
                        Test->TestTrue(TEXT("Bedtime Overdrive starts at 0:45 with a golden slipper and faster kids everywhere"),
                            ServerState->GetSecondsLeft() >= 43 && ServerState->GetSecondsLeft() <= 45);
                        Test->TestTrue(TEXT("Every clock turns amber and every screen says so"), EveryHud([](const SHouseGameplayHUD& Shown)
                        {
                            return Shown.GetClock().GetMood() == EHouseClockMood::Warning && Shown.GetEventPill().GetLine() == TEXT("0:45 OVERDRIVE");
                        }));
                        Next(EStep::Results);
                    }
                    else if (FPlatformTime::Seconds() - StepStarted > 120.0)
                    {
                        Test->AddError(TEXT("Bedtime Overdrive did not start on every machine."));
                        return true;
                    }
                }
                break;
            case EStep::Results:
                if (AllInPhase(EHousePhase::Results))
                {
                    for (int32 Index = 0; Index < 3; ++Index)
                    {
                        UWorld* World = Index == 0 ? Server : Clients[Index - 1];
                        const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(World);
                        Test->TestFalse(TEXT("Overdrive ends with the Hunt"), Chaos->IsOverdrive());
                        Test->TestEqual(TEXT("No chaos event outlives the Hunt"), Chaos->GetActiveEvent(), EHouseChaosEvent::None);
                    }
                    Test->TestTrue(TEXT("The gameplay HUD leaves the victory screen alone"), EveryHud([](const SHouseGameplayHUD& Shown) { return !Shown.GetView().bVisible; }));
                    Test->TestTrue(TEXT("Hunt timeout is a kid win"),
                        ServerState->Round.Result.Contains(TEXT("KIDS WIN")));
                    Test->TestFalse(TEXT("bMomWon is false on Hunt timeout"), ServerState->Round.bMomWon);
                    Test->TestEqual(TEXT("ClimaxBanner matches timeout"), ServerState->Round.ClimaxBanner, FString(TEXT("FREEDOM!")));
                    Test->TestTrue(TEXT("Server generated 2-3 House Awards"),
                        ServerState->Round.Awards.Num() >= 2 && ServerState->Round.Awards.Num() <= 3);
                    Test->TestEqual(TEXT("RosterSummary captured all 3 players"), ServerState->Round.RosterSummary.Num(), 3);
                    for (const FHousePlayerSummary& Row : Clients[0]->GetGameState<AHouseGameState>()->Round.RosterSummary)
                    {
                        const AHousePlayerState* Player = FindPlayer(*Server, Row.PlayerId);
                        Test->TestTrue(TEXT("The results remember everyone's colour"), Player && Row.ColorIndex == Player->ColorIndex);
                    }
                    Test->TestTrue(TEXT("RoundDurationSeconds recorded positive match time"), ServerState->Round.RoundDurationSeconds > 0);
                    const AHouseGameState* Client0State = Clients[0]->GetGameState<AHouseGameState>();
                    Test->TestTrue(TEXT("Remote client received replicated House Awards"),
                        Client0State && Client0State->Round.Awards.Num() == ServerState->Round.Awards.Num());
                    Test->TestEqual(TEXT("Kids scored the timeout win"), ServerState->Round.KidsWins, 1);
                    Test->TestEqual(TEXT("Round number advanced"), ServerState->Round.RoundNumber, 1);
                    Next(EStep::ResultsEmote);
                }
                break;
            case EStep::ResultsEmote:
                if (!bPressedEmote && Host->GetHUD<AHouseHUD>()->AreResultsReady())
                {
                    CastChecked<AHouseController>(Kid)->RequestEmote(EHouseEmote::VictoryDance);
                    bPressedEmote = true;
                }
                if (bPressedEmote && AllPosersEmote(Server, Clients))
                {
                    Test->TestTrue(TEXT("The victory screen acts out a client's emote for everyone"), true);
                    Next(EStep::Reset);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 15.0)
                {
                    Test->AddError(TEXT("A client's emote did not show on the victory screen."));
                    return true;
                }
                break;
            case EStep::Reset:
                if (AllInPhase(EHousePhase::Lobby))
                {
                    Test->TestFalse(TEXT("Caught status was cleared for the next round"), KidState->bCaught);
                    Test->TestEqual(TEXT("Score persists into the lobby"), ServerState->Round.KidsWins, 1);
                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        int32 Running = 0;
                        for (TActorIterator<AHouseAppliance> It(World); It; ++It) { Running += It->IsRunning() ? 1 : 0; }
                        Test->TestEqual(TEXT("No Lego, toys or noise are left over in the lobby"), Running + CountActors<AHouseLegoBucket>(World) +
                            CountActors<AHouseLegoPatch>(World) + CountActors<AHouseSqueakyToy>(World) + CountActors<AHouseSnack>(World) + CountActors<AHouseDecoy>(World), 0);
                    }
                    Test->TestEqual(TEXT("Server time dilation restored cleanly to 1.0"),
                        UGameplayStatics::GetGlobalTimeDilation(Server), 1.0f);
                    Test->TestEqual(TEXT("Client time dilation is 1.0 in Lobby"),
                        UGameplayStatics::GetGlobalTimeDilation(Clients[0]), 1.0f);
                    // Round two: a remote Mom, and a round abandoned in the middle of a blackout.
                    Host->LobbyAssignMom(KidState->GetPlayerId());
                    Next(EStep::SecondRound);
                }
                break;
            case EStep::SecondRound:
                if (KidState->HouseRole == EHouseRole::Seeker && ServerState->Round.Phase == EHousePhase::Lobby)
                {
                    ServerState->SetIntro(EHouseIntro::Off);
                    Mode->GlanceSeconds = 2.f;
                    Mode->ChaosSeconds = 2.f;
                    Mode->HuntSeconds = 180.f;
                    Host->LobbyStartRound();
                    Next(EStep::SecondHunt);
                }
                else if (MischiefTimedOut(TEXT("The second round did not start."))) { return true; }
                break;
            case EStep::SecondHunt:
                if (AllInPhase(EHousePhase::Hunt) && Cast<AHouseSeeker>(Kid->GetPawn()) && FindMom(Server))
                {
                    const float Due = ServerState->GetChaos()->GetScheduledSecondsLeft();
                    Test->TestTrue(FString::Printf(TEXT("With chaos events on, one is due between 1:45 and 1:15 (%.0f s left)"), Due), Due >= 75.f && Due <= 105.f);
                    Test->TestTrue(TEXT("The phone rings for a remote Mom"), ServerState->GetChaos()->StartEvent(EHouseChaosEvent::PhoneCall));
                    bPressedMischief = false;
                    Next(EStep::ChaosPhoneMom);
                }
                else if (FPlatformTime::Seconds() - StepStarted > 20.0)
                {
                    Test->AddError(TEXT("The second Hunt did not start."));
                    return true;
                }
                break;
            case EStep::ChaosPhoneMom:
                {
                    AHouseSeeker* RemoteMom = Cast<AHouseSeeker>(Kid->GetPawn());
                    AHouseSeeker* ServerMom = FindMom(Server);
                    const TActorIterator<AHouseEventPhone> Phone(Server);
                    // On a slow connection a new body's controls are hooked up a moment after it appears.
                    if (!bPressedMischief && FPlatformTime::Seconds() - StepStarted > 1.0 &&
                        Phone && RemoteMom && ServerMom && CountActors<AHouseEventPhone>(Clients[0]) == 1)
                    {
                        if (FVector::Dist2D(ServerMom->GetActorLocation(), Phone->GetActorLocation()) > 5.0)
                        {
                            PlaceMom(RemoteMom, Phone->GetActorLocation() + FVector(0, 0, MomFloorZ()));
                            PlaceMom(ServerMom, Phone->GetActorLocation() + FVector(0, 0, MomFloorZ()));
                        }
                        else if (RemoteMom->FindRingingPhone())
                        {
                            TapKey(Kid, EKeys::E);
                            bPressedMischief = true;
                        }
                    }
                    if (RemoteMom && ServerMom && !RemoteMom->SonarRoom.IsEmpty())
                    {
                        const AHouseHider* Nearest = nullptr;
                        for (TActorIterator<AHouseHider> It(Server); It; ++It)
                        {
                            if (!Nearest || FVector::DistSquared(It->GetActorLocation(), ServerMom->GetActorLocation()) <
                                FVector::DistSquared(Nearest->GetActorLocation(), ServerMom->GetActorLocation())) { Nearest = *It; }
                        }
                        Test->TestEqual(TEXT("The phone tells a remote Mom which room the nearest kid is in"), RemoteMom->SonarRoom,
                            FString(Nearest ? HouseRooms::Find(Nearest->GetActorLocation()).Name : TEXT("")));
                        Test->TestTrue(TEXT("The ping lasts 4 seconds"), RemoteMom->SonarUntil - Clients[0]->GetTimeSeconds() <= 4.0);
                        Test->TestTrue(TEXT("Nobody else is told"), ServerMom->SonarRoom.IsEmpty() && FindMom(Clients[1])->SonarRoom.IsEmpty());
                        Test->TestTrue(TEXT("The power goes out on a remote Mom"), ServerState->GetChaos()->StartEvent(EHouseChaosEvent::PowerOutage));
                        Next(EStep::AbandonInTheDark);
                    }
                    else if (MischiefTimedOut(TEXT("A remote Mom could not answer the phone."))) { return true; }
                }
                break;
            case EStep::AbandonInTheDark:
                {
                    int32 Dark = 0;
                    for (UWorld* World : {Server, Clients[0], Clients[1]})
                    {
                        const AHouseSeeker* Seen = FindMom(World);
                        Dark += UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() >= 1.f && Seen && Seen->IsFlashlightOn() ? 1 : 0;
                    }
                    if (Dark == 3)
                    {
                        Test->TestTrue(TEXT("A remote Mom's flashlight shines on every machine"), true);
                        FHouseNetworkTestAccess::ReturnToLobby(*Mode);
                        Next(EStep::LitLobby);
                    }
                    else if (MischiefTimedOut(TEXT("The second blackout did not reach every machine."))) { return true; }
                }
                break;
            case EStep::LitLobby:
                {
                    int32 Restored = 0;
                    for (int32 Index = 0; Index < 3; ++Index)
                    {
                        UWorld* World = Index == 0 ? Server : Clients[Index - 1];
                        Restored += IsLitNormally(World, HouseLights[Index]) && CountEventProps(World) == 0 &&
                            UHouseChaosEventComponent::Get(World)->GetState().Event == EHouseChaosEvent::None ? 1 : 0;
                    }
                    if (Restored == 3 && AllInPhase(EHousePhase::Lobby))
                    {
                        Test->TestTrue(TEXT("Leaving for the lobby mid-blackout brings the lights straight back on every machine"), true);
                        Test->TestTrue(TEXT("Nothing is scheduled in the lobby"), ServerState->GetChaos()->GetScheduledSecondsLeft() <= 0.f);
                        ServerState->GetChaos()->SetEventsEnabled(bChaosWasOn);
                        UE_LOG(LogTemp, Display, TEXT("House network test passed %s"), *StepName());
                        return true;
                    }
                    if (MischiefTimedOut(TEXT("An abandoned blackout left something behind in the lobby."))) { return true; }
                }
                break;
            }
            return false;
        }

    private:
        static inline const FVector LegoPlace = FVector(-920, -830, 0);
        static inline const FVector TelevisionPlace = FVector(-847, 1422, 221);
        struct FHouseLights
        {
            int32 Lit = 0;
            double Total = 0.0;
            /** How brightly the bulbs and lampshades themselves glow, 0 to 1. */
            float Bulbs = 0.f;
        };

        /** The house's own lights: what a blackout dims and has to put back. The lobby and victory scenes add stage lights of their own. */
        static FHouseLights MeasureLights(UWorld* World)
        {
            FHouseLights Result;
            Result.Bulbs = UKismetMaterialLibrary::GetScalarParameterValue(World,
                LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/House/Materials/MPC_House.MPC_House")), TEXT("Power"));
            for (TActorIterator<AActor> It(World); It; ++It)
            {
                if (!It->IsNetStartupActor() || (!It->IsA<ALight>() && !It->IsA<ASkyLight>())) { continue; }
                TInlineComponentArray<ULightComponentBase*> Lights(*It);
                for (const ULightComponentBase* Light : Lights)
                {
                    Result.Lit += Light->Intensity > 0.f ? 1 : 0;
                    Result.Total += Light->Intensity;
                }
            }
            return Result;
        }

        static bool IsLidOn(UWorld* World)
        {
            int32 Shown = 0, Hidden = 0;
            for (TActorIterator<AActor> It(World); It; ++It)
            {
                if (It->ActorHasTag(TEXT("HouseLid"))) { ++(It->IsHidden() ? Hidden : Shown); }
            }
            return Shown > 0 && Hidden == 0;
        }

        static bool KidsGlow(UWorld* World, const float Strength)
        {
            for (TActorIterator<AHouseHider> It(World); It; ++It)
            {
                if (!FMath::IsNearlyEqual(It->GetClothGlow(), Strength) || (It->GetVisibleBody()->GetOverlayMaterial() != nullptr) != (Strength > 0.f)) { return false; }
            }
            return true;
        }

        static bool IsLitNormally(UWorld* World, const FHouseLights& Before)
        {
            const FHouseLights Now = MeasureLights(World);
            const AHouseSeeker* Mom = FindMom(World);
            return Now.Lit == Before.Lit && Now.Total == Before.Total && Now.Bulbs == 1.f && UHouseChaosEventComponent::Get(World)->GetAppliedDarkness() == 0.f &&
                (!Mom || !Mom->IsFlashlightOn()) && KidsGlow(World, 0.f);
        }

        static int32 CountEventProps(UWorld* World) { return CountActors<AHouseSugarCandy>(World) + CountActors<AHouseEventPhone>(World) + CountActors<AHousePinata>(World); }
        static bool HasBoost(const AHouseHider& Kid, const EHouseBoost Kind) { return Kid.SpeedBoost.Kind == Kind && Kid.GetSpeedBoostRemaining() > 0.f; }
        static bool IsNearSpeed(const AHouseHider& Kid, const float Speed) { return FMath::IsNearlyEqual(Kid.GetCharacterMovement()->MaxWalkSpeed, Speed, 1.f); }

        /** A bonk on real level geometry: where, which way the slipper was going, and how far down it should at least send the kid. */
        struct FTumbleCase
        {
            const TCHAR* Name;
            FVector Feet;
            FVector Way;
            double MinFall;
        };
        static inline const FTumbleCase TumbleCases[] = {
            {TEXT("Top of the stairs"), FVector(-2130, 1705, 700), FVector(-1, 0, 0), 200.0},
            {TEXT("Head of the lower stairs"), FVector(-2970, 2230, 350), FVector(0, -1, 0), 100.0},
            {TEXT("Halfway down the stairs"), FVector(-2560, 2175, 175), FVector(-1, 0, 0), 60.0},
            {TEXT("Middle of the landing"), FVector(-3060, 1900, 350), FVector(0, 1, 0), -25.0},
            {TEXT("Gallery banister"), FVector(400, 1560, 700), FVector(0, -1, 0), -25.0},
            {TEXT("Open floor"), FVector(-920, -700, 0), FVector(0, -1, 0), -25.0},
        };
        static inline const FString DecoySpotName = TEXT("Storage ottoman");
        int32 TumbleCase = 0;
        bool bTumbling = false;
        bool bSawTumble[3] = {};
        bool bSawCrash = false;
        double SettledFor = -1.0;
        double SettledAge = 0.0;
        float LoudestTumble = 0.f;

        static AHouseSpot* FindSpot(UWorld* World, const FString& Name)
        {
            for (TActorIterator<AHouseSpot> It(World); It; ++It) { if (It->SpotName == Name) { return *It; } }
            return nullptr;
        }

        static int32 CountBursts(UWorld* World)
        {
            int32 Count = 0;
            for (TActorIterator<AHouseDecoy> It(World); It; ++It) { Count += It->IsBursting() && !It->IsActorBeingDestroyed() ? 1 : 0; }
            return Count;
        }

        static int32 CountLooseDecoys(UWorld* World)
        {
            int32 Count = 0;
            for (TActorIterator<AHouseDecoy> It(World); It; ++It) { Count += It->IsAvailable() ? 1 : 0; }
            return Count;
        }

        /** Somewhere Mom can stand, with nothing between her and the kid, within her reach. */
        static bool FindPickupPlace(const AHouseSeeker& Mom, const FVector& Kid, FVector& OutCenter)
        {
            UWorld* World = Mom.GetWorld();
            FCollisionQueryParams Query;
            for (TActorIterator<AHouseCharacter> Body(World); Body; ++Body) { Query.AddIgnoredActor(*Body); }
            for (int32 Index = 0; Index < 48; ++Index)
            {
                const double Angle = UE_DOUBLE_TWO_PI * Index / 16.0;
                const double Out = 70.0 + 25.0 * (Index / 16);
                const FVector Over(Kid.X + FMath::Cos(Angle) * Out, Kid.Y + FMath::Sin(Angle) * Out, Kid.Z + 60.0);
                FHitResult Floor;
                if (!World->LineTraceSingleByChannel(Floor, Over, Over - FVector(0, 0, 160), ECC_Pawn, Query) || Floor.ImpactNormal.Z < 0.7f ||
                    !CanStand(World, Floor.ImpactPoint, Mom))
                {
                    continue;
                }
                OutCenter = Floor.ImpactPoint + FVector(0, 0, MomFloorZ());
                if (FVector::Distance(OutCenter, Kid + FVector(0, 0, 15)) < 175.0 &&
                    !World->LineTraceTestByChannel(OutCenter, Kid + FVector(0, 0, 15), ECC_Visibility, Query))
                {
                    return true;
                }
            }
            return false;
        }

        TArray<FHouseLights> HouseLights;
        bool bChaosWasOn = true;
        FVector ToyPlace = FVector::ZeroVector;
        float MomBaseSpeed = 0.f;
        uint8 ToySqueaks = 0;
        bool bPressedMischief = false;
        bool bSawScatter = false;
        FVector KidIdleHand = FVector::ZeroVector;
        double KidArmLength = 0.0;
        bool bKidPoseChanged = false;
        bool bKidArmLengthPreserved = true;

        enum class EStep : uint8
        {
            Lobby, LobbyEmote, LobbyToot, RoleHandoffToClient, RoleHandoffBackToHost, Glance, Movement, Emotes, EmoteCancel, StartGroundedRoll, GroundedRoll, BufferLandingRoll, LandingRoll,
            RagdollReplication, Stand, Sabotage, StartMantle, MantleReady, Mantle, LivingRoomHiding,
            Sneeze, HiddenVoice, Hunt, MomEmote, Miss, Catch, Hit, ReplicatedCatch, Recover, Caged, RescueWaitCues, RescueWaitPenalty,
            RescueWaitRetry, RescueVerify, MischiefGrab, MischiefSpill, MischiefHop, MischiefTurnOn, MischiefTurnOff, MischiefToy,
            MomLivingRoomRoute, KidLivingRoomRoute, MomUpstairsCarryRoute, KidUpstairsLoopRoute,
            ChaosOutage, ChaosOutageOver, ChaosLego, ChaosLegoOver, ChaosCandy, ChaosCandyOver, ChaosPhoneKid,
            SugarRush, SugarCrash, DecoyGrab, DecoyTuckedIn, DecoyChecked, DecoyStanding, DecoySlippered, Tumbles, TumblePickup, Overdrive,
            Results, ResultsEmote, Reset, SecondRound, SecondHunt, ChaosPhoneMom, AbandonInTheDark, LitLobby
        };

        FString StepName() const
        {
            const TCHAR* Names[] = { TEXT("Lobby"), TEXT("lobby emote"), TEXT("lobby toot"), TEXT("role handoff to client"), TEXT("role handoff back to host"), TEXT("Glance"), TEXT("Movement"), TEXT("emotes"), TEXT("emote cancel"), TEXT("movement before roll"),
                TEXT("grounded roll"), TEXT("airborne dodge input"), TEXT("landing roll"),
                TEXT("ragdoll replication"), TEXT("standing"), TEXT("sabotage"), TEXT("mantle approach"), TEXT("starting mantle"), TEXT("mantle"), TEXT("living room hiding"), TEXT("sneeze"), TEXT("hidden voice"),
                TEXT("Hunt"), TEXT("Mom emote"), TEXT("projectile miss"), TEXT("wait to recover from stun"), TEXT("exit hiding/throw"),
                TEXT("knockdown replication"), TEXT("20-second recovery"), TEXT("cage deposit"), TEXT("lullaby wait cues"), TEXT("lullaby wrong penalty"), TEXT("lullaby retry cues"), TEXT("lullaby rescue verify"),
                TEXT("grabbing the Lego bucket"), TEXT("spilling the Lego"), TEXT("Mom's Lego hop"), TEXT("switching an appliance on"),
                TEXT("Mom switching it off"), TEXT("treading on a squeaky toy"),
                TEXT("Mom living room loop and doors"), TEXT("remote kid living room loop and doors"),
                TEXT("Mom upstairs carry route"), TEXT("remote kid second-floor loop"),
                TEXT("power outage"), TEXT("power restored"), TEXT("the floor is Lego"), TEXT("Lego floor tidied"), TEXT("candy delivery"), TEXT("candy tidied"),
                TEXT("prank hang-up"),
                TEXT("Sugar Rush"), TEXT("Sugar Crash"), TEXT("grabbing a decoy"), TEXT("tucking in a decoy"), TEXT("Mom checking a decoy"), TEXT("standing a decoy up"),
                TEXT("slippering a decoy"), TEXT("tumbling"), TEXT("picking up a tumbled kid"), TEXT("Bedtime Overdrive"), TEXT("Hunt timeout"), TEXT("victory emote"), TEXT("reset"),
                TEXT("second round"), TEXT("second Hunt"), TEXT("remote Mom answering the phone"), TEXT("abandoning a blackout"), TEXT("lit lobby") };
            static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EStep::LitLobby) + 1);
            return Names[static_cast<int32>(Step)];
        }

        void Next(EStep NewStep)
        {
            UE_LOG(LogTemp, Display, TEXT("House network test passed %s"), *StepName());
            Step = NewStep;
            StepStarted = FPlatformTime::Seconds();
        }

        static const AHousePlayerState* FindPlayer(const UWorld& World, const int32 PlayerId)
        {
            for (const APlayerState* Player : World.GetGameState()->PlayerArray)
            {
                if (Player && Player->GetPlayerId() == PlayerId) { return Cast<AHousePlayerState>(Player); }
            }
            return nullptr;
        }

        static bool AllStages(UWorld* Server, const TArray<UWorld*>& Clients, TFunctionRef<bool(const AHouseLobbyStage&)> Check)
        {
            TArray<UWorld*> Worlds(Clients);
            Worlds.Add(Server);
            for (const UWorld* World : Worlds)
            {
                const AHouseHUD* HUD = World->GetFirstPlayerController()->GetHUD<AHouseHUD>();
                if (!HUD || !HUD->GetLobbyStage() || !Check(*HUD->GetLobbyStage())) { return false; }
            }
            return true;
        }

        /** Every machine shows the same three people, in the colours the server gave them. */
        void CheckLobbyStages(UWorld* Server, const TArray<UWorld*>& Clients) const
        {
            TSet<uint8> Worn;
            for (const APlayerState* Base : Server->GetGameState()->PlayerArray)
            {
                const AHousePlayerState* Player = CastChecked<AHousePlayerState>(Base);
                Worn.Add(Player->ColorIndex);
                Test->TestTrue(TEXT("Every player has a colour"), Player->ColorIndex < HouseKidColors::Count);
                Test->TestTrue(TEXT("Every machine's lobby stage shows this player, dressed for their role"),
                    AllStages(Server, Clients, [Player](const AHouseLobbyStage& Stage)
                    {
                        const AHousePlayerState* Here = FindPlayer(*Stage.GetWorld(), Player->GetPlayerId());
                        return Stage.IsParty() && Stage.CountTroupe() == 3 && Here && Here->ColorIndex == Player->ColorIndex &&
                            (Player->HouseRole == EHouseRole::Seeker ? Stage.IsMomOnStage(Here) : Stage.GetShownColor(Here) == Player->ColorIndex);
                    }));
            }
            Test->TestEqual(TEXT("No two players share a colour"), Worn.Num(), 3);
        }

        static bool AllPosersEmote(UWorld* Server, const TArray<UWorld*>& Clients)
        {
            TArray<UWorld*> Worlds(Clients);
            Worlds.Add(Server);
            for (const UWorld* World : Worlds)
            {
                const APlayerController* Player = World->GetFirstPlayerController();
                const AHouseHUD* HUD = Player ? Cast<AHouseHUD>(Player->GetHUD()) : nullptr;
                if (!HUD || HUD->CountEmotingPosers() != 1)
                {
                    return false;
                }
            }
            return true;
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

        template <typename T>
        static int32 CountActors(UWorld* World)
        {
            int32 Count = 0;
            for (TActorIterator<T> It(World); It; ++It) { Count += It->IsActorBeingDestroyed() ? 0 : 1; }
            return Count;
        }

        /** The actor nearest a place: how the test finds the same bucket, patch, toy or appliance on every machine. */
        template <typename T>
        static T* FindAt(UWorld* World, const FVector& Location, const double Reach = 30.0)
        {
            T* Best = nullptr;
            double Nearest = Reach * Reach;
            for (TActorIterator<T> It(World); It; ++It)
            {
                const double Distance = FVector::DistSquared(It->GetActorLocation(), Location);
                if (Distance <= Nearest)
                {
                    Best = *It;
                    Nearest = Distance;
                }
            }
            return Best;
        }

        static AHouseSeeker* FindMom(UWorld* World)
        {
            TActorIterator<AHouseSeeker> It(World);
            return It ? *It : nullptr;
        }

        /** True when someone this size can stand with their feet here. */
        static bool CanStand(const UWorld* World, const FVector& Feet, const ACharacter& Who)
        {
            const UCapsuleComponent* Capsule = Who.GetCapsuleComponent();
            const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
            FCollisionQueryParams Query;
            Query.bIgnoreTouches = true;
            FCollisionResponseParams Solid(ECR_Block);
            Solid.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
            return !World->OverlapBlockingTestByChannel(Feet + FVector(0, 0, HalfHeight + 4.0), FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight), Query, Solid);
        }

        static bool HasFloor(const UWorld* World, const FVector& Feet)
        {
            FHitResult Hit;
            return World->LineTraceSingleByChannel(Hit, Feet + FVector(0, 0, 60), Feet - FVector(0, 0, 25), ECC_Pawn) && Hit.ImpactNormal.Z > 0.7f;
        }

        /** The floor of the storey a point is on. */
        static double StoreyFloor(const FVector& Point) { return Point.Z > SecondFloorZ ? SecondFloorZ : Point.Z < -100.0 ? BasementZ : 0.0; }

        /** A kid on the floor can grab a snack off this surface. */
        void CheckSnackReach(UWorld* Server, const ATargetPoint& Point, const AHouseHider& AnyKid) const
        {
            const FVector Snack = Point.GetActorLocation() + FVector(0, 0, 22);
            const double FloorZ = StoreyFloor(Snack);
            FCollisionQueryParams Query;
            for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Query.AddIgnoredActor(*Body); }
            int32 Places = 0;
            for (int32 Index = 0; Index < 64; ++Index)
            {
                const double Angle = UE_DOUBLE_TWO_PI * Index / 16.0;
                const double Out = 60.0 + 35.0 * (Index / 16);
                const FVector Feet(Snack.X + FMath::Cos(Angle) * Out, Snack.Y + FMath::Sin(Angle) * Out, FloorZ);
                const FVector Eyes = Feet + FVector(0, 0, KidFloorZ());
                Places += FVector::Distance(Eyes, Snack) < HouseChaosTuning::PickupRange && HasFloor(Server, Feet) && CanStand(Server, Feet, AnyKid) &&
                    !Server->LineTraceTestByChannel(Eyes, Snack, ECC_Visibility, Query) ? 1 : 0;
            }
            Test->TestTrue(FString::Printf(TEXT("A kid can reach %s (%d places to stand)"), *Point.GetActorLabel(), Places), Places >= 2);
        }

        /** Every marker from Scripts/place_mischief.py stands on clear floor, and every appliance can be reached. */
        void CheckMischiefPlacement(UWorld* Server, const AHouseHider& AnyKid, const AHouseSeeker& AnyMom) const
        {
            int32 Markers = 0;
            for (TActorIterator<ATargetPoint> Point(Server); Point; ++Point)
            {
                const bool bBucket = Point->ActorHasTag(HouseMischief::BucketPointTag);
                const bool bChaos = Point->ActorHasTag(UHouseChaosEventComponent::PhonePointTag) || Point->ActorHasTag(UHouseChaosEventComponent::CandyPointTag) ||
                    Point->ActorHasTag(UHouseChaosEventComponent::LegoPointTag) || Point->ActorHasTag(UHouseChaosEventComponent::LandingPointTag);
                if (Point->ActorHasTag(HouseSlapstick::SnackPointTag))
                {
                    ++Markers;
                    CheckSnackReach(Server, **Point, AnyKid);
                    continue;
                }
                if (!bBucket && !bChaos && !Point->ActorHasTag(HouseSlapstick::DecoyPointTag) && !Point->ActorHasTag(HouseMischief::ToyPointTag)) { continue; }
                ++Markers;
                const FVector Feet = Point->GetActorLocation();
                Test->TestTrue(FString::Printf(TEXT("%s (%s) has floor under it"), *Point->GetActorLabel(), *Feet.ToCompactString()), HasFloor(Server, Feet));
                Test->TestTrue(FString::Printf(TEXT("%s (%s) is clear of furniture"), *Point->GetActorLabel(), *Feet.ToCompactString()),
                    CanStand(Server, Feet, AnyKid));
                if (bChaos)
                {
                    Test->TestTrue(FString::Printf(TEXT("Mom fits at %s (%s)"), *Point->GetActorLabel(), *Feet.ToCompactString()), CanStand(Server, Feet, AnyMom));
                }
            }
            Test->TestTrue(TEXT("Every room has mischief markers"), Markers >= 76);
            for (TActorIterator<AHouseAppliance> It(Server); It; ++It)
            {
                const FVector Point = It->GetInteractPoint();
                const double FloorZ = StoreyFloor(Point);
                for (const ACharacter* Who : {static_cast<const ACharacter*>(&AnyKid), static_cast<const ACharacter*>(&AnyMom)})
                {
                    int32 Places = 0;
                    for (int32 Step32 = 0; Step32 < 48; ++Step32)
                    {
                        const double Angle = UE_DOUBLE_TWO_PI * Step32 / 16.0;
                        const double Out = 60.0 + 50.0 * (Step32 / 16);
                        const FVector Feet(Point.X + FMath::Cos(Angle) * Out, Point.Y + FMath::Sin(Angle) * Out, FloorZ);
                        const FVector Eyes = Feet + FVector(0, 0, Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
                        FCollisionQueryParams Query;
                        Query.AddIgnoredActor(*It);
                        for (TActorIterator<AHouseCharacter> Body(Server); Body; ++Body) { Query.AddIgnoredActor(*Body); }
                        const bool bReach = FVector::Distance(Eyes, Point) < HouseMischiefTuning::ApplianceRange;
                        Places += bReach && HasFloor(Server, Feet) && CanStand(Server, Feet, *Who) &&
                            !Server->LineTraceTestByChannel(Eyes, Point, ECC_Visibility, Query) ? 1 : 0;
                    }
                    Test->TestTrue(FString::Printf(TEXT("%s can reach the %s (%d places to stand)"),
                        Who == &AnyMom ? TEXT("Mom") : TEXT("A kid"), *It->ApplianceName, Places), Places >= 2);
                }
            }
        }

        static void PlaceMom(AHouseSeeker* Mom, const FVector& Location)
        {
            Mom->GetCharacterMovement()->StopMovementImmediately();
            Mom->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
        }

        static void TapKey(APlayerController* Player, const FKey& Key)
        {
            SendKey(Player, Key, IE_Pressed);
            SendKey(Player, Key, IE_Released);
        }

        bool MischiefTimedOut(const TCHAR* Problem) const
        {
            if (FPlatformTime::Seconds() - StepStarted > 8.0)
            {
                Test->AddError(Problem);
                return true;
            }
            return false;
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
        static constexpr double BasementZ = -640.0;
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

        FAutomationTestBase* Test;
        EStep Step = EStep::Lobby;
        double Started = FPlatformTime::Seconds();
        double StepStarted = Started;
        int32 WrongSequenceGeneration = 0;
        int32 EmoteIndex = 0;
        bool bPressedEmote = false;
        bool bBabyVoice = false;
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
    HousePlayTest::Play(MakeShared<FDriveHouseRound>(this));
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
        HouseTestWorld::Destroy(*World);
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

    // A kid who hugs the lock keeps nobody out, and a wall does.
    Mom->GetCharacterMovement()->StopMovementImmediately();
    Mom->SetActorLocationAndRotation({330, 0, MomFloorZ()}, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
    TestTrue(TEXT("Mom reaches the playpen from here"), AHouseCage::FindReachable(*Mom) == Cage);
    const FVector HelperPlace = Helper->GetActorLocation();
    Helper->SetActorLocation({205, 0, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
    TestTrue(TEXT("and past a kid who hugs the lock"), AHouseCage::FindReachable(*Mom) == Cage);
    Helper->SetActorLocation(HelperPlace, false, nullptr, ETeleportType::TeleportPhysics);
    Floor->SetWorldLocation({225, 0, 100});
    TestFalse(TEXT("but not through a wall"), AHouseCage::FindReachable(*Mom) == Cage);
    Floor->SetWorldLocation({0, 0, -20});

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
    Helper->SetPlayerState(World->SpawnActor<AHousePlayerState>());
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
        Cage->GetLockData().State == EPlaypenLockState::Idle && Cage->GetLockData().ActiveRescuerPlayerState == nullptr);

    Helper->SetActorLocation({285, 65, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
    TestTrue(TEXT("Another baby can immediately re-start after cancel"), Cage->StartPuzzle(*Helper));
    Cage->CancelPuzzle(Helper);
    TestTrue(TEXT("Explicit cancel resets lock to Idle"),
        Cage->GetLockData().State == EPlaypenLockState::Idle && Cage->GetLockData().ActiveRescuerPlayerState == nullptr);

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
            AHouseHider* Kid3 = World->SpawnActor<AHouseHider>(BabyClass, FVector(285, 150, KidFloorZ()), FRotator::ZeroRotator);
            Kid3->DispatchBeginPlay();
            Kid3->SetPlayerState(World->SpawnActor<AHousePlayerState>());
            TestTrue(TEXT("Two kids reach for the lock, and only the first one gets it"), Cage->StartPuzzle(*Kid3) && !Cage->StartPuzzle(*Helper));
            TestFalse(TEXT("The other cannot play along"), Cage->SubmitNote(*Helper, Cage->GetLockData().Sequence[0]));
            TestTrue(TEXT("A bonk takes their hand off the lock"), Kid3->KnockDown() && Cage->GetLockData().State == EPlaypenLockState::Idle);
            Kid3->RecoverFromBonk();
            TestTrue(TEXT("Helper starts 2-prisoner puzzle"), Cage->StartPuzzle(*Helper));
            TestEqual(TEXT("2+ detained babies scale sequence length to 4 notes"), Cage->GetLockData().Sequence.Num(), 4);
            const TArray<uint8> Seq4 = Cage->GetLockData().Sequence;
            Kid3->SetActorLocation({215, 29, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
            Advance(1);
            TestTrue(TEXT("A friend stepping in between does not take the rescuer's hand off the lock"), Cage->GetLockData().Sequence == Seq4);
            Kid3->SetActorLocation({285, 150, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
            Advance(27);
            for (uint8 Note : Seq4)
            {
                Cage->SubmitNote(*Helper, Note);
            }
            TestTrue(TEXT("Solving unlocks and frees ALL detained babies cleanly outside"),
                Kid->Detention == EHouseDetention::Free && Kid2->Detention == EHouseDetention::Free &&
                Kid->GetActorLocation().X > 155 && Kid2->GetActorLocation().X > 155);

            // Three kids in a row stand in the way of all seven seats.
            const FTransform& Pen = Cage->GetActorTransform();
            double Along = 78.0;
            for (AHouseHider* Body : {Kid, Kid2, Helper})
            {
                Body->Detention = EHouseDetention::Caged;
                Body->SetActorLocation(Pen.TransformPosition({Along, 0, 0}) + FVector(0, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
                Along -= 78.0;
            }
            Kid3->SetActorLocation({850, 0, KidFloorZ()}, false, nullptr, ETeleportType::TeleportPhysics);
            Mom->SetActorLocationAndRotation({730, 0, MomFloorZ()}, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
            if (TestTrue(TEXT("A fourth baby can be downed"), Kid3->KnockDown()))
            {
                Mom->HandleCarryInteraction();
                Mom->SetActorLocationAndRotation({235, -60, MomFloorZ()}, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
                for (const FVector& Seat : {FVector(100, 64, 0), FVector(100, -64, 0), FVector(-100, 64, 0), FVector(-100, -64, 0), FVector(0, 64, 0), FVector(0, -64, 0), FVector(-50, 0, 0)})
                {
                    TestFalse(TEXT("No seat has room for another"), Kid3->EnterCage(Pen.TransformPosition(Seat), Pen));
                }
                TestTrue(TEXT("Mom puts the fourth one in all the same"), Cage->Deposit(*Mom) && Cage->GetPrisonerCount() == 4 && !Mom->CarriedKid);
                const FVector Seat = Pen.InverseTransformPosition(Kid3->GetActorLocation());
                TestTrue(TEXT("inside the rails"), FMath::Abs(Seat.X) <= 101 && FMath::Abs(Seat.Y) <= 65);
            }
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
        HouseTestWorld::Destroy(*World);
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
    Helper->SetPlayerState(World->SpawnActor<AHousePlayerState>());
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

    Mom->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Mom->Crouch();
    Mom->GetCharacterMovement()->Crouch();
    TestTrue(TEXT("Mom is creeping"), Mom->bIsCrouched);
    Mom->Stun();
    TestTrue(TEXT("Mom passed out on stun"), Mom->bPassedOut);
    TestFalse(TEXT("from her full height"), Mom->bIsCrouched);
    TestEqual(TEXT("Mom movement disabled while passed out"), Mom->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
    const double FirstStunUntil = Mom->StunnedUntil;
    World->Tick(LEVELTICK_All, 0.2f);
    Mom->Stun();
    TestEqual(TEXT("Repeated stun while passed out is ignored"), Mom->StunnedUntil, FirstStunUntil);
    Mom->bPassedOut = false;
    Mom->OnRep_PassedOut();
    TestTrue(TEXT("OnRep_PassedOut restores movement mode out of MOVE_None"),
        Mom->GetCharacterMovement()->MovementMode != MOVE_None);
    TestEqual(TEXT("Awake again she stands on the floor, not in it"), Mom->GetMesh()->GetRelativeLocation(), MomClass->GetDefaultObject<AHouseSeeker>()->GetMesh()->GetRelativeLocation());

    Helper->SetActorLocationAndRotation(FVector(880, 500, KidFloorZ()), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
    UCharacterMovementComponent* HelperMove = Helper->GetCharacterMovement();
    HelperMove->SetMovementMode(MOVE_Walking);
    Helper->Crouch();
    HelperMove->Crouch();
    TestTrue(TEXT("Helper is crouched before mantle check"), Helper->bIsCrouched);
    TestTrue(TEXT("Mantle is rejected while crouched"), !Helper->TryMantle() && HelperMove->MovementMode != MOVE_Flying);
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
        HouseTestWorld::Destroy(*World);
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
    AHouseSpot* Nearer = World->SpawnActor<AHouseSpot>(FVector(-125, 70, 72), FRotator(0, 90, 0));
    Nearer->DispatchBeginPlay();
    Mom->SetActorLocation(FVector(-125, -40, MomFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    TestTrue(TEXT("On the server another spot is nearer to both"), Kid2->FindNearbySpot() == Nearer && Mom->FindNearbySpot() == Nearer);
    Mom->HandleCheckSpotRequest(Spot);
    TestTrue(TEXT("Mom checks the spot she asked for, not the nearest one"), Spot->GetRepState().CheckingSeeker == Mom);
    Spot->HandleSlipperImpact(Spot->GetActorLocation());
    Advance(40);
    Kid2->SetVoiceTransmitting(true);
    Kid2->HandleHideInteractRequest(Spot);
    TestTrue(TEXT("A kid hides in the spot they asked for, not the nearest one"), Kid2->HideSpot == Spot);
    Nearer->Destroy();
    Advance(8);
    TestTrue(TEXT("A kid already talking when they climb in shakes the door"), Spot->GetRepState().bOccupantTalking);
    Kid2->SetVoiceTransmitting(false);
    TestFalse(TEXT("The door calms down when they let go of the key"), Spot->GetRepState().bOccupantTalking);
    const auto DoorComesToRest = [&]
    {
        for (int32 Frame = 0; Frame < 40 && Spot->SpotAnimator->IsComponentTickEnabled(); ++Frame)
        {
            Advance(1, 0.2f);
        }
        return !Spot->SpotAnimator->IsComponentTickEnabled();
    };
    TestTrue(TEXT("The door comes to rest behind them, even at five frames a second"), DoorComesToRest());

    Kid2->JailbreakGraceEndsAt = World->GetTimeSeconds() + 2.0;
    Mom->HandleCheckSpotRequest(Spot);
    TestTrue(TEXT("Mom opens the door on a kid who was freed a moment ago"), Spot->IsDoorVisuallyOpen());
    Advance(9);
    TestTrue(TEXT("She cannot take them"), Spot->GetOccupant() == Kid2 && Kid2->HideSpot == Spot && !Spot->IsDoorVisuallyOpen());
    TestTrue(TEXT("and the door falls shut again"), DoorComesToRest());

    AActor* Crate = World->SpawnActor<AActor>();
    UBoxComponent* CrateBox = NewObject<UBoxComponent>(Crate);
    Crate->SetRootComponent(CrateBox);
    CrateBox->SetRelativeLocation({-180, 0, 62});
    CrateBox->InitBoxExtent({110, 110, 60});
    CrateBox->SetCollisionProfileName(TEXT("PhysicsActor"));
    CrateBox->RegisterComponent();
    Kid2->HandleHideInteractRequest(Spot);
    Advance(20);
    TestTrue(TEXT("A kid gets out although something big was shoved in front of the door"), !Kid2->HideSpot && !Spot->GetOccupant() && Kid2->GetCharacterMovement()->MovementMode == MOVE_Walking);
    TestFalse(TEXT("and stands beside it, not in it"), CrateBox->OverlapComponent(Kid2->GetActorLocation(), FQuat::Identity, Kid2->GetCapsuleComponent()->GetCollisionShape()));
    Crate->Destroy();
    Kid2->SetActorLocation(FVector(-125, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);

    // A guest who presses E twice in a row climbs in before their own screen shows them as a toy.
    AHouseProp* Toy = World->SpawnActor<AHouseProp>(FVector(-260, -160, 20), FRotator::ZeroRotator);
    Toy->Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")));
    Toy->SetActorScale3D(FVector(0.4));
    Toy->DispatchBeginPlay();
    State->MatchMode = EHouseMatchMode::ToyPropHunt;
    TestTrue(TEXT("A kid turns into a toy"), Kid2->GetDisguise()->Become(Toy) && Kid2->GetDisguise()->IsDisguised());
    Kid2->HandleHideInteractRequest(Spot);
    TestTrue(TEXT("and hides without taking it along"), Kid2->HideSpot == Spot && !Kid2->GetDisguise()->IsDisguised());
    State->MatchMode = EHouseMatchMode::Classic;
    Toy->Destroy();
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
        HouseTestWorld::Destroy(*World);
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
    TestEqual(TEXT("Fast round kids win sets FREEDOM banner"), State->Round.ClimaxBanner, FString(TEXT("FREEDOM!")));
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
    TestTrue(TEXT("Host can pause auto-return"), State->Round.bAutoReturnPaused && State->Round.PhaseEndServerTime == 0.0);
    Mode->RequestToggleAutoReturn(Host);
    TestTrue(TEXT("Host can resume auto-return"), !State->Round.bAutoReturnPaused && State->Round.PhaseEndServerTime > 0.0);

    Mode->RequestToggleAutoRotateMom(Host);
    TestTrue(TEXT("Host can toggle Mom auto-rotation"), State->Round.bAutoRotateMom);
    State->Intro = EHouseIntro::Off;
    Mode->RequestPlayAgain(Host);
    TestEqual(TEXT("Play Again enters Glance phase"), State->Round.Phase, EHousePhase::Glance);
    TestEqual(TEXT("Play Again restores time dilation to 1.0"), UGameplayStatics::GetGlobalTimeDilation(World), 1.0f);
    TestTrue(TEXT("Auto-rotate Mom reassigns seeker to another player"), Mode->SeekerPlayer.Get() != Host);
    TestTrue(TEXT("Play Again resets round stats cleanly"),
        HostPS->SlipperBonks == 0 && HostPS->FirstBonkSeconds < 0.f && Kid1PS->KidsRescued == 0 && Kid2PS->PropsYeeted == 0);

    Mode->RequestReturnToLobby(Kid1Ctrl);
    TestEqual(TEXT("Only the host can call everybody back to the lobby"), State->Round.Phase, EHousePhase::Glance);

    const AController* RotatedMom = Mode->SeekerPlayer.Get();
    State->Round.Phase = EHousePhase::Hunt;
    Mode->Finish(TEXT("MOM WINS!"), true);
    Mode->RequestReturnToLobby(Host);
    TestEqual(TEXT("Host can return from Results directly to Lobby"), State->Round.Phase, EHousePhase::Lobby);
    TestTrue(TEXT("ROTATE MOM also applies on the way back to the lobby"), Mode->SeekerPlayer.Get() != RotatedMom);
    TestEqual(TEXT("Return from Results restores time dilation to 1.0"), UGameplayStatics::GetGlobalTimeDilation(World), 1.0f);

    // A kid on either side of the only start keeps nobody out of the round.
    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    Mode->HiderClass = BabyClass;
    Mode->SeekerClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    const auto AddStart = [World](const TCHAR* Tag, const FVector& Place)
    {
        APlayerStart* Start = World->SpawnActor<APlayerStart>(Place, FRotator::ZeroRotator);
        Start->PlayerStartTag = Tag;
        return Start;
    };
    APlayerStart* FrontDoor = AddStart(TEXT("Mom"), {0, 0, MomFloorZ()});
    AddStart(TEXT("Kid"), {900, 0, KidFloorZ()});
    for (const double Side : {-90.0, 90.0})
    {
        World->SpawnActor<AHouseHider>(BabyClass, FVector(0, Side, KidFloorZ()), FRotator::ZeroRotator, CtrlParams);
    }
    AController* LateMom = Mode->SeekerPlayer.Get();
    // The engine only minds who stands where once the world is up.
    World->bActorsInitialized = true;
    Mode->RestartPlayerAtPlayerStart(LateMom, FrontDoor);
    TestNull(TEXT("There is no room for Mom in front of the door"), LateMom->GetPawn());
    Mode->SpawnRole(EHouseRole::Seeker, TEXT("Mom"));
    TestNotNull(TEXT("Mom comes in all the same"), LateMom->GetPawn<AHouseSeeker>());
    Mode->SpawnRole(EHouseRole::Hider, TEXT("Kid"));
    TestTrue(TEXT("Two kids come in by the same start"), !State->PlayerArray.ContainsByPredicate([](const APlayerState* Each) { return !Each->GetPawn(); }));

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
        HouseTestWorld::Destroy(*World);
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
    {
        // Walking up a ramp can put her feet on it the moment it leaves, and it must not carry her along.
        const FVector InTheAir = Mom->Slipper->GetActorLocation();
        Mom->Slipper->SetActorLocation(Mom->GetActorLocation() - FVector(0, 0, Mom->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 17.0));
        FFindFloorResult Under;
        Mom->GetCharacterMovement()->FindFloor(Mom->GetActorLocation(), Under, false);
        TestTrue(TEXT("Mom never stands on her flying slipper"), Under.HitResult.GetActor() != Mom->Slipper);
        Mom->Slipper->SetActorLocation(InTheAir);
    }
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
        HouseTestWorld::Destroy(*World);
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
    Kid->SetActorLocation(FVector(0, 0, KidFloorZ() + 60.0), false, nullptr, ETeleportType::TeleportPhysics);
    Move->SetMovementMode(MOVE_Falling);
    Kid->StartCrouch();
    Advance(1);
    TestFalse(TEXT("Nobody crouches in mid-air"), Kid->bIsCrouched);
    Advance(30);
    TestTrue(TEXT("With the key still down they crouch once they land"), Kid->bIsCrouched);
    Kid->StopCrouch();
    Advance(20);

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
    Kid->TryMantle();
    TestEqual(TEXT("LowVault enters MOVE_Flying"), Move->MovementMode.GetValue(), MOVE_Flying);
    Advance(20);
    TestTrue(TEXT("LowVault completes onto 44 cm ledge"), !Kid->bMantling && Kid->GetActorLocation().Z > 44.f + 90.f);

    Kid->SetActorLocation(FVector(0, 215, KidFloorZ() + 16.f), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, 90, 0));
    Move->SetMovementMode(MOVE_Falling);
    Advance(1);
    FHouseMantlePlan HighPlan;
    TestTrue(TEXT("Finds HighMantle from mid-air onto 108 cm ledge"), Kid->FindMantle(HighPlan) && HighPlan.Tier == EHouseMantleTier::HighMantle);
    Kid->TryMantle();
    TestEqual(TEXT("HighMantle enters MOVE_Flying"), Move->MovementMode.GetValue(), MOVE_Flying);
    Advance(28);
    TestTrue(TEXT("HighMantle lands cleanly on 108 cm ledge"), !Kid->bMantling && Kid->GetActorLocation().Z > 108.f + 90.f);

    Kid->SetActorLocation(FVector(-175, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->SetActorRotation(FRotator(0, 180, 0));
    Move->SetMovementMode(MOVE_Walking);
    Advance(3);
    FHouseMantlePlan CrouchPlan;
    TestTrue(TEXT("Low-ceiling ledge falls back to crouched landing"), Kid->FindMantle(CrouchPlan) && CrouchPlan.bEndCrouched);
    Kid->TryMantle();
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

    // When a packet is lost, a guest hears of the bonk before the end of the roll it cut short.
    Kid->DodgeRollUntil = 0.0;
    TestTrue(TEXT("Rolls once more"), Kid->StartDodgeRoll(&RollDir) && Kid->bIsCrouched);
    Kid->Detention = EHouseDetention::Downed;
    Kid->EndDodgeRoll(true);
    TestFalse(TEXT("Bonked in mid-roll, nobody gets up crouching"), Move->bWantsToCrouch);
    Kid->Detention = EHouseDetention::Free;
    Advance(5);

    State->MatchMode = EHouseMatchMode::ToyPropHunt;
    TestTrue(TEXT("Free kid can dress up as a toy"), Kid->GetDisguise()->CanDisguise());
    const FVector CageFloor = Cage->GetActorLocation();
    Kid->Detention = EHouseDetention::Caged;
    Kid->ApplyDetention();
    Kid->SetActorLocation(CageFloor + FVector(0, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
    Advance(2);
    FHouseMantlePlan CagePlan;
    TestFalse(TEXT("Caged kid cannot jump"), Kid->CanJump());
    TestFalse(TEXT("Caged kid cannot mantle over playpen rails"), Kid->FindMantle(CagePlan));
    TestFalse(TEXT("Caged kid cannot dodge roll out of playpen"), Kid->StartDodgeRoll(&RollDir));
    TestFalse(TEXT("Caged kid cannot dress up as a toy"), Kid->GetDisguise()->CanDisguise());
    Kid->StartCrouch();
    double Furthest = 0.0;
    int32 Escapes = 0;
    for (int32 Direction = 0; Direction < 16; ++Direction)
    {
        Kid->SetActorLocation(CageFloor + FVector(0, 0, KidFloorZ()), false, nullptr, ETeleportType::TeleportPhysics);
        for (int32 Frame = 0; Frame < 60; ++Frame)
        {
            Kid->AddMovementInput(FRotator(0, Direction * 22.5, 0).Vector());
            Advance(1);
        }
        const FVector Place = Cage->GetActorTransform().InverseTransformPosition(Kid->GetActorLocation());
        Furthest = FMath::Max(Furthest, Place.Size2D());
        Escapes += FMath::Abs(Place.X) > 155.0 || FMath::Abs(Place.Y) > 116.0 ? 1 : 0;
    }
    TestTrue(TEXT("Caged kid can creep about"), Kid->bIsCrouched && Furthest > 60.0);
    TestEqual(TEXT("but not out between the bars"), Escapes, 0);

    return true;
}

#endif
