#include "HouseSpotAnimatorComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HouseGameState.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UHouseSpotAnimatorComponent::UHouseSpotAnimatorComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> WoodAsset(TEXT("/Game/House/Materials/M_Wood"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> RugAsset(TEXT("/Game/House/Materials/M_Rug"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MintAsset(TEXT("/Game/House/Materials/M_Mint"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> YellowAsset(TEXT("/Game/House/Materials/M_Yellow"));

    CubeMesh = CubeAsset.Object;
    SphereMesh = SphereAsset.Object;
    WoodMaterial = WoodAsset.Object;
    RugMaterial = RugAsset.Object;
    MintMaterial = MintAsset.Object;
    YellowMaterial = YellowAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> OpenSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Door_Open_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CreakSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_and_Door_Creak_01_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CloseSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Door_Close_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CurtainSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Bag_Handle_1-5_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ThudSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Shield_Wood_Impact_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SlamSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_Chop_1-4_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StingSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Punch_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SneezeSoundAsset(TEXT("/Game/House/Audio/S_Sneeze"));

    DoorOpenSound = OpenSoundAsset.Object;
    DoorCreakSound = CreakSoundAsset.Object;
    DoorCloseSound = CloseSoundAsset.Object;
    CurtainWhooshSound = CurtainSoundAsset.Object;
    EmptyThudSound = ThudSoundAsset.Object;
    BustedSlamSound = SlamSoundAsset.Object;
    BustedStingSound = StingSoundAsset.Object;
    SneezeSound = SneezeSoundAsset.Object;
}

EHidingSpotArchetype UHouseSpotAnimatorComponent::ResolveArchetype(const FString& SpotName, const FString& ActorLabel, EHidingSpotArchetype Override)
{
    if (Override != EHidingSpotArchetype::Auto)
    {
        return Override;
    }
    const FString Combined = (SpotName + TEXT(" ") + ActorLabel).ToLower();
    if (Combined.Contains(TEXT("curtain")) || Combined.Contains(TEXT("teddy")) || Combined.Contains(TEXT("bathtub")))
    {
        return EHidingSpotArchetype::SlidingCurtain;
    }
    if (Combined.Contains(TEXT("ottoman")) || Combined.Contains(TEXT("chest")) ||
        Combined.Contains(TEXT("cereal")) || Combined.Contains(TEXT("box")))
    {
        return EHidingSpotArchetype::LiftLid;
    }
    if (Combined.Contains(TEXT("couch")) || Combined.Contains(TEXT("sofa")) || Combined.Contains(TEXT("bed")))
    {
        return EHidingSpotArchetype::UnderCover;
    }
    return EHidingSpotArchetype::HingedDoor;
}

void UHouseSpotAnimatorComponent::EnsureAttenuations()
{
    if (!LoudAttenuation)
    {
        LoudAttenuation = NewObject<USoundAttenuation>(this);
        LoudAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        LoudAttenuation->Attenuation.AttenuationShapeExtents = FVector(280.f, 0.f, 0.f);
        LoudAttenuation->Attenuation.FalloffDistance = 2400.f;
    }
    if (!SubtleAttenuation)
    {
        SubtleAttenuation = NewObject<USoundAttenuation>(this);
        SubtleAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        SubtleAttenuation->Attenuation.AttenuationShapeExtents = FVector(120.f, 0.f, 0.f);
        SubtleAttenuation->Attenuation.FalloffDistance = 750.f;
    }
}

