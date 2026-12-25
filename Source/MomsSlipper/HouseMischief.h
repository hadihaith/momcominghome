#pragma once

#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "HouseTypes.h"
#include "HouseMischief.generated.h"

class AHouseCharacter;
class AHouseHider;
class AHouseSeeker;
class ATargetPoint;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EHouseApplianceKind : uint8
{
    Television, Blender, Radio, Faucet, Vacuum, Washer
};

UENUM(BlueprintType)
enum class EHouseToyKind : uint8
{
    RubberDucky, WhoopeeCushion
};

namespace HouseMischief
{
    /** Level markers (Scripts/place_mischief.py): one bucket marker per room, toy markers in doorways and hallways. */
    inline const FName BucketPointTag(TEXT("MischiefBucket"));
    inline const FName ToyPointTag(TEXT("MischiefToy"));

    /** Server: clears the last round's mischief, then puts out fresh Lego buckets and squeaky toys. */
    void SpawnRound(UWorld& World);
    /** Server: removes every bucket, patch and toy, and switches the appliances off. */
    void ClearRound(UWorld& World);
    /** Spatialized, muffled through walls and floors, and audible out to Inner + Falloff. */
    USoundAttenuation* MakeAttenuation(UObject& Outer, float Inner, float Falloff);
    double ServerNow(const UWorld* World);
    /**
     * True if a one-shot event stamped with server time At has only just happened. False for a player who joins later,
     * also before the game state, and with it the server clock, has reached them.
     */
    bool IsFresh(const UWorld* World, double At);
    /** Shuffled markers with a given tag, arranged so the first picks always include both floors. */
    TArray<ATargetPoint*> PickPoints(UWorld& World, FName Tag, int32 Min, int32 Max);
}

/** Shared look: everything here is built from toy-like basic shapes painted with M_Mischief. */
UCLASS(Abstract)
class AHouseMischiefActor : public AActor
{
    GENERATED_BODY()

public:
    AHouseMischiefActor();
    /** A tiny glowing cube in world space for another actor's trail, hidden until it is needed. */
    UStaticMeshComponent* MakeSparkle(AActor& Wearer, const FLinearColor& Color) const;

protected:
    virtual void BeginPlay() override;
    /** Local visuals; never called on a dedicated server. */
    virtual void BuildLook() {}

    /** Adds a painted shape. Shapes with the same parent, mesh and paint share one component, and so one draw call. */
    void AddPart(AActor& Wearer, USceneComponent& Parent, UStaticMesh* Mesh, const FVector& Location,
        const FVector& Size, const FLinearColor& Color, float Glow = 0.f, const FRotator& Rotation = FRotator::ZeroRotator) const;
    void AddPart(AActor& Wearer, USceneComponent& Parent, UStaticMesh* Mesh, const FTransform& Place, const FLinearColor& Color, float Glow) const;
    /** A painted shape with a component of its own, for pieces that move, hide or change colour separately. */
    UStaticMeshComponent* AddLoosePart(AActor& Wearer, USceneComponent& Parent, UStaticMesh* Mesh, const FVector& Location,
        const FVector& Size, const FLinearColor& Color, float Glow = 0.f, const FRotator& Rotation = FRotator::ZeroRotator) const;

    UPROPERTY(VisibleAnywhere, Category = "Mischief")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMesh;

    /** Takes a Color and a Glow. */
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Paint;

private:
    void SetUpPart(UStaticMeshComponent& Part, USceneComponent& Parent, UStaticMesh* Mesh, const FLinearColor& Color, float Glow) const;
};

/** A tub of Lego a kid can grab with E and empty with G. */
UCLASS()
class AHouseLegoBucket : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseLegoBucket();

    virtual void Tick(float DeltaSeconds) override;
    FVector GetInteractPoint() const { return GetActorLocation() + FVector(0.f, 0.f, 24.f); }
    /** Server: hands the Lego to the kid and removes the bucket. */
    bool Claim(AHouseHider& Kid);
    /** The same tub, worn on the back of the kid who carries it. */
    void BuildTub(AActor& Wearer, USceneComponent& Parent) const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void BuildLook() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Mischief")
    TObjectPtr<USceneComponent> Tub;
};

/** Spilled Lego. Harmless to kids; Mom hops, and the bricks scatter away. */
UCLASS()
class AHouseLegoPatch : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseLegoPatch();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** Server: spills a patch on the floor under a kid. Returns null if there is no floor within reach. */
    static AHouseLegoPatch* Spill(AHouseHider& Kid);
    /** Server: spills a patch on the floor under a point. Glowing ones light up the floor around them. */
    static AHouseLegoPatch* SpillAt(UWorld& World, const FVector& Above, const FRotator& Facing, float Seconds, bool bGlows);
    bool IsGlowing() const { return bGlowing; }
    bool HasScattered() const { return bScattered; }
    bool IsUnderfoot(const AHouseCharacter& Character) const;
    int32 GetBrickCount() const { return Bricks.Num(); }

protected:
    virtual void BuildLook() override;

