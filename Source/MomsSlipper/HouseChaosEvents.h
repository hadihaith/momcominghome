#pragma once

#include "Components/ActorComponent.h"
#include "HouseMischief.h"
#include "HouseTypes.h"
#include "HouseChaosEvents.generated.h"

class AHouseGameState;
class AHouseHider;
class AHouseSeeker;
class APostProcessVolume;
class UExponentialHeightFogComponent;
class ULightComponentBase;
class UMaterialParameterCollection;

namespace HouseRooms
{
    struct FRoom
    {
        const TCHAR* Name;
        FVector Center;
        FBox2D Plan = FBox2D(ForceInit);
    };
    TArray<FRoom> GetAll();
    /** The room a place is in, by floor plan; the nearest one for closets and wall vents just outside a room. */
    FRoom Find(const FVector& Location);
    /** The space the lamps of each room light, in the order of GetAll. The great room and the stairs reach past the first floor. */
    TArray<FBox> GetSpaces();
    /** The number in GetAll of the room whose space this is in, or INDEX_NONE. */
    int32 FindIndex(const FVector& Place);
    /** On a level light that no wall switch turns off: daylight, the TV and the boiler. */
    inline const FName AlwaysLitTag(TEXT("AlwaysLit"));
}

/** Something an event puts out for a kid to use with E. */
UCLASS(Abstract)
class AHouseEventPickup : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    virtual FVector GetInteractPoint() const { return GetActorLocation() + FVector(0.f, 0.f, 45.f); }
    virtual bool IsAvailable() const { return !IsActorBeingDestroyed(); }
    virtual bool IsUsableBy(const AHouseHider& Kid) const { return IsAvailable(); }
    /** Close enough and in plain sight. Slack is the extra reach the server allows a moving player. */
    virtual bool IsInReach(const AHouseCharacter& Body, float Slack, double& OutDistanceSq) const;
    virtual const TCHAR* GetKidPrompt() const { return TEXT(""); }
    /** Marked on everyone's screen. */
    virtual bool ShowsWaypoint() const { return true; }
    /** E goes to this rather than to a hiding spot, even to a closer one. */
    virtual bool BeatsSpots() const { return false; }
    /** Server. */
    virtual bool UseByKid(AHouseHider& Kid) { return false; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

/** Something a kid holds E at. Letting go, wandering off or being bonked starts it over. */
UCLASS(Abstract)
class AHouseHeldPickup : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual bool IsAvailable() const override { return !Holder && Super::IsAvailable(); }
    /** Server: the kid starts. It goes on until LetGo, or until it is done. With no time to hold it is done at once. */
    virtual bool UseByKid(AHouseHider& Kid) override;
    virtual float GetHoldSeconds() const { return 0.f; }

    /** Server: the kid released E. */
    static void LetGo(const AHouseHider& Kid);
    /** What this kid has their hands on, on any machine. */
    static AHouseHeldPickup* FindHeldBy(const AHouseHider& Kid);
    AHouseHider* GetHolder() const { return Holder; }
    /** 0 to 1 while somebody is at it. */
    float GetProgress() const;

protected:
    /** Server. May destroy this. */
    virtual void FinishHold(AHouseHider& Kid) {}
    void StopHolding();

private:
    UPROPERTY(Replicated)
    TObjectPtr<AHouseHider> Holder;

    UPROPERTY(Replicated)
    double HeldSince = 0.0;
};

/** One Sugar Rush candy. */
UCLASS()
class AHouseSugarCandy : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseSugarCandy();
    virtual void Tick(float DeltaSeconds) override;
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Eat"); }
    virtual bool UseByKid(AHouseHider& Kid) override;

protected:
    virtual void BuildLook() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<USceneComponent> Candy;

    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<UPointLightComponent> Glow;
};

/** The piñata: swings for a moment, then bursts into confetti. The director puts the candies out as it bursts. */
UCLASS()
class AHousePinata : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHousePinata();
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BuildLook() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<USceneComponent> Pinata;

    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<UPointLightComponent> Glow;

    UPROPERTY()
    TObjectPtr<USoundBase> BurstSound;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Confetti;

    TArray<FVector> Launches;
    bool bBurst = false;
};

/** The ringing house phone. A kid hangs up for a speed boost; Mom answers for a sonar ping. First one there wins. */
UCLASS()
class AHouseEventPhone : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseEventPhone();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual FVector GetInteractPoint() const override { return GetActorLocation() + FVector(0.f, 0.f, 92.f); }
    virtual bool IsAvailable() const override { return !bAnswered && Super::IsAvailable(); }
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Unplug"); }
    virtual bool UseByKid(AHouseHider& Kid) override;
    /** Server: tells Mom which room the nearest free kid is in. */
    bool AnswerAsMom(AHouseSeeker& Mom);

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;

private:
    void StopRinging();

    UFUNCTION()
    void OnRep_Answered();

    UPROPERTY(ReplicatedUsing = OnRep_Answered)
    bool bAnswered = false;

    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<USceneComponent> Phone;

    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<UPointLightComponent> Glow;

    UPROPERTY(VisibleAnywhere, Category = "Chaos")
    TObjectPtr<UAudioComponent> Ring;

    UPROPERTY()
    TObjectPtr<USoundBase> RingSound;
};

/**
 * The House Chaos director. It lives on the game state: the server schedules one random event per round and the
 * final-45-seconds Bedtime Overdrive, and replicates a single small state. Everything players see and hear (lights,
 * flashlight, glow, music) is worked out from that state and the server clock on each machine, so it always
 * agrees and always switches itself off when the Hunt ends, however it ends.
 */