void UHouseSpotAnimatorComponent::InitializeVisuals(AHouseSpot& InOwnerSpot)
{
    OwnerSpot = &InOwnerSpot;
    if (GetNetMode() == NM_DedicatedServer || !InOwnerSpot.HitBox)
    {
        return;
    }

    ActiveArchetype = ResolveArchetype(InOwnerSpot.SpotName, InOwnerSpot.GetActorNameOrLabel(), InOwnerSpot.Archetype);
    HitExtent = InOwnerSpot.HitBox->GetUnscaledBoxExtent();
    OutwardSign = InOwnerSpot.ExitOffset.X >= 0.f ? 1.f : -1.f;

    ShakingProps.Empty();
    const FVector SpotLoc = InOwnerSpot.GetActorLocation();
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        AStaticMeshActor* MeshActor = *It;
        UStaticMeshComponent* Comp = MeshActor ? MeshActor->GetStaticMeshComponent() : nullptr;
        if (!Comp || Comp->Mobility != EComponentMobility::Movable || MeshActor->ActorHasTag(TEXT("LobbyScenery")))
        {
            continue;
        }
        if (FVector::DistSquared(SpotLoc, MeshActor->GetActorLocation()) <= FMath::Square(340.f))
        {
            FShakingProp Prop;
            Prop.Actor = MeshActor;
            Prop.BaseLoc = MeshActor->GetActorLocation();
            Prop.BaseRot = MeshActor->GetActorRotation();
            Prop.PhaseOffset = ShakingProps.Num() * 0.45f;
            ShakingProps.Add(Prop);
        }
    }

    if (!PanelPivot)
    {
        PanelPivot = NewObject<USceneComponent>(&InOwnerSpot, TEXT("SpotPanelPivot"));
        PanelPivot->SetupAttachment(InOwnerSpot.HitBox);
        PanelPivot->RegisterComponent();
    }
    if (!PanelMesh)
    {
        PanelMesh = NewObject<UStaticMeshComponent>(&InOwnerSpot, TEXT("SpotPanelMesh"));
        PanelMesh->SetupAttachment(PanelPivot);
        PanelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        PanelMesh->SetGenerateOverlapEvents(false);
        PanelMesh->SetCastShadow(false);
        if (CubeMesh)
        {
            PanelMesh->SetStaticMesh(CubeMesh);
        }
        PanelMesh->RegisterComponent();
    }

    const float SeamX = OutwardSign * (HitExtent.X + 2.f);
    const float WidthY = FMath::Clamp(HitExtent.Y * 1.45f, 36.f, 110.f);
    const float HeightZ = FMath::Clamp(HitExtent.Z * 1.50f, 34.f, 118.f);

    UMaterialInterface* PanelMat = WoodMaterial;
    const FString LowerName = InOwnerSpot.SpotName.ToLower();
    if (ActiveArchetype == EHidingSpotArchetype::SlidingCurtain)
    {
        PanelMat = RugMaterial;
    }
    else if (LowerName.Contains(TEXT("fridge")) || LowerName.Contains(TEXT("wash")) ||
             LowerName.Contains(TEXT("shower")) || LowerName.Contains(TEXT("vent")))
    {
        PanelMat = MintMaterial;
    }

    if (ActiveArchetype == EHidingSpotArchetype::HingedDoor)
    {
        PivotBaseLoc = FVector(SeamX, -HitExtent.Y * 0.68f, 0.f);
        PanelBaseScale = FVector(0.035f, WidthY / 100.f, HeightZ / 100.f);
        PanelMesh->SetRelativeLocation(FVector(0.f, WidthY * 0.5f, 0.f));
    }
    else if (ActiveArchetype == EHidingSpotArchetype::SlidingCurtain)
    {
        PivotBaseLoc = FVector(SeamX, 0.f, 0.f);
        PanelBaseScale = FVector(0.025f, WidthY / 100.f, HeightZ / 100.f);
        PanelMesh->SetRelativeLocation(FVector::ZeroVector);
    }
    else if (ActiveArchetype == EHidingSpotArchetype::LiftLid)
    {
        PivotBaseLoc = FVector(SeamX, 0.f, HitExtent.Z * 0.72f);
        PanelBaseScale = FVector(0.035f, WidthY / 100.f, (HeightZ * 0.72f) / 100.f);
        PanelMesh->SetRelativeLocation(FVector(0.f, 0.f, -HeightZ * 0.36f));
    }
    else
    {
        PivotBaseLoc = FVector(SeamX, 0.f, HitExtent.Z * 0.65f);
        PanelBaseScale = FVector(0.02f, WidthY / 100.f, (HeightZ * 0.42f) / 100.f);
        PanelMesh->SetRelativeLocation(FVector(0.f, 0.f, -HeightZ * 0.21f));
    }

    PivotBaseRot = FRotator::ZeroRotator;
    PanelPivot->SetRelativeLocationAndRotation(PivotBaseLoc, PivotBaseRot);
    PanelMesh->SetRelativeScale3D(PanelBaseScale);
    if (PanelMat)
    {
        PanelMesh->SetMaterial(0, PanelMat);
    }

    if (ActiveArchetype == EHidingSpotArchetype::HingedDoor || ActiveArchetype == EHidingSpotArchetype::LiftLid)
    {
        if (!KnobMesh && SphereMesh)
        {
            KnobMesh = NewObject<UStaticMeshComponent>(&InOwnerSpot, TEXT("SpotKnobMesh"));
            KnobMesh->SetupAttachment(PanelPivot);
            KnobMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            KnobMesh->SetGenerateOverlapEvents(false);
            KnobMesh->SetCastShadow(false);
            KnobMesh->SetStaticMesh(SphereMesh);
            if (YellowMaterial)
            {
                KnobMesh->SetMaterial(0, YellowMaterial);
            }
            KnobMesh->RegisterComponent();
        }
        if (KnobMesh)
        {
            if (ActiveArchetype == EHidingSpotArchetype::HingedDoor)
            {
                KnobMesh->SetRelativeLocation(FVector(OutwardSign * 3.5f, WidthY * 0.86f, 0.f));
            }
            else
            {
                KnobMesh->SetRelativeLocation(FVector(OutwardSign * 3.5f, 0.f, -HeightZ * 0.56f));
            }
            KnobMesh->SetRelativeScale3D(FVector(0.06f));
            KnobMesh->SetVisibility(false);
        }
    }
    else if (KnobMesh)
    {
        KnobMesh->SetVisibility(false);
    }

    PanelMesh->SetVisibility(false);
}

