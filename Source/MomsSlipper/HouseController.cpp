#include "HouseController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "HouseCage.h"
#include "HouseGameInstance.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHUD.h"
#include "HouseLobbyWidget.h"
#include "HousePlayerState.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"

AHouseController::AHouseController()
{
    bAutoManageActiveCameraTarget = false;
}

void AHouseController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ThisClass::StartVoice);
    InputComponent->BindKey(EKeys::V, IE_Released, this, &ThisClass::StopVoice);
}

void AHouseController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(LobbyCamera))
    {
        LobbyCamera->Destroy();
    }
    Super::EndPlay(Reason);
}

void AHouseController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (!IsLocalController())
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    if ((!GlanceCamera || !SpectatorCamera || !BlackoutCamera || !LobbyCameraAnchor) &&
        GetWorld()->GetRealTimeSeconds() >= NextCameraSearch)
    {
        NextCameraSearch = GetWorld()->GetRealTimeSeconds() + .35;
        for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
        {
            if (It->ActorHasTag(TEXT("GlanceCamera")))
            {
                GlanceCamera = *It;
            }
            if (It->ActorHasTag(TEXT("SpectatorCamera")))
            {
                SpectatorCamera = *It;
            }
            if (It->ActorHasTag(TEXT("BlackoutCamera")))
            {
                BlackoutCamera = *It;
            }
            if (It->ActorHasTag(TEXT("LobbyCamera")))
            {
                LobbyCameraAnchor = *It;
            }
        }
    }

    AActor* Target = GetPawn();
    if (!Target)
    {
        const AHousePlayerState* RoleState = GetPlayerState<AHousePlayerState>();
        const bool bMom = RoleState && RoleState->HouseRole == EHouseRole::Seeker;
        if (State->Round.Phase == EHousePhase::Lobby)
        {
            UpdateLobbyCamera(DeltaSeconds);
            Target = LobbyCamera ? LobbyCamera.Get() : GlanceCamera.Get();
        }
        else if (State->Round.Phase == EHousePhase::Glance && bMom)
        {
            Target = GlanceCamera;
        }
        else if (State->Round.Phase == EHousePhase::Glance || State->Round.Phase == EHousePhase::Chaos)
        {
            Target = BlackoutCamera;
        }
        else
        {
            Target = SpectatorCamera;
        }
    }
    if (Target && RequestedViewTarget.Get() != Target)
    {
        RequestedViewTarget = Target;
        const bool bBlendFromLobby = GetViewTarget() == LobbyCamera && Target == GlanceCamera;
        if (bBlendFromLobby)
        {
            SetViewTargetWithBlend(Target, 0.7f, VTBlend_Cubic);
        }
        else
        {
            SetViewTarget(Target);
        }
    }
}

void AHouseController::UpdateLobbyCamera(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Time = World->GetRealTimeSeconds();
    const FVector BaseLoc = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorLocation() : FVector(-206, -850, 197);
    const FRotator BaseRot = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorRotation()
        : (FVector(-510, 925, 192) - BaseLoc).Rotation();
    const AHouseHUD* HUD = GetHUD<AHouseHUD>();
    const EHouseLobbyView View = HUD ? HUD->GetLobbyView() : EHouseLobbyView::Title;
    FVector TargetOffset = FVector::ZeroVector;
    float TargetYaw = 0.f;
    switch (View)
    {
    case EHouseLobbyView::Browser: TargetOffset = FVector(29, -26, 4); TargetYaw = -.45f; break;
    case EHouseLobbyView::Connected: TargetOffset = FVector(47, 18, 0); TargetYaw = .35f; break;
    case EHouseLobbyView::Options: TargetOffset = FVector(77, -16, 7); TargetYaw = -.70f; break;
    default: break;
    }
    LobbyCameraOffset = FMath::VInterpTo(LobbyCameraOffset, TargetOffset, DeltaSeconds, 2.4f);
    LobbyCameraYaw = FMath::FInterpTo(LobbyCameraYaw, TargetYaw, DeltaSeconds, 2.4f);
    const FVector CamLoc = BaseLoc + BaseRot.RotateVector(LobbyCameraOffset +
        FVector(FMath::Cos(Time * .24) * 5.0, FMath::Sin(Time * .23) * 12.0, FMath::Sin(Time * .29) * 4.0));
    const FRotator CamRot = BaseRot + FRotator(
        FMath::Sin(Time * .23) * .18, LobbyCameraYaw + FMath::Cos(Time * .19) * .26, 0.0);

    bool bNewCamera = false;
    if (!LobbyCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        Params.Owner = this;
        LobbyCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamLoc, CamRot, Params);
        bNewCamera = LobbyCamera != nullptr;
    }
    if (!LobbyCamera)
    {
        return;
    }
    if (bNewCamera || AppliedLobbyCameraAnchor.Get() != LobbyCameraAnchor)
    {
        AppliedLobbyCameraAnchor = LobbyCameraAnchor;
        UCameraComponent* Camera = LobbyCamera->GetCameraComponent();
        const UCameraComponent* Anchor = LobbyCameraAnchor ? LobbyCameraAnchor->GetCameraComponent() : nullptr;
        Camera->SetFieldOfView(Anchor ? Anchor->FieldOfView : 64.f);
        Camera->bConstrainAspectRatio = false;
        Camera->bOverrideAspectRatioAxisConstraint = true;
        Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
        if (Anchor)
        {
            Camera->PostProcessSettings = Anchor->PostProcessSettings;
            Camera->PostProcessBlendWeight = Anchor->PostProcessBlendWeight;
        }
    }
    if (LobbyCameraAnchor)
    {
        const float AnchorFocus = LobbyCameraAnchor->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance;
        LobbyCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance =
            FMath::Max(100.f, AnchorFocus - static_cast<float>(LobbyCameraOffset.X));
    }

    LobbyCamera->SetActorLocationAndRotation(CamLoc, CamRot);
}

