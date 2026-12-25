#include "HouseClipAudio.h"
#include "Misc/ScopeLock.h"

std::atomic<int64> FHouseClipSamples::LiveBytes{0};

namespace
{
    constexpr int32 ClipBlock = HouseClipTuning::SampleRate / 100;

    constexpr int32 AdpcmSteps[89] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
        157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552,
        1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
        12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    constexpr int32 AdpcmIndexShift[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

    /** Both ends run this same step, so they never drift apart. */
    struct FAdpcmState
    {
        int32 Predicted = 0;
        int32 Index = 0;

        int32 Decode(const uint8 Nibble)
        {
            const int32 Step = AdpcmSteps[Index];
            int32 Delta = Step >> 3;
            if (Nibble & 4) { Delta += Step; }
            if (Nibble & 2) { Delta += Step >> 1; }
            if (Nibble & 1) { Delta += Step >> 2; }
            Predicted = FMath::Clamp(Predicted + (Nibble & 8 ? -Delta : Delta), -32768, 32767);
            Index = FMath::Clamp(Index + AdpcmIndexShift[Nibble & 7], 0, 88);
            return Predicted;
        }

        uint8 Encode(const int32 Sample)
        {
            int32 Difference = Sample - Predicted;
            uint8 Nibble = 0;
            if (Difference < 0)
            {
                Nibble = 8;
                Difference = -Difference;
            }
            int32 Step = AdpcmSteps[Index];
            for (const uint8 Bit : {4, 2, 1})
            {
                if (Difference >= Step)
                {
                    Nibble |= Bit;
                    Difference -= Step;
                }
                Step >>= 1;
            }
            Decode(Nibble);
            return Nibble;
        }
    };

    template <typename T>
    float RootMeanSquare(const T* Data, const int32 Count, const float Scale = 1.f)
    {
        double Sum = 0.0;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Sum += FMath::Square(static_cast<double>(Data[Index]) * Scale);
        }
        return Count > 0 ? static_cast<float>(FMath::Sqrt(Sum / Count)) : 0.f;
    }

    /** Loudness of the parts where somebody is speaking: pauses do not count. */
    template <typename T>
    float SpokenLoudness(const TConstArrayView<T> Samples, const float Scale = 1.f)
    {
        TArray<float> Blocks;
        float Loudest = 0.f;
        for (int32 Start = 0; Start < Samples.Num(); Start += ClipBlock)
        {
            Loudest = FMath::Max(Loudest, Blocks.Add_GetRef(RootMeanSquare(&Samples[Start], FMath::Min(ClipBlock, Samples.Num() - Start), Scale)));
        }
        double Sum = 0.0;
        int32 Count = 0;
        for (const float Block : Blocks)
        {
            if (Block > Loudest * 0.1f)
            {
                Sum += FMath::Square(Block);
                ++Count;
            }
        }
        return Count > 0 ? static_cast<float>(FMath::Sqrt(Sum / Count)) : 0.f;
    }
}

FHouseClipSamples::FHouseClipSamples(TArray<int16>&& InSamples)
    : Samples(MoveTemp(InSamples))
{
    constexpr int32 Stride = HouseClipTuning::SampleRate / HouseClipTuning::LevelsPerSecond;
    for (int32 Start = 0; Start < Samples.Num(); Start += Stride)
    {
        Levels.Add(RootMeanSquare(&Samples[Start], FMath::Min(Stride, Samples.Num() - Start), 1.f / 32767.f));
    }
    LiveBytes += Samples.Num() * sizeof(int16);
}

FHouseClipSamples::~FHouseClipSamples()
{
    Wipe();
}

int32 FHouseClipSamples::Read(const int32 Start, float* Out, const int32 Count) const
{
    const FScopeLock Guard(&Lock);
    const int32 Available = FMath::Clamp(Samples.Num() - Start, 0, Count);
    for (int32 Index = 0; Index < Available; ++Index) { Out[Index] = Samples[Start + Index] / 32768.f; }
    return Available;
}

void FHouseClipSamples::Wipe()
{
    const FScopeLock Guard(&Lock);
    LiveBytes -= Samples.Num() * sizeof(int16);
    HouseClipAudio::Wipe(Samples);
    HouseClipAudio::Wipe(Levels);
}

int32 FHouseClipSamples::Num() const
{
    const FScopeLock Guard(&Lock);
    return Samples.Num();
}

float FHouseClipSamples::GetLevel(const float Seconds) const
{
    const FScopeLock Guard(&Lock);
    const int32 Index = FMath::FloorToInt32(Seconds * HouseClipTuning::LevelsPerSecond);
    return Levels.IsValidIndex(Index) ? Levels[Index] : 0.f;
}