void UHouseSpotAnimatorComponent::PlaySpotAudio(USoundBase* Sound, float Volume, float Pitch, USoundAttenuation* Attenuation) const
{
    if (!Sound || GetNetMode() == NM_DedicatedServer || !OwnerSpot.IsValid())
    {
        return;
    }
    UGameplayStatics::PlaySoundAtLocation(this, Sound, OwnerSpot->GetActorLocation(), Volume, Pitch, 0.f, Attenuation);
}

void UHouseSpotAnimatorComponent::TriggerCameraPunch(float MaxAngleDeg, float Radius) const
{
    if (GetNetMode() == NM_DedicatedServer || !GetWorld() || !OwnerSpot.IsValid())
    {
        return;
    }
    const FVector Origin = OwnerSpot->GetActorLocation();
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        if (!PC || !PC->IsLocalController())
        {
            continue;
        }
        const APawn* ViewPawn = PC->GetPawn();
        const FVector ListenerLoc = ViewPawn ? ViewPawn->GetActorLocation() : PC->GetFocalLocation();
        const float Dist = FVector::Distance(Origin, ListenerLoc);
        if (Dist <= Radius)
        {
            const float Strength = (1.f - Dist / Radius) * MaxAngleDeg;
            PC->AddPitchInput(-Strength);
            PC->AddYawInput(FMath::FRandRange(-Strength * 0.8f, Strength * 0.8f));
        }
    }
}

