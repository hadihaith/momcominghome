#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "HouseClipAudio.h"
#include "Misc/Paths.h"

/** Made-up speech and other help for the voice tests, which never open a real microphone. */
namespace HouseVoiceTest
{
    inline constexpr float HighestSample = HouseClipTuning::Ceiling + 0.0001f;

    /** Something like a voice: a buzzing tone in syllables, between two silences. */
    inline TArray<float> MakeSpeech(const float Seconds, const int32 Rate, const float Volume, const float QuietStart = 0.f, const float QuietEnd = 0.f)
    {
        TArray<float> Samples;
        Samples.SetNumZeroed(FMath::RoundToInt32((QuietStart + Seconds + QuietEnd) * Rate));
        const int32 First = FMath::RoundToInt32(QuietStart * Rate);
        for (int32 Index = 0; Index < FMath::RoundToInt32(Seconds * Rate); ++Index)
        {
            const double Angle = UE_DOUBLE_TWO_PI * Index / Rate;
            const double Tone = FMath::Sin(210.0 * Angle) + 0.5 * FMath::Sin(840.0 * Angle) + 0.3 * FMath::Sin(2300.0 * Angle);
            Samples[First + Index] = static_cast<float>(Tone * (0.6 + 0.4 * FMath::Cos(4.0 * Angle))) * Volume;
        }
        return Samples;
    }

    inline float Peak(const TConstArrayView<float> Samples)
    {
        float Highest = 0.f;
        for (const float Sample : Samples) { Highest = FMath::Max(Highest, FMath::Abs(Sample)); }
        return Highest;
    }

    inline TArray<float> Copy(const FHouseClipSamples& Clip)
    {
        TArray<float> Samples;
        Samples.SetNumZeroed(Clip.Num());
        Clip.Read(0, Samples.GetData(), Samples.Num());
        return Samples;
    }

    inline float Peak(const FHouseClipSamples& Clip) { return Peak(Copy(Clip)); }

    inline TArray<float> MakeTone(const float Hertz, const float Seconds, const int32 Rate, const float Volume = 0.5f)
    {
        TArray<float> Samples;
        Samples.SetNumUninitialized(FMath::RoundToInt32(Seconds * Rate));
        for (int32 Index = 0; Index < Samples.Num(); ++Index) { Samples[Index] = Volume * static_cast<float>(FMath::Sin(UE_DOUBLE_TWO_PI * Hertz * Index / Rate)); }
        return Samples;
    }

    inline float Loudness(const TConstArrayView<float> Samples)
    {
        double Sum = 0.0;
        for (const float Sample : Samples) { Sum += FMath::Square(Sample); }
        return static_cast<float>(FMath::Sqrt(Sum / FMath::Max(1, Samples.Num())));
    }

    /** Every sound and save file the game could have left behind. */
    inline TSet<FString> FindSavedSounds()
    {
        TArray<FString> Files;
        for (const TCHAR* Pattern : {TEXT("*.wav"), TEXT("*.sav"), TEXT("*.raw"), TEXT("*.pcm"), TEXT("*.ogg"), TEXT("*.opus")})
        {
            IFileManager::Get().FindFilesRecursive(Files, *FPaths::ProjectSavedDir(), Pattern, true, false, false);
        }
        return TSet<FString>(Files);
    }
}

#endif
