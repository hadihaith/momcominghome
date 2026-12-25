#include "HouseBindings.h"
#include "GameFramework/PlayerController.h"
#include "HouseInputDevice.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    constexpr TCHAR BindingSection[] = TEXT("/Script/MomsSlipper.KeyBindings");

    TConstArrayView<FHouseActionInfo> Table()
    {
        using EGroup = EHouseActionGroup;
        static const FKey None;
        static const FHouseActionInfo Actions[] = {
            {TEXT("MoveForward"), TEXT("Move forward"), EGroup::Shared, {EKeys::W, EKeys::Up}, EKeys::Gamepad_Left2D},
            {TEXT("MoveBack"), TEXT("Move back"), EGroup::Shared, {EKeys::S, EKeys::Down}, EKeys::Gamepad_Left2D},
            {TEXT("MoveLeft"), TEXT("Move left"), EGroup::Shared, {EKeys::A, EKeys::Left}, EKeys::Gamepad_Left2D},
            {TEXT("MoveRight"), TEXT("Move right"), EGroup::Shared, {EKeys::D, EKeys::Right}, EKeys::Gamepad_Left2D},
            {TEXT("Jump"), TEXT("Jump / mantle"), EGroup::Shared, {EKeys::SpaceBar, None}, EKeys::Gamepad_FaceButton_Bottom},
            {TEXT("Interact"), TEXT("Interact / hide"), EGroup::Shared, {EKeys::E, None}, EKeys::Gamepad_FaceButton_Left},
            {TEXT("Talk"), TEXT("Push to talk"), EGroup::Shared, {EKeys::V, None}, EKeys::Gamepad_RightShoulder},
            {TEXT("Laugh"), TEXT("Point and laugh"), EGroup::Shared, {EKeys::Four, None}, EKeys::Gamepad_DPad_Up},
            {TEXT("Flop"), TEXT("Floor flop"), EGroup::Shared, {EKeys::Five, None}, EKeys::Gamepad_DPad_Right},
            {TEXT("Dance"), TEXT("Victory dance"), EGroup::Shared, {EKeys::Six, None}, EKeys::Gamepad_DPad_Down},
            {TEXT("Spin"), TEXT("Spinning T-pose"), EGroup::Shared, {EKeys::Seven, None}, EKeys::Gamepad_DPad_Left},
            {TEXT("Peek"), TEXT("Show the score"), EGroup::Shared, {EKeys::Tab, None}, EKeys::Gamepad_Special_Left},
            {TEXT("Crouch"), TEXT("Crouch / sneak"), EGroup::Shared, {EKeys::LeftControl, None}, EKeys::Gamepad_RightThumbstick},
            {TEXT("Roll"), TEXT("Dodge roll"), EGroup::Kid, {EKeys::C, None}, EKeys::Gamepad_FaceButton_Right},
            {TEXT("Cry"), TEXT("Cry when carried"), EGroup::Kid, {EKeys::LeftMouseButton, None}, EKeys::Gamepad_RightTrigger},
            {TEXT("Fart"), TEXT("Fart"), EGroup::Kid, {EKeys::X, None}, EKeys::Gamepad_LeftShoulder},
            {TEXT("Faint"), TEXT("Faint / lock prop"), EGroup::Kid, {EKeys::R, None}, EKeys::Gamepad_FaceButton_Top},
            {TEXT("Yeet"), TEXT("Yeet a prop"), EGroup::Kid, {EKeys::Q, None}, EKeys::Gamepad_LeftTrigger},
            {TEXT("Lego"), TEXT("Spill Lego"), EGroup::Kid, {EKeys::G, None}, EKeys::Gamepad_LeftThumbstick},
            {TEXT("Throw"), TEXT("Throw slipper"), EGroup::Mom, {EKeys::LeftMouseButton, None}, EKeys::Gamepad_RightTrigger},
            {TEXT("Aim"), TEXT("Aim / charge"), EGroup::Mom, {EKeys::RightMouseButton, None}, EKeys::Gamepad_LeftTrigger},
            {TEXT("NannyCam"), TEXT("Nanny cam"), EGroup::Mom, {EKeys::Q, None}, EKeys::Gamepad_LeftShoulder},
            {TEXT("Monitor"), TEXT("Check monitor"), EGroup::Mom, {EKeys::G, None}, EKeys::Gamepad_DPad_Up},
            {TEXT("TossToy"), TEXT("Toss a toy"), EGroup::Playpen, {EKeys::LeftMouseButton, None}, EKeys::Gamepad_RightTrigger},
            {TEXT("WatchTeam"), TEXT("Watch teammates"), EGroup::Playpen, {EKeys::Q, None}, EKeys::Gamepad_FaceButton_Top},
            {TEXT("Look"), TEXT("Look around"), EGroup::Fixed, {EKeys::Mouse2D, None}, EKeys::Gamepad_Right2D},
            {TEXT("Note1"), TEXT("Lullaby Lock"), EGroup::Fixed, {EKeys::One, None}, EKeys::Gamepad_FaceButton_Left},
            {TEXT("Note2"), TEXT("Lullaby Lock"), EGroup::Fixed, {EKeys::Two, None}, EKeys::Gamepad_FaceButton_Top},
            {TEXT("Note3"), TEXT("Lullaby Lock"), EGroup::Fixed, {EKeys::Three, None}, EKeys::Gamepad_FaceButton_Right},
            {TEXT("Sneeze1"), TEXT("Hold a sneeze"), EGroup::Fixed, {EKeys::F, None}, EKeys::Gamepad_DPad_Left},
            {TEXT("Sneeze2"), TEXT("Hold a sneeze"), EGroup::Fixed, {EKeys::G, None}, EKeys::Gamepad_DPad_Up},
            {TEXT("Sneeze3"), TEXT("Hold a sneeze"), EGroup::Fixed, {EKeys::H, None}, EKeys::Gamepad_DPad_Right},
            {TEXT("WatchNext"), TEXT("Watch the next player"), EGroup::Fixed, {EKeys::D, EKeys::LeftMouseButton}, EKeys::Gamepad_RightShoulder},
            {TEXT("WatchPrevious"), TEXT("Watch the player before"), EGroup::Fixed, {EKeys::A, EKeys::RightMouseButton}, EKeys::Gamepad_LeftShoulder},
            {TEXT("Menu"), TEXT("Pause menu"), EGroup::Fixed, {EKeys::Escape, None}, EKeys::Gamepad_Special_Right},
            {TEXT("Confirm"), TEXT("Select"), EGroup::Fixed, {EKeys::Enter, None}, EKeys::Gamepad_FaceButton_Bottom},
            {TEXT("Back"), TEXT("Back"), EGroup::Fixed, {EKeys::Escape, None}, EKeys::Gamepad_FaceButton_Right},
            {TEXT("SkipScene"), TEXT("Skip"), EGroup::Fixed, {EKeys::SpaceBar, None}, EKeys::Gamepad_FaceButton_Bottom},
            {TEXT("SkipStep"), TEXT("Skip step"), EGroup::Fixed, {EKeys::Tab, None}, EKeys::Gamepad_Special_Left},
            {TEXT("Restart"), TEXT("Replay"), EGroup::Fixed, {EKeys::R, None}, EKeys::Gamepad_FaceButton_Top},
            {TEXT("TurnLeft"), TEXT("Card before"), EGroup::Fixed, {EKeys::Left, None}, EKeys::Gamepad_DPad_Left},
            {TEXT("TurnRight"), TEXT("Next card"), EGroup::Fixed, {EKeys::Right, None}, EKeys::Gamepad_DPad_Right},
            {TEXT("Host"), TEXT("Host"), EGroup::Fixed, {EKeys::F1, None}, None},
            {TEXT("Browse"), TEXT("Browse"), EGroup::Fixed, {EKeys::F2, None}, None},
            {TEXT("Join"), TEXT("Join"), EGroup::Fixed, {EKeys::J, None}, None},
            {TEXT("Invite"), TEXT("Invite"), EGroup::Fixed, {EKeys::I, None}, None},
            {TEXT("Leave"), TEXT("Leave"), EGroup::Fixed, {EKeys::F4, None}, None},
            {TEXT("VoteYes"), TEXT("Vote yes"), EGroup::Fixed, {EKeys::F1, None}, EKeys::Gamepad_LeftThumbstick},
            {TEXT("VoteNo"), TEXT("Vote no"), EGroup::Fixed, {EKeys::F2, None}, EKeys::Gamepad_RightThumbstick},
        };
        static_assert(UE_ARRAY_COUNT(Actions) == FHouseBindings::ActionCount);
        return Actions;
    }
}

