#pragma once

#include "DSP/Delay.h"
#include "DSP/TapDelayPitchShifter.h"
#include "Sound/SoundEffectSource.h"
#include "HouseVoiceEffect.generated.h"

USTRUCT(BlueprintType)
struct FHouseVoicePitchSettings
{
    GENERATED_BODY()

    /** Pitch shift in semitones; 0 passes the voice through untouched. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice", meta = (ClampMin = "-12", ClampMax = "12"))
    float Semitones = 0.f;
};

/**
 * "Baby voice": raises a live voice without speeding it up.
 * Changing the audio component's pitch would play voice packets faster than they arrive and stutter.
 */
class FHouseVoicePitch : public FSoundEffectSource
{
public:
    virtual void Init(const FSoundEffectSourceInitData& InitData) override;
    virtual void OnPresetChanged() override;
    virtual void ProcessAudio(const FSoundEffectSourceInputData& InData, float* OutAudioBufferData) override;

private:
    struct FChannel
    {
        Audio::FDelay Delay;
        Audio::FTapDelayPitchShifter Shifter;
        TArray<float> In;
        TArray<float> Out;
    };
    TArray<TUniquePtr<FChannel>> Channels;
    float Semitones = 0.f;
};

UCLASS()
class UHouseVoicePitchPreset : public USoundEffectSourcePreset
{
    GENERATED_BODY()

public:
    EFFECT_PRESET_METHODS(HouseVoicePitch)

    /** Saved as well as pushed live: the engine reloads the saved settings when the first voice starts. */
    void SetSettings(const FHouseVoicePitchSettings& InSettings)
    {
        Settings = InSettings;
        UpdateSettings(InSettings);
    }

    UPROPERTY(EditAnywhere, Category = "Voice", meta = (ShowOnlyInnerProperties))
    FHouseVoicePitchSettings Settings;
};
