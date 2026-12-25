#pragma once

#include "GameFramework/Actor.h"
#include "HouseFeel.h"
#include "HouseTypes.h"
#include "HouseSlipper.generated.h"

class AHouseSeeker;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProjectileMovementComponent;
class USoundAttenuation;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

class AHouseHider;
struct FHouseRulesConfig;

/** What the slipper ran into. */
UENUM()
enum class EHouseSlipperHit : uint8
{
    None, EmptySpot, Wall, Prop, Glass
};

/** One throw, whole: every machine flies it from here by the server's clock. */
USTRUCT()
struct FHouseSlipperFlight
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 ThrowId = 0;

    UPROPERTY()
    bool bInFlight = false;

    UPROPERTY()
    FVector_NetQuantize10 Origin = FVector_NetQuantize10(FVector::ZeroVector);

    UPROPERTY()
    FVector_NetQuantize10 Velocity = FVector_NetQuantize10(FVector::ZeroVector);

    UPROPERTY()
    float GravityScale = HouseSlipperTuning::BaseGravityScale;

    UPROPERTY()
    float ChargeAlpha = 0.f;

    /** Server time. */
    UPROPERTY()
    double LaunchedAt = 0.0;
};

/** Where the server's slipper last changed course: off something, or on past a kid who dodged it. */
USTRUCT()
struct FSlipperBounceState
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 ThrowId = 0;

    UPROPERTY()
    uint8 Count = 0;

    UPROPERTY()
    EHouseSlipperHit Hit = EHouseSlipperHit::None;

    UPROPERTY()
    FVector_NetQuantize10 ImpactLocation = FVector_NetQuantize10(FVector::ZeroVector);

    UPROPERTY()
    FVector_NetQuantizeNormal ImpactNormal = FVector_NetQuantizeNormal(FVector::UpVector);

    /** The slipper itself, as it carries on. */
    UPROPERTY()
    FVector_NetQuantize10 Location = FVector_NetQuantize10(FVector::ZeroVector);

    UPROPERTY()
    FVector_NetQuantize10 Velocity = FVector_NetQuantize10(FVector::ZeroVector);

    /** Server time. */
    UPROPERTY()
    double ServerTime = 0.0;
};

UCLASS(Blueprintable)
class AHouseSlipper : public AActor
{
    GENERATED_BODY()

public:
    AHouseSlipper();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<USphereComponent> Contact;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UStaticMeshComponent> Sole;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UStaticMeshComponent> Strap;

    UPROPERTY(VisibleAnywhere, Category = "Slipper")
    TArray<TObjectPtr<UStaticMeshComponent>> TrailBeads;

    UPROPERTY(VisibleAnywhere, Category = "Slipper")
    TArray<TObjectPtr<UStaticMeshComponent>> BurstSparks;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<UProjectileMovementComponent> Projectile;

    /** On this machine: a remote Mom's own slipper is in the air before the server has heard of it. */
    UPROPERTY(BlueprintReadOnly, Category = "Slipper")
    bool bInFlight = false;

    /** On this machine. */
    UPROPERTY(BlueprintReadOnly, Category = "Slipper")
    uint8 BounceCount = 0;

    UPROPERTY(ReplicatedUsing = OnRep_HandHidden, BlueprintReadOnly, Category = "Slipper")
    bool bHandHidden = false;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float ThrowSpeed = HouseSlipperTuning::BaseThrowSpeed;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float FlightGravityScale = HouseSlipperTuning::BaseGravityScale;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    float FlightLimit = 5.f;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TObjectPtr<UMaterialInterface> TrailMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TObjectPtr<UMaterialInterface> SparkMaterial;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> ThrowSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> FlightWhooshSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> CatchBonkSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> CatchCrackSound;

    /** Rubber on a wall, and higher with every bounce. */
    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> ThwackSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> EmptySpotSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> PropHitSound;

    /** Off a window pane. */
    UPROPERTY()
    TObjectPtr<USoundBase> GlassTinkSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> ReadyClickSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> SlipperAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> FlightAudioComp;

    void PlayFlightWhoosh(float Volume, float Pitch, USoundAttenuation* Attenuation);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> SparkMaterials;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> FireMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> FirePaint;

    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> FireLight;

    bool bIsFiery = false;

    void ReturnToHand(bool bStartCooldownHide = false);
    void SetHandHidden(bool bNewHidden);
    /** Server. ThrownAt is the server's time on the thrower's screen, 0 for now; the flight catches up from there. */
    void Throw(const FVector& Direction, float ChargeAlpha = 0.f, const FVector* SpawnOverride = nullptr, double ThrownAt = 0.0, uint8 ThrowId = 0);
    /** On a remote Mom's own machine: lets go at once, ahead of the server. Returns the throw's id. */
    uint8 PredictThrow(const FVector& Direction, float ChargeAlpha, const FVector& Spawn);
    /** The server would not have that throw. */
    void RefuseThrow(uint8 ThrowId);
    const FHouseSlipperFlight& GetFlight() const { return Flight; }
    const FSlipperBounceState& GetBounce() const { return Bounce; }
    void PlayLocalReadyFeedback();