const FHouseActionInfo& FHouseBindings::GetInfo(const EHouseAction Action)
{
    return Table()[static_cast<int32>(Action)];
}

bool FHouseBindings::CanBind(const FKey& Key)
{
    return Key.IsValid() && Key.IsBindableToActions() && !Key.IsGamepadKey() && !Key.IsTouch() && !Key.IsGesture() && !Key.IsVirtual() && !Key.IsAnalog() &&
        Key != EKeys::Escape && Key != EKeys::BackSpace && Key != EKeys::Tilde && Key != EKeys::AnyKey && Key != EKeys::LeftCommand && Key != EKeys::RightCommand &&
        Key != EKeys::MouseScrollUp && Key != EKeys::MouseScrollDown;
}

bool FHouseBindings::Overlaps(const EHouseActionGroup A, const EHouseActionGroup B)
{
    return A == B || A == EHouseActionGroup::Shared || B == EHouseActionGroup::Shared;
}

void FHouseBindings::ReadDefaults(FKey (&Out)[ActionCount][SlotCount])
{
    for (int32 Index = 0; Index < ActionCount; ++Index)
    {
        for (int32 Slot = 0; Slot < SlotCount; ++Slot) { Out[Index][Slot] = Table()[Index].Keys[Slot]; }
    }
}