void AHouseController::LobbyStartRound()
{
    ServerStartRound();
}

void AHouseController::LobbyAssignMom(int32 TargetPlayerId)
{
    ServerAssignMom(TargetPlayerId);
}

void AHouseController::LobbyHost()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->HostLobby();
    }
}

void AHouseController::LobbyFind()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        SelectedLobby = 0;
        Instance->FindLobbies();
    }
}

void AHouseController::LobbyJoin(int32 Index)
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        LobbySelect(Index);
        Instance->JoinLobby(SelectedLobby);
    }
}

void AHouseController::LobbyInvite()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->InviteFriends();
    }
}

void AHouseController::LobbyLeave()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>(); Instance && !GetWorld()->IsPlayInEditor())
    {
        Instance->LeaveLobby();
    }
}

void AHouseController::LobbySelect(int32 Index)
{
    if (const UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        const int32 Count = Instance->GetLobbyCount();
        SelectedLobby = Count > 0 ? FMath::Clamp(Index, 0, Count - 1) : 0;
    }
    else
    {
        SelectedLobby = FMath::Max(0, Index);
    }
}

void AHouseController::LobbyQuit()
{
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AHouseController::ServerStartRound_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestStart(this);
    }
}

void AHouseController::ServerAssignMom_Implementation(int32 TargetPlayerId)
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestSetMom(this, TargetPlayerId);
    }
}

void AHouseController::RequestStartRescue()
{
    if (IsLocalController())
    {
        ServerRequestStartRescue();
    }
}

void AHouseController::SubmitRescueInput(uint8 Note)
{
    if (IsLocalController())
    {
        ServerSubmitRescueInput(Note);
    }
}

void AHouseController::CancelRescue()
{
    if (IsLocalController())
    {
        ServerCancelRescue();
    }
}

void AHouseController::ServerRequestStartRescue_Implementation()
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        if (AHouseCage* Cage = AHouseCage::FindReachable(*Kid))
        {
            Cage->StartPuzzle(*Kid);
        }
    }
}

void AHouseController::ServerSubmitRescueInput_Implementation(uint8 Note)
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        AHouseCage* Cage = AHouseCage::FindActiveFor(*Kid);
        if (!Cage)
        {
            Cage = AHouseCage::FindReachable(*Kid);
        }
        if (Cage)
        {
            Cage->SubmitNote(*Kid, Note);
        }
    }
}

void AHouseController::ServerCancelRescue_Implementation()
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        if (AHouseCage* Cage = AHouseCage::FindActiveFor(*Kid))
        {
            Cage->CancelPuzzle(Kid);
        }
    }
}

void AHouseController::StartVoice()
{
    if (GetPawn())
    {
        StartTalking();
    }
}

void AHouseController::StopVoice()
{
    StopTalking();
}
