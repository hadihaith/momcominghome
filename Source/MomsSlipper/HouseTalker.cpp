#include "HouseTalker.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "HouseVoiceEffect.h"
#include "Interfaces/VoiceInterface.h"
#include "OnlineSubsystemUtils.h"
#include "Sound/SoundEffectSource.h"
#include "SourceEffects/SourceEffectSimpleDelay.h"
#include "VoicePacketImpl.h"

namespace
{
    /** The engine writes the mic amplitude into each local packet but only exposes it to derived types. */
    struct FPacketAmplitude : FVoicePacketImpl
    {
        static float Read(const FVoicePacketImpl& Packet)
        {
            return Packet.*(&FPacketAmplitude::MicrophoneAmplitude) / 32767.f;
        }
    };
}

void UHouseTalker::Configure(USceneComponent* Origin, EHouseVoice Space)
{
    if (!Settings.AttenuationSettings)
    {
        Settings.ComponentToAttachTo = Origin;
        Settings.AttenuationSettings = NewObject<USoundAttenuation>(this);
        FSoundAttenuationSettings& Attenuation = Settings.AttenuationSettings->Attenuation;
        Attenuation.bSpatialize = true;
        Attenuation.bAttenuate = true;
        Attenuation.AttenuationShapeExtents = FVector(180, 0, 0);
        Attenuation.FalloffDistance = 1450;

        // One chain for the whole session. Effects are switched through their settings, because a voice
        // that is already playing keeps the chain it started with.
        VoiceChain = NewObject<USoundEffectSourcePresetChain>(this);
        PitchPreset = NewObject<UHouseVoicePitchPreset>(VoiceChain);
        EchoPreset = NewObject<USourceEffectSimpleDelayPreset>(VoiceChain);
        for (USoundEffectSourcePreset* Preset : {static_cast<USoundEffectSourcePreset*>(PitchPreset), static_cast<USoundEffectSourcePreset*>(EchoPreset)})
        {
            FSourceEffectChainEntry& Entry = VoiceChain->Chain.AddDefaulted_GetRef();
            Entry.Preset = Preset;
            Entry.bBypass = false;
        }
        VoiceChain->bPlayEffectChainTails = true;
        Settings.SourceEffectChain = VoiceChain;
        SetBabyVoice(bBabyVoice);
    }

    VoiceSpace = Space;
    const bool bEcho = Space == EHouseVoice::Echo;
    FSourceEffectSimpleDelaySettings Echo;
    Echo.bDelayBasedOnDistance = false;
    Echo.DelayAmount = 0.105f;
    Echo.DryAmount = bEcho ? 0.85f : 1.f;
    Echo.WetAmount = bEcho ? 0.43f : 0.f;
    Echo.Feedback = bEcho ? 0.35f : 0.f;
    // Saved as well as pushed live: the engine reloads the saved settings when the first voice starts.
    EchoPreset->Settings = Echo;
    EchoPreset->SetSettings(Echo);
    ApplySpace(ActiveAudio.Get());
}

void UHouseTalker::SetBabyVoice(const bool bEnabled)
{
    bBabyVoice = bEnabled;
    if (PitchPreset)
    {
        FHouseVoicePitchSettings Pitch;
        Pitch.Semitones = bEnabled ? HouseVoiceTuning::BabySemitones : 0.f;
        PitchPreset->SetSettings(Pitch);
    }
}

void UHouseTalker::ApplySpace(UAudioComponent* Audio)
{
    if (!Audio)
    {
        return;
    }
    // Every hiding spot muffles the voice like a closed door; tiled ones keep more highs under the echo.
    const bool bEcho = VoiceSpace == EHouseVoice::Echo;
    const bool bMuffle = VoiceSpace != EHouseVoice::Open;
    Audio->bEnableLowPassFilter = bMuffle; // For the next voice on this component; the setter only reaches one already playing.
    Audio->SetLowPassFilterEnabled(bMuffle);
    Audio->SetLowPassFilterFrequency(bEcho ? HouseVoiceTuning::EchoLowPassHz : HouseVoiceTuning::MuffledLowPassHz);
    Audio->SetVolumeMultiplier(VoiceSpace == EHouseVoice::Open ? 1.f
        : bEcho ? HouseVoiceTuning::EchoVolume : HouseVoiceTuning::MuffledVolume);
    Audio->SetSourceEffectChain(Settings.SourceEffectChain);
}

void UHouseTalker::OnTalkingBegin(UAudioComponent* AudioComponent)
{
    ActiveAudio = AudioComponent;
    ApplySpace(AudioComponent);
    Super::OnTalkingBegin(AudioComponent);
}

void UHouseTalker::OnTalkingEnd()
{
    ActiveAudio.Reset();
    Super::OnTalkingEnd();
}

float UHouseTalker::ReadAmplitude(const APawn& Speaker, const double Now)
{
#if WITH_DEV_AUTOMATION_TESTS
    if (TestAmplitude.IsSet())
    {
        return TestAmplitude.GetValue();
    }
#endif
    const APlayerState* State = Speaker.GetPlayerState();
    const IOnlineVoicePtr Voice = Online::GetVoiceInterface(GetWorld());
    if (!Voice.IsValid() || !State || !State->GetUniqueId().IsValid())
    {
        return 0.f;
    }
    float Amplitude = HeldAmplitude;
    bool bFresh = false;
    if (Speaker.IsLocallyControlled())
    {
        // The packet waiting to be sent this frame. Frames between packets hold the last level.
        if (const TSharedPtr<FVoicePacket> Packet = Voice->GetLocalPacket(0))
        {
            Amplitude = FPacketAmplitude::Read(static_cast<const FVoicePacketImpl&>(*Packet));
            bFresh = true;
        }
    }
    else
    {
        Amplitude = Voice->GetAmplitudeOfRemoteTalker(*State->GetUniqueId());
        bFresh = Amplitude != LastAmplitude;
        LastAmplitude = Amplitude;
    }
    if (bFresh)
    {
        LastAmplitudeChange = Now;
    }
    // The engine keeps the last level for a second after the packets stop.
    HeldAmplitude = Now - LastAmplitudeChange <= HouseVoiceTuning::PacketHoldSeconds ? Amplitude : 0.f;
    return HeldAmplitude;
}

float UHouseTalker::UpdateLevel(const APawn& Speaker)
{
    const double Now = FPlatformTime::Seconds();
    PendingLevels.Add({Now, ReadAmplitude(Speaker, Now)});
    // Received voice waits in the jitter buffer before it plays, so the head waits with it.
    const double Delay = Speaker.IsLocallyControlled() ? 0.0 : UVOIPStatics::GetBufferingDelay();
    int32 Current = 0;
    while (PendingLevels.IsValidIndex(Current + 1) && PendingLevels[Current + 1].Time <= Now - Delay)
    {
        ++Current;
    }
    PendingLevels.RemoveAt(0, Current, EAllowShrinking::No);
    const float Amplitude = PendingLevels[0].Time <= Now - Delay ? PendingLevels[0].Amplitude : 0.f;
    const float Loudness = FMath::Clamp((Amplitude - HouseVoiceTuning::QuietAmplitude) /
        (HouseVoiceTuning::LoudAmplitude - HouseVoiceTuning::QuietAmplitude), 0.f, 1.f);
    // Ordinary talking should already read on screen; yelling only adds the last part.
    return FMath::Sqrt(Loudness);
}
