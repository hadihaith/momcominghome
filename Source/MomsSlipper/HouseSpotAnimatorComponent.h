#pragma once

#include "Components/ActorComponent.h"
#include "HouseTypes.h"
#include "HouseSpotAnimatorComponent.generated.h"

class AHouseSpot;
class UMaterialInterface;
class USceneComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class UHouseSpotAnimatorComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseSpotAnimatorComponent();

    static EHidingSpotArchetype ResolveArchetype(const FString& SpotName, const FString& ActorLabel, EHidingSpotArchetype Override);

    void InitializeVisuals(AHouseSpot& InOwnerSpot);
    void HandleSpotEvent(EHidingSpotState NewState, EHidingSpotEvent Event, bool bOccupantTalking);
    void SetVoiceActive(bool bTalking);
    /** The occupant's loudness (0 to 1), refreshed every frame while they hide: the door shakes with their voice. */
    void SetVoiceLevel(float Level);
    float GetVoiceShake() const { return VoiceVibAlpha; }
    void TriggerLegacyShake(float Intensity, float Duration);
    void ResetVisuals();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    void EnsureAttenuations();
    void PlaySpotAudio(USoundBase* Sound, float Volume, float Pitch, USoundAttenuation* Attenuation) const;
    void TriggerCameraPunch(float MaxAngleDeg, float Radius) const;
    void UpdatePanelTransform(float DeltaTime);
    void UpdateNearbyProps(float DeltaTime);
    void UpdateDustBurst(float DeltaTime);
    void SetPuffTint(const FLinearColor& Tint) const;

    struct FShakingProp
    {
        TWeakObjectPtr<AActor> Actor;
        FVector BaseLoc = FVector::ZeroVector;
        FRotator BaseRot = FRotator::ZeroRotator;
        float PhaseOffset = 0.f;
    };

    TWeakObjectPtr<AHouseSpot> OwnerSpot;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> PanelPivot;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> PanelMesh;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> KnobMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> WoodMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> RugMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> MintMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> YellowMaterial;

    UPROPERTY()
    TObjectPtr<USoundBase> DoorOpenSound;

    UPROPERTY()
    TObjectPtr<USoundBase> DoorCreakSound;

    UPROPERTY()
    TObjectPtr<USoundBase> DoorCloseSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CurtainWhooshSound;

    UPROPERTY()
    TObjectPtr<USoundBase> EmptyThudSound;

    UPROPERTY()
    TObjectPtr<USoundBase> BustedSlamSound;

    UPROPERTY()
    TObjectPtr<USoundBase> BustedStingSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SneezeSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> LoudAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SubtleAttenuation;

    TArray<FShakingProp> ShakingProps;
    EHidingSpotArchetype ActiveArchetype = EHidingSpotArchetype::HingedDoor;
    EHidingSpotState CurrentState = EHidingSpotState::Empty;

    FVector PivotBaseLoc = FVector::ZeroVector;
    FRotator PivotBaseRot = FRotator::ZeroRotator;
    FVector PanelBaseScale = FVector(0.05f, 1.0f, 1.0f);
    FVector HitExtent = FVector(22.f, 80.f, 65.f);
    float OutwardSign = -1.f;

    float OpenAlpha = 0.f;
    float OpenVelocity = 0.f;
    float TargetOpenAlpha = 0.f;
    float AutoCloseDelay = -1.f;
    bool bCloseSoundPending = false;

    float RattleEnergy = 0.f;
    float RattleElapsed = 0.f;
    float BreathPhase = 0.f;
    float VoiceVibAlpha = 0.f;
    float VoiceLevel = 0.f;
    bool bVoiceTalking = false;

    float DustRemaining = 0.f;
    float DustDuration = 0.55f;
    float DustScale = 1.f;
};
