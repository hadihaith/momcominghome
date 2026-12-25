#pragma once

#include "HouseAIController.h"
#include "HouseChaosEvents.h"

class AHouseDecoy;
class AHouseFixture;
class AHouseHider;
class AHouseSeeker;
class AHouseSpot;

/**
 * Mom, or a tattletale. She goes by what she can see from where she stands and by what there is to hear, and never looks
 * into a hiding spot without a reason.
 */
class FHouseMomBrain final : public FHouseBotBrain
{
public:
    explicit FHouseMomBrain(AHouseAIController& InBot);
    virtual void Think(double Now) override;
    virtual void Steer(double Now) override;
    virtual void Hear(const FHouseNoise& Noise, double Now) override;
    virtual const TCHAR* GetPlanName() const override;

    /** Rooms she has set foot in since she came home. */
    int32 GetRoomsVisited() const;
    int32 GetThrows() const { return Throws; }

private:
    enum class EPlan : uint8
    {
        None, Patrol, Investigate, Scan, Check, Chase, Collect, Carry, Dazed, Chore
    };

    struct FSighting
    {
        TWeakObjectPtr<AHouseHider> Kid;
        FVector Where = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        double SeenSince = 0.0;
        double SeenAt = 0.0;
        bool bVisible = false;
        /** Tinkering with the lock of the playpen. */
        bool bAtLock = false;
    };

    struct FSuspicion
    {
        TWeakObjectPtr<AHouseSpot> Spot;
        double Until = 0.0;
        float Weight = 0.f;
    };

    AHouseSeeker& Mom() const;

    void Look(double Now);
    void Listen(double Now);
    /** Midnight Snack Run: who is only pretending? */
    void LookAtBeds(double Now);
    bool CanSee(const FVector& Point, const AActor& What, double Range) const;
    void Suspect(AHouseSpot& Spot, float Weight, double Now);
    FSighting* PickPrey(double Now);
    AHouseHider* FindKnownDowned() const;

    void Chase(FSighting& Prey, double Now);
    bool ThinkCarry(double Now);
    bool ThinkCollect(double Now);
    bool ThinkCheck(double Now);
    bool ThinkInvestigate(double Now);
    bool ThinkDummy(double Now);
    /** Peels a sticker off a cam, turns the lights back on, or flips a latch she is passing. */
    bool ThinkChore(double Now);
    bool NeedsDoing(const AHouseFixture& Fixture, double Now) const;
    /** Puts a cam up by the playpen and one in the kitchen, once she happens to be there. */
    bool ThinkCam(double Now);
    bool FindCamPoint(const FVector& Prize);
    void ThinkScan(double Now);
    void Patrol(double Now);
    void BeginScan(double Now, float Seconds);
    /** Something close by that looks like a kid but may only be a plushie or a lamp. */
    AActor* FindDummy(double Now) const;
    /** Toy Prop Hunt: whatever stands nearest to a giggle. */
    AActor* GuessProp(const FVector& Around) const;

    void StartAiming(AActor& At, double Now);
    void StopAiming();
    FVector GetAimPoint(double Now) const;
    /** Off a wall and round the corner, to where a kid just went. */
    bool FindRicochet(const FVector& Prey, FVector& OutPoint) const;

    EPlan Plan = EPlan::None;
    TArray<FSighting> Sightings;
    TArray<FSuspicion> Suspicions;

    FHouseNoise Lead;
    float LeadWeight = 0.f;
    double LeadAt = -100.0;
    bool bHasLead = false;
    /** One toy out of the playpen is worth a look, and the ones after it are not. */
    double NextToyAt = 0.0;
    double NextListenAt = 0.0;

    TArray<HouseRooms::FRoom> Rooms;
    TArray<double> VisitedAt;
    int32 Room = INDEX_NONE;
    int32 LastRoom = INDEX_NONE;
    FVector Stand = FVector::ZeroVector;
    double PlanUntil = 0.0;

    double ScanUntil = 0.0;
    double ScanStarted = 0.0;
    float ScanYaw = 0.f;

    TWeakObjectPtr<AActor> AimAt;
    bool bAiming = false;
    bool bRicochet = false;
    FVector RicochetPoint = FVector::ZeroVector;
    double AimStarted = 0.0;
    double AimSeenAt = 0.0;
    float ChargeSeconds = 0.f;
    float AimYawError = 0.f;
    float AimPitchError = 0.f;
    double NextThrowAt = 0.0;
    /** The pillow she last threw at. If it still stands, she goes and has another try. */
    TWeakObjectPtr<AHouseDecoy> Dummy;
    double DummyUntil = 0.0;
    int32 Throws = 0;

    TWeakObjectPtr<AHouseFixture> Chore;
    double NextChoreAt = 0.0;
    double NextLatchAt = 0.0;
    /** When she next lifts a blanket on a mere hunch. */
    double NextHunchAt = 0.0;
    double NextBedRoundAt = 0.0;
    /** She has just turned on the light, and looks round the whole room. */
    double LookRoundUntil = 0.0;
    /** When the print she last followed was made. */
    double LastTrackAt = -100.0;
    FVector CamPoint = FVector::ZeroVector;
    FVector CamAim = FVector::ZeroVector;
    /** When the cam in her hand goes up, or 0. */
    double CamDueAt = 0.0;
    double NextCamAt = 0.0;
};
