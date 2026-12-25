#pragma once

#include "HouseChaosEvents.h"
#include "HouseMatchRules.h"
#include "HouseMidnightSnack.generated.h"

class AStaticMeshActor;
class UPointLightComponent;
class USpotLightComponent;

/**
 * The refrigerator, or a kitchen cupboard, with something in it worth getting up for. Its door stands ajar while there is, with light
 * spilling out, and swings wide open with a creak when a kid helps themselves.
 *
 * It stands on the hinge, faces -Y before it is turned, and borrows the door that is already in the level. What shows behind it is the
 * furniture's own inside.
 */
UCLASS()
class AHouseLarder : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseLarder();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** On every piece of a Leaf: nothing else in the room may move it. */
    static inline const FName LeafTag = FName(TEXT("LarderLeaf"));

    /** The larder that this place is inside of. */
    static AHouseLarder* FindAround(const UWorld& World, const FVector& Place);

    /** Server. */
    void SetStocked(bool bHasSnack);
    void Open();
    void Shut();
    bool IsOpen() const;
    /** 0 shut, 1 wide open, on this machine. */
    float GetSwing() const { return Swing; }
    /** Where a kid reaches in. */
    FVector GetFront() const { return GetActorTransform().TransformPosition(Front); }

    /** What hangs on the hinge: the door, and whatever is stuck to it. They swing together. */
    UPROPERTY(EditInstanceOnly, Category = "Larder")
    TArray<TObjectPtr<AStaticMeshActor>> Leaf;

    /** The space behind the door, from the hinge. */
    UPROPERTY(EditInstanceOnly, Category = "Larder")
    FBox Inside = FBox(FVector(0, 0, -50), FVector(100, 60, 50));

    UPROPERTY(EditInstanceOnly, Category = "Larder")
    FVector Front = FVector(50, -30, 0);

    /** Negative for a door with its hinge on the left. */
    UPROPERTY(EditInstanceOnly, Category = "Larder")
    float WideAngle = -105.f;

    UPROPERTY(EditInstanceOnly, Category = "Larder")
    FLinearColor LightColor = FLinearColor(0.78f, 0.90f, 1.f);

    /** Lumens with the door wide open. */
    UPROPERTY(EditInstanceOnly, Category = "Larder")
    float Brightness = 900.f;

protected:
    virtual void BeginPlay() override;

private:
    UFUNCTION()
    void OnRep_OpenUntil();

    UPROPERTY(Replicated)
    bool bStocked = false;

    /** Server time. */
    UPROPERTY(ReplicatedUsing = OnRep_OpenUntil)
    double OpenUntil = 0.0;

    UPROPERTY(VisibleAnywhere, Category = "Larder")
    TObjectPtr<USceneComponent> Hinge;

    UPROPERTY(VisibleAnywhere, Category = "Larder")
    TObjectPtr<USpotLightComponent> Lamp;

    UPROPERTY()
    TObjectPtr<USoundBase> CreakSound;

    UPROPERTY()
    TObjectPtr<USoundBase> ShutSound;

    float Swing = 0.f;
    bool bHeardShut = true;
};

/** Something to eat, on the counter or behind a door. It glows a little, so that it can be found in the dark. */
UCLASS()
class AHouseMidnightSnack : public AHouseEventPickup
{
    GENERATED_BODY()

public:
    AHouseMidnightSnack();

    /** Level markers (Scripts/place_midnight_snack.py). */
    static inline const FName PointTag = FName(TEXT("MidnightSnack"));

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual FVector GetInteractPoint() const override;
    virtual bool IsInReach(const AHouseCharacter& Body, float Slack, double& OutDistanceSq) const override;
    virtual bool IsUsableBy(const AHouseHider& Kid) const override;
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Steal"); }
    virtual bool ShowsWaypoint() const override { return false; }
    virtual bool BeatsSpots() const override { return true; }
    virtual bool UseByKid(AHouseHider& Kid) override;

    /** Server, before it is spawned for good. */
    void SetKind(EHouseSnack NewKind) { Kind = NewKind; }
    EHouseSnack GetKind() const { return Kind; }

    /** What it looks like, on whatever is to hold it. */
    void BuildSnack(AActor& Wearer, USceneComponent& Parent, EHouseSnack Snack) const;
    /** Around the mouth, facing +Y. */
    void BuildSmudges(AActor& Wearer, USceneComponent& Face) const;
    UStaticMeshComponent* BuildCrumb(AActor& Wearer, int32 Index) const;
    /** A striped foot, toes at +X. */
    void BuildSock(AActor& Wearer, USceneComponent& Foot, const FLinearColor& Yarn, const FLinearColor& Stripe) const;

protected:
    virtual void BuildLook() override;

private:
    UPROPERTY(Replicated)
    EHouseSnack Kind = EHouseSnack::Cake;

    UPROPERTY(VisibleAnywhere, Category = "Snack")
    TObjectPtr<USceneComponent> Plate;

    UPROPERTY(VisibleAnywhere, Category = "Snack")
    TObjectPtr<UPointLightComponent> Glow;
};

/** Eat enough, and be back in bed. Mom needs every kid in the playpen, or a sunrise with too few snacks gone. */
UCLASS()
class UHouseMidnightSnackRules : public UHouseMatchRules
{
    GENERATED_BODY()

public:
    /** Where Mom wakes up. */
    static inline const FName MomStartTag = FName(TEXT("MomAsleep"));

    virtual void BeginRound() override;
    virtual void BeginHunt() override;
    virtual void EndRound() override;
    virtual float GetHeadStart(float Usual) const override { return FMath::Min(Usual, HouseBedtimeTuning::HeadStartSeconds); }
    virtual FName GetMomStart() const override { return MomStartTag; }
    virtual void OnKidArrived(AHouseHider& Kid) override;
    virtual FHouseVerdict Judge(EHouseEnding Ending) const override;
    virtual void AddAwards(TConstArrayView<const AHousePlayerState*> Players, bool bMomWon, TArray<FHouseAward>& Awards) const override;

    void OnSnackTaken(const AHouseMidnightSnack& Snack);
    void OnSnackEaten(AHouseHider& Kid);
    /** Enough eaten: from here on, all that counts is who is in bed. */
    static bool IsQuotaMet(const UWorld* World);
    /** Every kid who is not in the playpen lies under a blanket, and there is at least one. */
    bool IsEverybodyTucked() const;

private:
    void Watch();
    /** A creak from the kitchen, and Mom is wide awake. */
    void WakeMom();
    void PutOut();
    int32 CountKids() const;

    FTimerHandle WatchTimer;
    FTimerHandle WakeTimer;
    TArray<double> RestockAt;
    /** Where the latest ones were taken from, so that the next turns up somewhere else. */
    TArray<FVector> Taken;
    int32 NextKind = 0;
    int32 Arrivals = 0;
};
