#include "HouseSpectatorCam.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "HouseBindings.h"
#include "HouseControlSettings.h"
#include "HouseController.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseSpot.h"

namespace
{
    /** On a controller the next player shares a button with the microphone: a tap is the one, holding it the other. */
    constexpr double TapSeconds = 0.3;
    /** Nobody walks this far between two frames. */
    constexpr double LostSight = 500.0;
}

UHouseSpectatorCamComponent::UHouseSpectatorCamComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UHouseSpectatorCamComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(Camera)) { Camera->Destroy(); }
    Super::EndPlay(Reason);
}

AHouseController& UHouseSpectatorCamComponent::GetPlayer() const { return *CastChecked<AHouseController>(GetOwner()); }

EHouseSpectator UHouseSpectatorCamComponent::GetKind(const APlayerState* Viewer)
{
    const AHousePlayerState* Me = Cast<AHousePlayerState>(Viewer);
    const AHouseGameState* State = Me ? Me->GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    if (!State || (State->Round.Phase != EHousePhase::Chaos && State->Round.Phase != EHousePhase::Hunt))
    {
        return EHouseSpectator::None;
    }
    if (Me->HouseRole == EHouseRole::Waiting)
    {
        return Me->GetPawn() ? EHouseSpectator::None : EHouseSpectator::Waiting;
    }
    const AHouseHider* Kid = Me->HouseRole == EHouseRole::Hider ? Cast<AHouseHider>(Me->GetPawn()) : nullptr;
    return Kid && Kid->Detention == EHouseDetention::Caged ? EHouseSpectator::Detained : EHouseSpectator::None;
}

TArray<const APlayerState*> UHouseSpectatorCamComponent::GetValidSpectateTargetsForPlayer(const APlayerState* Viewer)
{
    TArray<const APlayerState*> Targets;
    const EHouseSpectator Kind = GetKind(Viewer);
    if (Kind == EHouseSpectator::None)
    {
        return Targets;
    }
    for (const APlayerState* Base : Viewer->GetWorld()->GetGameState()->PlayerArray)
    {
        const AHousePlayerState* Member = Cast<AHousePlayerState>(Base);
        if (!Member || Member == Viewer || !Cast<AHouseCharacter>(Member->GetPawn()))
        {
            continue;
        }
        if (Kind == EHouseSpectator::Detained)
        {
            // Mom's side has a seeker's body and a seeker's role. Neither will do.
            const AHouseHider* Kid = Cast<AHouseHider>(Member->GetPawn());
            if (!Kid || Member->HouseRole != EHouseRole::Hider || Member->bTattletale || Kid->Detention != EHouseDetention::Free) { continue; }
        }
        Targets.Add(Member);
    }
    Targets.Sort([](const APlayerState& A, const APlayerState& B) { return A.GetPlayerId() < B.GetPlayerId(); });
    return Targets;
}

bool UHouseSpectatorCamComponent::JustPressed(const EHouseAction Action) const
{
    const AHouseController& Player = GetPlayer();
    for (int32 Slot = 0; Slot < FHouseBindings::SlotCount; ++Slot)
    {
        if (const FKey& Key = FHouseBindings::Get().GetKey(Action, Slot); Key.IsValid() && Player.WasInputKeyJustPressed(Key)) { return true; }
    }
    return false;
}

int32 UHouseSpectatorCamComponent::ReadStep()
{
    const AHouseController& Player = GetPlayer();
    const double Now = GetWorld()->GetRealTimeSeconds();
    const FKey& Shoulder = FHouseBindings::GetInfo(EHouseAction::WatchNext).Pad;
    if (Player.WasInputKeyJustPressed(Shoulder)) { ShoulderPressedAt = Now; }
    if (JustPressed(EHouseAction::WatchNext) || (Player.WasInputKeyJustReleased(Shoulder) && Now - ShoulderPressedAt < TapSeconds)) { return 1; }
    return JustPressed(EHouseAction::WatchPrevious) || Player.WasInputKeyJustPressed(FHouseBindings::GetInfo(EHouseAction::WatchPrevious).Pad) ? -1 : 0;
}

