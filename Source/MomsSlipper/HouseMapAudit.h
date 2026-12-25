#pragma once

#if WITH_EDITOR

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"

class AActor;
class UStaticMesh;
class UWorld;

/**
 * Measures how the level's props stand, from the triangles that are drawn and not from collision, so rugs and leaves count.
 * Scripts/settle_house.py fixes what it finds and MomsSlipper.Map.FloorGroundingAndLabelAudit checks the result.
 */
class FHouseSurfaces
{
public:
    explicit FHouseSurfaces(const UWorld& World);

    struct FStand
    {
        /** The lowest point of what is drawn. */
        double Bottom = 0.0;
        /** Air between the actor and the surface under its nearest foot. Below zero it is sunk in by that much. */
        double Gap = 0.0;
        /** What it stands on, or null when there is nothing below within reach. */
        const AActor* On = nullptr;
    };
    /** Empty when nothing of the actor is drawn. Group is moved as one, and its members never hold each other up. */
    TOptional<FStand> Measure(TConstArrayView<const AActor*> Group) const;
    /** One for each piece of an actor that draws many: books on a shelf, blocks on the floor. They may stand on each other. */
    TArray<FStand> MeasureEach(const AActor& Holder) const;
    /** True when anything drawn that is not in the group comes within Reach of it: a shelf on a wall, a book in a row. */
    bool IsTouching(TConstArrayView<const AActor*> Group, double Reach) const;

private:
    struct FShape { TArray<FVector> Corners; FBox Box = FBox(ForceInit); };
    struct FPiece { const AActor* Actor; const FShape* Shape; FTransform Place; FBox Box; };
    const FShape* Read(const UStaticMesh& Mesh);
    TOptional<FStand> Weigh(TFunctionRef<bool(const FPiece&)> IsOwn) const;

    TArray<FPiece> Pieces;
    TMap<const UStaticMesh*, TUniquePtr<FShape>> Shapes;
};

/** A stretch of the house a body could fall through. */
struct FHouseFloorHole
{
    FBox2D Area = FBox2D(ForceInit);
    double Storey = 0.0;
    /** How far down the next solid thing is; negative when there is none at all. */
    double Drop = 0.0;
    int32 Cells = 0;
};

/** Looks at the house the way a camera does: the invisible barriers are not there, and only what is drawn and solid is in the way. */
class FHouseShell
{
public:
    /** Actors with the tag Without count as gone too. */
    explicit FHouseShell(const UWorld& World, FName Without = NAME_None);

    /** The first thing drawn between the two points, if any. */
    TOptional<FHitResult> Look(const FVector& From, const FVector& To) const;
    /** How many drawn, solid parts of the house this point is inside of. */
    int32 CountAround(const FVector& At) const;

private:
    const UWorld& World;
    FCollisionQueryParams Query;
};

namespace HouseMapAudit
{
    /** Where bodies can get to. */
    inline const FBox2D House(FVector2D(-2400, -1500), FVector2D(5440, 4560));
    /** Drops a line through every storey on a grid, and reports narrow gaps with floor on both sides, and any way to the void. */
    TArray<FHouseFloorHole> FindHoles(const UWorld& World, double Spacing, int32& OutDrops);
}

#endif
