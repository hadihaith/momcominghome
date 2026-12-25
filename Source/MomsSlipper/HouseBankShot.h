#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "HouseBankShot.generated.h"

class AHouseSlipper;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

namespace HouseBankShotTuning
{
    inline constexpr int32 MaxPoints = 34;
    /** Three legs at the most, however often the house rules let the slipper bounce. */
    inline constexpr int32 MaxBounces = 2;
    inline constexpr double StepSeconds = 0.04;
}

/** Where a slipper would go if it left the hand now. Worked out in place: it never allocates. */
struct FHouseBankShot
{
    struct FTurn
    {
        FVector Location = FVector::ZeroVector;
        FVector Normal = FVector::UpVector;
        /** Off a wall or the side of something rather than the floor, which is what a bank shot is. */
        bool bBank = false;
    };

    /** What the slipper would run into between two places. */
    using FSweep = TFunctionRef<bool(FHitResult& OutHit, const FVector& From, const FVector& To)>;

    struct FThrow
    {
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        double Gravity = 0.0;
        float Bounciness = 0.56f;
        float Friction = 0.24f;
        /** Slower than this off a surface, it stays there. */
        double StopSpeed = 300.0;
        /** The one after this is where it ends, or where the preview does. */
        int32 Bounces = HouseBankShotTuning::MaxBounces;
        /** In a toy hunt every toy ends the throw, so one with a kid inside gives nothing away. */
        bool bPropsEnd = false;
    };

    /** The velocity after a bounce, by the same sum as the projectile's own. */
    static FVector Reflect(const FVector& Velocity, const FVector& Normal, float Bounciness, float Friction);
    void Trace(const FThrow& Throw, FSweep Sweep);

    TStaticArray<FVector, HouseBankShotTuning::MaxPoints> Points;
    /** How many bounces come before each point. */
    TStaticArray<uint8, HouseBankShotTuning::MaxPoints> Legs;
    int32 PointCount = 0;
    TStaticArray<FTurn, HouseBankShotTuning::MaxBounces> Turns;
    int32 TurnCount = 0;
    /** What it comes to rest against, or the last thing shown, if it gets that far. */
    FTurn End;
    bool bEnds = false;

private:
    void Add(const FVector& Point);
};

/**
 * The dashes and rings Mom sees while she aims. Only her own machine ever makes them, and only once she has aimed.
 */
UCLASS()
class UHouseBankShotPreview : public USceneComponent
{
    GENERATED_BODY()

public:
    UHouseBankShotPreview();
    void Show(const AHouseSlipper& Slipper, const FVector& Origin, const FVector& Velocity, float GravityScale, float ChargeAlpha);
    void Hide();
    bool IsShown() const { return bShown; }
    const FHouseBankShot& GetShot() const { return Shot; }

private:
    void Build();
    UInstancedStaticMeshComponent* MakeRing(UMaterialInstanceDynamic* Paint);
    static void PlaceRing(UInstancedStaticMeshComponent& Ring, const FHouseBankShot::FTurn* Turn, float Size);

    UPROPERTY()
    TObjectPtr<UStaticMesh> DashMesh;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PaintMaterial;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Dashes;
    /** One for every bounce, and the last for where it ends. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> Rings;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LivePaint;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> SpentPaint;

    FHouseBankShot Shot;
    bool bShown = false;
};
