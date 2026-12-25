#pragma once

#include "Engine/NetSerialization.h"
#include "HouseFixture.h"
#include "HouseNannyCam.generated.h"

/** What set a nanny cam off. */
UENUM()
enum class EHouseCamAlert : uint8
{
    Running, Jump, Cupboard, Sneeze, Seen, Tummy,
    /** A kid farted into the lens. Sounds worse than it is. */
    Panic
};

USTRUCT()
struct FHouseCamState
{
    GENERATED_BODY()

    UPROPERTY()
    bool bStickered = false;

    UPROPERTY()
    bool bRecalled = false;

    /** Server times. */
    UPROPERTY()
    double FoggedUntil = 0.0;

    UPROPERTY()
    double ChangedAt = -100.0;
};

/** Where a cam goes: the point it touches, which way that surface faces, and where the lens looks. */
struct FHouseCamMount
{
    FVector Place = FVector::ZeroVector;
    FVector Normal = FVector::UpVector;
    FRotator Facing = FRotator::ZeroRotator;
};

/**
 * A baby monitor cam Mom puts on a shelf or a wall. It hears kids who run, jump, sneeze or open a cupboard, and sees the ones who
 * walk upright through its view. Only seekers are told. Kids sneak past, stick something over the lens or fart into it.
 */
UCLASS()
class AHouseNannyCam final : public AHouseFixture
{
    GENERATED_BODY()

public:
    AHouseNannyCam();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual FVector GetInteractPoint() const override { return GetLens(); }
    virtual bool IsAvailable() const override { return !State.bRecalled && Super::IsAvailable(); }
    /** From behind or beside it only. */
    virtual bool IsUsableBy(const AHouseHider& Kid) const override;
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Sticker it"); }
    virtual float GetHoldSeconds() const override { return HouseNannyCamTuning::StickerSeconds; }
    virtual const TCHAR* GetMomPrompt(const AHouseSeeker& Mom) const override;
    virtual void UseByMom(AHouseSeeker& Mom) override;

    /** Whether a cam holds at the point Mom aims at, from where she stands. The same answer on every machine. */
    static bool FindMount(const AHouseSeeker& Mom, const FVector& Point, const FVector& Aim, float Slack, FHouseCamMount& OutMount);
    /** Server: puts one up. The oldest comes down when there are too many, and its number goes to the new one. */
    static AHouseNannyCam* Place(const AHouseSeeker& Mom, const FHouseCamMount& Mount);
    /** By number. */
    static TArray<AHouseNannyCam*, TInlineAllocator<4>> GetActive(const UWorld* World);
    /** Server: a kid made this noise here. */
    static void Hear(const AActor& Source, const FVector& Where, EHouseCamAlert Kind);
    /** Server: a kid farted here. */
    static void Smell(const AActor& Source, const FVector& Where);

    /** Server: down it comes. */
    void Recall();
    /** Server. */
    void SetStickered(bool bStickered);

    FVector GetLens() const { return GetActorLocation() + Normal * GetStandoff() + GetActorForwardVector() * 8.0; }
    uint8 GetNumber() const { return Number; }
    bool IsStickered() const { return State.bStickered; }
    bool IsFogged() const;
    /** Inside the cam's field of view, with nothing said about walls. */
    bool IsInCone(const FVector& Point) const;
    /** Server and clients: this kid is in view, upright and moving, and nothing is in the way. */
    bool SeesWalking(const AHouseHider& Kid) const;
    /** Server: how often it has gone off. */
    int32 GetAlertCount() const { return AlertCount; }

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;
    virtual void FinishHold(AHouseHider& Kid) override;

private:
    float GetStandoff() const { return Normal.Z > 0.7 ? 14.f : 16.f; }
    void Watch();
    void Raise(EHouseCamAlert Kind, const FVector& Where);
    void ApplyState();
    void Change();

    UFUNCTION()
    void OnRep_State();

    UPROPERTY(ReplicatedUsing = OnRep_State)
    FHouseCamState State;

    UPROPERTY(Replicated)
    uint8 Number = 1;

    UPROPERTY(Replicated)
    double PlacedAt = 0.0;

    /** Of the surface it is on. */
    UPROPERTY(Replicated)
    FVector_NetQuantizeNormal Normal = FVector::UpVector;

    /** Mom's hand as she put it up. */
    UPROPERTY(Replicated)
    FVector_NetQuantize Hand;

    UPROPERTY(VisibleAnywhere, Category = "Cam")
    TObjectPtr<USceneComponent> Body;

    UPROPERTY(VisibleAnywhere, Category = "Cam")
    TObjectPtr<USceneComponent> Stand;

    UPROPERTY(VisibleAnywhere, Category = "Cam")
    TObjectPtr<USceneComponent> Head;

    UPROPERTY(VisibleAnywhere, Category = "Cam")
    TObjectPtr<USceneComponent> Sticker;

    UPROPERTY(VisibleAnywhere, Category = "Cam")
    TObjectPtr<UStaticMeshComponent> Glint;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Light;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Puffs;

    UPROPERTY()
    TObjectPtr<USoundBase> BootSound;

    UPROPERTY()
    TObjectPtr<USoundBase> StickerSound;

    UPROPERTY()
    TObjectPtr<USoundBase> RecallSound;

    /** Server, world time. */
    double QuietUntil = 0.0;
    double NextWatchAt = 0.0;
    int32 AlertCount = 0;
};
