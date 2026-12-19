#include "HouseVoiceEffect.h"

namespace
{
    constexpr float PitchWindowMs = 40.f;
}

void FHouseVoicePitch::Init(const FSoundEffectSourceInitData& InitData)
{
    bIsActive = true;
    Channels.Reset();
    for (int32 Index = 0; Index < InitData.NumSourceChannels; ++Index)
    {
        TUniquePtr<FChannel>& Channel = Channels.Add_GetRef(MakeUnique<FChannel>());
        Channel->Delay.Init(InitData.SampleRate, 0.25f);
        Channel->Shifter.Init(InitData.SampleRate, Semitones, PitchWindowMs);
    }
}

void FHouseVoicePitch::OnPresetChanged()
{
    GET_EFFECT_SETTINGS(HouseVoicePitch);
    Semitones = Settings.Semitones;
    for (const TUniquePtr<FChannel>& Channel : Channels)
    {
        Channel->Shifter.SetPitchShift(Semitones);
    }
}

void FHouseVoicePitch::ProcessAudio(const FSoundEffectSourceInputData& InData, float* OutAudioBufferData)
{
    const int32 NumChannels = Channels.Num();
    if (NumChannels == 0 || FMath::IsNearlyZero(Semitones))
    {
        FMemory::Memcpy(OutAudioBufferData, InData.InputSourceEffectBufferPtr, InData.NumSamples * sizeof(float));
        return;
    }
    const int32 NumFrames = InData.NumSamples / NumChannels;
    for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
    {
        FChannel& Channel = *Channels[ChannelIndex];
        Channel.In.SetNumUninitialized(NumFrames, EAllowShrinking::No);
        Channel.Out.SetNumUninitialized(NumFrames, EAllowShrinking::No);
        for (int32 Frame = 0; Frame < NumFrames; ++Frame)
        {
            Channel.In[Frame] = InData.InputSourceEffectBufferPtr[Frame * NumChannels + ChannelIndex];
        }
        Channel.Shifter.ProcessAudio(Channel.Delay, Channel.In.GetData(), NumFrames, Channel.Out.GetData());
        for (int32 Frame = 0; Frame < NumFrames; ++Frame)
        {
            OutAudioBufferData[Frame * NumChannels + ChannelIndex] = Channel.Out[Frame];
        }
    }
}
