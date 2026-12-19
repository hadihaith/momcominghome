#include "HouseController.h"
#include "HouseChaosEvents.h"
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
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "HouseTypes.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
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
    InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ThisClass::EmoteKey4);
    InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ThisClass::EmoteKey5);
    InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ThisClass::EmoteKey6);
    InputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &ThisClass::EmoteKey7);
}

EHouseEmote AHouseController::EmoteForKey(const FKey& Key)
{
    return Key == EKeys::Four ? EHouseEmote::PointAndLaugh
        : Key == EKeys::Five ? EHouseEmote::FloorFlop
        : Key == EKeys::Six ? EHouseEmote::VictoryDance
        : Key == EKeys::Seven ? EHouseEmote::SpinTPose : EHouseEmote::None;
}

void AHouseController::EmoteKey4() { EmoteKey(EHouseEmote::PointAndLaugh); }
void AHouseController::EmoteKey5() { EmoteKey(EHouseEmote::FloorFlop); }
void AHouseController::EmoteKey6() { EmoteKey(EHouseEmote::VictoryDance); }
void AHouseController::EmoteKey7() { EmoteKey(EHouseEmote::SpinTPose); }

void AHouseController::EmoteKey(const EHouseEmote Emote)
{
    // The lobby and results screens read these keys themselves, so a typed join code never emotes.
    if (GetPawn())
    {
        RequestEmote(Emote);
    }
}

void AHouseController::RequestEmote(const EHouseEmote Emote)
{
    if (IsLocalController() && Emote != EHouseEmote::None)
    {
        ServerPlayEmote(Emote);
    }
}

void AHouseController::ServerPlayEmote_Implementation(const EHouseEmote Emote)
{
    AHousePlayerState* State = GetPlayerState<AHousePlayerState>();
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (!State || !Game || Emote == EHouseEmote::None || Emote > EHouseEmote::Toot ||
        (Emote == EHouseEmote::Toot && Game->Round.Phase != EHousePhase::Lobby))
    {
        return;
    }
    const bool bOnScreenWithoutPawn = Game->Round.Phase == EHousePhase::Lobby || Game->Round.Phase == EHousePhase::Results;
    const AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn());
    if (Body ? Body->CanEmote() : bOnScreenWithoutPawn)
    {
        State->TriggerEmote(Emote);
    }
}

void AHouseController::LobbyToggleBabyVoice()
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Game && Game->HasAuthority() && IsLocalController())
    {
        Game->bBabyVoicePitch = !Game->bBabyVoicePitch;
        Game->ForceNetUpdate();
        FHouseSocialSettings::Get().bBabyVoicePitch = Game->bBabyVoicePitch;
        FHouseSocialSettings::Get().Save();
    }
}

void AHouseController::LobbyToggleChaosEvents()
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Game && Game->HasAuthority() && IsLocalController() && Game->Round.Phase == EHousePhase::Lobby)
    {
        Game->GetChaos()->SetEventsEnabled(!Game->GetChaos()->AreEventsEnabled());
        FHouseSocialSettings::Get().bChaosEvents = Game->GetChaos()->AreEventsEnabled();
        FHouseSocialSettings::Get().Save();
    }
}