UCLASS()
class UHouseChaosEventComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseChaosEventComponent();
    static UHouseChaosEventComponent* Get(const UWorld* World);

    /** Level markers (Scripts/place_mischief.py). */
    static inline const FName LegoPointTag = FName(TEXT("ChaosLego"));
    static inline const FName LandingPointTag = FName(TEXT("ChaosLanding"));
    static inline const FName CandyPointTag = FName(TEXT("ChaosCandy"));
    static inline const FName PhonePointTag = FName(TEXT("ChaosPhone"));

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** Host's lobby toggle. Off plays a classic round: no event and no Bedtime Overdrive. */
    bool AreEventsEnabled() const { return bEventsEnabled; }
    void SetEventsEnabled(bool bEnabled);

    /** Server: Mom is home. Picks when this round's event happens. */
    void BeginHunt();
    /** Server: the Hunt is over or abandoned. */
    void EndHunt();
    /** Server: starts an event now. Only one runs at a time. */
    bool StartEvent(EHouseChaosEvent Event);
    /** Server: the phone was picked up, so the event is over early. */
    void FinishEvent();

    const FHouseChaosState& GetState() const { return State; }
    bool IsEventActive(EHouseChaosEvent Event) const;
    EHouseChaosEvent GetActiveEvent() const;
    float GetEventElapsed() const;
    float GetEventSecondsLeft() const;
    bool IsOverdrive() const;
    /** Seconds on the Hunt clock when this round's event is due, or 0 for none or already done. */
    float GetScheduledSecondsLeft() const { return EventAtSecondsLeft; }
    /** The power is out, for an event or for good by the house rules. */
    bool IsBlackout() const { return IsLightsOut() || IsEventActive(EHouseChaosEvent::PowerOutage); }
    /** 0 is fully lit and 1 is the blackout, with the flicker in between. Already includes the round being over. */
    float GetDarkness() const;
    /** How dark this machine's lights actually are. */
    float GetAppliedDarkness() const { return AppliedDarkness; }
    /** Midnight Snack Run is played at night: 1, and a little less as the sun comes up. */
    float GetNight() const;
    float GetAppliedNight() const { return AppliedNight; }
    /** The wall switches have changed. */
    void RefreshLamps();
    static const TCHAR* GetTitle(EHouseChaosEvent Event);
    static FLinearColor GetAccent(EHouseChaosEvent Event);

private:
    struct FDimmedLight
    {
        TWeakObjectPtr<ULightComponentBase> Light;
        float Intensity = 0.f;
        /** How much of it is left in a blackout. */
        float Floor = 0.f;
        /** And how much of it at night. */
        float NightFloor = 1.f;
        /** Whose wall switch it hangs on, or INDEX_NONE. */
        int32 Room = INDEX_NONE;
    };

    AHouseGameState* GameState() const;
    double ServerNow() const;
    bool IsHunting() const;
    /** The house rules keep the lights off, from the moment the kids run in until the round is over. */
    bool IsLightsOut() const;
    void UpdateDirector();
    void UpdatePresentation();
    /** Every lamp in the house and the light from outside, from how dark an outage makes it, which rooms are switched off and how late it is. */
    void ApplyLamps(float Darkness, uint32 RoomMask, float Night);
    void SyncLoop(TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, bool bPlay, float Volume, float Pitch);
    void PlayOnce(USoundBase* Sound, float Volume = 1.f) const;
    EHouseChaosEvent DrawEvent();
    void SpawnCandies();
    void Sync();

    UPROPERTY(Replicated)
    FHouseChaosState State;

    UPROPERTY(Replicated)
    bool bEventsEnabled = true;

    UPROPERTY()
    TObjectPtr<USoundBase> StingSound;
    UPROPERTY()
    TObjectPtr<USoundBase> OverdriveSound;
    UPROPERTY()
    TObjectPtr<USoundBase> PowerDownSound;
    UPROPERTY()
    TObjectPtr<USoundBase> PowerUpSound;
    UPROPERTY()
    TObjectPtr<USoundBase> ToyBoxMusic;
    UPROPERTY()
    TObjectPtr<USoundBase> ChaseMusic;
    /** Its "Power" is how brightly every bulb, tube and lampshade of the house glows. */
    UPROPERTY()
    TObjectPtr<UMaterialParameterCollection> Mains;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> ToyBoxAudio;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> ChaseAudio;

    /** Server: what is left of the shuffled events, so a group sees all four before a repeat. */
    TArray<EHouseChaosEvent> Bag;
    TArray<TWeakObjectPtr<AActor>> EventActors;
    FVector CandyPlace = FVector::ZeroVector;
    float EventAtSecondsLeft = 0.f;
    bool bHuntRunning = false;
    bool bCandyOut = false;

    TArray<FDimmedLight> DimmedLights;
    TWeakObjectPtr<UExponentialHeightFogComponent> Haze;
    FLinearColor HazeColor = FLinearColor::Black;
    /** The house's own grade. It hurries bounced light along while the lamps change: too dear for a whole round. */
    TWeakObjectPtr<APostProcessVolume> Grade;
    double LampsChangedAt = 0.0;
    float AppliedDarkness = 0.f;
    float AppliedNight = 0.f;
    /** Of the sun, in kelvin. The moon is much bluer. */
    float SunTemperature = 0.f;
    FLinearColor SkyColor = FLinearColor::White;
    uint32 AppliedRooms = MAX_uint32;
    double HeardEventAt = 0.0;
    double HeardLightsOutAt = 0.0;
    double HeardOverdriveAt = 0.0;
    double HeardPowerUpFor = 0.0;
};
