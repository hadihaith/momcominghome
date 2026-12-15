#pragma once

#include "GameFramework/SpringArmComponent.h"
#include "HouseSpringArmComponent.generated.h"

/**
 * Camera boom for Mom and the kids.
 *
 * The stock spring arm only ignores its owner, so anything attached to the owner (a carried baby,
 * the slipper in Mom's hand) can block the probe. While that geometry animates, the probe flips
 * between hit and clear every few frames and the camera pumps close-far-close-far.
 *
 * This boom re-sweeps with every attached actor ignored and recovers from a collision smoothly:
 * it pulls in instantly (never clips into walls) but eases back out, so a brief hit at a door frame
 * cannot make the arm length flicker.
 */
UCLASS(ClassGroup = Camera, meta = (BlueprintSpawnableComponent))
class UHouseSpringArmComponent : public USpringArmComponent
{
    GENERATED_BODY()

public:
    /** How quickly the arm extends back out after a collision clears. 0 snaps out instantly. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera Collision", meta = (ClampMin = "0"))
    float CollisionRecoverySpeed = 6.f;

    /** Fraction of the full arm length used last frame. 1 is unobstructed. */
    float GetCurrentArmFraction() const { return SmoothedArmFraction; }

protected:
    virtual FVector BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime) override;

private:
    float SmoothedArmFraction = 1.f;
    bool bHasSmoothedFraction = false;
};