void AHouseController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(LobbyCamera))
    {
        LobbyCamera->Destroy();
    }
    if (IsValid(PeekCamera))
    {
        PeekCamera->Destroy();
    }
    if (IsValid(VictoryCamera))
    {
        VictoryCamera->Destroy();
    }
    if (UWorld* World = GetWorld())
    {
        UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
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
    bool bExitingPeek = false;
    const bool bResultsPhase = (State->Round.Phase == EHousePhase::Results);
    if (bResultsPhase)
    {
        if (ResultsPhaseEnteredRealTime < 0.0)
        {
            ResultsPhaseEnteredRealTime = GetWorld()->GetRealTimeSeconds();
        }
    }
    else
    {
        ResultsPhaseEnteredRealTime = -1.0;
    }

    const AHouseHider* HiderPawn = Cast<AHouseHider>(Target);
    if (!bResultsPhase && HiderPawn && HiderPawn->IsHiding() && IsValid(HiderPawn->HideSpot))
    {
        UpdatePeekCamera(DeltaSeconds, *HiderPawn->HideSpot);
        if (PeekCamera)
        {
            Target = PeekCamera.Get();
        }
        bWasPeeking = true;
    }
    else
    {
        if (bWasPeeking)
        {
            bExitingPeek = true;
            bWasPeeking = false;
            ActivePeekSpot.Reset();
        }
        if (bResultsPhase && (GetWorld()->GetRealTimeSeconds() - ResultsPhaseEnteredRealTime) >= HouseRoundEndTiming::ClimaxTotalSeconds)
        {
            UpdateVictoryCamera(DeltaSeconds, State->Round.bMomWon);
            if (VictoryCamera)
            {
                Target = VictoryCamera.Get();
            }
        }
        else if (!Target)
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
    }
    if (Target && RequestedViewTarget.Get() != Target)
    {
        RequestedViewTarget = Target;
        const bool bBlendFromLobby = GetViewTarget() == LobbyCamera && Target == GlanceCamera;
        if (bBlendFromLobby)
        {
            SetViewTargetWithBlend(Target, 0.7f, VTBlend_Cubic);
        }
        else if (Target == VictoryCamera)
        {
            SetViewTargetWithBlend(Target, HouseRoundEndTiming::CameraBlendSeconds, VTBlend_Cubic);
        }
        else if (Target == PeekCamera)
        {
            SetViewTargetWithBlend(Target, HouseHidingTiming::PeekCameraBlend, VTBlend_Cubic);
        }
        else if (bExitingPeek && Target == GetPawn())
        {
            SetViewTargetWithBlend(Target, HouseHidingTiming::PeekExitBlend, VTBlend_Cubic);
        }
        else
        {
            SetViewTarget(Target);
        }
    }
}

void AHouseController::UpdatePeekCamera(float DeltaSeconds, AHouseSpot& Spot)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    if (!IsValid(PeekCamera))
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        PeekCamera = World->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
        if (PeekCamera && PeekCamera->GetCameraComponent())
        {
            PeekCamera->GetCameraComponent()->SetFieldOfView(88.f);
            PeekCamera->GetCameraComponent()->bConstrainAspectRatio = false;
        }
    }
    if (!IsValid(PeekCamera))
    {
        return;
    }

    const FTransform BaseXform = Spot.GetPeekCameraTransform();
    PeekBaseRot = BaseXform.Rotator();
    if (ActivePeekSpot.Get() != &Spot)
    {
        ActivePeekSpot = &Spot;
        SetControlRotation(PeekBaseRot);
    }

    FRotator Delta = (GetControlRotation() - PeekBaseRot).GetNormalized();
    Delta.Yaw = FMath::Clamp(Delta.Yaw, -HouseHidingTiming::PeekMaxYawDeg, HouseHidingTiming::PeekMaxYawDeg);
    Delta.Pitch = FMath::Clamp(Delta.Pitch, -HouseHidingTiming::PeekMaxPitchDeg, HouseHidingTiming::PeekMaxPitchDeg);
    Delta.Roll = 0.f;
    const FRotator ClampedRot = (PeekBaseRot + Delta).GetNormalized();
    if (!GetControlRotation().Equals(ClampedRot, 0.01f))
    {
        SetControlRotation(ClampedRot);
    }

    const double Time = World->GetTimeSeconds();
    FVector BobOffset(0.0, 0.0, FMath::Sin(Time * 1.9) * 1.1);
    if (Spot.HasActiveSneezeAlert(Time))
    {
        BobOffset += FVector(0.0, FMath::Sin(Time * 42.0) * 1.8, FMath::Cos(Time * 35.0) * 1.4);
    }
    PeekCamera->SetActorLocationAndRotation(BaseXform.GetLocation() + BobOffset, ClampedRot);
}

