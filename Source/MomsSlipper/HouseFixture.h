#pragma once

#include "HouseChaosEvents.h"
#include "HouseFixture.generated.h"

class AHouseCharacter;

/** Something on a wall or a shelf that both sides can use. It only takes the E of a player who looks at it. */
UCLASS(Abstract)
class AHouseFixture : public AHouseHeldPickup
{
    GENERATED_BODY()

public:
    virtual bool ShowsWaypoint() const override { return false; }
    /** Measured along the floor, with the arms up. */
    virtual bool IsInReach(const AHouseCharacter& Body, float Slack, double& OutDistanceSq) const override;

    /** Null while there is nothing Mom can do with it. */
    virtual const TCHAR* GetMomPrompt(const AHouseSeeker& Mom) const { return nullptr; }
    /** Server. */
    virtual void UseByMom(AHouseSeeker& Mom) {}

    /** The fixture this player looks at and can use, and the cosine of how far off the middle of the view it is. */
    static AHouseFixture* FindLookedAt(const AHouseCharacter& Body, double& OutAim);
    /** The cosine of the angle between where a player looks and a point. */
    static double GetAim(const AHouseCharacter& Body, const FVector& Point);
};
