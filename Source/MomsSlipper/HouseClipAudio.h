#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include <atomic>

/** Custom clips are 16 kHz mono and never longer than this, on the recorder, on the server and on whoever receives them. */
namespace HouseClipTuning
{
    inline constexpr float MaxSeconds = 5.f;
    inline constexpr int32 SampleRate = 16000;
    inline constexpr int32 MaxSamples = static_cast<int32>(MaxSeconds * SampleRate);
    inline constexpr int32 MinSamples = SampleRate / 10;
    /** Four bits a sample: a full clip is 40 KB. */
    inline constexpr int32 MaxPackedBytes = (MaxSamples + 1) / 2;
    /** No sample ever goes over this: -2 dBFS. */
    inline constexpr float Ceiling = 0.794f;
    /** How loud every clip ends up, whatever the microphone: -18 dBFS while somebody is speaking. */
    inline constexpr float TargetLoudness = 0.126f;
    inline constexpr float MaxGain = 20.f;
    inline constexpr int32 LevelsPerSecond = 50;
}

/**
 * One clip, ready to play. It exists only in memory: nothing here can be saved, and Wipe overwrites the samples
 * before letting go of them. The audio thread reads while the game thread may wipe, hence the lock.
 */
class FHouseClipSamples
{
public:
    explicit FHouseClipSamples(TArray<int16>&& InSamples);
    ~FHouseClipSamples();
    UE_NONCOPYABLE(FHouseClipSamples);

    /** Copies what there is from Start on, and says how much that was. Any thread. */
    int32 Read(int32 Start, float* Out, int32 Count) const;
    void Wipe();
    int32 Num() const;
    float GetSeconds() const { return static_cast<float>(Num()) / HouseClipTuning::SampleRate; }
    /** How loud the clip is at this moment, on the microphone's 0 to 1 scale. */
    float GetLevel(float Seconds) const;

    /** Bytes of recorded sound held by every clip in the process. */
    static int64 GetLiveBytes() { return LiveBytes.load(); }

private:
    mutable FCriticalSection Lock;
    TArray<int16> Samples;
    TArray<float> Levels;
    static std::atomic<int64> LiveBytes;
};

using FHouseClipSamplesRef = TSharedRef<FHouseClipSamples, ESPMode::ThreadSafe>;
using FHouseClipSamplesPtr = TSharedPtr<FHouseClipSamples, ESPMode::ThreadSafe>;

namespace HouseClipAudio
{
    /** Overwrites, then frees. */
    template <typename T>
    void Wipe(TArray<T>& Buffer)
    {
        if (!Buffer.IsEmpty())
        {
            FMemory::Memzero(Buffer.GetData(), Buffer.Num() * sizeof(T));
        }
        Buffer.Empty();
    }

    /** To 16 kHz, cut off at five seconds. */
    TArray<float> Resample(TConstArrayView<float> In, int32 InRate);
    /** Cuts the silence off both ends, evens out the loudness and limits the peaks. False when nobody said anything. */
    bool Condition(TArray<float>& Samples);
    /** A look-ahead limiter: turns peaks down before they arrive, so nothing is clipped and nothing passes the ceiling. */
    void Limit(TArrayView<float> Samples);

    /** IMA ADPCM. */
    TArray<uint8> Pack(TConstArrayView<float> Samples);
    /**
     * The other way round, for bytes that may come from anybody: refuses clips that are too long or do not add up,
     * and turns down whatever is louder than Condition would have left it.
     */
    bool Unpack(TConstArrayView<uint8> Packed, int32 NumSamples, TArray<int16>& Out);
}