void AHouseController::UpdateLobbyCamera(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Time = World->GetRealTimeSeconds();
    const FVector BaseLoc = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorLocation() : FVector(-465, -1070, 249);
    const FRotator BaseRot = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorRotation()
        : (FVector(-576, 750, 65) - BaseLoc).Rotation();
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
    // Leans a little towards the pointer, turning back as it goes, so the near and far of the room slide past each other.
    FVector2D Pointer = FVector2D::ZeroVector;
    double MouseX = 0.0, MouseY = 0.0;
    int32 Width = 0, Height = 0;
    GetViewportSize(Width, Height);
    if (Width > 0 && Height > 0 && GetMousePosition(MouseX, MouseY))
    {
        Pointer = FVector2D(FMath::Clamp(MouseX / Width * 2.0 - 1.0, -1.0, 1.0), FMath::Clamp(MouseY / Height * 2.0 - 1.0, -1.0, 1.0));
    }
    LobbyPointer = FMath::Vector2DInterpTo(LobbyPointer, Pointer, DeltaSeconds, 3.2f);
    const FVector CamLoc = BaseLoc + BaseRot.RotateVector(LobbyCameraOffset +
        FVector(FMath::Cos(Time * .24) * 4.0, FMath::Sin(Time * .23) * 7.0 + LobbyPointer.X * 24.0, FMath::Sin(Time * .29) * 3.0 - LobbyPointer.Y * 11.0));
    const FRotator CamRot = BaseRot + FRotator(
        FMath::Sin(Time * .23) * .14 - LobbyPointer.Y * .35, LobbyCameraYaw + FMath::Cos(Time * .19) * .2 - LobbyPointer.X * .75, 0.0);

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

void AHouseController::UpdateVictoryCamera(float DeltaSeconds, bool bMomWon)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Time = World->GetRealTimeSeconds();
    FVector CamLoc;
    FRotator CamRot;
    float TargetFov = 55.f;
    float FocalDist = 420.f;

    if (bMomWon)
    {
        const AHouseCage* Cage = AHouseCage::FindAny(World);
        const FTransform Anchor = Cage ? Cage->GetActorTransform() : FTransform(FVector(-1050.0, 320.0, 0.0));
        const FVector BasePos = Anchor.TransformPosition(FVector(490.0, 230.0, 134.0));
        const FVector LookTarget = Anchor.TransformPosition(FVector(100.0, 90.0, 118.0));
        const FRotator Aim = (LookTarget - BasePos).Rotation();
        CamLoc = BasePos + Aim.RotateVector(FVector(
            FMath::Sin(Time * 0.42) * 5.0,
            FMath::Cos(Time * 0.36) * 8.0,
            FMath::Sin(Time * 0.51) * 3.5));
        CamRot = (LookTarget - CamLoc).Rotation() + FRotator(FMath::Sin(Time * 0.38) * 0.25, FMath::Cos(Time * 0.31) * 0.30, 0.0);
        TargetFov = 60.f;
        FocalDist = static_cast<float>(FVector::Distance(CamLoc, Anchor.TransformPosition(FVector(235.0, 25.0, 115.0))));
    }
    else
    {
        // Framed for AHouseHUD::UpdateVictoryDiorama, so it does not follow the lobby camera.
        const FVector BaseLoc(-465.0, -1070.0, 249.0);
        const FRotator BaseRot = (FVector(-576.0, 750.0, 65.0) - BaseLoc).Rotation();
        const FVector CloserPos = BaseLoc + BaseRot.RotateVector(FVector(240.0, -35.0, -35.0));
        const FVector LookTarget(-720.0, 560.0, 122.0);
        CamLoc = CloserPos + BaseRot.RotateVector(FVector(
            FMath::Cos(Time * 0.38) * 6.0,
            FMath::Sin(Time * 0.33) * 10.0,
            FMath::Sin(Time * 0.44) * 4.0));
        CamRot = (LookTarget - CamLoc).Rotation() + FRotator(FMath::Sin(Time * 0.35) * 0.28, FMath::Cos(Time * 0.29) * 0.34, 0.0);
        TargetFov = 58.f;
        FocalDist = static_cast<float>(FVector::Distance(CamLoc, FVector(-990.0, 510.0, 125.0)));
    }

    bool bNewCamera = false;
    if (!VictoryCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        Params.Owner = this;
        VictoryCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamLoc, CamRot, Params);
        bNewCamera = VictoryCamera != nullptr;
    }
    if (!VictoryCamera)
    {
        return;
    }

    if (bNewCamera || AppliedVictoryCameraAnchor.Get() != LobbyCameraAnchor)
    {
        AppliedVictoryCameraAnchor = LobbyCameraAnchor;
        UCameraComponent* Camera = VictoryCamera->GetCameraComponent();
        Camera->bConstrainAspectRatio = false;
        Camera->bOverrideAspectRatioAxisConstraint = true;
        Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
        if (LobbyCameraAnchor && LobbyCameraAnchor->GetCameraComponent())
        {
            Camera->PostProcessSettings = LobbyCameraAnchor->GetCameraComponent()->PostProcessSettings;
            Camera->PostProcessBlendWeight = LobbyCameraAnchor->GetCameraComponent()->PostProcessBlendWeight;
        }
    }

    if (UCameraComponent* Camera = VictoryCamera->GetCameraComponent())
    {
        Camera->SetFieldOfView(TargetFov);
        Camera->PostProcessBlendWeight = 1.0f;
        Camera->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
        Camera->PostProcessSettings.DepthOfFieldFstop = 2.0f;
        Camera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
        Camera->PostProcessSettings.DepthOfFieldFocalDistance = FMath::Max(120.f, FocalDist);
    }

    VictoryCamera->SetActorLocationAndRotation(CamLoc, CamRot);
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

