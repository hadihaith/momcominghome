#pragma once

#include "Engine/NetSerialization.h"
#include "HouseMischief.h"
#include "HousePlaypenToy.generated.h"

class AHousePlayerState;

enum class EHousePlaypenToy : uint8 { RubberDuck, BabyRattle, FoamBlock, Count };

UENUM()
enum class EHouseToyState : uint8 { Away, Flying, Landed };

/** One toss, whole: every machine flies the toy from here by the server's clock, off the same walls and floors. */
USTRUCT()
struct FHouseToyCourse
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseToyState State = EHouseToyState::Away;

    /** The thrower's own count, which tells their machine which toy it has already shown. */
    UPROPERTY()
    uint8 TossId = 0;

    UPROPERTY()
    uint8 Bounces = 0;

    /** It has met Mom, and goes on from her. */
    UPROPERTY()
    bool bOffMom = false;

    UPROPERTY()
    int32 ThrowerId = INDEX_NONE;

    UPROPERTY()
    FVector_NetQuantize10 Location = FVector_NetQuantize10(FVector::ZeroVector);

    UPROPERTY()
    FVector_NetQuantize10 Velocity = FVector_NetQuantize10(FVector::ZeroVector);

    /** Server time. */
    UPROPERTY()
    double At = 0.0;
};

/**
 * A duck, a rattle or a foam block that a detained kid tosses out of the playpen. It squeaks, and that is all it does: Mom
 * is neither slowed nor hurt by one. Nothing in the house can touch it. It feels its own way along walls, floors and Mom, so no
 * kid can stand on it and no camera backs away from it. AHouseCage has six of them and uses them over and over.
 */
UCLASS(NotBlueprintable)
class AHousePlaypenToyProjectile final : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHousePlaypenToyProjectile();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** All three come round in every three tosses, in an order that every machine agrees on. */
    static EHousePlaypenToy PickKind(int32 ThrowerId, uint8 TossId);
    /** Where to look for a toss from Kid to land on Target. */
    static FVector FindAim(const AHouseHider& Kid, const FVector& Target);

    /** Server. Way is where the kid looks. ThrownAt is the server's time on their screen, 0 for now. */
    void Toss(AHouseHider& Kid, const FVector& Way, uint8 TossId, double ThrownAt);
    /** On a remote kid's own machine: a toy of its own is in the air at once, until the server's takes over from it. */
    static AHousePlaypenToyProjectile* Predict(AHouseHider& Kid, const FVector& Way, uint8 TossId);
    /** Server. */
    void PutAway();

    const FHouseToyCourse& GetCourse() const { return Course; }
    EHousePlaypenToy GetKind() const { return PickKind(Course.ThrowerId, Course.TossId); }
    /** On this machine. */
    bool IsOut() const { return Course.State != EHouseToyState::Away; }
    bool IsFlying() const { return bFlying; }

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;

private:
    UFUNCTION()
    void OnRep_Course();

    /** Shows Course, the same on the server and everywhere else. */
    void ApplyCourse();
    /** Server: this is the course from now on. */
    void Publish(EHouseToyState State);
    bool IsServers() const { return HasAuthority() && !bPredicted; }
    static FHouseToyCourse MakeCourse(const AHouseHider& Kid, const FVector& Way, uint8 TossId, double ThrownAt);

    /** Catches up with the clock, in steps that are the same length everywhere. */
    void Fly(double Now);
    void StepOn();
    /** A seeker in the way from Start to where it is now. */
    AHouseSeeker* FindSeeker(const FVector& Start, FVector& OutContact, FVector& OutAway) const;
    void MeetSeeker(AHouseSeeker& Seeker, const FVector& Contact, const FVector& Away);
    void Bounce(double IntoSpeed);
    void Land();
    /** Off Mom: stars and a squeak, and nothing more. */
    void PlayHit(const FVector& Where);
    void Squeak(float Volume);
    void Animate(float DeltaSeconds);

    UPROPERTY(ReplicatedUsing = OnRep_Course)
    FHouseToyCourse Course;

    UPROPERTY(VisibleAnywhere, Category = "Toy")
    TObjectPtr<USceneComponent> Body;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Looks;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Stars;

    UPROPERTY()
    TArray<TObjectPtr<USoundBase>> Sounds;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> Attenuation;

    TWeakObjectPtr<AHouseHider> Thrower;
    FTimerHandle PutAwayTimer;
    bool bPredicted = false;

    // The flight on this machine: where it was one step ago, where it is, and up to when that is worked out.
    bool bFlying = false;
    FVector Before = FVector::ZeroVector;
    FVector Here = FVector::ZeroVector;
    FVector Speed = FVector::ZeroVector;
    double SteppedTo = 0.0;
    int32 Bounces = 0;
    uint8 ShownToss = 0;
    int32 ShownThrower = INDEX_NONE;
    /** Against Mom, until the server says whether it hit her. */
    double HeldUntil = 0.0;
    bool bPassSeekers = false;

    /** How far what is seen still is from where the toy is. */
    FVector SeenOffset = FVector::ZeroVector;
    FVector StarsAt = FVector::ZeroVector;
    float StarAge = 10.f;
    float SquashAge = 10.f;
    float Size = 0.f;
    FQuat Tumble = FQuat::Identity;
};
