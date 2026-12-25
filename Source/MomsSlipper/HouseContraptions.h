#pragma once

#include "HouseChaosEvents.h"
#include "HouseContraptions.generated.h"

class UBoxComponent;

/**
 * The backyard trampoline. Anyone who touches the mat flies: towards the landing they are steering for, or straight up.
 * Placed by Scripts/build_yard_and_basement.py.
 */
UCLASS()
class AHouseTrampoline : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseTrampoline();

    virtual void Tick(float DeltaSeconds) override;

    /** Floors a bounce carries people to, relative to the trampoline: the balcony and the treehouse. */
    UPROPERTY(EditAnywhere, Category = "Trampoline", meta = (MakeEditWidget))
    TArray<FVector> Landings;

    /** The landing a character is steering for, or INDEX_NONE for a bounce on the spot. */
    int32 FindLanding(const AHouseCharacter& Who) const;
    /** The velocity that takes a character's feet to a landing, or a plain hop for INDEX_NONE. */
    FVector GetBounceVelocity(const AHouseCharacter& Who, int32 Landing) const;
    /** Sends a character off the mat on the server or on their own machine. */
    void Throw(AHouseCharacter& Who, int32 Landing);
    /** Bounces this machine has shown. */
    int32 GetBouncesShown() const { return BouncesShown; }

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;

private:
    UFUNCTION()
    void OnMatTouched(UPrimitiveComponent* Mat, AActor* Other, UPrimitiveComponent* OtherBody, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastBounced(AHouseCharacter* Who);

    void ShowBounce(float Weight);

    /** The solid part. The mat itself is only for looks, so it can sag. */
    UPROPERTY(VisibleAnywhere, Category = "Trampoline")
    TObjectPtr<UStaticMeshComponent> Frame;

    UPROPERTY(VisibleAnywhere, Category = "Trampoline")
    TObjectPtr<UBoxComponent> Trigger;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Mat;

    UPROPERTY()
    TObjectPtr<USoundBase> BoingSound;

    TMap<TWeakObjectPtr<AHouseCharacter>, double> LastBounces;
    double BouncedAt = -100.0;
    float BounceWeight = 1.f;
    int32 BouncesShown = 0;
};

/** The laundry chute from the upstairs bathroom to the basement. Kids slide down it; Mom can only rattle the flap. */
UCLASS()
class AHouseLaundryChute : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseLaundryChute();

    virtual void Tick(float DeltaSeconds) override;
    virtual FVector GetInteractPoint() const override { return GetActorTransform().TransformPosition(FVector(45.0, 0.0, 0.0)); }
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Slide"); }
    virtual bool ShowsWaypoint() const override { return false; }
    virtual bool UseByKid(AHouseHider& Kid) override;

    /** The middle of a kid on the way down, relative to the flap. The last point is where they land. */
    UPROPERTY(EditAnywhere, Category = "Chute", meta = (MakeEditWidget))
    TArray<FVector> Slide;

    /** Where a ride is, 0 to 1, in world space. Starts gently and speeds up. */
    FVector GetRidePoint(float Alpha) const;
    /** This machine only: the flap swings and, for a ride, the slide is heard from top to bottom. */
    void ShowUse(bool bRide);

    /** Server: Mom tries her luck. */
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastRattle();

protected:
    virtual void BuildLook() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Chute")
    TObjectPtr<USceneComponent> Flap;

    UPROPERTY()
    TObjectPtr<USoundBase> SlideSound;

    UPROPERTY()
    TObjectPtr<USoundBase> RattleSound;

    double SwungAt = -100.0;
    float SwingDegrees = 0.f;
};

/** The fuse box in the basement: a green light on a quiet day, sparks and an angry red one in a power outage. */
UCLASS()
class AHouseBreakerBox : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseBreakerBox();

    virtual void Tick(float DeltaSeconds) override;
    bool IsShowingOutage() const { return bShowingOutage; }

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Breaker Box")
    TObjectPtr<USceneComponent> Door;

    UPROPERTY(VisibleAnywhere, Category = "Breaker Box")
    TObjectPtr<UPointLightComponent> Glow;

    UPROPERTY(VisibleAnywhere, Category = "Breaker Box")
    TObjectPtr<UAudioComponent> Hum;

    UPROPERTY()
    TObjectPtr<USoundBase> BuzzSound;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LampPaint;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Sparks;

    bool bShowingOutage = false;
    float DoorSwing = 0.f;
};
