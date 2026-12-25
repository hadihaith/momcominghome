#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"

/** Thin, testable helpers over Steamworks. Everything here is safe to call without Steam: it reports "not there". */
namespace HouseSteam
{
    /** The Spacewar test app. Custom achievements and rich presence tokens do not exist there. */
    inline constexpr uint32 TestAppId = 480;

    /** The lobby in "+connect_lobby <id>", which Steam adds when a friend's invite starts the game, or 0. */
    uint64 ParseConnectLobby(const TCHAR* CommandLine);
    /** The Steam client is running, the API initialised and the player is signed in. */
    bool IsReady();
    /** The app Steam started us as, or 0 without Steam. */
    uint32 GetAppId();
    /** Shift+Tab works. Players can switch it off in Steam's settings. */
    bool IsOverlayEnabled();

    /** Puts a picture, three bytes a pixel, among the player's Steam screenshots. Steam shows a note about it. False without Steam. */
    bool AddScreenshot(TArray<uint8> Rgb, FIntPoint Size);

    /** Where the local player is, for the friends list. */
    enum class EPlace : uint8 { Home, Tutorial, Lobby, Match };

    struct FPresenceState
    {
        EPlace Place = EPlace::Home;
        EHouseMatchMode Mode = EHouseMatchMode::Classic;
        int32 Players = 0;
        int32 Capacity = 8;
        /** The Steam lobby this player is in, for "Join Game" and the friends-list party grouping. */
        uint64 LobbyId = 0;
        /** Anyone may find the lobby. A private one is joined by invite or code only. */
        bool bPublic = false;
        /** Streamer Mode keeps the lobby out of rich presence. Invites still work. */
        bool bStreamer = false;

        bool operator==(const FPresenceState& Other) const = default;
    };

    /**
     * The rich presence keys for a state, steam_display first. An empty value removes a key the engine adds on its own,
     * which is how a private or streamer lobby stays out of "Join Game" and the friends-list party grouping.
     */
    TArray<TPair<FString, FString>> DescribePresence(const FPresenceState& State);
    /** Replaces this player's rich presence through the online subsystem. Does nothing without Steam. */
    void PublishPresence(const FPresenceState& State);
}