void UHouseSpotAnimatorComponent::HandleSpotEvent(EHidingSpotState NewState, EHidingSpotEvent Event, bool bOccupantTalking)
{
    CurrentState = NewState;
    bVoiceTalking = bOccupantTalking;
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    SetComponentTickEnabled(true);
    EnsureAttenuations();

    const bool bCurtain = ActiveArchetype == EHidingSpotArchetype::SlidingCurtain;
    USoundBase* OpenCue = bCurtain && CurtainWhooshSound ? CurtainWhooshSound.Get() : DoorOpenSound.Get();

    switch (Event)
    {
    case EHidingSpotEvent::Enter:
        TargetOpenAlpha = 0.88f;
        AutoCloseDelay = 0.17f;
        bCloseSoundPending = true;
        RattleEnergy = FMath::Max(RattleEnergy, 0.25f);
        PlaySpotAudio(bCurtain ? CurtainWhooshSound.Get() : DoorCreakSound.Get(), 0.78f, FMath::FRandRange(0.95f, 1.06f), LoudAttenuation);
        break;

    case EHidingSpotEvent::Exit:
        TargetOpenAlpha = 0.92f;
        AutoCloseDelay = 0.16f;
        bCloseSoundPending = true;
        RattleEnergy = FMath::Max(RattleEnergy, 0.30f);
        PlaySpotAudio(OpenCue, 0.85f, FMath::FRandRange(0.96f, 1.08f), LoudAttenuation);
        break;

    case EHidingSpotEvent::SneezeSuppress:
        SetPuffTint(FLinearColor::Transparent);
        RattleEnergy = FMath::Max(RattleEnergy, 0.34f);
        DustDuration = 0.38f;
        DustRemaining = DustDuration;
        DustScale = 0.55f;
        PlaySpotAudio(SneezeSound.Get(), 0.36f, FMath::FRandRange(1.55f, 1.75f), SubtleAttenuation);
        break;

    case EHidingSpotEvent::SneezeFail:
        SetPuffTint(FLinearColor::Transparent);
        RattleEnergy = 1.65f;
        DustDuration = 0.78f;
        DustRemaining = DustDuration;
        DustScale = 1.35f;
        PlaySpotAudio(SneezeSound.Get(), 1.35f, FMath::FRandRange(0.86f, 1.16f), LoudAttenuation);
        break;

    case EHidingSpotEvent::Fart:
        // The door rattles and a green puff leaks out of the crack.
        SetPuffTint(FLinearColor(0.46f, 0.86f, 0.18f));
        TargetOpenAlpha = 0.16f;
        AutoCloseDelay = 0.22f;
        bCloseSoundPending = false;
        RattleEnergy = FMath::Max(RattleEnergy, 1.15f);
        DustDuration = 0.95f;
        DustRemaining = DustDuration;
        DustScale = 1.15f;
        break;

    case EHidingSpotEvent::RestlessTell:
        RattleEnergy = FMath::Max(RattleEnergy, 0.26f);
        PlaySpotAudio(bCurtain ? CurtainWhooshSound.Get() : DoorCreakSound.Get(), 0.42f, FMath::FRandRange(0.92f, 1.08f), SubtleAttenuation);
        break;

    case EHidingSpotEvent::MomCheckStart:
        TargetOpenAlpha = 1.12f;
        AutoCloseDelay = -1.f;
        bCloseSoundPending = false;
        RattleEnergy = FMath::Max(RattleEnergy, 0.45f);
        PlaySpotAudio(OpenCue, 1.0f, FMath::FRandRange(0.92f, 1.05f), LoudAttenuation);
        break;

    case EHidingSpotEvent::MomCheckEmpty:
        SetPuffTint(FLinearColor::Transparent);
        TargetOpenAlpha = 0.25f;
        AutoCloseDelay = 0.12f;
        bCloseSoundPending = true;
        RattleEnergy = FMath::Max(RattleEnergy, 0.58f);
        DustDuration = 0.42f;
        DustRemaining = DustDuration;
        DustScale = 0.72f;
        PlaySpotAudio(EmptyThudSound.Get(), 1.05f, FMath::FRandRange(0.90f, 1.08f), LoudAttenuation);
        break;

    case EHidingSpotEvent::FlushedSlipper:
    case EHidingSpotEvent::FlushedManual:
        SetPuffTint(FLinearColor::Transparent);
        TargetOpenAlpha = 1.24f;
        OpenVelocity += 7.2f;
        AutoCloseDelay = -1.f;
        bCloseSoundPending = false;
        RattleEnergy = 1.45f;
        DustDuration = 0.85f;
        DustRemaining = DustDuration;
        DustScale = 1.45f;
        PlaySpotAudio(BustedSlamSound.Get(), 1.2f, FMath::FRandRange(0.92f, 1.06f), LoudAttenuation);
        PlaySpotAudio(BustedStingSound.Get(), 1.15f, FMath::FRandRange(0.95f, 1.05f), LoudAttenuation);
        TriggerCameraPunch(Event == EHidingSpotEvent::FlushedSlipper ? 1.8f : 1.35f, 950.f);
        break;

    default:
        if (NewState == EHidingSpotState::Empty)
        {
            TargetOpenAlpha = 0.f;
            AutoCloseDelay = -1.f;
            if (bCloseSoundPending)
            {
                bCloseSoundPending = false;
                PlaySpotAudio(DoorCloseSound.Get(), 0.72f, FMath::FRandRange(0.95f, 1.08f), LoudAttenuation);
            }
        }
        break;
    }
}

