#pragma once

#include "CoreMinimal.h"

enum class EHouseInputDevice : uint8 { KeyboardMouse, Gamepad };

/** Which device the player used last, so that prompts show its buttons. A button switches at once; a stick or a mouse must mean it. */
class FHouseInputDevice
{
public:
    /** How far a stick must be pushed before it counts. */
    static constexpr float StickThreshold = 0.4f;
    /** How far the mouse must travel within MouseWindow before it counts, in pixels. */
    static constexpr float MouseTravel = 14.f;
    static constexpr double MouseWindow = 0.3;
    /** A stick or a mouse only takes over once the other device has been left alone this long. */
    static constexpr double QuietSeconds = 0.5;

    static FHouseInputDevice& Get();
    EHouseInputDevice GetDevice() const { return Device; }
    bool IsGamepad() const { return Device == EHouseInputDevice::Gamepad; }

    /** When either of them last did anything, in FPlatformTime. */
    double GetLastUsedAt() const { return FMath::Max(LastUsed[0], LastUsed[1]); }

    void NoteButton(EHouseInputDevice From, double Now);
    void NoteStick(float Amount, double Now);
    void NoteMouseMove(float Pixels, double Now);

    /** Listens to everything the player presses, for as long as a game runs. Counted, because the editor can run several. */
    static void StartListening();
    static void StopListening();

private:
    void Use(EHouseInputDevice From, double Now);

    EHouseInputDevice Device = EHouseInputDevice::KeyboardMouse;
    double LastUsed[2] = {-1.0e9, -1.0e9};
    double MouseSince = -1.0e9;
    float MouseMoved = 0.f;
};
