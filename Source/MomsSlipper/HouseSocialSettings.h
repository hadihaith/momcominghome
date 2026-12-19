#pragma once

#include "CoreMinimal.h"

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

    bool HidesLobbyNames() const { return bStreamerMode && bHideLobbyNames; }

    /** What to draw for a join code. */
    FString DisplayCode(const FString& Code) const;
    /** What to draw for row Index (zero based) of the lobby browser. */
    FString DisplayLobbyName(const FString& HostName, bool bFriend, int32 Index) const;

    /** Shared instance, loaded on first use. */
    static FHouseSocialSettings& Get();
    void Save() const;
};