FHouseBindings::FHouseBindings()
{
    ReadDefaults(Keys);
}

FHouseBindings& FHouseBindings::Get()
{
    static FHouseBindings Bindings = []
    {
        FHouseBindings Loaded;
        Loaded.Load();
        return Loaded;
    }();
    return Bindings;
}

bool FHouseBindings::Matches(const EHouseAction Action, const FKey& Key) const
{
    const FKey (&Mine)[SlotCount] = Keys[static_cast<int32>(Action)];
    return Key.IsValid() && (Key == Mine[0] || Key == Mine[1] || Key == GetInfo(Action).Pad);
}

bool FHouseBindings::IsFree(const FKey& Key) const
{
    for (int32 Index = 0; Index <= static_cast<int32>(EHouseAction::Sneeze3); ++Index)
    {
        const EHouseActionGroup Group = Table()[Index].Group;
        if (Group != EHouseActionGroup::Mom && Group != EHouseActionGroup::Playpen && (Keys[Index][0] == Key || Keys[Index][1] == Key)) { return false; }
    }
    return true;
}

EHouseRebind FHouseBindings::Rebind(const EHouseAction Action, const int32 Slot, const FKey& Key, TArray<EHouseAction>* OutTouched)
{
    if (!IsRemappable(Action) || !CanBind(Key))
    {
        return EHouseRebind::Refused;
    }
    const int32 Mine = static_cast<int32>(Action);
    const FKey Old = Keys[Mine][Slot];
    if (Old == Key)
    {
        return EHouseRebind::Done;
    }
    const auto Touch = [OutTouched](const int32 Index) { if (OutTouched) { OutTouched->AddUnique(static_cast<EHouseAction>(Index)); } };

    const EHouseActionGroup Group = GetInfo(Action).Group;
    TArray<int32, TInlineAllocator<4>> Holders;
    bool bSharedKey = Group == EHouseActionGroup::Shared;
    for (int32 Index = 0; Index < RemappableCount; ++Index)
    {
        const EHouseActionGroup Other = Table()[Index].Group;
        if (Overlaps(Group, Other) && (Keys[Index][0] == Key || Keys[Index][1] == Key))
        {
            Holders.Add(Index);
            bSharedKey |= Other == EHouseActionGroup::Shared;
        }
    }

    if (Holders.IsEmpty())
    {
        Keys[Mine][Slot] = Key;
    }
    else if (Old.IsValid())
    {
        // The two keys trade places. With a shared action on either side they do so for everybody, which keeps each of them free of clashes.
        for (int32 Index = 0; Index < RemappableCount; ++Index)
        {
            if (!bSharedKey && Table()[Index].Group != Group)
            {
                continue;
            }
            for (FKey& Each : Keys[Index])
            {
                if (Each == Key || Each == Old)
                {
                    Each = Each == Key ? Old : Key;
                    Touch(Index);
                }
            }
        }
    }
    else
    {
        // Filling an empty slot: whoever has the key must have another one to fall back on.
        for (const int32 Index : Holders)
        {
            if (Index == Mine || !Keys[Index][1].IsValid())
            {
                Touch(Index);
                Touch(Mine);
                return EHouseRebind::Refused;
            }
        }
        for (const int32 Index : Holders)
        {
            if (Keys[Index][0] == Key) { Keys[Index][0] = Keys[Index][1]; }
            Keys[Index][1] = FKey();
            Touch(Index);
        }
        Keys[Mine][Slot] = Key;
    }
    Touch(Mine);
    Apply();
    return Holders.IsEmpty() ? EHouseRebind::Done : EHouseRebind::Swapped;
}

