#include "HouseMapAudit.h"

#if WITH_EDITOR

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HouseCharacter.h"
#include "HouseTypes.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

namespace
{
    /** Anything this close to an actor's lowest point is one of its feet. */
    constexpr double FootHeight = 1.5;
    /** How deep a foot may be sunk in before the surface above it stops counting as the one it stands on. */
    constexpr double DeepestSink = 12.0;
    constexpr double SearchDepth = 400.0;

    /** Height of a triangle over a point, if the point is inside it from above. */
    bool HeightAt(const FVector& A, const FVector& B, const FVector& C, const FVector2D& At, double& OutHeight)
    {
        const double Area = (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
        if (FMath::Abs(Area) < 1e-6)
        {
            return false;
        }
        const double U = ((At.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (At.Y - A.Y)) / Area;
        const double V = ((B.X - A.X) * (At.Y - A.Y) - (At.X - A.X) * (B.Y - A.Y)) / Area;
        if (U < -1e-6 || V < -1e-6 || U + V > 1.0 + 1e-6)
        {
            return false;
        }
        OutHeight = A.Z + U * (B.Z - A.Z) + V * (C.Z - A.Z);
        return true;
    }
}

const FHouseSurfaces::FShape* FHouseSurfaces::Read(const UStaticMesh& Mesh)
{
    if (const TUniquePtr<FShape>* Known = Shapes.Find(&Mesh))
    {
        return Known->Get();
    }
    TUniquePtr<FShape> Shape = MakeUnique<FShape>();
    // The mesh as it was modelled: what Nanite draws, which its fallback only comes near.
    if (const FMeshDescription* Source = Mesh.GetMeshDescription(0))
    {
        const FVector Scale = Mesh.GetSourceModel(0).BuildSettings.BuildScale3D;
        const TVertexAttributesConstRef<FVector3f> Positions = FStaticMeshConstAttributes(*Source).GetVertexPositions();
        for (const FTriangleID Triangle : Source->Triangles().GetElementIDs())
        {
            for (const FVertexID Corner : Source->GetTriangleVertices(Triangle)) { Shape->Corners.Add(FVector(Positions[Corner]) * Scale); }
        }
    }
    else if (const FStaticMeshRenderData* Render = Mesh.GetRenderData(); Render && !Render->LODResources.IsEmpty())
    {
        const FStaticMeshLODResources& Detail = Render->LODResources[0];
        const FIndexArrayView Indices = Detail.IndexBuffer.GetArrayView();
        for (int32 Index = 0; Index < Indices.Num(); ++Index) { Shape->Corners.Add(FVector(Detail.VertexBuffers.PositionVertexBuffer.VertexPosition(Indices[Index]))); }
    }
    for (const FVector& Corner : Shape->Corners) { Shape->Box += Corner; }
    return Shapes.Add(&Mesh, MoveTemp(Shape)).Get();
}

FHouseSurfaces::FHouseSurfaces(const UWorld& World)
{
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        if (It->IsHidden())
        {
            continue;
        }
        TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
        for (const UStaticMeshComponent* Part : Parts)
        {
            // Grass is no floor.
            if (!Part->GetStaticMesh() || !Part->IsVisible() || Part->bHiddenInGame || Part->IsA<UHierarchicalInstancedStaticMeshComponent>())
            {
                continue;
            }
            const FShape* Shape = Read(*Part->GetStaticMesh());
            const auto Add = [this, Shape, Actor = *It](const FTransform& Place) { Pieces.Add({Actor, Shape, Place, Shape->Box.TransformBy(Place)}); };
            const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
            if (!Many)
            {
                Add(Part->GetComponentTransform());
                continue;
            }
            for (int32 Index = 0; Index < Many->GetInstanceCount(); ++Index)
            {
                FTransform Place;
                Many->GetInstanceTransform(Index, Place, true);
                Add(Place);
            }
        }
    }
}

TOptional<FHouseSurfaces::FStand> FHouseSurfaces::Measure(const TConstArrayView<const AActor*> Group) const
{
    return Weigh([Group](const FPiece& Piece) { return Group.Contains(Piece.Actor); });
}

TArray<FHouseSurfaces::FStand> FHouseSurfaces::MeasureEach(const AActor& Holder) const
{
    TArray<FStand> Stands;
    for (const FPiece& Own : Pieces)
    {
        if (Own.Actor != &Holder) { continue; }
        if (const TOptional<FStand> Stand = Weigh([&Own](const FPiece& Piece) { return &Piece == &Own; })) { Stands.Add(*Stand); }
    }
    return Stands;
}

TOptional<FHouseSurfaces::FStand> FHouseSurfaces::Weigh(const TFunctionRef<bool(const FPiece&)> IsOwn) const
{
    TArray<FVector> Corners;
    for (const FPiece& Piece : Pieces)
    {
        if (!IsOwn(Piece)) { continue; }
        for (const FVector& Corner : Piece.Shape->Corners) { Corners.Add(Piece.Place.TransformPosition(Corner)); }
    }
    if (Corners.IsEmpty())
    {
        return {};
    }
    FStand Stand;
    Stand.Bottom = TNumericLimits<double>::Max();
    for (const FVector& Corner : Corners) { Stand.Bottom = FMath::Min(Stand.Bottom, Corner.Z); }

    // Its feet: a grid over everything that reaches the bottom, plus the very corners.
    TArray<FVector> Feet;
    FBox2D Print(ForceInit);
    TArray<int32> Soles;
    for (int32 First = 0; First + 2 < Corners.Num(); First += 3)
    {
        const double Top = FMath::Max3(Corners[First].Z, Corners[First + 1].Z, Corners[First + 2].Z);
        if (Top <= Stand.Bottom + FootHeight)
        {
            Soles.Add(First);
        }
        for (int32 Each = First; Each < First + 3; ++Each)
        {
            if (Corners[Each].Z <= Stand.Bottom + FootHeight)
            {
                Print += FVector2D(Corners[Each]);
                Feet.Add(Corners[Each]);
            }
        }
    }
    const int32 Stride = FMath::Max(1, Feet.Num() / 48);
    for (int32 Index = Feet.Num() - 1; Index >= 0; --Index)
    {
        if (Index % Stride != 0) { Feet.RemoveAtSwap(Index); }
    }
    constexpr int32 Across = 9;
    for (int32 Cell = 0; Cell < Across * Across; ++Cell)
    {
        const FVector2D At = Print.Min + Print.GetSize() * FVector2D((Cell % Across + 0.5) / Across, (Cell / Across + 0.5) / Across);
        for (const int32 First : Soles)
        {
            double Height = 0.0;
            if (HeightAt(Corners[First], Corners[First + 1], Corners[First + 2], At, Height)) { Feet.Emplace(At, Height); break; }
        }
    }

    // What is under, or just over, each foot. Something much smaller than the actor is beside it, not under it.
    TArray<double> Gaps;
    Gaps.Init(SearchDepth, Feet.Num());
    TArray<const AActor*> Supports;
    Supports.Init(nullptr, Feet.Num());
    double Farthest = SearchDepth;
    const double Needed = Print.GetArea() * 0.35;
    for (const FPiece& Piece : Pieces)
    {
        if (IsOwn(Piece) || Piece.Box.GetSize().X * Piece.Box.GetSize().Y < Needed || Piece.Box.Min.Z > Stand.Bottom + DeepestSink || Piece.Box.Max.Z < Stand.Bottom - SearchDepth ||
            Piece.Box.Max.X < Print.Min.X || Piece.Box.Min.X > Print.Max.X || Piece.Box.Max.Y < Print.Min.Y || Piece.Box.Min.Y > Print.Max.Y)
        {
            continue;
        }
        for (int32 First = 0; First + 2 < Piece.Shape->Corners.Num(); First += 3)
        {
            const FVector A = Piece.Place.TransformPosition(Piece.Shape->Corners[First]);
            const FVector B = Piece.Place.TransformPosition(Piece.Shape->Corners[First + 1]);
            const FVector C = Piece.Place.TransformPosition(Piece.Shape->Corners[First + 2]);
            const double Top = FMath::Max3(A.Z, B.Z, C.Z);
            // Only something flat enough to stand on, and above what has been found already.
            if (Stand.Bottom - Top >= Farthest || FMath::Abs(((B - A) ^ (C - A)).GetSafeNormal().Z) < 0.5)
            {
                continue;
            }
            for (int32 Foot = 0; Foot < Feet.Num(); ++Foot)
            {
                double Height = 0.0;
                if (HeightAt(A, B, C, FVector2D(Feet[Foot]), Height) && Height <= Feet[Foot].Z + DeepestSink && Feet[Foot].Z - Height < Gaps[Foot])
                {
                    Gaps[Foot] = Feet[Foot].Z - Height;
                    Supports[Foot] = Piece.Actor;
                }
            }
        }
        Farthest = FMath::Max(Gaps) + FootHeight;
    }
    // Floating by its nearest foot, sunk in when a quarter of its feet are. A chair with one leg on a rug is neither.
    TArray<int32> Order;
    for (int32 Foot = 0; Foot < Feet.Num(); ++Foot) { Order.Add(Foot); }
    Order.Sort([&Gaps](const int32 A, const int32 B) { return Gaps[A] < Gaps[B]; });
    const int32 Nearest = Order[Gaps[Order[0]] < 0.0 ? Order.Num() / 4 : 0];
    Stand.Gap = Gaps[Order[0]] < 0.0 ? FMath::Min(Gaps[Nearest], 0.0) : Gaps[Nearest];
    Stand.On = Supports[Nearest];
    return Stand;
}

bool FHouseSurfaces::IsTouching(const TConstArrayView<const AActor*> Group, const double Reach) const
{
    TArray<const FPiece*> Mine;
    for (const FPiece& Piece : Pieces) { if (Group.Contains(Piece.Actor)) { Mine.Add(&Piece); } }
    return Mine.ContainsByPredicate([this, Group, Reach](const FPiece* Own)
    {
        const FBox Around = Own->Box.ExpandBy(Reach);
        return Pieces.ContainsByPredicate([&](const FPiece& Piece) { return !Group.Contains(Piece.Actor) && Around.Intersect(Piece.Box); });
    });
}

FHouseShell::FHouseShell(const UWorld& InWorld, const FName Without)
    : World(InWorld)
{
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        const bool bGone = It->IsHidden() || It->IsA<AHouseCharacter>() || (!Without.IsNone() && It->ActorHasTag(Without));
        TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
        for (const UPrimitiveComponent* Part : Parts) { if (bGone || !Part->IsVisible()) { Query.AddIgnoredComponent(Part); } }
    }
}

