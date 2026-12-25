#pragma once

#include "CoreMinimal.h"

class AHouseHider;
class APlayerController;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
struct FSoundAttenuationSettings;

namespace HouseSensesTuning
{
    /** Mom closer than this makes a free kid's heart race. */
    inline constexpr double TensionRange = 750.0;
    /** How much of it is left when a wall is in the way. */
    inline constexpr float UnseenShare = 0.55f;
    inline constexpr float SlowBeat = 1.05f;
    inline constexpr float FastBeat = 0.62f;

    inline constexpr float CueSeconds = 0.9f;
    /** Anything quieter could not be made out by ear either. */
    inline constexpr float FaintestCue = 0.05f;
}

/** How close the nearest Mom is to the kid at this machine: darkens the edges of their screen and sets their heart going. */
class FHouseTension
{
public:
    /** Heart is made on first use, and belongs to Player. */
    void Update(APlayerController& Player, USoundBase* Heartbeat, TObjectPtr<UAudioComponent>& Heart, float DeltaSeconds);
    /** 0 while she is far away, 1 when she is on top of them in plain sight. */
    float GetAmount() const { return Amount; }
    /** 1 on every thump, then fading. */
    float GetThump() const;

private:
    float Measure(const AHouseHider& Kid, float DeltaSeconds);

    float Amount = 0.f;
    float BeatLeft = 0.f;
    float BeatAge = 1.f;
    float LookLeft = 0.f;
    bool bSeen = false;
};

enum class EHouseSoundCue : uint8
{
    Footstep, Sneeze, Appliance, Chime, Cry
};

/** What the player at this machine could have heard in the last moment, for those who would rather see it. */
class FHouseSoundCues
{
public:
    struct FCue
    {
        TWeakObjectPtr<const AActor> Source;
        EHouseSoundCue Kind = EHouseSoundCue::Footstep;
        FVector Where = FVector::ZeroVector;
        /** At the listener's ear, 0 to 1. */
        float Loudness = 0.f;
        float Age = HouseSensesTuning::CueSeconds;
        bool IsLive() const { return Age < HouseSensesTuning::CueSeconds; }
    };

    /**
     * Call it wherever one of these sounds is really played, with the same volume and attenuation.
     * Does nothing with Visual Sound Cues off, or when this machine's player is out of earshot or made the sound.
     */
    static void Report(const AActor& Source, EHouseSoundCue Kind, const FVector& Where, float Volume, const USoundAttenuation* Attenuation);
    /** How loud a sound is by the time it reaches Ear: exactly 0 past the end of its falloff, and quieter through a wall. */
    static float GetLoudness(const UWorld& World, const FSoundAttenuationSettings& Settings, float Volume, const FVector& Where, const FVector& Ear);

    void Update(const APlayerController& Player, float DeltaSeconds);
    const TStaticArray<FCue, 6>& GetCues() const { return Cues; }
    int32 CountLive() const;

private:
    void Hear(const APlayerController& Player, const AActor& Source, EHouseSoundCue Kind, const FVector& Where, float Volume, const USoundAttenuation& Attenuation);

    TStaticArray<FCue, 6> Cues;
    float ApplianceIn = 0.f;
};