void FHouseBindings::ClearSecondary(const EHouseAction Action)
{
    if (FKey& Second = Keys[static_cast<int32>(Action)][1]; IsRemappable(Action) && Second.IsValid())
    {
        Second = FKey();
        Apply();
    }
}

void FHouseBindings::ResetToDefaults()
{
    ReadDefaults(Keys);
    Apply();
}

bool FHouseBindings::IsDefault() const
{
    for (int32 Index = 0; Index < RemappableCount; ++Index)
    {
        for (int32 Slot = 0; Slot < SlotCount; ++Slot)
        {
            if (Keys[Index][Slot] != Table()[Index].Keys[Slot]) { return false; }
        }
    }
    return true;
}

void FHouseBindings::PlaceCues()
{
    const auto Place = [this](const EHouseAction First, const TConstArrayView<FKey> Candidates)
    {
        const int32 Begin = static_cast<int32>(First);
        for (int32 Cue = 0; Cue < 3; ++Cue) { Keys[Begin + Cue][0] = FKey(); }
        const auto IsTaken = [this, Begin](const FKey& Key)
        {
            for (int32 Index = 0; Index < RemappableCount; ++Index)
            {
                // Lego cannot be spilled from a hiding spot, so it shares its key with a sneeze.
                const EHouseActionGroup Group = Table()[Index].Group;
                if (Group != EHouseActionGroup::Mom && Group != EHouseActionGroup::Playpen && static_cast<EHouseAction>(Index) != EHouseAction::Lego &&
                    (Keys[Index][0] == Key || Keys[Index][1] == Key)) { return true; }
            }
            return Keys[Begin][0] == Key || Keys[Begin + 1][0] == Key || Keys[Begin + 2][0] == Key;
        };
        // Whoever can keep the usual key does, and only then do the others look for a new one.
        for (int32 Cue = 0; Cue < 3; ++Cue)
        {
            if (const FKey& Usual = Table()[Begin + Cue].Keys[0]; !IsTaken(Usual)) { Keys[Begin + Cue][0] = Usual; }
        }
        for (int32 Cue = 0; Cue < 3; ++Cue)
        {
            if (!Keys[Begin + Cue][0].IsValid())
            {
                const FKey* Free = Candidates.FindByPredicate([&IsTaken](const FKey& Key) { return !IsTaken(Key); });
                Keys[Begin + Cue][0] = Free ? *Free : FKey();
            }
        }
    };
    // More than the player's own keys could ever cover.
    const FKey Letters[] = {EKeys::J, EKeys::K, EKeys::L, EKeys::T, EKeys::Y, EKeys::U, EKeys::I, EKeys::O, EKeys::P, EKeys::B, EKeys::N, EKeys::M, EKeys::Z};
    const FKey Digits[] = {EKeys::Zero, EKeys::Nine, EKeys::Eight, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::NumPadOne, EKeys::NumPadTwo,
        EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix};
    Place(EHouseAction::Sneeze1, Letters);
    Place(EHouseAction::Note1, Digits);
    // House Boot Camp has no use for the peek, so its skip key can never be one the player needs.
    Keys[static_cast<int32>(EHouseAction::SkipStep)][0] = GetKey(EHouseAction::Peek);
}

bool FHouseBindings::IsHeldByAnother(const int32 Index, const FKey& Key) const
{
    for (int32 Other = 0; Other < RemappableCount; ++Other)
    {
        if (Other != Index && Overlaps(Table()[Other].Group, Table()[Index].Group) && (Keys[Other][0] == Key || Keys[Other][1] == Key)) { return true; }
    }
    return false;
}