TArray<float> HouseClipAudio::Resample(const TConstArrayView<float> In, const int32 InRate)
{
    TArray<float> Out;
    if (InRate <= 0 || In.IsEmpty())
    {
        return Out;
    }
    const double Ratio = static_cast<double>(InRate) / HouseClipTuning::SampleRate;
    const int32 Count = static_cast<int32>(FMath::Min<double>(HouseClipTuning::MaxSamples, In.Num() / Ratio));
    // A windowed sinc, cut off just under the lower of the two Nyquist limits so a hissing "s" does not fold back down.
    const double Cutoff = 0.94 * FMath::Min(1.0, 1.0 / Ratio);
    const double Reach = 16.0 / Cutoff;
    const int32 Half = FMath::CeilToInt32(Reach);
    const int32 Taps = 2 * Half + 1;
    // Output samples only ever fall on a few positions between two input samples: one at 48 kHz, 160 at 44.1.
    const int32 Grid = FMath::GreatestCommonDivisor(InRate, HouseClipTuning::SampleRate);
    const int32 Phases = HouseClipTuning::SampleRate / Grid;
    TArray<float> Kernel;
    Kernel.SetNumUninitialized(Phases * Taps);
    for (int32 Phase = 0; Phase < Phases; ++Phase)
    {
        float* Weights = &Kernel[Phase * Taps];
        double Sum = 0.0;
        for (int32 Tap = 0; Tap < Taps; ++Tap)
        {
            const double Away = Tap - Half - static_cast<double>(Phase) / Phases;
            const double Angle = UE_DOUBLE_PI * Away * Cutoff;
            const double Weight = FMath::Abs(Away) >= Reach ? 0.0
                : (FMath::Abs(Angle) < 1.e-6 ? 1.0 : FMath::Sin(Angle) / Angle) * (0.5 + 0.5 * FMath::Cos(UE_DOUBLE_PI * Away / Reach));
            Weights[Tap] = static_cast<float>(Weight);
            Sum += Weight;
        }
        for (int32 Tap = 0; Tap < Taps; ++Tap) { Weights[Tap] /= static_cast<float>(Sum); }
    }
    Out.SetNumUninitialized(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const int64 Position = static_cast<int64>(Index) * InRate;
        const int32 Start = static_cast<int32>(Position / HouseClipTuning::SampleRate) - Half;
        const float* Weights = &Kernel[static_cast<int32>(Position % HouseClipTuning::SampleRate) / Grid * Taps];
        float Sum = 0.f;
        for (int32 Tap = FMath::Max(0, -Start); Tap < FMath::Min(Taps, In.Num() - Start); ++Tap) { Sum += In[Start + Tap] * Weights[Tap]; }
        Out[Index] = Sum;
    }
    return Out;
}

bool HouseClipAudio::Condition(TArray<float>& Samples)
{
    if (Samples.Num() > HouseClipTuning::MaxSamples)
    {
        FMemory::Memzero(&Samples[HouseClipTuning::MaxSamples], (Samples.Num() - HouseClipTuning::MaxSamples) * sizeof(float));
        Samples.SetNum(HouseClipTuning::MaxSamples, EAllowShrinking::No);
    }
    // Desk thumps and mains hum sit below any voice.
    const float Keep = FMath::Exp(-UE_TWO_PI * 70.f / HouseClipTuning::SampleRate);
    float LastIn = 0.f, LastOut = 0.f;
    for (float& Sample : Samples)
    {
        const float In = FMath::IsFinite(Sample) ? FMath::Clamp(Sample, -4.f, 4.f) : 0.f;
        LastOut = Keep * (LastOut + In - LastIn);
        LastIn = In;
        Sample = LastOut;
    }

    const int32 NumBlocks = Samples.Num() / ClipBlock;
    float Loudest = 0.f;
    for (int32 Block = 0; Block < NumBlocks; ++Block)
    {
        Loudest = FMath::Max(Loudest, RootMeanSquare(&Samples[Block * ClipBlock], ClipBlock));
    }
    constexpr float Silence = 0.0018f;
    if (Loudest < Silence)
    {
        Wipe(Samples);
        return false;
    }
    const float Threshold = FMath::Max(Silence, Loudest * 0.05f);
    auto IsQuiet = [&Samples, Threshold](const int32 Block) { return RootMeanSquare(&Samples[Block * ClipBlock], ClipBlock) < Threshold; };
    int32 First = 0, Last = NumBlocks - 1;
    while (First < Last && IsQuiet(First)) { ++First; }
    while (Last > First && IsQuiet(Last)) { --Last; }
    // Leave the breath before the first word and the tail of the last one.
    const int32 Begin = FMath::Max(0, First - 4) * ClipBlock;
    const int32 End = FMath::Min(Samples.Num(), (Last + 13) * ClipBlock);
    const int32 Length = FMath::Max(End - Begin, FMath::Min(HouseClipTuning::MinSamples, Samples.Num() - Begin));
    FMemory::Memmove(Samples.GetData(), Samples.GetData() + Begin, Length * sizeof(float));
    FMemory::Memzero(Samples.GetData() + Length, (Samples.Num() - Length) * sizeof(float));
    Samples.SetNum(Length, EAllowShrinking::No);
    if (Length < HouseClipTuning::MinSamples)
    {
        Wipe(Samples);
        return false;
    }

    const float Gain = FMath::Min(HouseClipTuning::MaxGain, HouseClipTuning::TargetLoudness / SpokenLoudness(TConstArrayView<float>(Samples)));
    for (float& Sample : Samples) { Sample *= Gain; }
    Limit(Samples);
    constexpr int32 Fade = HouseClipTuning::SampleRate / 200;
    for (int32 Index = 0; Index < Fade; ++Index)
    {
        const float Volume = static_cast<float>(Index) / Fade;
        Samples[Index] *= Volume;
        Samples[Length - 1 - Index] *= Volume;
    }
    return true;
}

