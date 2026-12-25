#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "HouseFeel.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** How hits, landings and turns feel. All of it is for the eye and ear: none of it changes who gets caught. */
namespace HouseFeel
{
    /** Only the slipper and the kid it hit slow down. The world's own clock is never touched for a hit. */
    inline constexpr float HitStopSeconds = 0.045f;
    inline constexpr float HitStopDilation = 0.08f;

    inline constexpr float SquashSeconds = 0.12f;
    inline constexpr float SquashedHeight = 0.88f;
    inline constexpr float StretchedHeight = 1.06f;

    /** Degrees. */
    inline constexpr float TurnLean = 5.5f;
    inline constexpr float SugarRushLean = 6.f;
    inline constexpr float SniperZoom = -6.f;

    inline constexpr float StarSeconds = 2.2f;

    /** What to scale a body by, Age seconds after a bump. Its volume stays the same. A negative Strength stretches first. */
    FVector GetSquash(float Age, float Strength = 1.f);
    /** The slipper's thwack climbs with every bounce. The first is 1. */
    float GetRicochetPitch(int32 Bounce);
}

/** Holds one actor almost still for an instant, timed by the real clock so nothing can stretch it. The actor updates it every frame. */
class FHouseHitStop
{
public:
    void Begin(AActor& Actor);
    /** True on the one frame it ends. */
    bool Update(AActor& Actor);
    bool IsOn() const { return EndsAt > 0.0; }

private:
    double EndsAt = 0.0;
};

/** A knock to the camera that rings out in under half a second. */
class FHouseCameraKick
{
public:
    /** Way is where the push came from as the camera sees it: X forward, Y right. */
    void Start(const FVector2D& Way);
    FRotator Update(float DeltaSeconds);

private:
    FVector2D Push = FVector2D::ZeroVector;
    float Age = 1.f;
};

/** Cartoon stars going round a bonked kid's head. Built on the first bonk and used again after that. */
UCLASS()
class UHouseBonkStars : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseBonkStars();
    void Play();
    /** They circle the head, or are gone while bVisible is false. */
    void Update(const FVector& Head, bool bVisible, float DeltaSeconds);
    bool IsPlaying() const { return Age < HouseFeel::StarSeconds; }

private:
    void Build();

    UPROPERTY()
    TObjectPtr<UStaticMesh> PointMesh;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Paint;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> Stars;

    float Age = HouseFeel::StarSeconds;
};
