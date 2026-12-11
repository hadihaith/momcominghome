#include "HouseController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "HouseGameInstance.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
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
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ThisClass::StartRound);
    InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ThisClass::HostLobby);
    InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ThisClass::FindLobbies);
    InputComponent->BindKey(EKeys::I, IE_Pressed, this, &ThisClass::InviteFriends);
    InputComponent->BindKey(EKeys::F4, IE_Pressed, this, &ThisClass::LeaveLobby);
    InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ThisClass::PreviousLobby);
    InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ThisClass::NextLobby);
    InputComponent->BindKey(EKeys::J, IE_Pressed, this, &ThisClass::JoinLobby);
    InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ThisClass::StartVoice);
    InputComponent->BindKey(EKeys::V, IE_Released, this, &ThisClass::StopVoice);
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
    if (!GlanceCamera || !SpectatorCamera || !BlackoutCamera)
    {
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
            UpdateLobbyCamera();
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
    if (Target && GetViewTarget() != Target)
    {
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

void AHouseController::UpdateLobbyCamera()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Time = World->GetRealTimeSeconds();
    const FVector BaseLoc = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorLocation() : FVector(40, -2195, 1860);
    const FRotator BaseRot = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorRotation()
        : (FVector(40, 190, 90) - BaseLoc).Rotation();
    const FVector CamLoc = BaseLoc + BaseRot.RotateVector(FVector(
        FMath::Cos(Time * 0.19) * 8.0,
        FMath::Sin(Time * 0.23) * 22.0,
        FMath::Sin(Time * 0.27) * 7.0));
    const FRotator CamRot = BaseRot + FRotator(
        FMath::Sin(Time * 0.23) * 0.28, FMath::Cos(Time * 0.19) * 0.38, 0.0);

    if (!LobbyCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        LobbyCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamLoc, CamRot, Params);
        if (LobbyCamera)
        {
            UCameraComponent* Camera = LobbyCamera->GetCameraComponent();
            const UCameraComponent* Anchor = LobbyCameraAnchor ? LobbyCameraAnchor->GetCameraComponent() : nullptr;
            Camera->SetFieldOfView(Anchor ? Anchor->FieldOfView : 61.f);
            Camera->bConstrainAspectRatio = false;
            if (Anchor)
            {
                Camera->PostProcessSettings = Anchor->PostProcessSettings;
                Camera->PostProcessBlendWeight = Anchor->PostProcessBlendWeight;
            }
        }
        return;
    }

    LobbyCamera->SetActorLocationAndRotation(CamLoc, CamRot);
}

void AHouseController::LobbyStartRound()
{
    StartRound();
}

void AHouseController::LobbyAssignMom(int32 TargetPlayerId)
{
    ServerAssignMom(TargetPlayerId);
}

void AHouseController::LobbyHost()
{
    HostLobby();
}

void AHouseController::LobbyFind()
{
    FindLobbies();
}

void AHouseController::LobbyJoin(int32 Index)
{
    LobbySelect(Index);
    JoinLobby();
}

void AHouseController::LobbyInvite()
{
    InviteFriends();
}

void AHouseController::LobbyLeave()
{
    LeaveLobby();
}

void AHouseController::LobbySelect(int32 Index)
{
    if (const UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        const int32 Count = Instance->GetLobbyNames().Num();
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

void AHouseController::StartRound()
{
    ServerStartRound();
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

void AHouseController::HostLobby()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->HostLobby();
    }
}

void AHouseController::FindLobbies()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        SelectedLobby = 0;
        Instance->FindLobbies();
    }
}

void AHouseController::JoinLobby()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->JoinLobby(SelectedLobby);
    }
}

void AHouseController::InviteFriends()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->InviteFriends();
    }
}

void AHouseController::LeaveLobby()
{
    if (!GetWorld()->IsPlayInEditor())
    {
        if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
        {
            Instance->LeaveLobby();
        }
    }
}

void AHouseController::PreviousLobby()
{
    SelectedLobby = FMath::Max(0, SelectedLobby - 1);
}

void AHouseController::NextLobby()
{
    if (const UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        SelectedLobby = FMath::Clamp(SelectedLobby + 1, 0, FMath::Max(0, Instance->GetLobbyNames().Num() - 1));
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
