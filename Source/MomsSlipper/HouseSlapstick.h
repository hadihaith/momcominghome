#pragma once

#include "Components/ActorComponent.h"
#include "HouseChaosEvents.h"
#include "HouseKidColors.h"
#include "HouseSlapstick.generated.h"

class AHouseSpot;
class UBoxComponent;

UENUM()
enum class EHouseSnackKind : uint8
{
    CandyBar, SodaCan
};

namespace HouseSlapstick
{
    /** Level markers (Scripts/place_mischief.py). Snack markers sit on the surface itself. */
    inline const FName SnackPointTag(TEXT("SnackStash"));
    inline const FName DecoyPointTag(TEXT("DecoyPlushie"));

    /** Server: this round's snacks and decoys. */
    void SpawnRound(UWorld& World);
    void ClearRound(UWorld& World);
}

/** A candy bar or soda can from the secret stash: a Sugar Rush now, a Sugar Crash after. */
UCLASS()
class AHouseSnack : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseSnack();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual FVector GetInteractPoint() const override { return GetActorLocation() + FVector(0.f, 0.f, 22.f); }
    virtual const TCHAR* GetKidPrompt() const override { return Kind == EHouseSnackKind::SodaCan ? TEXT("Drink") : TEXT("Eat"); }
    virtual bool ShowsWaypoint() const override { return false; }
    virtual bool UseByKid(AHouseHider& Kid) override;

    UPROPERTY(Replicated)
    EHouseSnackKind Kind = EHouseSnackKind::CandyBar;

protected:
    virtual void BuildLook() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Slapstick")
    TObjectPtr<USceneComponent> Snack;

    UPROPERTY(VisibleAnywhere, Category = "Slapstick")
    TObjectPtr<UPointLightComponent> Glow;
};

/**
 * A pillow dressed as a kid. Lying around it can be grabbed; once placed, in a hiding spot or on the floor, it waits
 * for Mom. A slipper or a spot check bursts it into feathers.
 */
UCLASS()
class AHouseDecoy : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseDecoy();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual bool IsAvailable() const override { return !bPlaced && !bPopped && Super::IsAvailable(); }
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Grab"); }
    virtual bool ShowsWaypoint() const override { return false; }
    virtual bool UseByKid(AHouseHider& Kid) override;

    /** Server: props a decoy up in a spot, or on the floor in front of the kid when there is none. */
    static AHouseDecoy* Place(AHouseHider& Kid, AHouseSpot* Spot);
    /** Server: Mom fell for it. Mom may be null if nobody is to be teased. */
    bool Pop(AHouseSeeker* Mom);
    bool IsPlaced() const { return bPlaced; }
    bool IsPopped() const { return bPopped; }
    /** True while the feathers are in the air on this machine. */
    bool IsBursting() const { return bBurst; }
    /** The dummy itself, also carried under a kid's arm, in that kid's colour. Faces +X, sits on its origin. */
    void BuildDummy(AActor& Wearer, USceneComponent& Parent, int32 InColorIndex) const;

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;

private:
    void Burst();
    void RustleSpot();

    UFUNCTION()
    void OnRep_Popped();

    UPROPERTY(Replicated)
    bool bPlaced = false;

    /** Server: the kid who set it up, who gets the credit when Mom falls for it. */
    TWeakObjectPtr<APlayerState> Prankster;

    UPROPERTY(ReplicatedUsing = OnRep_Popped)
    bool bPopped = false;

    UPROPERTY(Replicated)
    double PoppedAt = 0.0;

    /** It wears the colour of the kid who set it up. */
    UPROPERTY(Replicated)
    uint8 ColorIndex = HouseKidColors::None;

    /** Stops the slipper, and nothing else. Off inside a spot, whose own door takes the hit. */
    UPROPERTY(VisibleAnywhere, Category = "Slapstick")
    TObjectPtr<UBoxComponent> HitBox;

    UPROPERTY(VisibleAnywhere, Category = "Slapstick")
    TObjectPtr<USceneComponent> Dummy;

    UPROPERTY()
    TObjectPtr<USoundBase> PopSound;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Feathers;

    TWeakObjectPtr<AHouseSpot> Spot;
    TArray<FVector> Launches;
    float BurstAge = 0.f;
    bool bBurst = false;
    FTimerHandle RustleTimer;
};

/** What a Sugar Rush and the crash after it look and sound like on this machine. Driven by the kid's tick. */
UCLASS()
class UHouseSugarFx : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseSugarFx();
    void Update(AHouseHider& Kid, float DeltaSeconds);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    int32 CountSparkles() const;
    bool IsGiggling() const { return Giggle != nullptr; }
    bool IsPanting() const { return Pant != nullptr; }

private:
    struct FSparkle
    {
        float Age = 10.f;
        FVector Origin = FVector::ZeroVector;
        FVector Drift = FVector::ZeroVector;
    };

    void SyncLoop(AHouseHider& Kid, TObjectPtr<UAudioComponent>& Loop, USoundBase* Sound, bool bPlay);

    UPROPERTY()
    TObjectPtr<USoundBase> GiggleSound;
    UPROPERTY()
    TObjectPtr<USoundBase> PantSound;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Giggle;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Pant;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Sparkles;

    TArray<FSparkle> SparkleStates;
    float NextSparkle = 0.f;
    int32 NextIndex = 0;
};
