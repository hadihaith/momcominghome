#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"

/** How the camera answers the mouse and stick, saved per PC in GameUserSettings.ini and applied straight away. */
struct FHouseControlSettings
{
    static constexpr float MinSensitivity = .1f;
    static constexpr float MaxSensitivity = 3.f;
    static constexpr float MinFieldOfView = 80.f;
    static constexpr float MaxFieldOfView = 105.f;

    static constexpr float MinDeadzone = .02f;
    static constexpr float MaxDeadzone = .4f;
    /** How fast a stick pushed all the way over turns the camera. */
    static constexpr float StickDegreesPerSecond = 130.f;

    /** Multiplies mouse look. */
    float LookSensitivity = 1.f;
    /** Multiplies stick look, across and up and down. */
    float StickSensitivityX = 1.f;
    float StickSensitivityY = 1.f;
    /** How far a stick moves before it does anything, of its whole reach. */
    float StickDeadzone = .12f;
    bool bInvertY = false;
    /** Degrees across the screen. A sugar rush or a burst of speed widens it for a moment. */
    float FieldOfView = 90.f;

    /** A look axis from the mouse, scaled and flipped as the player wants it. */
    FVector2D ApplyToLook(const FVector2D& Axis) const;
    /** The same for the stick. */
    FVector2D ApplyToStick(const FVector2D& Axis) const;

    /** Shared instance, loaded on first use. */
    static FHouseControlSettings& Get();
    void Save() const;
    FSimpleMulticastDelegate OnSaved;
};