    /** How it bounces: on every machine, whenever the house rules change. */
    void ApplyHouseRules(const FHouseRulesConfig& Rules);

    /** Cosmetic, per machine: Bedtime Overdrive's golden, flickering slipper. */
    void SetFiery(bool bFiery);
    bool IsFiery() const { return bIsFiery; }

    /** Launch speed for a throw, scaled from the editable ThrowSpeed. */
    float GetLaunchSpeed(float ChargeAlpha) const;

    /** Projectile gravity for a throw, scaled from the editable FlightGravityScale. */
    float GetLaunchGravityScale(float ChargeAlpha) const;

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnBounced(const FHitResult& ImpactResult, const FVector& ImpactVelocity);

    UFUNCTION()
    void OnStopped(const FHitResult& Hit);

    UFUNCTION()
    void OnRep_Flight();

    UFUNCTION()
    void OnRep_HandHidden();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastCatch(AHouseHider* Kid, FVector_NetQuantize Location, FVector_NetQuantizeNormal Normal);

    /** In flight: a kid who is a mug right now can only be hit on the mug. */
    void PassThroughDisguisedKids();
    void HandleImpact(const FHitResult& Hit, const FVector& ImpactVelocity, bool bFromStop);
    /** Ahead of the server's word: off whatever it is, or still in the air against a kid until the server says who won. */
    void PredictImpact(const FHitResult& Hit, const FVector& ImpactVelocity, bool bFromStop);
    /** In flight or in the hand, on this machine. */
    void ApplyFlight();
    void LeaveHand(const FHouseSlipperFlight& From);
    void AttachToHand();
    /** Puts the slipper on the server's course as of now, and eases what is seen of it over there. */
    void FollowCourse(const FVector& Location, const FVector& Velocity, double Since);
    void Fly(const FVector& Velocity);
    void Advance(double Seconds);
    /** Server: this is the course from now on. */
    void PublishCourse(EHouseSlipperHit Hit, const FVector& ImpactLocation, const FVector& ImpactNormal);
    /** Bounces counts this one. */
    void PlayImpact(EHouseSlipperHit Hit, const FVector& Location, const FVector& Normal, int32 Bounces);
    /** Sole and strap as they sit in the hand. */
    void RestParts();
    /** Slapped flat against whoever it hit for as long as the hit-stop lasts, though the server has it back in the hand already. */
    void HoldStruckPose();
    void PlayThrow();
    void HitKid(AHouseHider& Kid, const FVector& ImpactVelocity, const FVector& ImpactLocation, const FVector& ImpactNormal);
    /** The server's time as far as this slipper has flown. */
    double GetFlightClock() const;
    void UpdateHeldHit();
    void PlacePart(UStaticMeshComponent& Part, const FVector& Offset, const FQuat& Rotation) const;
    USoundAttenuation* GetAttenuation();
    void FinishMiss();
    void OnFlightExpired();
    void ApplyHandVisibility();
    void TriggerBurst(const FVector& Origin, const FVector& Normal, bool bGold);
    void UpdateTickState();
    void ResetTrail();

    UPROPERTY(ReplicatedUsing = OnRep_Flight)
    FHouseSlipperFlight Flight;

    UPROPERTY(ReplicatedUsing = OnRep_Flight)
    FSlipperBounceState Bounce;

    /** A slipper that has reached a kid, and stops there until it is clear whether they had dodged it. */
    struct FHeldHit
    {
        TWeakObjectPtr<AHouseHider> Kid;
        FVector Velocity = FVector::ZeroVector;
        FVector ImpactLocation = FVector::ZeroVector;
        FVector ImpactNormal = FVector::UpVector;
        /** Server time. */
        double At = 0.0;
        double Until = 0.0;
    };
    TOptional<FHeldHit> HeldHit;

    /** The throw this machine shows, and the last change of course it knows of. */
    FHouseSlipperFlight Shown;
    uint8 HeardThrow = 0;
    double CourseAt = 0.0;
    /** How much of its flight Advance has yet to make up. */
    double BehindSeconds = 0.0;
    bool bPredictedThrow = false;
    /** How far what is seen still is from where the slipper is. */
    FVector VisualOffset = FVector::ZeroVector;

    FTimerHandle ReturnTimer;
    float FlightTime = 0.f;
    float SpinAngle = 0.f;
    float TrailSampleTimer = 0.f;
    float EquipPopRemaining = 0.f;
    float BurstRemaining = 0.f;
    float BurstDuration = 0.34f;
    bool bCaughtTargetThisThrow = false;
    /** This throw came off a wall or a piece of furniture, for "Geometry Mom". */
    bool bBankedThisThrow = false;
    /** Where this throw left the hand, for "Sniper Chancla". */
    FVector ThrowOrigin = FVector::ZeroVector;
    bool bWasHandHiddenLocal = false;
    FVector BurstOrigin = FVector::ZeroVector;
    FVector BurstNormal = FVector::UpVector;
    FHouseHitStop HitStop;
    FVector StruckAt = FVector::ZeroVector;
    FQuat StruckPose = FQuat::Identity;
    TArray<FVector> TrailHistory;
};