void AHouseController::ResultsPlayAgain()
{
    ServerPlayAgain();
}

void AHouseController::ResultsReturnToLobby()
{
    ServerReturnToLobby();
}

void AHouseController::ResultsToggleAutoRotateMom()
{
    ServerToggleAutoRotateMom();
}

void AHouseController::ResultsToggleAutoReturn()
{
    ServerToggleAutoReturn();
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

void AHouseController::ServerPlayAgain_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestPlayAgain(this);
    }
}

void AHouseController::ServerReturnToLobby_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestReturnToLobby(this);
    }
}

void AHouseController::ServerToggleAutoRotateMom_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestToggleAutoRotateMom(this);
    }
}

void AHouseController::ServerToggleAutoReturn_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestToggleAutoReturn(this);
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

void AHouseController::RequestHideInteract(AHouseSpot* Spot)
{
    if (IsLocalController())
    {
        ServerRequestHideInteract(Spot);
    }
}

void AHouseController::RequestMomCheckSpot(AHouseSpot* Spot)
{
    if (IsLocalController())
    {
        ServerRequestMomCheckSpot(Spot);
    }
}

void AHouseController::ServerRequestHideInteract_Implementation(AHouseSpot* Spot)
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        Kid->HandleHideInteractRequest(Spot);
    }
}

void AHouseController::ServerRequestMomCheckSpot_Implementation(AHouseSpot* Spot)
{
    if (AHouseSeeker* Mom = Cast<AHouseSeeker>(GetPawn()))
    {
        Mom->HandleCheckSpotRequest(Spot);
    }
}

void AHouseController::ServerSetVoiceTalking_Implementation(bool bTalking)
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        Kid->SetVoiceTransmitting(bTalking);
    }
}

void AHouseController::StartVoice()
{
    if (GetPawn())
    {
        StartTalking();
        ServerSetVoiceTalking(true);
    }
}

void AHouseController::StopVoice()
{
    StopTalking();
    if (GetPawn())
    {
        ServerSetVoiceTalking(false);
    }
}
