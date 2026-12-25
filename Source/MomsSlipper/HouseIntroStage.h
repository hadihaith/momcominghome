#pragma once

#include "HouseCutsceneStage.h"
#include "HouseIntroStage.generated.h"

class AStaticMeshActor;

/**
 * The round's opening: the living room party that Mom's headlights cut short, Mom on the doormat, and the scatter as she
 * bursts in. Its own front door stands in for the level's, which cannot open.
 */
UCLASS(Transient, NotBlueprintable)
class AHouseIntroStage : public AHouseCutsceneStage
{
    GENERATED_BODY()

public:
    using EShot = HouseIntro::EShot;

    AHouseIntroStage();

    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    EShot GetShot() const { return static_cast<EShot>(ShotIndex); }
    /** The person at this machine is Mom, who has no body yet: the show ends out on the porch, where she waits. */
    bool IsOnPorch() const { return bOnPorch; }
    bool IsMomSpeaking() const;

protected:
    virtual void BuildSet(const FHouseRound& Round, EHouseMatchMode Mode) override;
    virtual int32 FindShot(const double Time) const override { return static_cast<int32>(HouseIntro::GetShot(Time)); }
    virtual void EnterShot() override;
    virtual void Perform(double Time) override;
    virtual FView GetView(double Time) const override;

private:
    FView GetPorchView(double Time) const;
    void BuildDoor();
    void BuildPorch();
    void BuildCar(USceneComponent& Mark);
    void BuildParty();
    void PerformParty(double Time);
    void PerformMom(double Time);
    void PerformScatter(double Time);
    void UpdateHeadlights(double Time);
    void UpdateDoor(double Time);
    /** The slipper on its way into her other palm. */
    void SlapSlipper(const AHouseCutsceneDouble& Mom);
    /** Everything goes but Mom and what she can see from the porch. */
    void Strike();
    /** Shows the level's own front door again. */
    void ReturnDoor();
    FVector GetBoltPlace(int32 Index) const;

    UPROPERTY()
    TObjectPtr<UAnimSequence> SneakAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> StartleAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> SlapAnim;

    UPROPERTY()
    TObjectPtr<UStaticMesh> DoorMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> FrameMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> LeafMesh;

    UPROPERTY()
    TObjectPtr<USoundBase> ScreechSound;

    UPROPERTY()
    TObjectPtr<USoundBase> ChirpSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CarDoorSound;

    UPROPERTY()
    TObjectPtr<USoundBase> KeysSound;

    UPROPERTY()
    TObjectPtr<USoundBase> GaspSound;

    UPROPERTY()
    TObjectPtr<USoundBase> BurstSound;

    /** Everything indoors, struck as one. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Indoors;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Alarms;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Leaves;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Headlamps;

    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> Headlight;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Threshold;

    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> ThresholdLight;

    /** Behind Mom as the door flies open. */
    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> BackLight;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Jar;

    TWeakObjectPtr<AStaticMeshActor> RealDoor;
    bool bOnPorch = false;
    bool bStruck = false;
};
