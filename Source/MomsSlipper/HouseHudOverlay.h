#pragma once

#include "Brushes/SlateImageBrush.h"
#include "CoreMinimal.h"
#include "HouseGameplayHud.h"
#include "HouseSenses.h"

class APlayerController;
class AHouseSeeker;

/** Behind everything else: the stink cloud's wobbling rim, the Lego shower and the rings of Mom's phone sonar. */
class SHouseScreenFx final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Tension <= 0.f && StinkLeft <= 0.f && LegoLeft <= 0.f && SonarLeft <= 0.f && Rescue <= 0.f; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    void PaintStink(const FHouseHudPainter& Painter) const;
    void PaintLegos(const FHouseHudPainter& Painter) const;
    void PaintTension(const FHouseHudPainter& Painter) const;

    FSlateImageBrush VignetteBrush = FSlateImageBrush(FName(), FVector2f(128.f, 128.f));
    FSlateImageBrush EdgeBrush = FSlateImageBrush(FName(), FVector2f(128.f, 128.f));
    float Tension = 0.f;
    float Thump = 0.f;
    /** In the playpen, while somebody works on the lock. */
    float Rescue = 0.f;
    /** Seconds in and seconds to go; nothing to draw when there are none to go. */
    float StinkAge = 0.f;
    float StinkLeft = 0.f;
    float LegoAge = 0.f;
    float LegoLeft = 0.f;
    float SonarAge = 0.f;
    float SonarLeft = 0.f;
};

/** Where places in the house are on a zone, for one frame. */
class FHouseHudLens
{
public:
    FHouseHudLens(const APlayerController* InPlayer, FVector2f InSize);
    bool IsValid() const { return bValid; }
    /** False when it is behind the camera. */
    bool Find(const FVector& Place, FVector2f& OutPoint) const;
    /** Like Find, but no further than Reach from the middle: past that it slides to the edge in the direction to turn. False when it had to. */
    bool Hold(const FVector& Place, FVector2f Reach, FVector2f& OutPoint) const;

private:
    bool bValid = false;
    FVector2f Size;
    /** Worked out once, and not for every mark. */
    FMatrix ToScreen = FMatrix::Identity;
    FVector Eye = FVector::ZeroVector;
    FRotator Look = FRotator::ZeroRotator;
};

/** Marks pinned to places in the house, and never to a kid. */
class SHouseWorldMarkers final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Markers.IsEmpty() && PopLeft <= 0.f; }
    /** How many places have this mark right now, in view or not. */
    int32 Count(EHouseIcon Icon) const;

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    enum class EStyle : uint8
    {
        /** A pulsing disc with a label, kept at the edge of the screen while its place is out of view. */
        Waypoint,
        /** A small disc, only while in view. */
        Small,
        /** A bouncing speech pill, only while in view. */
        Shout
    };
    struct FMarker
    {
        EStyle Style = EStyle::Small;
        EHouseIcon Icon = EHouseIcon::Alert;
        FVector Place = FVector::ZeroVector;
        FLinearColor Color = FLinearColor::White;
        /** Static text, or one of this widget's own strings. */
        const FString* Label = nullptr;
        /** Shown after the label when it is not negative. */
        float Number = -1.f;
        const FString* Unit = nullptr;
    };
    void AddDistance(FMarker Marker, const FVector& Eye);
    void AddMomMarkers(const AHouseSeeker& Mom, const FHouseHudView& View, double Now);
    void PaintMarker(const FHouseHudPainter& Painter, const FMarker& Marker, FVector2f Point) const;
    void PaintBamboozled(const FHouseHudPainter& Painter, const FHouseHudLens& Lens) const;

    TWeakObjectPtr<const APlayerController> Viewer;
    TArray<FMarker, TInlineAllocator<24>> Markers;
    FString SonarRoom;
    FString PopLine;
    FVector PopAt = FVector::ZeroVector;
    float PopAge = 0.f;
    float PopLeft = 0.f;
};

/** Visual sound cues: a faint arc around the middle of the screen towards each sound the player could hear. */
class SHouseSoundCueRing final : public SHouseHudZone
{
public:
    static constexpr float Radius = 90.f;

    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Arcs.IsEmpty(); }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    struct FArc
    {
        EHouseSoundCue Kind = EHouseSoundCue::Footstep;
        /** Share of a turn, clockwise from straight ahead. */
        float Turn = 0.f;
        float Strength = 0.f;
        float Age = 0.f;
    };
    TArray<FArc, TFixedAllocator<6>> Arcs;
};

/** Mom's and the tattletales' aim: ticks that open with every throw, the charge, the cooldown ring and the hitmarker. */
class SHouseReticle final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return !bShown; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    bool bShown = false;
    bool bInFlight = false;
    bool bStunned = false;
    bool bGoldHit = false;
    float Charge = 0.f;
    float Cooldown = 0.f;
    /** Fades the ring out once the slipper is back. */
    float RingShow = 0.f;
    float Bloom = 0.f;
    /** 1 as it lands, 0 once it has faded. */
    float Hit = 0.f;
};
