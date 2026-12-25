#include "AudioCaptureCore.h"
#include "HouseVoiceClips.h"
#include "Misc/ScopeLock.h"

/** Keeps the engine's capture types out of the header. */
class FHouseMicStream
{
public:
    ~FHouseMicStream()
    {
        // The engine's capture thread raises its running flag as it starts. A stop that got in first would be lost, and waiting
        // for the thread would never end, so a stream that was opened this instant is given the time to get going.
        constexpr double SettleSeconds = 0.05;
        FPlatformProcess::Sleep(static_cast<float>(FMath::Clamp(OpenedAt + SettleSeconds - FPlatformTime::Seconds(), 0.0, SettleSeconds)));
        // Joins the thread, so no callback is left running.
        Capture.AbortStream();
        Capture.CloseStream();
    }

    Audio::FAudioCapture Capture;
    double OpenedAt = 0.0;
};

FHouseMicRecorder::FHouseMicRecorder()
    : Buffer(MakeShared<FHouseMicBuffer, ESPMode::ThreadSafe>())
{
}

FHouseMicRecorder::~FHouseMicRecorder()
{
    Close();
}

bool FHouseMicRecorder::Open()
{
    Stream = MakeUnique<FHouseMicStream>();
    Audio::FCaptureDeviceInfo Device;
    if (!Stream->Capture.GetCaptureDeviceInfo(Device) || Device.PreferredSampleRate <= 0)
    {
        Stream.Reset();
        return false;
    }
    // All of it up front: growing would leave copies behind.
    Buffer->Samples.Reserve(FMath::CeilToInt32(HouseClipTuning::MaxSeconds * Device.PreferredSampleRate));
    Audio::FOnAudioCaptureFunction OnCapture = [Shared = Buffer](const void* Frames, const int32 NumFrames, const int32 NumChannels, const int32 Rate, double, bool)
    {
        Feed(*Shared, static_cast<const float*>(Frames), NumFrames, NumChannels, Rate);
    };
    Stream->OpenedAt = FPlatformTime::Seconds();
    if (!Stream->Capture.OpenAudioCaptureStream(Audio::FAudioCaptureDeviceParams(), MoveTemp(OnCapture), 1024) || !Stream->Capture.StartStream())
    {
        Stream.Reset();
        return false;
    }
    return true;
}

void FHouseMicRecorder::Feed(FHouseMicBuffer& Buffer, const float* Frames, const int32 NumFrames, const int32 NumChannels, const int32 Rate)
{
    const FScopeLock Guard(&Buffer.Lock);
    if (!Buffer.bOpen || !Frames || NumChannels <= 0 || Rate <= 0 || (Buffer.Rate != 0 && Buffer.Rate != Rate))
    {
        return;
    }
    Buffer.Rate = Rate;
    Buffer.LastFedAt = FPlatformTime::Seconds();
    // The hard limit: whatever comes after five seconds is never even copied.
    const int32 Taken = FMath::Min(NumFrames, static_cast<int32>(HouseClipTuning::MaxSeconds * Rate) - Buffer.Samples.Num());
    double Sum = 0.0;
    for (int32 Frame = 0; Frame < Taken; ++Frame)
    {
        float Mixed = 0.f;
        for (int32 Channel = 0; Channel < NumChannels; ++Channel) { Mixed += Frames[Frame * NumChannels + Channel]; }
        // A driver hiccup must not reach the meter, the resampler or anybody's ears.
        Mixed = FMath::IsFinite(Mixed) ? FMath::Clamp(Mixed / NumChannels, -4.f, 4.f) : 0.f;
        Buffer.Samples.Add(Mixed);
        Sum += FMath::Square(Mixed);
    }
    if (Taken > 0)
    {
        // Decibels, from a whisper at -50 to a shout at -10.
        const float Decibels = 10.f * FMath::LogX(10.f, static_cast<float>(Sum / Taken) + 1.e-9f);
        Buffer.Level = FMath::Max(FMath::Clamp((Decibels + 50.f) / 40.f, 0.f, 1.f), Buffer.Level * 0.85f);
    }
}

void FHouseMicRecorder::Close()
{
    {
        const FScopeLock Guard(&Buffer->Lock);
        Buffer->bOpen = false;
    }
    Stream.Reset();
    const FScopeLock Guard(&Buffer->Lock);
    HouseClipAudio::Wipe(Buffer->Samples);
}

void FHouseMicRecorder::Take(TArray<float>& OutSamples, int32& OutRate)
{
    {
        const FScopeLock Guard(&Buffer->Lock);
        Buffer->bOpen = false;
        OutSamples = MoveTemp(Buffer->Samples);
        OutRate = Buffer->Rate;
    }
    Close();
}

bool FHouseMicRecorder::IsFull() const
{
    const FScopeLock Guard(&Buffer->Lock);
    return Buffer->Rate > 0 && Buffer->Samples.Num() >= static_cast<int32>(HouseClipTuning::MaxSeconds * Buffer->Rate);
}

bool FHouseMicRecorder::IsStalled() const
{
    // A Bluetooth headset can take a couple of seconds to switch its microphone on. Once it runs, sound never pauses: silence is sent too.
    constexpr double StartSeconds = 4.0, RunningSeconds = 1.0;
    const FScopeLock Guard(&Buffer->Lock);
    return FPlatformTime::Seconds() - Buffer->LastFedAt > (Buffer->Rate > 0 ? RunningSeconds : StartSeconds);
}

float FHouseMicRecorder::GetSeconds() const
{
    const FScopeLock Guard(&Buffer->Lock);
    return Buffer->Rate > 0 ? static_cast<float>(Buffer->Samples.Num()) / Buffer->Rate : 0.f;
}

float FHouseMicRecorder::GetLevel() const
{
    const FScopeLock Guard(&Buffer->Lock);
    return Buffer->Level;
}

int64 FHouseMicRecorder::GetHeldBytes() const
{
    const FScopeLock Guard(&Buffer->Lock);
    return Buffer->Samples.Num() * sizeof(float);
}
