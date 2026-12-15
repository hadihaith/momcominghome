#pragma once

#include "CoreMinimal.h"

class USoundClass;
class USoundMix;
class UWorld;

/**
 * Options -> Sound: independent Master, Music and SFX volumes, each with its own mute.
 * Master drives the device's primary volume; Music and SFX are class overrides on SMX_HouseVolumes.
 * Every sound without an explicit class uses SCL_HouseSFX (DefaultEngine.ini), so new effects land in SFX automatically.
 */
struct FHouseVolumeSettings
{
    float Master = 1.f;
    float Music = 1.f;
    float Sfx = 1.f;
    bool bMasterMuted = false;
    bool bMusicMuted = false;
    bool bSfxMuted = false;

    float EffectiveMaster() const { return bMasterMuted ? 0.f : Master; }
    float EffectiveMusic() const { return bMusicMuted ? 0.f : Music; }
    float EffectiveSfx() const { return bSfxMuted ? 0.f : Sfx; }

    /** Reads GameUserSettings.ini. Older saves only had MasterVolume and bAudioMuted, which still load. */
    static FHouseVolumeSettings Load();
    /** Writes GameUserSettings.ini and flushes it to disk; call only when a drag or toggle has finished. */
    void Save() const;
    /** Pushes the values to the world's audio device; cheap enough for every slider tick. */
    void Apply(const UWorld* World) const;
};

namespace HouseAudio
{
    inline constexpr TCHAR MusicClassPath[] = TEXT("/Game/House/Audio/Mix/SCL_HouseMusic.SCL_HouseMusic");
    inline constexpr TCHAR SfxClassPath[] = TEXT("/Game/House/Audio/Mix/SCL_HouseSFX.SCL_HouseSFX");
    inline constexpr TCHAR VolumeMixPath[] = TEXT("/Game/House/Audio/Mix/SMX_HouseVolumes.SMX_HouseVolumes");

    USoundClass* GetMusicClass();
    USoundClass* GetSfxClass();
    USoundMix* GetVolumeMix();
}
