#include "HouseInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "HouseBindings.h"
#include "HouseControlSettings.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

void UHouseInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    FHouseBindings::Get().OnChanged.AddUObject(this, &ThisClass::Rebuild);
    FHouseControlSettings::Get().OnSaved.AddUObject(this, &ThisClass::Rebuild);
}

void UHouseInputSubsystem::Deinitialize()
{
    FHouseBindings::Get().OnChanged.RemoveAll(this);
    FHouseControlSettings::Get().OnSaved.RemoveAll(this);
    Super::Deinitialize();
}

void UHouseInputSubsystem::Use(const UInputMappingContext* Template, const UInputAction* Move, const UInputAction* Jump)
{
    Source = Template;
    MoveAction = Move;
    JumpAction = Jump;
    Rebuild();
}

void UHouseInputSubsystem::Rebuild()
{
    UEnhancedInputLocalPlayerSubsystem* Input = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    if (!Source || !Input)
    {
        return;
    }
    if (Context) { Input->RemoveMappingContext(Context); }
    Context = NewObject<UInputMappingContext>(this);
    UInputModifierDeadZone* DeadZone = NewObject<UInputModifierDeadZone>(Context);
    DeadZone->LowerThreshold = FHouseControlSettings::Get().StickDeadzone;
    const auto Add = [this](const FEnhancedActionKeyMapping& Like, const FKey& Key) -> FEnhancedActionKeyMapping&
    {
        FEnhancedActionKeyMapping& Mapping = Context->MapKey(Like.Action, Key);
        Mapping.Modifiers = Like.Modifiers;
        Mapping.Triggers = Like.Triggers;
        return Mapping;
    };
    for (const FEnhancedActionKeyMapping& Mapping : Source->GetMappings())
    {
        if (Mapping.Key.IsGamepadKey())
        {
            FEnhancedActionKeyMapping& Mine = Add(Mapping, Mapping.Key);
            if (Mapping.Key.IsAxis2D())
            {
                Mine.Modifiers.RemoveAll([](const UInputModifier* Each) { return Each && Each->IsA<UInputModifierDeadZone>(); });
                Mine.Modifiers.Insert(DeadZone, 0);
            }
        }
    }
    const FHouseBindings& Bindings = FHouseBindings::Get();
    for (const EHouseAction Action : {EHouseAction::MoveForward, EHouseAction::MoveBack, EHouseAction::MoveLeft, EHouseAction::MoveRight, EHouseAction::Jump})
    {
        // The usual key's mapping knows which way the action points.
        const UInputAction* Wanted = Action == EHouseAction::Jump ? JumpAction : MoveAction;
        const FEnhancedActionKeyMapping* Usual = Source->GetMappings().FindByPredicate([Action, Wanted](const FEnhancedActionKeyMapping& Mapping)
        {
            return Mapping.Action == Wanted && Mapping.Key == FHouseBindings::GetInfo(Action).Keys[0];
        });
        for (int32 Slot = 0; Usual && Slot < FHouseBindings::SlotCount; ++Slot)
        {
            if (const FKey& Key = Bindings.GetKey(Action, Slot); Key.IsValid()) { Add(*Usual, Key); }
        }
    }
    Input->AddMappingContext(Context, 0);
}
