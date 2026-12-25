#pragma once

#include "HouseCutsceneStage.h"
#include "HouseVictoryStage.generated.h"

/** The two endings: the playpen slamming shut on the kids, or the kids bursting out of it. Then the hero shot behind the results. */
UCLASS(Transient, NotBlueprintable)
class AHouseVictoryStage : public AHouseCutsceneStage
{
    GENERATED_BODY()

public:
    using EShot = HouseVictory::EShot;

    AHouseVictoryStage();

    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    EShot GetShot() const { return static_cast<EShot>(ShotIndex); }

protected:
    virtual void BuildSet(const FHouseRound& Round, EHouseMatchMode Mode) override;
    virtual int32 FindShot(const double Time) const override { return static_cast<int32>(HouseVictory::GetShot(Time)); }
    virtual void EnterShot() override;
    virtual void Perform(double Time) override;
    virtual FView GetView(double Time) const override;

private:
    FView GetMomView(double Time) const;
    FView GetKidsView(double Time) const;
    void PerformMomWin(double Time);
    void PerformKidsWin(double Time);
    void UpdateGate(double Time) const;
    void UpdateSlipper();
    void BuildMomWin();
    void BuildKidsWin();
    void Weep(const AHouseCutsceneDouble& Kid);
    /** From the playpen's own space, gate towards +X, to the world. */
    FVector InPen(double X, double Y, double Z) const { return Pen.TransformPosition(FVector(X, Y, Z)); }

    /** On the winning Mom's face, for the hero shot alone. */
    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> FaceLight;

    /** Mom's seat after a defeat. */
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Pouf;

    UPROPERTY()
    TObjectPtr<UAnimSequence> SulkAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> RattleAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CheerAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> SlumpAnim;

    UPROPERTY()
    TObjectPtr<USoundBase> HornSound;

    UPROPERTY()
    TObjectPtr<USoundBase> TwinkleSound;

    UPROPERTY()
    TObjectPtr<USoundBase> TootSound;

    FTransform Pen;
    int32 PartyBeat = 0;
    bool bMomWon = false;
    bool bHeist = false;
};