void UHouseSpectatorCamComponent::Follow(const APlayerState* Next)
{
    Target = Next;
    TargetId = Next ? Next->GetPlayerId() : INDEX_NONE;
    bChoseHouse = !Next;
    bJustSwitched = true;
    if (const APawn* Body = Next ? Next->GetPawn() : nullptr)
    {
        const AHouseHider* Kid = Cast<AHouseHider>(Body);
        const AHouseSpot* Spot = Kid ? Kid->HideSpot.Get() : nullptr;
        // Behind their back, or facing the door they are behind.
        Look = FRotator(-14.0, Spot ? (-Spot->GetOutwardDirection()).Rotation().Yaw : Body->GetActorRotation().Yaw, 0.0);
    }
}

void UHouseSpectatorCamComponent::Cycle(const int32 Step)
{
    const APlayerState* Viewer = GetPlayer().PlayerState;
    const TArray<const APlayerState*> Targets = GetValidSpectateTargetsForPlayer(Viewer);
    if (Targets.IsEmpty())
    {
        Target.Reset();
        return;
    }
    const int32 Turns = Targets.Num() + (GetKind(Viewer) == EHouseSpectator::Waiting ? 1 : 0);
    int32 From = Targets.IndexOfByKey(Target.Get());
    if (From == INDEX_NONE && bChoseHouse && Turns > Targets.Num())
    {
        From = Targets.Num();
    }
    else if (From == INDEX_NONE)
    {
        // Where the lost one stood in the row.
        while (Targets.IsValidIndex(From + 1) && Targets[From + 1]->GetPlayerId() < TargetId) { ++From; }
        if (Step < 0) { ++From; }
    }
    const int32 Next = ((From + Step) % Turns + Turns) % Turns;
    Follow(Targets.IsValidIndex(Next) ? Targets[Next] : nullptr);
}

void UHouseSpectatorCamComponent::Toggle()
{
    if (bOrbiting)
    {
        ReturnToBody(HouseSpectatorTuning::BlendSeconds);
        return;
    }
    AHouseController& Player = GetPlayer();
    const TArray<const APlayerState*> Targets = GetValidSpectateTargetsForPlayer(Player.PlayerState);
    AHouseHider* Body = Player.GetPawn<AHouseHider>();
    if (GetKind(Player.PlayerState) != EHouseSpectator::Detained || Targets.IsEmpty() || !Body)
    {
        return;
    }
    // The friend from last time, if they are still about.
    const APlayerState* const* Last = Targets.FindByPredicate([this](const APlayerState* Each) { return Each->GetPlayerId() == TargetId; });
    Follow(Last ? *Last : Targets[0]);
    bOrbiting = true;
    Body->LetGoOfKeys();
    Body->DisableInput(&Player);
}

void UHouseSpectatorCamComponent::ReturnToBody(const float BlendSeconds)
{
    if (!bOrbiting)
    {
        return;
    }
    bOrbiting = false;
    Target.Reset();
    AHouseController& Player = GetPlayer();
    if (APawn* Body = Player.GetPawn())
    {
        Body->EnableInput(&Player);
        Player.SetViewTargetWithBlend(Body, BlendSeconds, VTBlend_Cubic, 0.f, true);
    }
}

