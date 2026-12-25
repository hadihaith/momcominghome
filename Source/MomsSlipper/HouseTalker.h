#pragma once

#include "Net/VoiceConfig.h"
#include "HouseTypes.h"
#include "HouseTalker.generated.h"

class UHouseVoicePitchPreset;
class USoundEffectSourcePresetChain;
class USourceEffectSimpleDelayPreset;

/** One player's proximity voice: where it plays from, how the room colours it, and how loud it is right now. */
UCLASS()
class UHouseTalker : public UVOIPTalker
{
    GENERATED_BODY()

public:
    void Configure(USceneComponent* Origin, EHouseVoice Space);
    void SetBabyVoice(bool bEnabled);
    bool IsBabyVoice() const { return bBabyVoice; }
    EHouseVoice GetVoiceSpace() const { return VoiceSpace; }

    /**
     * How loud the player is, 0 to 1, in step with what is heard.
     * Voice packets already carry the speaker's microphone amplitude, so this costs no extra bandwidth.
     * Call once per frame.
     */
    float UpdateLevel(const APlayerState* Speaker, bool bLocal);

    virtual void OnTalkingBegin(UAudioComponent* AudioComponent) override;
    virtual void OnTalkingEnd() override;

#if WITH_DEV_AUTOMATION_TESTS
    /** Stands in for a microphone, which automation does not have. */
    TOptional<float> TestAmplitude;
#endif

private:
    void ApplySpace(UAudioComponent* Audio);
    float ReadAmplitude(const APlayerState* Speaker, bool bLocal, double Now);

    UPROPERTY(Transient)
    TObjectPtr<USoundEffectSourcePresetChain> VoiceChain;

    UPROPERTY(Transient)
    TObjectPtr<UHouseVoicePitchPreset> PitchPreset;

    UPROPERTY(Transient)
    TObjectPtr<USourceEffectSimpleDelayPreset> EchoPreset;

    TWeakObjectPtr<UAudioComponent> ActiveAudio;
    EHouseVoice VoiceSpace = EHouseVoice::Open;
    bool bBabyVoice = false;

    struct FLevelSample
    {
        double Time = 0.0;
        float Amplitude = 0.f;
    };
    TArray<FLevelSample> PendingLevels;
    float HeldAmplitude = 0.f;
    float LastAmplitude = 0.f;
    double LastAmplitudeChange = -1.0;
};
