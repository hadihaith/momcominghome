#include "HouseHighlight.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"

const FHouseHighlightInfo& HouseHighlights::GetInfo(const EHouseHighlight Kind)
{
    static constexpr FHouseHighlightInfo Infos[] =
    {
        {TEXT("Geometry Homework Paid Off"), 95, 0.28f, true},
        {TEXT("Sniped from Downtown!"), 95, 0.28f, true},
        {TEXT("The Great Toddler Escape!"), 90, 0.45f, false},
        {TEXT("Fast Asleep? Nice Try!"), 88, 0.30f, false},
        {TEXT("Found Behind the Coats!"), 85, 0.30f, false},
        {TEXT("The Great Toddler Escape!"), 82, 0.45f, false},
        {TEXT("Biological Warfare!"), 80, 0.45f, true},
        {TEXT("Death by Plastic Brick!"), 75, 0.35f, false},
        {TEXT("Bamboozled by a Pillow!"), 75, 0.20f, false},
        {TEXT("Pelted from the Playpen!"), 70, 0.10f, true},
        {TEXT(""), 0, 0.f, false},
    };
    static_assert(UE_ARRAY_COUNT(Infos) == static_cast<int32>(EHouseHighlight::Count) + 1);
    return Infos[FMath::Min(static_cast<int32>(Kind), static_cast<int32>(EHouseHighlight::Count))];
}

bool FHouseHighlightReel::Offer(FHouseHighlightMoment& Moment)
{
    if (Moment.At - LastAt < HouseHighlightTuning::Cooldown)
    {
        return false;
    }
    int32 Weakest = 0;
    for (int32 Slot = 0; Slot < HouseHighlightTuning::Slots; ++Slot)
    {
        if (!Kept[Slot])
        {
            Weakest = Slot;
            break;
        }
        if (Kept[Slot]->GetScore() < Kept[Weakest]->GetScore()) { Weakest = Slot; }
    }
    if (Kept[Weakest] && Kept[Weakest]->GetScore() >= Moment.GetScore())
    {
        return false;
    }
    Moment.Slot = static_cast<uint8>(Weakest);
    Kept[Weakest] = Moment;
    LastAt = Moment.At;
    return true;
}

FHousePolaroidFraming HouseHighlights::Frame(const AHouseCharacter* Subject, const AHouseCharacter* Partner, const FVector& Spot, const FVector& Facing)
{
    using namespace HouseHighlightTuning;
    // A kid fits into a photo whole. Mom is over three metres tall, and it is her face that matters.
    constexpr double KidHair = 30.0, KidBelowHead = 45.0, MomHair = 45.0, MomBelowHead = 170.0;
    FHousePolaroidFraming Framing;
    Framing.Facing = Facing;
    FBox Shown(ForceInit);
    const auto Add = [&Framing, &Shown](const AHouseCharacter& Who)
    {
        const AHouseHider* Kid = Cast<AHouseHider>(&Who);
        const FVector Head = Kid ? Kid->GetBabyHead() : Who.GetMesh()->GetSocketLocation(TEXT("head"));
        const double Feet = Who.GetActorLocation().Z - Who.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        Shown += Head + FVector(0.0, 0.0, Kid ? KidHair : MomHair);
        Shown += FVector(Head.X, Head.Y, FMath::Max(Head.Z - (Kid ? KidBelowHead : MomBelowHead), FMath::Min(Feet, Head.Z)));
        if (Framing.Cast.IsEmpty()) { Framing.Star = Head; }
        Framing.Cast.Add(&Who);
    };
    if (Subject) { Add(*Subject); }
    const FVector Where = Subject ? Subject->GetActorLocation() : Spot;
    if (Partner && FVector::Dist(Where, Partner->GetActorLocation()) <= WidestPair) { Add(*Partner); }
    if (Framing.Cast.IsEmpty()) { Framing.Star = Spot; }
    if (Framing.Cast.Num() < 2 && FVector::Dist(Where, Spot) <= WidestPair) { Shown += Spot; }

    Framing.Focus = Shown.GetCenter();
    const double Across = FMath::Tan(FMath::DegreesToRadians(0.5 * FieldOfView));
    const double Up = Across * PhotoHeight / PhotoWidth;
    Framing.Distance = FMath::Clamp(FMath::Max(Shown.GetExtent().Z / Up, (Shown.GetExtent().Size2D() + 45.0) / Across), NearestCamera, FarthestCamera);
    return Framing;
}

FTransform HouseHighlights::ComputePolaroidCameraTransform(const UWorld& World, const FHousePolaroidFraming& Framing)
{
    using namespace HouseHighlightTuning;
    const double Ideal = FMath::Clamp(Framing.Distance, NearestCamera, FarthestCamera);
    constexpr double Elevations[] = {10.0, 28.0, 52.0};
    constexpr double Turns[] = {0.0, 28.0, -28.0, 56.0, -56.0, 90.0, -90.0, 130.0, -130.0, 180.0};

    FCollisionQueryParams Query(SCENE_QUERY_STAT(HousePolaroid), false);
    // Whoever is found in a wardrobe starts out inside it.
    Query.bFindInitialOverlaps = false;
    TArray<const AHouseCharacter*, TInlineAllocator<16>> Bystanders;
    const auto Gather = [&Framing, &Query, &Bystanders](const auto& People)
    {
        for (const AHouseCharacter* Each : People)
        {
            Query.AddIgnoredActor(Each);
            if (!Framing.Cast.Contains(Each) && !Each->IsHidden()) { Bystanders.Add(Each); }
        }
    };
    Gather(UHouseWorldRegistry::Get<AHouseHider>(&World));
    Gather(UHouseWorldRegistry::Get<AHouseSeeker>(&World));

    const FVector Facing = Framing.Facing.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
    FVector Best = Framing.Focus + Facing * CameraRadius;
    double BestWorth = -1.0;
    for (const double Elevation : Elevations)
    {
        for (const double Turn : Turns)
        {
            const FVector Way = (Facing.Rotation() + FRotator(Elevation, Turn, 0.0)).Vector();
            FHitResult Wall;
            const bool bWall = World.SweepSingleByChannel(Wall, Framing.Focus, Framing.Focus + Way * Ideal, FQuat::Identity, ECC_Camera,
                FCollisionShape::MakeSphere(CameraRadius), Query);
            const double Room = bWall ? Wall.Distance : Ideal;
            const FVector Camera = Framing.Focus + Way * Room;
            const bool bInTheWay = Bystanders.ContainsByPredicate([&](const AHouseCharacter* Each)
            {
                return FMath::PointDistToSegment(Each->GetActorLocation(), Camera, Framing.Focus + Way * 70.0) < 60.0;
            });
            const bool bSeen = !World.LineTraceTestByChannel(Camera, Framing.Star, ECC_Camera, Query);
            if (Room >= NearestCamera && bSeen && !bInTheWay)
            {
                Best = Camera;
                BestWorth = Ideal;
                break;
            }
            if (const double Worth = Room * (bSeen ? 1.0 : 0.4) * (bInTheWay ? 0.5 : 1.0); Worth > BestWorth)
            {
                Best = Camera;
                BestWorth = Worth;
            }
        }
        if (BestWorth >= Ideal)
        {
            break;
        }
    }
    FRotator Look = (Framing.Focus - Best).Rotation();
    Look.Roll = Framing.bTiltLeft ? -TiltDegrees : TiltDegrees;
    return FTransform(Look, Best);
}
