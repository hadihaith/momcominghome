#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "HouseHighlight.generated.h"

class AHouseCharacter;
class UWorld;

/** What Mom keeps a Polaroid of, best first. */
UENUM()
enum class EHouseHighlight : uint8 { BankShot, LongShot, BuzzerJailbreak, BedBust, SpotBust, Jailbreak, FaceFart, LegoStep, Bamboozle, ToyPelting, Count };

struct FHouseHighlightInfo
{
    /** Written under the photo. */
    const TCHAR* Caption;
    uint8 Score;
    /** From the moment itself to its funniest: the door swings open, Mom starts to reel. */
    float Delay;
    /** The name under the photo is that of the other one in it. */
    bool bPartnerStars;
};

namespace HouseHighlightTuning
{
    inline constexpr int32 Slots = 3;
    /** Between two photos. */
    inline constexpr double Cooldown = 2.5;
    /** From Mom's hand to the kid. */
    inline constexpr double LongShot = 900.0;
    inline constexpr int32 PhotoWidth = 640, PhotoHeight = 480;
    inline constexpr float FieldOfView = 68.f;
    inline constexpr float TiltDegrees = 4.5f;
    inline constexpr double NearestCamera = 220.0, FarthestCamera = 300.0;
    /** The camera is a ball this big, so that nothing pokes through its lens. */
    inline constexpr float CameraRadius = 14.f;
    /** Two people further apart than this do not fit into one photo. */
    inline constexpr double WidestPair = 320.0;
}

namespace HouseHighlights
{
    const FHouseHighlightInfo& GetInfo(EHouseHighlight Kind);
}

/** "Take a photo of this, now." All that ever crosses the network: every machine takes its own. */
USTRUCT()
struct FHouseHighlightMoment
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseHighlight Kind = EHouseHighlight::Count;

    /** Which of the three it replaces. */
    UPROPERTY()
    uint8 Slot = 0;

    /** The low byte of the round's number. */
    UPROPERTY()
    uint8 Round = 0;

    /** From the subject to where the camera looks best, a full turn in 256 steps. */
    UPROPERTY()
    uint8 Yaw = 0;

    UPROPERTY()
    int32 SubjectId = INDEX_NONE;

    /** Whoever else belongs in it. */
    UPROPERTY()
    int32 PartnerId = INDEX_NONE;

    /** Where it happened: what to look at if the subject is nowhere to be found, or a thing to have in the photo. */
    UPROPERTY()
    FVector_NetQuantize Spot = FVector_NetQuantize(FVector::ZeroVector);

    /** On the server's clock. */
    UPROPERTY()
    double At = 0.0;

    uint8 GetScore() const { return HouseHighlights::GetInfo(Kind).Score; }
    FVector GetFacing() const { return FRotator(0.0, FRotator::DecompressAxisFromByte(Yaw), 0.0).Vector(); }
};
static_assert(sizeof(FHouseHighlightMoment) < 64, "A moment is a word to every client, not a picture.");

/** The best three moments of a round so far. */
class FHouseHighlightReel
{
public:
    /** Whether the moment beats the weakest of the three, and comes no sooner than the cooldown after the last one kept. Fills in its slot. */
    bool Offer(FHouseHighlightMoment& Moment);
    void Reset() { *this = FHouseHighlightReel(); }
    TConstArrayView<TOptional<FHouseHighlightMoment>> GetKept() const { return Kept; }

private:
    TOptional<FHouseHighlightMoment> Kept[HouseHighlightTuning::Slots];
    double LastAt = -HouseHighlightTuning::Cooldown;
};

/** What a photo is to show. */
struct FHousePolaroidFraming
{
    /** The middle of the picture. */
    FVector Focus = FVector::ZeroVector;
    /** From there to where the camera would like to stand, and how far off. */
    FVector Facing = FVector::ForwardVector;
    double Distance = 270.0;
    /** Has to be seen from the camera. */
    FVector Star = FVector::ZeroVector;
    /** Nobody who only stands in the way: the people in the picture. */
    TArray<const AHouseCharacter*, TInlineAllocator<2>> Cast;
    /** Which way the camera hangs. */
    bool bTiltLeft = false;
};

namespace HouseHighlights
{
    /** Subject from the head down, with Partner or the spot it happened at if they are close enough for one photo. */
    FHousePolaroidFraming Frame(const AHouseCharacter* Subject, const AHouseCharacter* Partner, const FVector& Spot, const FVector& Facing);

    /**
     * Where to take it from: close by on the wanted side, or else wherever round the subject there is room between it and the
     * walls. Never behind something solid, and a little crooked.
     */
    FTransform ComputePolaroidCameraTransform(const UWorld& World, const FHousePolaroidFraming& Framing);
}