AActor* UHouseSpectatorCamComponent::Update(const float DeltaSeconds)
{
    AHouseController& Player = GetPlayer();
    const EHouseSpectator Kind = GetKind(Player.PlayerState);
    if (Kind != EHouseSpectator::Detained) { ReturnToBody(HouseSpectatorTuning::ReturnSeconds); }
    if (Kind == EHouseSpectator::None)
    {
        Target.Reset();
        TargetId = INDEX_NONE;
        bChoseHouse = false;
        return nullptr;
    }
    if (Kind == EHouseSpectator::Detained)
    {
        if (JustPressed(EHouseAction::WatchTeam) || Player.WasInputKeyJustPressed(FHouseBindings::GetInfo(EHouseAction::WatchTeam).Pad)) { Toggle(); }
        if (!bOrbiting) { return nullptr; }
    }
    if (const int32 Step = ReadStep(); Step != 0) { Cycle(Step); }
    if (!bChoseHouse && !GetValidSpectateTargetsForPlayer(Player.PlayerState).Contains(Target.Get()))
    {
        // Just arrived, or whoever it was has left or been caught.
        Cycle(1);
    }
    const APawn* Body = Target.IsValid() ? Target->GetPawn() : nullptr;
    if (!Body)
    {
        ReturnToBody(HouseSpectatorTuning::BlendSeconds);
        return nullptr;
    }
    PlaceCamera(*Body, DeltaSeconds);
    if (bOrbiting && Camera) { Player.SetViewTargetWithBlend(Camera, HouseSpectatorTuning::BlendSeconds, VTBlend_Cubic, 0.f, true); }
    return Camera;
}

void UHouseSpectatorCamComponent::PlaceCamera(const APawn& Body, const float DeltaSeconds)
{
    using namespace HouseSpectatorTuning;
    AHouseController& Player = GetPlayer();
    if (!IsValid(Camera))
    {
        FActorSpawnParameters Spawn;
        Spawn.Owner = &Player;
        Spawn.ObjectFlags |= RF_Transient;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Camera = GetWorld()->SpawnActor<ACameraActor>(Body.GetActorLocation(), Look, Spawn);
        if (!Camera) { return; }
        Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
    }
    float MouseX = 0.f, MouseY = 0.f, StickX = 0.f, StickY = 0.f;
    if (!Player.IsLookInputIgnored())
    {
        Player.GetInputMouseDelta(MouseX, MouseY);
        Player.GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick, StickX, StickY);
    }
    const FHouseControlSettings& Controls = FHouseControlSettings::Get();
    const FVector2D Turn = Controls.ApplyToLook(FVector2D(MouseX, MouseY)) * 2.2 +
        Controls.ApplyToStick(FVector2D(StickX, StickY)) * (FHouseControlSettings::StickDegreesPerSecond * DeltaSeconds);
    Look.Yaw += Turn.X;
    Look.Pitch = FMath::Clamp(Look.Pitch + Turn.Y, -65.0, 25.0);

    // Of somebody in hiding only the door is seen, from the room.
    const AHouseHider* Kid = Cast<AHouseHider>(&Body);
    const AHouseSpot* Spot = Kid ? Kid->HideSpot.Get() : nullptr;
    const FVector Head = (Spot ? Spot->GetExitLocation() : Body.GetActorLocation()) + FVector(0, 0, HeadHeight);
    const bool bSnap = bJustSwitched || FVector::DistSquared(Head, Pivot) > FMath::Square(LostSight);
    bJustSwitched = false;
    Pivot = bSnap ? Head : FMath::VInterpTo(Pivot, Head, DeltaSeconds, LagSpeed);

    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSpectator), false, &Body);
    const FCollisionShape Probe = FCollisionShape::MakeSphere(ProbeRadius);
    FHitResult Wall;
    // Lagging behind must not take it round a corner through the wall.
    if (GetWorld()->SweepSingleByChannel(Wall, Head, Pivot, FQuat::Identity, ECC_Camera, Probe, Query)) { Pivot = Wall.Location; }
    const bool bHit = GetWorld()->SweepSingleByChannel(Wall, Pivot, Pivot - Look.Vector() * ArmLength, FQuat::Identity, ECC_Camera, Probe, Query);
    const double Room = bHit ? Wall.Distance : ArmLength;
    // In at once, and out again gently.
    Arm = bSnap || Room < Arm ? Room : FMath::FInterpTo(Arm, Room, static_cast<double>(DeltaSeconds), static_cast<double>(LagSpeed));
    Camera->SetActorLocationAndRotation(Pivot - Look.Vector() * Arm, Look);
}