void UHouseSpotAnimatorComponent::SetPuffTint(const FLinearColor& Tint) const
{
    const AHouseSpot* Spot = OwnerSpot.Get();
    if (!Spot)
    {
        return;
    }
    // A transparent tint restores the spot's usual dust colour.
    const FLinearColor Color = Tint.A > 0.f ? Tint
        : (Spot->bDusty ? FLinearColor(0.88f, 0.84f, 0.72f) : FLinearColor(0.94f, 0.90f, 0.80f));
    for (UStaticMeshComponent* Puff : Spot->RustlePuffs)
    {
        if (UMaterialInstanceDynamic* Material = Puff ? Cast<UMaterialInstanceDynamic>(Puff->GetMaterial(0)) : nullptr)
        {
            Material->SetVectorParameterValue(TEXT("Color"), Color);
        }
    }
}

void UHouseSpotAnimatorComponent::SetVoiceActive(bool bTalking)
{
    bVoiceTalking = bTalking;
    if (bTalking && GetNetMode() != NM_DedicatedServer)
    {
        SetComponentTickEnabled(true);
    }
}

void UHouseSpotAnimatorComponent::SetVoiceLevel(const float Level)
{
    VoiceLevel = FMath::Clamp(Level, 0.f, 1.f);
    if (VoiceLevel > 0.02f && GetNetMode() != NM_DedicatedServer)
    {
        SetComponentTickEnabled(true);
    }
}

void UHouseSpotAnimatorComponent::TriggerLegacyShake(float Intensity, float Duration)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    SetComponentTickEnabled(true);
    RattleEnergy = FMath::Max(RattleEnergy, Intensity);
    DustDuration = FMath::Max(0.2f, Duration);
    DustRemaining = DustDuration;
    DustScale = FMath::Clamp(Intensity, 0.7f, 1.4f);
}

void UHouseSpotAnimatorComponent::ResetVisuals()
{
    CurrentState = EHidingSpotState::Empty;
    OpenAlpha = 0.f;
    OpenVelocity = 0.f;
    TargetOpenAlpha = 0.f;
    AutoCloseDelay = -1.f;
    bCloseSoundPending = false;
    RattleEnergy = 0.f;
    RattleElapsed = 0.f;
    VoiceVibAlpha = 0.f;
    VoiceLevel = 0.f;
    bVoiceTalking = false;
    DustRemaining = 0.f;

    if (PanelPivot)
    {
        PanelPivot->SetRelativeLocationAndRotation(PivotBaseLoc, PivotBaseRot);
    }
    if (PanelMesh)
    {
        PanelMesh->SetRelativeScale3D(PanelBaseScale);
        PanelMesh->SetVisibility(false);
    }
    if (KnobMesh)
    {
        KnobMesh->SetVisibility(false);
    }
    for (const FShakingProp& Prop : ShakingProps)
    {
        if (AActor* Target = Prop.Actor.Get())
        {
            Target->SetActorLocationAndRotation(Prop.BaseLoc, Prop.BaseRot);
        }
    }
    if (AHouseSpot* Spot = OwnerSpot.Get())
    {
        for (UStaticMeshComponent* Puff : Spot->RustlePuffs)
        {
            if (Puff)
            {
                Puff->SetVisibility(false);
            }
        }
    }
    SetComponentTickEnabled(false);
}

void UHouseSpotAnimatorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (GetNetMode() == NM_DedicatedServer || !OwnerSpot.IsValid())
    {
        SetComponentTickEnabled(false);
        return;
    }

    UpdatePanelTransform(DeltaTime);
    UpdateNearbyProps(DeltaTime);
    UpdateDustBurst(DeltaTime);

    const bool bCurtainOccupied = CurrentState == EHidingSpotState::Occupied && ActiveArchetype == EHidingSpotArchetype::SlidingCurtain;
    const bool bSettledState = (CurrentState == EHidingSpotState::Empty || CurrentState == EHidingSpotState::Occupied) && !bCurtainOccupied;
    if (bSettledState && AutoCloseDelay < 0.f && FMath::IsNearlyZero(TargetOpenAlpha, 0.005f) &&
        FMath::IsNearlyZero(OpenAlpha, 0.005f) && FMath::IsNearlyZero(OpenVelocity, 0.01f) &&
        RattleEnergy <= 0.01f && VoiceVibAlpha <= 0.01f && !bVoiceTalking && DustRemaining <= 0.f)
    {
        SetComponentTickEnabled(false);
    }
}