TOptional<FHitResult> FHouseShell::Look(const FVector& From, const FVector& To) const
{
    FHitResult Hit;
    return World.LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Query) ? Hit : TOptional<FHitResult>();
}

int32 FHouseShell::CountAround(const FVector& At) const
{
    TArray<FOverlapResult> Parts;
    World.OverlapMultiByChannel(Parts, At, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(0.5f), Query);
    return Parts.FilterByPredicate([](const FOverlapResult& Part) { return Part.bBlockingHit; }).Num();
}

TArray<FHouseFloorHole> HouseMapAudit::FindHoles(const UWorld& World, const double Spacing, int32& OutDrops)
{
    struct FStorey { double Height; FBox2D Area; TArray<FVector2D> Rooms; };
    // The ground and the basement are searched from these points as far as a body can walk. The floors above end in open air.
    const FStorey Storeys[] = {{-640.0, {{600.0, 1430.0}, {3750.0, 3750.0}}, {{1200.0, 2600.0}, {3000.0, 2600.0}}},
        {0.0, House, {{-900.0, -300.0}, {1200.0, -300.0}, {0.0, 1700.0}, {-900.0, 2900.0}, {600.0, 3100.0}, {1500.0, 3000.0}, {-2200.0, 1700.0}, {3000.0, 2600.0}, {3500.0, 0.0}}},
        // The landing halfway up the stairs, the treehouse, and the whole second floor with its balcony.
        {350.0, {{-3280.0, 1480.0}, {-2800.0, 2340.0}}, {}}, {420.0, {{4560.0, 250.0}, {5060.0, 800.0}}, {}}, {700.0, House, {}}};
    constexpr double Ledge = 60.0, Void = -3000.0;
    const FIntPoint Size(FMath::FloorToInt(House.GetSize().X / Spacing), FMath::FloorToInt(House.GetSize().Y / Spacing));
    FCollisionQueryParams Query;
    for (TActorIterator<AHouseCharacter> Body(&World); Body; ++Body) { Query.AddIgnoredActor(*Body); }
    TArray<FHouseFloorHole> Holes;
    OutDrops = 0;
    const auto Place = [&](const int32 X, const int32 Y) { return House.Min + FVector2D(X + 0.5, Y + 0.5) * Spacing; };
    for (const FStorey& Storey : Storeys)
    {
        const auto IsOutside = [&](const int32 X, const int32 Y) { return X < 0 || Y < 0 || X >= Size.X || Y >= Size.Y || !Storey.Area.IsInside(Place(X, Y)); };
        // How far the first solid thing is below the floor's height. The slab under the house is no floor: it only catches.
        TArray<float> Drops;
        Drops.Init(-1.f, Size.X * Size.Y);
        const auto Measure = [&](const int32 X, const int32 Y)
        {
            FHitResult Hit;
            const bool bHit = World.LineTraceSingleByChannel(Hit, FVector(Place(X, Y), Storey.Height + 25.0), FVector(Place(X, Y), Void), ECC_Pawn, Query);
            const bool bCaught = bHit && Hit.GetActor() && Hit.GetActor()->ActorHasTag(HouseFooting::SafetySlabTag);
            ++OutDrops;
            return !bHit || bCaught ? MAX_flt : static_cast<float>(Storey.Height - Hit.ImpactPoint.Z);
        };
        if (Storey.Rooms.IsEmpty())
        {
            for (int32 Y = 0; Y < Size.Y; ++Y) { for (int32 X = 0; X < Size.X; ++X) { if (!IsOutside(X, Y)) { Drops[Y * Size.X + X] = Measure(X, Y); } } }
        }
        else
        {
            // A wall is solid at a kid's knee and above Mom's head. Anything lower can be climbed over.
            const auto IsWall = [&](const int32 X, const int32 Y)
            {
                const auto IsSolid = [&](const double Up)
                {
                    return World.OverlapBlockingTestByChannel(FVector(Place(X, Y), Storey.Height + Up), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(4.f), Query);
                };
                return IsSolid(60.0) && IsSolid(200.0);
            };
            TBitArray<> Seen(false, Drops.Num());
            TArray<FIntPoint> Open;
            const auto Visit = [&](const int32 X, const int32 Y)
            {
                if (IsOutside(X, Y) || Seen[Y * Size.X + X])
                {
                    return;
                }
                Seen[Y * Size.X + X] = true;
                if (!IsWall(X, Y))
                {
                    Drops[Y * Size.X + X] = Measure(X, Y);
                    Open.Emplace(X, Y);
                }
            };
            for (const FVector2D& Room : Storey.Rooms)
            {
                const FVector2D Cell = (Room - House.Min) / Spacing;
                Visit(FMath::FloorToInt(Cell.X), FMath::FloorToInt(Cell.Y));
            }
            while (!Open.IsEmpty())
            {
                const FIntPoint At = Open.Pop(EAllowShrinking::No);
                Visit(At.X + 1, At.Y);
                Visit(At.X - 1, At.Y);
                Visit(At.X, At.Y + 1);
                Visit(At.X, At.Y - 1);
            }
        }
        const auto Drop = [&](const int32 X, const int32 Y) { return IsOutside(X, Y) ? MAX_flt : Drops[Y * Size.X + X]; };
        const int32 Reach = FMath::Max(1, FMath::CeilToInt(Ledge / Spacing));
        const auto HasFloor = [&](const int32 X, const int32 Y, const FIntPoint Way)
        {
            for (int32 Step = 1; Step <= Reach; ++Step) { if (Drop(X + Way.X * Step, Y + Way.Y * Step) < 20.f) { return true; } }
            return false;
        };
        for (int32 Y = 0; Y < Size.Y; ++Y)
        {
            for (int32 X = 0; X < Size.X; ++X)
            {
                if (IsOutside(X, Y))
                {
                    continue;
                }
                const float Here = Drop(X, Y);
                const bool bSeam = Here > 40.f && ((HasFloor(X, Y, {1, 0}) && HasFloor(X, Y, {-1, 0})) || (HasFloor(X, Y, {0, 1}) && HasFloor(X, Y, {0, -1})));
                const bool bVoid = Here == MAX_flt && !Storey.Rooms.IsEmpty();
                if (!bSeam && !bVoid)
                {
                    continue;
                }
                const FVector2D At = Place(X, Y);
                const double Down = Here == MAX_flt ? -1.0 : Here;
                FHouseFloorHole* Near = Holes.FindByPredicate([&](const FHouseFloorHole& Hole)
                {
                    return Hole.Storey == Storey.Height && (Hole.Drop < 0.0) == (Down < 0.0) && Hole.Area.ExpandBy(1.6 * Spacing).IsInside(At);
                });
                if (!Near)
                {
                    Near = &Holes.AddDefaulted_GetRef();
                    Near->Storey = Storey.Height;
                }
                Near->Area += At;
                Near->Drop = Down < 0.0 ? -1.0 : FMath::Max(Near->Drop, Down);
                ++Near->Cells;
            }
        }
    }
    return Holes;
}

#endif
