#pragma once

#include "HouseMischief.h"
#include "Subsystems/WorldSubsystem.h"
#include "HouseFootprints.generated.h"

class AHouseHider;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** What is on the floor, and then under somebody's feet. */
UENUM()
enum class EHouseSpillKind : uint8
{
    Flour, Water, Mud, Paint
};

/** What is on a kid's soles. Replicated, so everybody sees the same prints. */
USTRUCT()
struct FHouseSoles
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseSpillKind Kind = EHouseSpillKind::Water;

    /** Server time. */
    UPROPERTY()
    double CoatedUntil = 0.0;
};

/** Something spilled on the floor. Kids who step in it leave tracks. */
UCLASS()
class AHouseSpill final : public AActor
{
    GENERATED_BODY()

public:
    AHouseSpill();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    bool Contains(const FVector& Foot) const;

    UPROPERTY(EditAnywhere, Category = "Spill")
    EHouseSpillKind Kind = EHouseSpillKind::Water;

    /** Half its length and width, in cm. */
    UPROPERTY(EditAnywhere, Category = "Spill")
    FVector2D Reach = FVector2D(95.0, 75.0);

private:
    UPROPERTY(VisibleAnywhere, Category = "Spill")
    TObjectPtr<UDecalComponent> Stain;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> StainMaterials[4];
};

/** One print. */
struct FHouseFootprint
{
    FVector Place = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;
    /** In this machine's world time. */
    double At = -100.0;
    float Strength = 0.f;
    EHouseSpillKind Kind = EHouseSpillKind::Water;
    bool bLeft = false;
};

/**
 * Everybody's tracks on this machine: a ring of prints that never grows. The decals are made once and the oldest is used again, so
 * walking about allocates nothing.
 */
UCLASS()
class UHouseFootprints final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UHouseFootprints();
    static UHouseFootprints* Get(const UWorld* World) { return World ? World->GetSubsystem<UHouseFootprints>() : nullptr; }

    virtual void Deinitialize() override;

    void Stamp(const FVector& Floor, const FVector& Forward, bool bLeft, float Strength, EHouseSpillKind Kind);
    /** The newest print that is still visible and that somebody can see. */
    const FHouseFootprint* FindFreshest(double NewerThan, TFunctionRef<bool(const FVector& Place)> CanSee) const;
    TConstArrayView<FHouseFootprint> GetPrints() const { return Prints; }
    int32 CountVisible() const;
    int32 CountDecals() const { return Decals.Num(); }
    int32 GetStampedCount() const { return Stamped; }
    static const FLinearColor& GetTint(EHouseSpillKind Kind);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

private:
    void MakeDecals();
    void HideFaded();

    FHouseFootprint Prints[HouseFootprintTuning::MaxDecals];
    int32 Next = 0;
    int32 Stamped = 0;

    UPROPERTY(Transient)
    TObjectPtr<AActor> Owner;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UDecalComponent>> Decals;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Inks;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> PrintMaterial;

    FTimerHandle FadeTimer;
};