private:
    struct FBrick
    {
        FVector Location = FVector::ZeroVector;
        FQuat Rotation = FQuat::Identity;
        FVector Size = FVector::OneVector;
        FIntPoint Studs = FIntPoint(2, 2);
        int32 Color = 0;
        FVector Launch = FVector::ZeroVector;
        FVector Spin = FVector::UpVector;
    };

    void UpdateBricks(double Age);
    void Scatter(const FVector& Direction, const AHouseSeeker& Mom);

    /** Server: the kid who spilled it, who gets the credit when Mom steps on it. None for the chaos event's. */
    TWeakObjectPtr<APlayerState> Prankster;

    UFUNCTION()
    void OnRep_Scattered();

    UPROPERTY(Replicated)
    int32 Seed = 0;

    UPROPERTY(Replicated)
    float Lifetime = HouseMischiefTuning::LegoSeconds;

    UPROPERTY(Replicated)
    bool bGlowing = false;

    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> Glow;

    UPROPERTY(Replicated)
    double SpilledAt = 0.0;

    UPROPERTY(Replicated)
    FVector_NetQuantizeNormal ScatterDirection = FVector_NetQuantizeNormal(FVector::ForwardVector);

    UPROPERTY(ReplicatedUsing = OnRep_Scattered)
    bool bScattered = false;

    UPROPERTY()
    TObjectPtr<USoundBase> SpillSound;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> BrickMeshes;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> StudMeshes;

    TArray<FBrick> Bricks;
    double ScatteredAt = 0.0;
    bool bSettled = false;
};

/** A household appliance kids can switch on to bait Mom, placed in the level by Scripts/place_mischief.py. */
UCLASS()
class AHouseAppliance : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseAppliance();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mischief")
    EHouseApplianceKind Kind = EHouseApplianceKind::Television;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mischief")
    FString ApplianceName;

    /** Where a player reaches for it, relative to the actor. Keep it clear of furniture. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mischief", meta = (MakeEditWidget))
    FVector InteractOffset = FVector::ZeroVector;

    FVector GetInteractPoint() const { return GetActorTransform().TransformPosition(InteractOffset); }
    bool IsRunning() const { return bRunning; }
    const UAudioComponent& GetNoise() const { return *Noise; }
    bool CanTurnOn() const;
    float GetCooldownRemaining() const;
    /** True while this machine shows it running: the light and the moving parts. */
    bool IsShowingRunning() const;

    /** Server. Only a kid can switch it on, and only off cooldown. */
    bool TurnOn(const AHouseHider& Kid);
    /** Server. Mom silences it, with a mutter. */
    bool TurnOff(AHouseSeeker& Mom);
    /** Server: off and ready again. */
    void ResetForNewRound();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void BuildLook() override;

private:
    void SetRunning(bool bOn);
    void PowerDown();

    UFUNCTION()
    void OnRep_Running();

    UPROPERTY(ReplicatedUsing = OnRep_Running)
    bool bRunning = false;

    UPROPERTY(Replicated)
    double ReadyAt = 0.0;

    /** Carries every part that shakes while it runs. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mischief", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> Body;

    UPROPERTY(VisibleAnywhere, Category = "Mischief")
    TObjectPtr<UPointLightComponent> Glow;

    UPROPERTY(VisibleAnywhere, Category = "Mischief")
    TObjectPtr<UAudioComponent> Noise;

    /** Indexed by EHouseApplianceKind. */
    UPROPERTY()
    TArray<TObjectPtr<USoundBase>> Loops;

    /** Parts that only show while it runs: the TV picture, the water, sound rings. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> LiveParts;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> LivePaint;

    FVector BodyHome = FVector::ZeroVector;
    FRotator BodyHomeRotation = FRotator::ZeroRotator;
    TArray<FVector> LiveHomes;
    TArray<FVector> LiveSizes;
    float Wobble = 0.f;
    FTimerHandle PowerTimer;
};

/** A rubber ducky or whoopee cushion on the floor. Whoever treads on it, Mom or kid, tells half the house. */
UCLASS()
class AHouseSqueakyToy : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseSqueakyToy();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Mischief")
    EHouseToyKind Kind = EHouseToyKind::RubberDucky;

    /** The rubber ducky itself, also a prop on the lobby stage. Faces +X, sits on its origin. */
    void BuildDucky(AActor& Wearer, USceneComponent& Parent) const;
    uint8 GetSqueakCount() const { return SqueakCount; }
    /** How far the toy is squashed on this machine, 0 to 1. */
    float GetSquash() const { return Squash; }

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;

private:
    static constexpr float IdleTickSeconds = 0.05f;
    bool IsUnderfoot(const AHouseCharacter& Character) const;
    void Squeak();

    UFUNCTION()
    void OnRep_Squeak();

    UPROPERTY(ReplicatedUsing = OnRep_Squeak)
    uint8 SqueakCount = 0;

    /** Keeps players who join later from hearing an old squeak. */
    UPROPERTY(Replicated)
    double SqueakedAt = -100.0;

    UPROPERTY()
    TObjectPtr<USoundBase> DuckSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CushionSound;

    UPROPERTY(VisibleAnywhere, Category = "Mischief")
    TObjectPtr<USceneComponent> Toy;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> Attenuation;

    /** Whoever is standing on it, so one step squeaks once. */
    TSet<TWeakObjectPtr<const AHouseCharacter>> Standing;
    float Squash = 0.f;
    float SquashAge = 10.f;
};