void FHouseBindings::PlaceWatchKeys()
{
    // Tossing is the one thing in the playpen that nobody does while watching.
    constexpr int32 Toss = static_cast<int32>(EHouseAction::TossToy);
    const auto Place = [this](const EHouseAction Watch, const EHouseAction Step)
    {
        const int32 Index = static_cast<int32>(Watch);
        const FKey& Button = Table()[Index].Keys[1];
        Keys[Index][0] = GetKey(Step);
        Keys[Index][1] = IsHeldByAnother(Toss, Button) ? FKey() : Button;
    };
    Place(EHouseAction::WatchNext, EHouseAction::MoveRight);
    Place(EHouseAction::WatchPrevious, EHouseAction::MoveLeft);
}

void FHouseBindings::Apply()
{
    PlaceCues();
    PlaceWatchKeys();
    Save();
    OnChanged.Broadcast();
}

void FHouseBindings::Load()
{
    ReadDefaults(Keys);
    if (!GConfig)
    {
        return;
    }
    bool bUnknown[RemappableCount] = {};
    for (int32 Index = 0; Index < RemappableCount; ++Index)
    {
        FString Saved;
        if (!GConfig->GetString(BindingSection, Table()[Index].Name, Saved, GGameUserSettingsIni))
        {
            bUnknown[Index] = true;
            continue;
        }
        FString First, Second;
        if (!Saved.Split(TEXT(","), &First, &Second)) { First = Saved; }
        if (const FKey Primary{*First}; CanBind(Primary))
        {
            Keys[Index][0] = Primary;
            const FKey Secondary{*Second};
            Keys[Index][1] = CanBind(Secondary) ? Secondary : FKey();
        }
    }
    // An edited file, or an action from a newer version, can want a key that is taken.
    for (int32 Index = 0; Index < RemappableCount; ++Index)
    {
        for (int32 Slot = 0; Slot < SlotCount; ++Slot)
        {
            for (int32 Earlier = 0; Earlier < Index * SlotCount + Slot; ++Earlier)
            {
                const int32 Other = Earlier / SlotCount;
                if (Keys[Index][Slot].IsValid() && Keys[Other][Earlier % SlotCount] == Keys[Index][Slot] && Overlaps(Table()[Other].Group, Table()[Index].Group))
                {
                    Keys[Index][Slot] = FKey();
                }
            }
        }
        if (!Keys[Index][0].IsValid()) { Swap(Keys[Index][0], Keys[Index][1]); }
        if (!Keys[Index][0].IsValid() && bUnknown[Index])
        {
            // New in this version, and the player has long since put something else there.
            for (const FKey& Spare : {EKeys::T, EKeys::B, EKeys::N, EKeys::M, EKeys::K, EKeys::L})
            {
                if (!IsHeldByAnother(Index, Spare))
                {
                    Keys[Index][0] = Spare;
                    break;
                }
            }
        }
        if (!Keys[Index][0].IsValid())
        {
            ReadDefaults(Keys);
            break;
        }
    }
    PlaceCues();
    PlaceWatchKeys();
}

void FHouseBindings::Save() const
{
    if (!GConfig)
    {
        return;
    }
    for (int32 Index = 0; Index < RemappableCount; ++Index)
    {
        const FString Second = Keys[Index][1].IsValid() ? Keys[Index][1].ToString() : FString();
        GConfig->SetString(BindingSection, Table()[Index].Name, *(Keys[Index][0].ToString() + TEXT(",") + Second), GGameUserSettingsIni);
    }
    GConfig->Flush(false, GGameUserSettingsIni);
}

const FKey& HouseKeys::Shown(const EHouseAction Action)
{
    return FHouseInputDevice::Get().IsGamepad() ? FHouseBindings::GetInfo(Action).Pad : FHouseBindings::Get().GetKey(Action);
}

