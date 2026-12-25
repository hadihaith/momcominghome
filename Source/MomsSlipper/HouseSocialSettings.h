#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"

/** Whose recorded voice clips to play. Everybody else is heard with the game's own voices. */
enum class EHouseClipFilter : uint8 { All, Friends, Off };
/** How much to show over teammates' heads. Minimal leaves the arrows and calls for help, without names. */
enum class EHouseTeamIndicators : uint8 { Full, Minimal, Off };

/**
 * Broadcast and party preferences, saved per PC in GameUserSettings.ini.
 * Streamer Mode only changes what is drawn: copying or using a join code always works on the real code.
 */
struct FHouseSocialSettings
{
    /** Hides the lobby join code (and a code being typed) on screen. */
    bool bStreamerMode = false;
    /** While Streamer Mode is on, lobbies not hosted by a friend are listed as "House #1", "House #2"... */
    bool bHideLobbyNames = true;
    /** The host's preference for new lobbies; the live value is AHouseGameState::bBabyVoicePitch. */
    bool bBabyVoicePitch = false;
    /** Likewise; the live value is UHouseChaosEventComponent::AreEventsEnabled. */
    bool bChaosEvents = true;
    /** Likewise; the live value is AHouseGameState::Intro. */
    EHouseIntro Intro = EHouseIntro::On;
    /** Likewise; the live value is AHouseGameState::BotSkill. */
    EHouseBotSkill BotSkill = EHouseBotSkill::Rowdy;

    EHouseClipFilter ClipFilter = EHouseClipFilter::All;
    EHouseTeamIndicators TeamIndicators = EHouseTeamIndicators::Full;
    /** Arcs around the middle of the screen for sounds within earshot. */
    bool bVisualSoundCues = false;

    /** Until then the home screen points new players at PLAY TUTORIAL. */
    bool bTutorialCompleted = false;

    bool HidesLobbyNames() const { return bStreamerMode && bHideLobbyNames; }

    /** What to draw for a join code. */
    FString DisplayCode(const FString& Code) const;
    /** What to draw, in big letters, for somebody's name. In Streamer Mode other people go by their outfit colour. */
    FString DisplayPlayerName(const FString& Name, uint8 ColorIndex, bool bLocalPlayer) const;
    /** What to draw for row Index (zero based) of the lobby browser. */
    FString DisplayLobbyName(const FString& HostName, bool bFriend, int32 Index) const;

    /** Switches one of the flags above and saves straight away. */
    void Flip(bool FHouseSocialSettings::*Flag);

    /** Shared instance, loaded on first use. */
    static FHouseSocialSettings& Get();
    void Save() const;
};
