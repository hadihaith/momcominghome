#include "HouseInputDevice.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
    /** Sees every key before the game and the menus do, and leaves it to them. */
    class FDeviceListener final : public IInputProcessor
    {
    public:
        virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

        virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            // A stick in a menu arrives as a key as well; how far it was pushed says more.
            const FKey Key = Event.GetKey();
            const bool bStick = Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left ||
                Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down ||
                Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
            if (!bStick)
            {
                FHouseInputDevice::Get().NoteButton(Key.IsGamepadKey() ? EHouseInputDevice::Gamepad : EHouseInputDevice::KeyboardMouse, FPlatformTime::Seconds());
            }
            return false;
        }

        virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override
        {
            if (Event.GetKey().IsGamepadKey()) { FHouseInputDevice::Get().NoteStick(Event.GetAnalogValue(), FPlatformTime::Seconds()); }
            return false;
        }

        virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event) override
        {
            FHouseInputDevice::Get().NoteMouseMove(Event.GetCursorDelta().Size(), FPlatformTime::Seconds());
            return false;
        }

        virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override
        {
            FHouseInputDevice::Get().NoteButton(EHouseInputDevice::KeyboardMouse, FPlatformTime::Seconds());
            return false;
        }

        virtual const TCHAR* GetDebugName() const override { return TEXT("HouseInputDevice"); }
    };

    TSharedPtr<FDeviceListener> DeviceListener;
    int32 DeviceListenerUsers = 0;
}

FHouseInputDevice& FHouseInputDevice::Get()
{
    static FHouseInputDevice Device;
    return Device;
}

void FHouseInputDevice::Use(const EHouseInputDevice From, const double Now)
{
    Device = From;
    LastUsed[static_cast<int32>(From)] = Now;
    MouseMoved = 0.f;
}

void FHouseInputDevice::NoteButton(const EHouseInputDevice From, const double Now)
{
    Use(From, Now);
}

void FHouseInputDevice::NoteStick(const float Amount, const double Now)
{
    if (FMath::Abs(Amount) >= StickThreshold && (IsGamepad() || Now - LastUsed[static_cast<int32>(EHouseInputDevice::KeyboardMouse)] >= QuietSeconds))
    {
        Use(EHouseInputDevice::Gamepad, Now);
    }
}

void FHouseInputDevice::NoteMouseMove(const float Pixels, const double Now)
{
    if (!IsGamepad())
    {
        if (Pixels > 0.f) { LastUsed[static_cast<int32>(EHouseInputDevice::KeyboardMouse)] = Now; }
        return;
    }
    if (Now - MouseSince > MouseWindow)
    {
        MouseSince = Now;
        MouseMoved = 0.f;
    }
    MouseMoved += Pixels;
    if (MouseMoved >= MouseTravel && Now - LastUsed[static_cast<int32>(EHouseInputDevice::Gamepad)] >= QuietSeconds)
    {
        Use(EHouseInputDevice::KeyboardMouse, Now);
    }
}

void FHouseInputDevice::StartListening()
{
    if (++DeviceListenerUsers == 1 && FSlateApplication::IsInitialized())
    {
        DeviceListener = MakeShared<FDeviceListener>();
        FSlateApplication::Get().RegisterInputPreProcessor(DeviceListener);
        // The menus move by the key a stick sends. Slate would move the focus once more for the stick itself.
        FSlateApplication::Get().GetNavigationConfig()->bAnalogNavigation = false;
    }
}

void FHouseInputDevice::StopListening()
{
    if (--DeviceListenerUsers == 0 && DeviceListener)
    {
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication::Get().UnregisterInputPreProcessor(DeviceListener);
            FSlateApplication::Get().GetNavigationConfig()->bAnalogNavigation = true;
        }
        DeviceListener.Reset();
    }
}
