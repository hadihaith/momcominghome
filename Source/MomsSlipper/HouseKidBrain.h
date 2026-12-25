#pragma once

#include "HouseAIController.h"

class AHouseCage;
class AHouseHider;
class AHouseSeeker;
class AHouseSpot;

/**
 * A kid: scatters, hides, runs, robs jars, sets bait and gets friends out of the playpen. It knows of Mom only what it
 * has seen or heard of her.
 */
class FHouseKidBrain final : public FHouseBotBrain
{
public:
    explicit FHouseKidBrain(AHouseAIController& InBot);
    virtual void Think(double Now) override;
    virtual void Steer(double Now) override;
    virtual const TCHAR* GetPlanName() const override;

private:
    enum class EPlan : uint8
    {
        None, Scatter, Hide, Flee, Rescue, Lock, Steal, Bait, Decoy, Grab, Disguise, Wander, Detained
    };

    AHouseHider& Kid() const;

    void Sense(double Now);
    /** Whether whoever is after the kids is near enough to do something about it. */
    bool IsInDanger(double Now) const;
    double GetThreatDistance() const;

    void ThinkDetained(double Now);
    void ThinkHidden(double Now);
    void ThinkLock(AHouseCage& Cage, double Now);
    void Flee(double Now);
    void Choose(double Now);
    void Pursue(double Now);

    void SetPlan(EPlan NewPlan, AActor* NewTarget, double Now, double Seconds);
    void DropPlan();
    /** Commits to a target if there is a way to it. */
    bool TryPlan(EPlan NewPlan, AActor& NewTarget, const FVector& Point, float Range, double Now);
    bool TryScatter(double Now);
    bool TryHide(double Now, float Within, bool bBedsOnly = false);
    /** Midnight Snack Run: down to the kitchen, back up again, and nobody has seen a thing. */
    void ThinkBedtime(double Now, bool bDanger);
    void ThinkInBed(double Now);
    bool TrySnack(double Now);
    bool IsBedtime() const;
    double GetSecondsSinceMom(double Now) const { return Now - FMath::Max(ThreatSeenAt, ThreatHeardAt); }
    bool TryRescue(double Now);
    bool TryDisguise(double Now);
    /** Sweets, Lego and decoys that are right there. */
    void PickUpInPassing(double Now);
    void DropLegosIfUseful(double Now);
    void WatchForSlippers(double Now);
    /** A narrow place, where whoever follows has to come through. */
    bool IsInDoorway() const;
    FVector GetLockStand(const AHouseCage& Cage) const;

    EPlan Plan = EPlan::None;
    TWeakObjectPtr<AActor> Target;
    FVector Stand = FVector::ZeroVector;
    double PlanUntil = 0.0;

    TWeakObjectPtr<AHouseSeeker> Threat;
    FVector ThreatWhere = FVector::ZeroVector;
    double ThreatSeenAt = -100.0;
    double ThreatHeardAt = -100.0;
    /** She is looking this way, with nothing in between. */
    double WatchedAt = -100.0;
    double AlarmedAt = -100.0;

    double HideUntil = 0.0;
    /** Straight from a hiding spot: time to stretch the legs. */
    bool bJustOut = false;
    double NextEscapeAt = 0.0;
    double NextBaitAt = 0.0;
    double NextPassingAt = 0.0;
    double NextCryAt = 0.0;
    double NextToyAt = 0.0;
    double NextFartAt = 0.0;
    double NextYeetAt = 0.0;
    double NextSwitchAt = 0.0;
    double NextNoteAt = 0.0;
    int32 LockGeneration = 0;
    uint8 AnsweredKey = 0;
    double AnswerSneezeAt = 0.0;
    double DisguisedUntil = 0.0;
    /** Eats it where it stands, or takes it upstairs. */
    bool bWolfsItDown = false;
    /** Remembers to wipe that face and to get their breath back. */
    bool bCareful = true;
    /** Has had enough for now. */
    bool bSleepy = false;
    bool bHadSnack = false;

    /** The slipper on its way here, and what to do about it. */
    bool bSlipperComing = false;
    bool bWillDodge = false;
    double DodgeAt = 0.0;
    float WeavePhase = 0.f;
    FVector MomsStart = FVector::ZeroVector;
    FName ScatterRoom;
};