void UHouseSpotAnimatorComponent::UpdatePanelTransform(float DeltaTime)
{
    if (AutoCloseDelay > 0.f)
    {
        AutoCloseDelay -= DeltaTime;
        if (AutoCloseDelay <= 0.f)
        {
            AutoCloseDelay = -1.f;
            TargetOpenAlpha = 0.f;
            if (bCloseSoundPending && DoorCloseSound)
            {
                bCloseSoundPending = false;
                PlaySpotAudio(DoorCloseSound.Get(), 0.72f, FMath::FRandRange(0.94f, 1.06f), LoudAttenuation);
            }
        }
    }
    else if (CurrentState == EHidingSpotState::Empty && TargetOpenAlpha > 0.f && AutoCloseDelay < 0.f)
    {
        TargetOpenAlpha = 0.f;
        if (bCloseSoundPending && DoorCloseSound)
        {
            bCloseSoundPending = false;
            PlaySpotAudio(DoorCloseSound.Get(), 0.68f, FMath::FRandRange(0.94f, 1.06f), LoudAttenuation);
        }
    }

    const float Stiffness = 220.f;
    const float Damping = 19.f;
    const float Force = (TargetOpenAlpha - OpenAlpha) * Stiffness - OpenVelocity * Damping;
    OpenVelocity += Force * DeltaTime;
    OpenAlpha = FMath::Clamp(OpenAlpha + OpenVelocity * DeltaTime, -0.15f, 1.38f);

    BreathPhase += DeltaTime * (CurrentState == EHidingSpotState::Occupied ? 2.4f : 1.0f);
    // Holding V gives the door a faint tremble everyone can spot; the voice itself does the real shaking.
    // Ask the spot itself: CurrentState only changes with events, and settling into a spot is not one.
    const bool bOccupied = OwnerSpot.IsValid() && OwnerSpot->GetSpotState() == EHidingSpotState::Occupied;
    const float VoiceShake = bOccupied ? FMath::Max(bVoiceTalking ? 0.18f : 0.f, VoiceLevel) : 0.f;
    VoiceVibAlpha = FMath::FInterpTo(VoiceVibAlpha, VoiceShake, DeltaTime, 20.f);

    const float RattleOsc = RattleEnergy > 0.01f ? FMath::Sin(RattleElapsed * 46.f) * RattleEnergy : 0.f;
    const float VoiceOsc = VoiceVibAlpha > 0.01f ? FMath::Sin(BreathPhase * 22.f) * VoiceVibAlpha * 2.2f : 0.f;

    const AHouseGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const bool bInLobby = !GameState || GameState->Round.Phase == EHousePhase::Lobby;
    const bool bShouldShowPanel = !bInLobby && (OpenAlpha > 0.03f || RattleEnergy > 0.08f || VoiceVibAlpha > 0.05f ||
        (CurrentState != EHidingSpotState::Empty && ActiveArchetype != EHidingSpotArchetype::UnderCover));

    if (!PanelPivot || !PanelMesh)
    {
        return;
    }

    PanelMesh->SetVisibility(bShouldShowPanel);
    if (KnobMesh)
    {
        KnobMesh->SetVisibility(bShouldShowPanel);
    }

    FVector PivotLoc = PivotBaseLoc;
    FRotator PivotRot = PivotBaseRot;
    FVector PanelScale = PanelBaseScale;

    if (ActiveArchetype == EHidingSpotArchetype::HingedDoor)
    {
        const float SwingDeg = -102.f * OpenAlpha * OutwardSign + RattleOsc * 4.8f + VoiceOsc;
        PivotRot.Yaw += SwingDeg;
    }
    else if (ActiveArchetype == EHidingSpotArchetype::SlidingCurtain)
    {
        const float ClampedOpen = FMath::Clamp(OpenAlpha, 0.f, 1.2f);
        const float Slide = HitExtent.Y * 0.65f * ClampedOpen;
        const float BreathSway = CurrentState == EHidingSpotState::Occupied ? FMath::Sin(BreathPhase) * 2.2f : 0.f;
        PivotLoc.Y += Slide + RattleOsc * 3.5f;
        PivotRot.Roll += BreathSway + RattleOsc * 3.5f + VoiceOsc;
        PanelScale.Y = PanelBaseScale.Y * FMath::Lerp(1.f, 0.36f, FMath::Clamp(ClampedOpen, 0.f, 1.f));
    }
    else if (ActiveArchetype == EHidingSpotArchetype::LiftLid)
    {
        PivotRot.Pitch += OutwardSign * (-84.f * OpenAlpha + RattleOsc * 4.2f + VoiceOsc);
    }
    else
    {
        PivotRot.Pitch += OutwardSign * (-64.f * OpenAlpha + RattleOsc * 3.8f + VoiceOsc);
    }

    PanelPivot->SetRelativeLocationAndRotation(PivotLoc, PivotRot);
    PanelMesh->SetRelativeScale3D(PanelScale);
}

