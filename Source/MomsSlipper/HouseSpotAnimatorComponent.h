#pragma once

#include "Components/ActorComponent.h"
#include "HouseTypes.h"
#include "HouseSpotAnimatorComponent.generated.h"

class AHouseSpot;
class USoundAttenuation;
class USoundBase;

/** What a hiding spot sounds and shakes like: hinges, dust and the things around it. */
UCLASS()
class UHouseSpotAnimatorComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseSpotAnimatorComponent();

    static EHidingSpotArchetype ResolveArchetype(const FString& SpotName, const FString& ActorLabel, EHidingSpotArchetype Override);

    void InitializeVisuals(AHouseSpot& InOwnerSpot);
    /** After every change to the spot. */
    void HandleSpotEvent(EHidingSpotState NewState, EHidingSpotEvent Event, bool bOccupantTalking);
    /** The occupant's loudness (0 to 1), refreshed every frame while they hide: whatever stands close by shakes with their voice. */
    void SetVoiceLevel(float Level);
    float GetVoiceShake() const { return VoiceVibAlpha; }
    void ResetVisuals();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    void EnsureAttenuations();
    void PlaySpotAudio(USoundBase* Sound, float Volume, float Pitch, USoundAttenuation* Attenuation) const;
    void TriggerCameraPunch(float MaxAngleDeg, float Radius) const;
    void UpdateVoiceShake(float DeltaTime);
    void PlayCloseSound();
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

    UPROPERTY()
    TObjectPtr<USoundBase> LeavesSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> LoudAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SubtleAttenuation;

    TArray<FShakingProp> ShakingProps;
    EHidingSpotArchetype ActiveArchetype = EHidingSpotArchetype::HingedDoor;
    EHidingSpotState CurrentState = EHidingSpotState::Empty;

    /** Seconds until whatever was opened falls shut again. Nothing is open below zero. */
    float ClosesIn = -1.f;

    float RattleEnergy = 0.f;
    float RattleElapsed = 0.f;
    float VoiceVibAlpha = 0.f;
    float VoiceLevel = 0.f;
    bool bVoiceTalking = false;

    float DustRemaining = 0.f;
    float DustDuration = 0.55f;
    float DustScale = 1.f;
};