FText HouseKeys::Label(const FKey& Key)
{
    static const TMap<FKey, FText> Short = []
    {
        TMap<FKey, FText> Names;
        const auto Add = [&Names](const FKey& Each, const TCHAR* Text) { Names.Add(Each, FText::FromString(Text)); };
        Add(EKeys::SpaceBar, TEXT("SPACE"));
        Add(EKeys::LeftControl, TEXT("CTRL"));
        Add(EKeys::RightControl, TEXT("R CTRL"));
        Add(EKeys::LeftShift, TEXT("SHIFT"));
        Add(EKeys::RightShift, TEXT("R SHIFT"));
        Add(EKeys::LeftAlt, TEXT("ALT"));
        Add(EKeys::RightAlt, TEXT("ALT GR"));
        Add(EKeys::Enter, TEXT("ENTER"));
        Add(EKeys::Escape, TEXT("ESC"));
        Add(EKeys::Tab, TEXT("TAB"));
        Add(EKeys::CapsLock, TEXT("CAPS"));
        Add(EKeys::PageUp, TEXT("PG UP"));
        Add(EKeys::PageDown, TEXT("PG DN"));
        Add(EKeys::Insert, TEXT("INS"));
        Add(EKeys::Delete, TEXT("DEL"));
        Add(EKeys::Up, TEXT("UP"));
        Add(EKeys::Down, TEXT("DOWN"));
        Add(EKeys::Left, TEXT("LEFT"));
        Add(EKeys::Right, TEXT("RIGHT"));
        Add(EKeys::LeftMouseButton, TEXT("LMB"));
        Add(EKeys::RightMouseButton, TEXT("RMB"));
        Add(EKeys::MiddleMouseButton, TEXT("MMB"));
        Add(EKeys::ThumbMouseButton, TEXT("MOUSE 4"));
        Add(EKeys::ThumbMouseButton2, TEXT("MOUSE 5"));
        Add(EKeys::Mouse2D, TEXT("MOUSE"));
        Add(EKeys::Gamepad_FaceButton_Bottom, TEXT("A"));
        Add(EKeys::Gamepad_FaceButton_Right, TEXT("B"));
        Add(EKeys::Gamepad_FaceButton_Left, TEXT("X"));
        Add(EKeys::Gamepad_FaceButton_Top, TEXT("Y"));
        Add(EKeys::Gamepad_LeftShoulder, TEXT("LB"));
        Add(EKeys::Gamepad_RightShoulder, TEXT("RB"));
        Add(EKeys::Gamepad_LeftTrigger, TEXT("LT"));
        Add(EKeys::Gamepad_RightTrigger, TEXT("RT"));
        Add(EKeys::Gamepad_LeftThumbstick, TEXT("L3"));
        Add(EKeys::Gamepad_RightThumbstick, TEXT("R3"));
        Add(EKeys::Gamepad_Left2D, TEXT("LS"));
        Add(EKeys::Gamepad_Right2D, TEXT("RS"));
        Add(EKeys::Gamepad_Special_Left, TEXT("VIEW"));
        Add(EKeys::Gamepad_Special_Right, TEXT("MENU"));
        Add(EKeys::Gamepad_DPad_Up, TEXT("D-PAD UP"));
        Add(EKeys::Gamepad_DPad_Down, TEXT("D-PAD DOWN"));
        Add(EKeys::Gamepad_DPad_Left, TEXT("D-PAD LEFT"));
        Add(EKeys::Gamepad_DPad_Right, TEXT("D-PAD RIGHT"));
        for (int32 Digit = 0; Digit < 10; ++Digit)
        {
            static const FKey Row[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
            static const FKey Pad[] = {EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
                EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
            Names.Add(Row[Digit], FText::FromString(FString::FromInt(Digit)));
            Names.Add(Pad[Digit], FText::FromString(FString::Printf(TEXT("NUM %d"), Digit)));
        }
        return Names;
    }();
    if (!Key.IsValid()) { return FText::FromString(TEXT("—")); }
    const FText* Found = Short.Find(Key);
    return Found ? *Found : FText::FromString(Key.GetDisplayName(false).ToString().ToUpper());
}

FString HouseKeys::Name(const EHouseAction Action)
{
    return Label(Shown(Action)).ToString();
}

bool HouseKeys::IsDown(const APlayerController& Player, const EHouseAction Action)
{
    const FHouseBindings& Bindings = FHouseBindings::Get();
    for (int32 Slot = 0; Slot < FHouseBindings::SlotCount; ++Slot)
    {
        if (const FKey& Key = Bindings.GetKey(Action, Slot); Key.IsValid() && Player.IsInputKeyDown(Key)) { return true; }
    }
    const FKey& Pad = FHouseBindings::GetInfo(Action).Pad;
    return Pad.IsValid() && Player.IsInputKeyDown(Pad);
}
