#pragma once

#include "Components/ActorComponent.h"
#include "HouseMischief.h"
#include "HouseTypes.h"
#include "HouseChaosEvents.generated.h"

class AHouseGameState;
class AHouseHider;
class AHouseSeeker;
class ULightComponentBase;

namespace HouseRooms
{
    struct FRoom
    {
        const TCHAR* Name;
        FVector Center;
    };
    /** The room a place is in, by floor plan; the nearest one for closets and wall vents just outside a room. */
    FRoom Find(const FVector& Location);
}

/** Something an event puts out for a kid to use with E. */
UCLASS(Abstract)
class AHouseEventPickup : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    virtual FVector GetInteractPoint() const { return GetActorLocation() + FVector(0.f, 0.f, 45.f); }
    virtual bool IsAvailable() const { return !IsActorBeingDestroyed(); }
    virtual const TCHAR* GetKidPrompt() const { return TEXT(""); }
    /** Marked on everyone's screen. */
    virtual bool ShowsWaypoint() const { return true; }
    /** Server. */
    virtual bool UseByKid(AHouseHider& Kid) { return false; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

/** One Sugar Rush candy. */
UCLASS()
class AHouseSugarCandy : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseSugarCandy();
    virtual void Tick(float DeltaSeconds) override;
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("EAT CANDY"); }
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
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("PRANK HANG UP"); }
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

/** What the banner on screen should say right now. */
struct FHouseChaosBanner
{
    FString Title;
    FString Subtitle;
    FLinearColor Accent = FLinearColor::White;
    float Age = 0.f;
    float Length = 1.f;
};

/**
 * The House Chaos director. It lives on the game state: the server schedules one random event per round and the
 * final-45-seconds Bedtime Overdrive, and replicates a single small state. Everything players see and hear (lights,
 * flashlight, glow, music, banners) is worked out from that state and the server clock on each machine, so it always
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
    /** 0 is fully lit and 1 is the blackout, with the flicker in between. Already includes the round being over. */
    float GetDarkness() const;
    /** How dark this machine's lights actually are. */
    float GetAppliedDarkness() const { return AppliedDarkness; }
    bool GetBanner(FHouseChaosBanner& OutBanner, bool bMom) const;
    static const TCHAR* GetTitle(EHouseChaosEvent Event);
    static FLinearColor GetAccent(EHouseChaosEvent Event);

private:
    struct FDimmedLight
    {
        TWeakObjectPtr<ULightComponentBase> Light;
        float Intensity = 0.f;
        /** How much of it is left in a blackout. */
        float Floor = 0.f;
    };

    AHouseGameState* GameState() const;
    double ServerNow() const;
    bool IsHunting() const;
    void UpdateDirector();
    void UpdatePresentation();
    void ApplyDarkness(float Darkness);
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
    float AppliedDarkness = 0.f;
    double HeardEventAt = 0.0;
    double HeardOverdriveAt = 0.0;
    double HeardPowerUpFor = 0.0;
};
