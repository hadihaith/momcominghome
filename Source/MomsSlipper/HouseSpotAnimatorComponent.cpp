#include "HouseSpotAnimatorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HouseMidnightSnack.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UHouseSpotAnimatorComponent::UHouseSpotAnimatorComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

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
    static ConstructorHelpers::FObjectFinder<USoundBase> LeavesSoundAsset(TEXT("/Game/House/Audio/Yard/SC_Leaves"));
    LeavesSound = LeavesSoundAsset.Object;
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
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    ActiveArchetype = ResolveArchetype(InOwnerSpot.SpotName, InOwnerSpot.GetActorNameOrLabel(), InOwnerSpot.Archetype);
    if (InOwnerSpot.bLeafy)
    {
        // Every noise a bush makes is a rustle.
        DoorOpenSound = DoorCreakSound = DoorCloseSound = CurtainWhooshSound = LeavesSound;
    }

    ShakingProps.Empty();
    const FVector SpotLoc = InOwnerSpot.GetActorLocation();
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        AStaticMeshActor* MeshActor = *It;
        UStaticMeshComponent* Comp = MeshActor ? MeshActor->GetStaticMeshComponent() : nullptr;
        if (!Comp || Comp->Mobility != EComponentMobility::Movable || MeshActor->ActorHasTag(TEXT("LobbyScenery")) || MeshActor->ActorHasTag(AHouseLarder::LeafTag))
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
        ClosesIn = 0.17f;
        RattleEnergy = FMath::Max(RattleEnergy, 0.25f);
        PlaySpotAudio(bCurtain ? CurtainWhooshSound.Get() : DoorCreakSound.Get(), 0.78f, FMath::FRandRange(0.95f, 1.06f), LoudAttenuation);
        break;

    case EHidingSpotEvent::Exit:
        ClosesIn = 0.16f;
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
        // A green puff leaks out of the crack.
        SetPuffTint(FLinearColor(0.46f, 0.86f, 0.18f));
        ClosesIn = -1.f;
        RattleEnergy = FMath::Max(RattleEnergy, 1.15f);
        DustDuration = 0.95f;
        DustRemaining = DustDuration;
        DustScale = 1.15f;
        break;

    case EHidingSpotEvent::RestlessTell:
        RattleEnergy = FMath::Max(RattleEnergy, OwnerSpot.IsValid() && OwnerSpot->bLeafy ? 0.75f : 0.26f);
        PlaySpotAudio(bCurtain ? CurtainWhooshSound.Get() : DoorCreakSound.Get(), 0.42f, FMath::FRandRange(0.92f, 1.08f), SubtleAttenuation);
        break;

    case EHidingSpotEvent::MomCheckStart:
        ClosesIn = -1.f;
        RattleEnergy = FMath::Max(RattleEnergy, 0.45f);
        PlaySpotAudio(OpenCue, 1.0f, FMath::FRandRange(0.92f, 1.05f), LoudAttenuation);
        break;

    case EHidingSpotEvent::MomCheckEmpty:
        SetPuffTint(FLinearColor::Transparent);
        ClosesIn = 0.12f;
        RattleEnergy = FMath::Max(RattleEnergy, 0.58f);
        DustDuration = 0.42f;
        DustRemaining = DustDuration;
        DustScale = 0.72f;
        PlaySpotAudio(EmptyThudSound.Get(), 1.05f, FMath::FRandRange(0.90f, 1.08f), LoudAttenuation);
        break;

    case EHidingSpotEvent::FlushedSlipper:
    case EHidingSpotEvent::FlushedManual:
        SetPuffTint(FLinearColor::Transparent);
        ClosesIn = -1.f;
        RattleEnergy = 1.45f;
        DustDuration = 0.85f;
        DustRemaining = DustDuration;
        DustScale = 1.45f;
        PlaySpotAudio(BustedSlamSound.Get(), 1.2f, FMath::FRandRange(0.92f, 1.06f), LoudAttenuation);
        PlaySpotAudio(BustedStingSound.Get(), 1.15f, FMath::FRandRange(0.95f, 1.05f), LoudAttenuation);
        TriggerCameraPunch(Event == EHidingSpotEvent::FlushedSlipper ? 1.8f : 1.35f, 950.f);
        break;

    default:
        if (ClosesIn > 0.f && OwnerSpot.IsValid() && !OwnerSpot->IsDoorVisuallyOpen()) { PlayCloseSound(); }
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
    const FLinearColor Color = Tint.A > 0.f ? Tint : Spot->GetPuffColor();
    for (UStaticMeshComponent* Puff : Spot->RustlePuffs)
    {
        if (UMaterialInstanceDynamic* Material = Puff ? Cast<UMaterialInstanceDynamic>(Puff->GetMaterial(0)) : nullptr)
        {
            Material->SetVectorParameterValue(TEXT("Color"), Color);
        }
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

void UHouseSpotAnimatorComponent::ResetVisuals()
{
    CurrentState = EHidingSpotState::Empty;
    ClosesIn = -1.f;
    RattleEnergy = 0.f;
    RattleElapsed = 0.f;
    VoiceVibAlpha = 0.f;
    VoiceLevel = 0.f;
    bVoiceTalking = false;
    DustRemaining = 0.f;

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

    if (ClosesIn > 0.f)
    {
        ClosesIn -= DeltaTime;
        if (ClosesIn <= 0.f) { PlayCloseSound(); }
    }
    UpdateVoiceShake(DeltaTime);
    UpdateNearbyProps(DeltaTime);
    UpdateDustBurst(DeltaTime);

    if (ClosesIn < 0.f && RattleEnergy <= 0.01f && VoiceVibAlpha <= 0.01f && !bVoiceTalking && DustRemaining <= 0.f)
    {
        SetComponentTickEnabled(false);
    }
}

void UHouseSpotAnimatorComponent::PlayCloseSound()
{
    ClosesIn = -1.f;
    PlaySpotAudio(DoorCloseSound.Get(), 0.72f, FMath::FRandRange(0.94f, 1.08f), LoudAttenuation);
}

void UHouseSpotAnimatorComponent::UpdateVoiceShake(float DeltaTime)
{
    // Holding V makes a faint tremble; the voice itself does the real shaking.
    const float Wanted = CurrentState == EHidingSpotState::Occupied ? FMath::Max(bVoiceTalking ? 0.18f : 0.f, VoiceLevel) : 0.f;
    VoiceVibAlpha = FMath::FInterpTo(VoiceVibAlpha, Wanted, DeltaTime, 20.f);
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
