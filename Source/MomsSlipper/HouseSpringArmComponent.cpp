#include "HouseSpringArmComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

FVector UHouseSpringArmComponent::BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime)
{
    // UpdateDesiredArmLocation stores the sweep origin in PreviousArmOrigin before calling us.
    const FVector Origin = PreviousArmOrigin;
    FVector Target = bHitSomething ? TraceHitLocation : DesiredArmLocation;

    const AActor* Owner = GetOwner();
    UWorld* World = GetWorld();
    if (bHitSomething && Owner && World)
    {
        // The base sweep only ignores the owner. Sweep again ignoring everything attached to it.
        TArray<AActor*> Attached;
        Owner->GetAttachedActors(Attached, true, true);
        if (!Attached.IsEmpty())
        {
            FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSpringArm), false, Owner);
            Query.AddIgnoredActors(Attached);
            FHitResult Hit;
            Target = World->SweepSingleByChannel(Hit, Origin, DesiredArmLocation, FQuat::Identity, ProbeChannel,
                FCollisionShape::MakeSphere(ProbeSize), Query) ? Hit.Location : DesiredArmLocation;
        }
    }

    const double FullLength = FVector::Distance(Origin, DesiredArmLocation);
    if (FullLength <= UE_KINDA_SMALL_NUMBER)
    {
        return Target;
    }

    const float TargetFraction = static_cast<float>(FMath::Clamp(FVector::Distance(Origin, Target) / FullLength, 0.0, 1.0));
    if (!bHasSmoothedFraction || TargetFraction <= SmoothedArmFraction || CollisionRecoverySpeed <= 0.f)
    {
        // Pull in immediately so the camera never ends up inside a wall.
        SmoothedArmFraction = TargetFraction;
    }
    else
    {
        SmoothedArmFraction = FMath::FInterpTo(SmoothedArmFraction, TargetFraction, DeltaTime, CollisionRecoverySpeed);
        if (TargetFraction - SmoothedArmFraction < 0.002f)
        {
            SmoothedArmFraction = TargetFraction;
        }
    }
    bHasSmoothedFraction = true;
    return FMath::IsNearlyEqual(SmoothedArmFraction, 1.f) ? DesiredArmLocation
        : Origin + (DesiredArmLocation - Origin) * SmoothedArmFraction;
}
