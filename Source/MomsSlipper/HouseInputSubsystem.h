#pragma once

#include "Subsystems/LocalPlayerSubsystem.h"
#include "HouseInputSubsystem.generated.h"

class UInputAction;
class UInputMappingContext;

/** The Enhanced Input half of the bindings: walking, jumping and the sticks, on the keys and with the deadzone this player has chosen. */
UCLASS()
class UHouseInputSubsystem : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Template supplies the mappings' modifiers. */
    void Use(const UInputMappingContext* Template, const UInputAction* Move, const UInputAction* Jump);
    const UInputMappingContext* GetContext() const { return Context; }

private:
    void Rebuild();

    UPROPERTY(Transient)
    TObjectPtr<const UInputMappingContext> Source;

    UPROPERTY(Transient)
    TObjectPtr<const UInputAction> MoveAction;

    UPROPERTY(Transient)
    TObjectPtr<const UInputAction> JumpAction;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> Context;
};
