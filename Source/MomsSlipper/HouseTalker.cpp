#include "HouseTalker.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundEffectSource.h"
#include "SourceEffects/SourceEffectSimpleDelay.h"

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

        EchoChain = NewObject<USoundEffectSourcePresetChain>(this);
        USourceEffectSimpleDelayPreset* Delay = NewObject<USourceEffectSimpleDelayPreset>(EchoChain);
        FSourceEffectSimpleDelaySettings DelaySettings;
        DelaySettings.bDelayBasedOnDistance = false;
        DelaySettings.DelayAmount = 0.105f;
        DelaySettings.DryAmount = 0.85f;
        DelaySettings.WetAmount = 0.43f;
        DelaySettings.Feedback = 0.35f;
        Delay->SetSettings(DelaySettings);

        FSourceEffectChainEntry& Entry = EchoChain->Chain.AddDefaulted_GetRef();
        Entry.Preset = Delay;
        Entry.bBypass = false;
        EchoChain->bPlayEffectChainTails = true;
    }

    VoiceSpace = Space;
    Settings.SourceEffectChain = Space == EHouseVoice::Echo ? EchoChain.Get() : nullptr;
    ApplySpace(ActiveAudio.Get());
}

void UHouseTalker::ApplySpace(UAudioComponent* Audio)
{
    if (!Audio)
    {
        return;
    }
    Audio->SetLowPassFilterEnabled(VoiceSpace == EHouseVoice::Muffled);
    Audio->SetLowPassFilterFrequency(850.f);
    Audio->SetVolumeMultiplier(VoiceSpace == EHouseVoice::Muffled ? 0.58f : 1.f);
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
