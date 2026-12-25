#pragma once

#include "CoreMinimal.h"

/**
 * A little help for a thumb on a stick while Mom lines up a slipper. The view slows down over a kid in plain sight and leans a touch
 * towards them, only while the stick is moving. It never aims by itself, never finds anybody who is hiding, and a mouse gets none of it.
 */
namespace HouseAimAssist
{
    /** From the middle of the view. */
    inline constexpr float ConeDegrees = 6.f;
    inline constexpr float Reach = 2200.f;
    /** How much of the stick's speed is taken off right on a kid. */
    inline constexpr float Friction = 0.4f;
    /** Degrees a second, right on a kid. */
    inline constexpr float Pull = 7.f;

    /** From 1 with the kid in the middle of the view to 0 at the edge of the cone. ToTarget is in degrees from the middle. */
    inline float Grip(const FVector2D& ToTarget) { return FMath::Max(0.f, 1.f - static_cast<float>(ToTarget.Size()) / ConeDegrees); }

    /** What is left of the stick's look. */
    inline FVector2D Slow(const FVector2D& Look, const FVector2D& ToTarget) { return Look * (1.f - Friction * Grip(ToTarget)); }

    /** Degrees to turn towards the kid this frame. A stick at rest gets none. */
    inline float Lean(const FVector2D& Look, const FVector2D& ToTarget, const float DeltaSeconds)
    {
        const float Most = Look.IsNearlyZero() ? 0.f : Pull * Grip(ToTarget) * DeltaSeconds;
        return FMath::Clamp(static_cast<float>(ToTarget.X), -Most, Most);
    }
}