void HouseClipAudio::Limit(const TArrayView<float> Samples)
{
    const int32 Count = Samples.Num();
    if (Count == 0)
    {
        return;
    }
    constexpr int32 Ahead = HouseClipTuning::SampleRate / 200;
    constexpr float Release = 1.f / (0.12f * HouseClipTuning::SampleRate);
    TArray<float> Gains;
    Gains.SetNumUninitialized(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        float Peak = 0.f;
        for (int32 Next = Index; Next < FMath::Min(Count, Index + Ahead); ++Next)
        {
            Peak = FMath::Max(Peak, FMath::Abs(Samples[Next]));
        }
        const float Wanted = Peak > HouseClipTuning::Ceiling ? HouseClipTuning::Ceiling / Peak : 1.f;
        Gains[Index] = Index > 0 ? FMath::Min(Wanted, Gains[Index - 1] + Release) : Wanted;
    }
    // Averaging the last few gains glides into each peak. Every one of them already allowed for this sample, so the average does too.
    double Sum = static_cast<double>(Gains[0]) * Ahead;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Sum += Gains[Index] - Gains[FMath::Max(0, Index - Ahead)];
        Samples[Index] = FMath::Clamp(Samples[Index] * static_cast<float>(Sum / Ahead), -HouseClipTuning::Ceiling, HouseClipTuning::Ceiling);
    }
}

TArray<uint8> HouseClipAudio::Pack(const TConstArrayView<float> Samples)
{
    TArray<uint8> Packed;
    Packed.SetNumZeroed((Samples.Num() + 1) / 2);
    FAdpcmState Coder;
    for (int32 Index = 0; Index < Samples.Num(); ++Index)
    {
        Packed[Index / 2] |= Coder.Encode(FMath::RoundToInt32(FMath::Clamp(Samples[Index], -1.f, 1.f) * 32767.f)) << (Index % 2 * 4);
    }
    return Packed;
}

bool HouseClipAudio::Unpack(const TConstArrayView<uint8> Packed, const int32 NumSamples, TArray<int16>& Out)
{
    if (NumSamples < HouseClipTuning::MinSamples || NumSamples > HouseClipTuning::MaxSamples || Packed.Num() != (NumSamples + 1) / 2)
    {
        return false;
    }
    Out.SetNumUninitialized(NumSamples);
    FAdpcmState Coder;
    for (int32 Index = 0; Index < NumSamples; ++Index)
    {
        Out[Index] = static_cast<int16>(Coder.Decode((Packed[Index / 2] >> (Index % 2 * 4)) & 15));
    }
    const float Loudness = SpokenLoudness(TConstArrayView<int16>(Out), 1.f / 32767.f);
    constexpr float Loudest = HouseClipTuning::TargetLoudness * 1.2f;
    const float Gain = Loudness > Loudest ? Loudest / Loudness : 1.f;
    constexpr int32 Ceiling = static_cast<int32>(HouseClipTuning::Ceiling * 32767.f);
    for (int16& Sample : Out)
    {
        Sample = static_cast<int16>(FMath::Clamp(FMath::RoundToInt32(Sample * Gain), -Ceiling, Ceiling));
    }
    return true;
}