void UHouseSpotAnimatorComponent::UpdateNearbyProps(float DeltaTime)
{
    if (RattleEnergy <= 0.01f && VoiceVibAlpha <= 0.01f)
    {
        return;
    }

    RattleElapsed += DeltaTime;
    RattleEnergy = FMath::Max(0.f, RattleEnergy - DeltaTime * 2.1f);
    const float Combined = RattleEnergy + VoiceVibAlpha * 0.14f;

    if (Combined <= 0.01f)
    {
        RattleEnergy = 0.f;
        for (const FShakingProp& Prop : ShakingProps)
        {
            if (AActor* Target = Prop.Actor.Get())
            {
                Target->SetActorLocationAndRotation(Prop.BaseLoc, Prop.BaseRot);
            }
        }
        return;
    }

    for (const FShakingProp& Prop : ShakingProps)
    {
        if (AActor* Target = Prop.Actor.Get())
        {
            const float S = FMath::Sin(RattleElapsed * 42.f + Prop.PhaseOffset);
            const float C = FMath::Cos(RattleElapsed * 36.f + Prop.PhaseOffset);
            Target->SetActorLocationAndRotation(
                Prop.BaseLoc + FVector(S * 7.5f * Combined, C * 7.5f * Combined, FMath::Abs(S) * 3.f * Combined),
                Prop.BaseRot + FRotator(S * 3.4f * Combined, C * 2.0f * Combined, C * 3.4f * Combined));
        }
    }
}

void UHouseSpotAnimatorComponent::UpdateDustBurst(float DeltaTime)
{
    AHouseSpot* Spot = OwnerSpot.Get();
    if (!Spot)
    {
        return;
    }

    if (DustRemaining <= 0.f)
    {
        return;
    }

    DustRemaining = FMath::Max(0.f, DustRemaining - DeltaTime);
    const float Progress = 1.f - DustRemaining / FMath::Max(0.01f, DustDuration);
    const FVector BaseExitDir = Spot->GetOutwardDirection();

    for (int32 i = 0; i < Spot->RustlePuffs.Num(); ++i)
    {
        UStaticMeshComponent* Puff = Spot->RustlePuffs[i];
        if (!Puff)
        {
            continue;
        }
        if (DustRemaining <= 0.f)
        {
            Puff->SetVisibility(false);
            continue;
        }
        const float AngleDeg = (i - 2) * 30.f;
        const FVector Dir = BaseExitDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
        const FVector WorldPos = Spot->GetActorLocation() + Dir * (32.f + 125.f * Progress * DustScale)
            + FVector(0.f, 0.f, 12.f + FMath::Sin(Progress * PI) * 52.f + (i % 2) * 16.f);
        const float PuffSize = FMath::Sin(Progress * PI) * (0.32f + 0.08f * (i % 2)) * DustScale;
        Puff->SetWorldLocation(WorldPos);
        Puff->SetWorldScale3D(FVector(FMath::Max(0.02f, PuffSize)));
        Puff->SetVisibility(PuffSize > 0.03f);
    }
}
