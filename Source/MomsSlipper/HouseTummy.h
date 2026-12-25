#pragma once

#include "Components/ActorComponent.h"
#include "HouseBed.h"
#include "HouseTypes.h"
#include "HouseTummy.generated.h"

class AHouseHider;
class UAudioComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

/** A kid's evening as everybody can see and hear it. All times are the server's. */
USTRUCT()
struct FHouseTummy
{
    GENERATED_BODY()

    /** In their hands. */
    UPROPERTY()
    EHouseSnack Snack = EHouseSnack::None;

    /** Zero while they are not at it. */
    UPROPERTY()
    double EatingSince = 0.0;

    UPROPERTY()
    double WipingSince = 0.0;

    UPROPERTY()
    double SmudgedUntil = 0.0;

    UPROPERTY()
    double PantingUntil = 0.0;

    UPROPERTY()
    double SockUntil = 0.0;

    UPROPERTY()
    double RumbledAt = -100.0;
};

/**
 * Midnight Snack Run: how hungry a kid is, what they are carrying, and what gives them away in bed. Always there; only that mode
 * lets it do anything.
 */
UCLASS()
class UHouseTummyComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseTummyComponent();

    virtual void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    EHouseSnack GetSnack() const { return State.Snack; }
    bool IsEating() const { return State.EatingSince > 0.0; }
    bool IsWiping() const { return State.WipingSince > 0.0; }
    bool IsSmudged() const { return State.SmudgedUntil > ServerNow(); }
    bool IsPanting() const { return State.PantingUntil > ServerNow(); }
    bool IsSockOut() const { return State.SockUntil > ServerNow(); }
    float GetSecondsSinceRumble() const { return static_cast<float>(ServerNow() - State.RumbledAt); }
    /** 0 to 1. */
    float GetEatingProgress() const;
    float GetWipingProgress() const;
    /** Until the next rumble that comes by itself. Known on the server and on the kid's own machine; a big number in other modes. */
    float GetHungerRemaining() const;
    /** The worst thing Mom would find right now. */
    EHouseBedTell GetTell() const;

    bool CanEat() const;
    bool CanWipe() const;
    /** Server: still out of breath, which would show under a blanket. */
    bool IsBreathless() const { return ServerNow() - RanAt < HouseBedtimeTuning::BreathlessSeconds; }

    /** The kid's own keys. False when there is nothing to eat, or nothing to wipe off. */
    bool RequestEat(bool bEat);
    bool RequestWipe();

    /** Server: the evening begins. */
    void Begin(float HungryIn);
    /** Server: a snack, straight from the shelf. */
    void Take(EHouseSnack Snack);
    /** Server. */
    void SetEating(bool bEat);
    void StartWiping();
    /** Server: into bed. The panting and the sock are decided here. */
    void NotifyInBed(const AHouseBed& Bed);
    /** Server: Mom has looked, and believed it. */
    void NotifyFooled();
    /** Server: bonked, and everything flies. */
    void NotifyCaught();

private:
    UFUNCTION(Server, Reliable)
    void ServerSetEating(bool bEat);

    UFUNCTION(Server, Reliable)
    void ServerWipe();

    UFUNCTION()
    void OnRep_State();

    AHouseHider& GetKid() const;
    double ServerNow() const;
    bool IsOn() const;
    void Think(double Now);
    void Swallow(double Now);
    void Rumble(double Now);
    void Publish();
    void Present(float DeltaSeconds);
    void BuildFace();
    void Play(USoundBase* Sound, float Volume, float Inner, float Falloff) const;
    void SyncLoop(TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, bool bOn, float Volume, float Inner, float Falloff);

    UPROPERTY(ReplicatedUsing = OnRep_State)
    FHouseTummy State;

    /** Nobody else's business. */
    UPROPERTY(Replicated)
    double HungryAt = 0.0;

    /** Server. */
    double NextRumbleAt = 0.0;
    double RanAt = -100.0;
    FTimerHandle FooledTimer;

    /** What this machine has shown so far. */
    FHouseTummy Shown;
    double GurgledFor = 0.0;

    /** Under the capsule: whatever is in their hands. */
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Hands;

    /** On the head: chocolate all around the mouth. */
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Smudges;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Crumbs;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> CrunchLoop;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> PantLoop;

    UPROPERTY()
    TObjectPtr<USoundBase> CrunchSound;

    UPROPERTY()
    TObjectPtr<USoundBase> PantSound;

    UPROPERTY()
    TObjectPtr<USoundBase> GurgleSound;

    UPROPERTY()
    TObjectPtr<USoundBase> GrumbleSound;

    UPROPERTY()
    TObjectPtr<USoundBase> GulpSound;

    UPROPERTY()
    TObjectPtr<USoundBase> WipeSound;
};
