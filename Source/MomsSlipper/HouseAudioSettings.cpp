#include "HouseAudioSettings.h"
#include "AudioDevice.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
    constexpr TCHAR AudioSection[] = TEXT("/Script/MomsSlipper.AudioSettings");

    template <typename T>
    T* LoadCached(TWeakObjectPtr<T>& Cache, const TCHAR* Path)
    {
        if (!Cache.IsValid())
        {
            Cache = LoadObject<T>(nullptr, Path);
        }
        return Cache.Get();
    }
}

USoundClass* HouseAudio::GetMusicClass()
{
    static TWeakObjectPtr<USoundClass> Cache;
    return LoadCached(Cache, MusicClassPath);
}

USoundClass* HouseAudio::GetSfxClass()
{
    static TWeakObjectPtr<USoundClass> Cache;
    return LoadCached(Cache, SfxClassPath);
}

USoundClass* HouseAudio::GetVoicesClass()
{
    static TWeakObjectPtr<USoundClass> Cache;
    return LoadCached(Cache, VoicesClassPath);
}

USoundMix* HouseAudio::GetVolumeMix()
{
    static TWeakObjectPtr<USoundMix> Cache;
    return LoadCached(Cache, VolumeMixPath);
}

FHouseVolumeSettings FHouseVolumeSettings::Load()
{
    FHouseVolumeSettings Settings;
    if (GConfig)
    {
        GConfig->GetFloat(AudioSection, TEXT("MasterVolume"), Settings.Master, GGameUserSettingsIni);
        GConfig->GetFloat(AudioSection, TEXT("MusicVolume"), Settings.Music, GGameUserSettingsIni);
        GConfig->GetFloat(AudioSection, TEXT("SfxVolume"), Settings.Sfx, GGameUserSettingsIni);
        GConfig->GetFloat(AudioSection, TEXT("VoicesVolume"), Settings.Voices, GGameUserSettingsIni);
        // bAudioMuted is the master mute's original key, kept so existing saves carry over.
        GConfig->GetBool(AudioSection, TEXT("bAudioMuted"), Settings.bMasterMuted, GGameUserSettingsIni);
        GConfig->GetBool(AudioSection, TEXT("bMusicMuted"), Settings.bMusicMuted, GGameUserSettingsIni);
        GConfig->GetBool(AudioSection, TEXT("bSfxMuted"), Settings.bSfxMuted, GGameUserSettingsIni);
        GConfig->GetBool(AudioSection, TEXT("bVoicesMuted"), Settings.bVoicesMuted, GGameUserSettingsIni);
    }
    Settings.Master = FMath::Clamp(Settings.Master, 0.f, 1.f);
    Settings.Music = FMath::Clamp(Settings.Music, 0.f, 1.f);
    Settings.Sfx = FMath::Clamp(Settings.Sfx, 0.f, 1.f);
    Settings.Voices = FMath::Clamp(Settings.Voices, 0.f, 1.f);
    return Settings;
}

void FHouseVolumeSettings::Save() const
{
    if (!GConfig)
    {
        return;
    }
    GConfig->SetFloat(AudioSection, TEXT("MasterVolume"), Master, GGameUserSettingsIni);
    GConfig->SetFloat(AudioSection, TEXT("MusicVolume"), Music, GGameUserSettingsIni);
    GConfig->SetFloat(AudioSection, TEXT("SfxVolume"), Sfx, GGameUserSettingsIni);
    GConfig->SetFloat(AudioSection, TEXT("VoicesVolume"), Voices, GGameUserSettingsIni);
    GConfig->SetBool(AudioSection, TEXT("bAudioMuted"), bMasterMuted, GGameUserSettingsIni);
    GConfig->SetBool(AudioSection, TEXT("bMusicMuted"), bMusicMuted, GGameUserSettingsIni);
    GConfig->SetBool(AudioSection, TEXT("bSfxMuted"), bSfxMuted, GGameUserSettingsIni);
    GConfig->SetBool(AudioSection, TEXT("bVoicesMuted"), bVoicesMuted, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void FHouseVolumeSettings::Apply(const UWorld* World) const
{
    if (!World)
    {
        return;
    }
    FAudioDeviceHandle Device = World->GetAudioDevice();
    if (!Device)
    {
        return;
    }
    Device->SetTransientPrimaryVolume(EffectiveMaster());
    USoundMix* Mix = HouseAudio::GetVolumeMix();
    if (!Mix)
    {
        return;
    }
    UWorld* MutableWorld = const_cast<UWorld*>(World);
    if (USoundClass* MusicClass = HouseAudio::GetMusicClass())
    {
        UGameplayStatics::SetSoundMixClassOverride(MutableWorld, Mix, MusicClass, EffectiveMusic(), 1.f, 0.f, true);
    }
    if (USoundClass* SfxClass = HouseAudio::GetSfxClass())
    {
        UGameplayStatics::SetSoundMixClassOverride(MutableWorld, Mix, SfxClass, EffectiveSfx(), 1.f, 0.f, true);
    }
    if (USoundClass* VoicesClass = HouseAudio::GetVoicesClass())
    {
        UGameplayStatics::SetSoundMixClassOverride(MutableWorld, Mix, VoicesClass, EffectiveVoices(), 1.f, 0.f, true);
    }
    // The overrides above apply live once the mix is active, so push it only once per world.
    static TArray<TWeakObjectPtr<const UWorld>> PushedWorlds;
    PushedWorlds.RemoveAll([](const TWeakObjectPtr<const UWorld>& Pushed) { return !Pushed.IsValid(); });
    if (!PushedWorlds.Contains(World))
    {
        PushedWorlds.Add(World);
        UGameplayStatics::PushSoundMixModifier(MutableWorld, Mix);
    }
}
