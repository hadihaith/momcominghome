#pragma once

#include "Components/InputComponent.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;

/** Everything a key can do. The players' own keys come first; the ones after them are fixed. */
enum class EHouseAction : uint8
{
    MoveForward, MoveBack, MoveLeft, MoveRight, Jump, Interact, Talk, Laugh, Flop, Dance, Spin, Peek,
    Crouch, Roll, Cry, Fart, Faint, Yeet, Lego,
    Throw, Aim, NannyCam, Monitor,
    TossToy, WatchTeam,
    Look, Note1, Note2, Note3, Sneeze1, Sneeze2, Sneeze3, WatchNext, WatchPrevious,
    Menu, Confirm, Back, SkipScene, SkipStep, Restart, TurnLeft, TurnRight, Host, Browse, Join, Invite, Leave, VoteYes, VoteNo,
    Count,
    /** In a row of badges, a slash between two of them. */
    None = Count
};

/** Nobody is a kid at large, a kid in the playpen and Mom at once, so those keys may overlap. Everybody has the shared ones. */
enum class EHouseActionGroup : uint8 { Shared, Kid, Mom, Playpen, Fixed };

struct FHouseActionInfo
{
    /** In GameUserSettings.ini. */
    const TCHAR* Name;
    const TCHAR* Title;
    EHouseActionGroup Group;
    FKey Keys[2];
    FKey Pad;
};

enum class EHouseRebind : uint8
{
    Done,
    /** Somebody else had the key and got the old one for it. */
    Swapped,
    /** It is the only key of another action, and there is nothing to give back for it. */
    Refused
};

/** Which key does what on this PC. One table for both homes of the Controls page, for the game's input and for every badge. */
class FHouseBindings
{
public:
    static constexpr int32 SlotCount = 2;
    static constexpr int32 ActionCount = static_cast<int32>(EHouseAction::Count);
    static constexpr int32 RemappableCount = static_cast<int32>(EHouseAction::WatchTeam) + 1;

    /** Shared instance, loaded on first use. */
    static FHouseBindings& Get();
    static const FHouseActionInfo& GetInfo(EHouseAction Action);
    static bool IsRemappable(const EHouseAction Action) { return static_cast<int32>(Action) < RemappableCount; }
    /** Escape, Backspace and the console key stay what they are, and a gamepad has its own fixed layout. */
    static bool CanBind(const FKey& Key);

    /** On the keyboard or mouse. Invalid when the slot is empty. */
    const FKey& GetKey(EHouseAction Action, int32 Slot = 0) const { return Keys[static_cast<int32>(Action)][Slot]; }
    bool Matches(EHouseAction Action, const FKey& Key) const;
    /** Nothing a kid at large can press is on it, the minigames included. */
    bool IsFree(const FKey& Key) const;

    /** Saves and applies at once. OutTouched gets everything whose keys changed, or that stood in the way. */
    EHouseRebind Rebind(EHouseAction Action, int32 Slot, const FKey& Key, TArray<EHouseAction>* OutTouched = nullptr);
    void ClearSecondary(EHouseAction Action);
    void ResetToDefaults();
    bool IsDefault() const;

    void Load();
    void Save() const;

    /** The game's input listens to this, so a new key works in the middle of a round. */
    FSimpleMulticastDelegate OnChanged;

    /** Every key of an action, the gamepad's button included. */
    template <typename OwnerType>
    void Bind(UInputComponent& Input, const EHouseAction Action, const EInputEvent Event, OwnerType* Owner, void (OwnerType::*Method)(),
        const bool bPad = true) const
    {
        for (const FKey& Key : Keys[static_cast<int32>(Action)])
        {
            if (Key.IsValid()) { Input.BindKey(Key, Event, Owner, Method); }
        }
        if (bPad && GetInfo(Action).Pad.IsValid()) { Input.BindKey(GetInfo(Action).Pad, Event, Owner, Method); }
    }

private:
    FHouseBindings();
    static bool Overlaps(EHouseActionGroup A, EHouseActionGroup B);
    static void ReadDefaults(FKey (&Out)[ActionCount][SlotCount]);
    /** The minigames' own keys step aside for anything the player has put on them. */
    void PlaceCues();
    /** The next and the previous player are where the player steps right and left, and on the mouse. */
    void PlaceWatchKeys();
    /** Somebody who can press Index has Key on another action. */
    bool IsHeldByAnother(int32 Index, const FKey& Key) const;
    void Apply();

    FKey Keys[ActionCount][SlotCount];
};

/** How keys are shown: on the badges and in sentences. */
namespace HouseKeys
{
    /** What this action is on right now, on the device in the player's hands. Invalid when it has no key there. */
    const FKey& Shown(EHouseAction Action);
    /** Short enough for a badge: CTRL, SPACE, LMB, RT. A dash for no key. */
    FText Label(const FKey& Key);
    FString Name(EHouseAction Action);
    bool IsDown(const APlayerController& Player, EHouseAction Action);
}
