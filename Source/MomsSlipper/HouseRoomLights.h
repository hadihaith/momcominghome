#pragma once

#include "HouseFixture.h"
#include "HouseRoomLights.generated.h"

/**
 * A light switch by a door, for the lamps of the room it is in. Anybody can flick it. Which rooms are lit is in
 * AHouseGameState::GetRoomLightMask, so the lamps are the same on every machine.
 */
UCLASS()
class AHouseLightSwitch final : public AHouseFixture
{
    GENERATED_BODY()

public:
    AHouseLightSwitch();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual FVector GetInteractPoint() const override { return GetActorTransform().TransformPosition(FVector(8, 0, 0)); }
    virtual bool IsAvailable() const override;
    virtual const TCHAR* GetKidPrompt() const override { return GetWords(); }
    virtual const TCHAR* GetMomPrompt(const AHouseSeeker& Mom) const override { return IsAvailable() ? GetWords() : nullptr; }
    virtual void UseByMom(AHouseSeeker& Mom) override;

    /** Server: on or off, whichever it is not. */
    void Flick();
    bool IsOn() const;
    int32 GetRoom() const { return Room; }

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;
    virtual void FinishHold(AHouseHider& Kid) override;

private:
    const TCHAR* GetWords() const { return IsOn() ? TEXT("Lights off") : TEXT("Lights on"); }

    UFUNCTION()
    void OnRep_FlickedAt();
    void ApplyFlick();

    /** Server time. */
    UPROPERTY(ReplicatedUsing = OnRep_FlickedAt)
    double FlickedAt = -100.0;

    UPROPERTY(VisibleAnywhere, Category = "Switch")
    TObjectPtr<USceneComponent> Rocker;

    UPROPERTY()
    TObjectPtr<USoundBase> ClickSound;

    int32 Room = INDEX_NONE;
};
