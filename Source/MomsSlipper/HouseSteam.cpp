#include "HouseSteam.h"
#include "HouseMatchRules.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlinePresenceInterface.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"

#if PLATFORM_WINDOWS
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END
#endif

namespace HouseSteamText
{
    /** "COOKIE HEIST" reads as "Cookie Heist" in a friends list. */
    FString ModeName(const EHouseMatchMode Mode)
    {
        FString Name = FString(HouseMatch::GetInfo(Mode).Title).ToLower();
        bool bStart = true;
        for (TCHAR& Letter : Name)
        {
            if (bStart) { Letter = FChar::ToUpper(Letter); }
            bStart = Letter == TEXT(' ');
        }
        return Name;
    }
}

uint64 HouseSteam::ParseConnectLobby(const TCHAR* CommandLine)
{
    static constexpr TCHAR Switch[] = TEXT("+connect_lobby");
    const TCHAR* Found = CommandLine ? FCString::Stristr(CommandLine, Switch) : nullptr;
    if (!Found)
    {
        return 0;
    }
    const TCHAR* At = Found + UE_ARRAY_COUNT(Switch) - 1;
    if (*At != TEXT(' ') && *At != TEXT('='))
    {
        return 0;
    }
    while (*At == TEXT(' ') || *At == TEXT('=')) { ++At; }
    FString Digits;
    while (FChar::IsDigit(*At)) { Digits.AppendChar(*At++); }
    // A Steam ID has at most 20 digits, and nothing may stick to its end.
    const bool bClean = *At == TEXT('\0') || FChar::IsWhitespace(*At);
    return bClean && !Digits.IsEmpty() && Digits.Len() <= 20 ? FCString::Strtoui64(*Digits, nullptr, 10) : 0;
}

bool HouseSteam::IsReady()
{
#if PLATFORM_WINDOWS
    return SteamUser() && SteamUser()->BLoggedOn();
#else
    return false;
#endif
}

uint32 HouseSteam::GetAppId()
{
#if PLATFORM_WINDOWS
    return SteamUtils() ? SteamUtils()->GetAppID() : 0;
#else
    return 0;
#endif
}

bool HouseSteam::IsOverlayEnabled()
{
#if PLATFORM_WINDOWS
    return SteamUtils() && SteamUtils()->IsOverlayEnabled();
#else
    return false;
#endif
}

bool HouseSteam::AddScreenshot(TArray<uint8> Rgb, const FIntPoint Size)
{
#if PLATFORM_WINDOWS
    return IsReady() && SteamScreenshots() && !Rgb.IsEmpty() && Rgb.Num() == Size.X * Size.Y * 3 &&
        SteamScreenshots()->WriteScreenshot(Rgb.GetData(), Rgb.Num(), Size.X, Size.Y) != INVALID_SCREENSHOT_HANDLE;
#else
    return false;
#endif
}

TArray<TPair<FString, FString>> HouseSteam::DescribePresence(const FPresenceState& State)
{
    TArray<TPair<FString, FString>> Keys;
    const FString Mode = HouseSteamText::ModeName(State.Mode);
    switch (State.Place)
    {
    case EPlace::Tutorial:
        Keys.Emplace(TEXT("steam_display"), TEXT("#Status_Tutorial"));
        Keys.Emplace(TEXT("status"), TEXT("Learning the Ropes (Tutorial)"));
        break;
    case EPlace::Lobby:
        Keys.Emplace(TEXT("steam_display"), TEXT("#Status_Lobby"));
        Keys.Emplace(TEXT("status"), FString::Printf(TEXT("Waiting in Lobby (%d/%d) — %s"), State.Players, State.Capacity, *Mode));
        Keys.Emplace(TEXT("players"), FString::FromInt(State.Players));
        Keys.Emplace(TEXT("capacity"), FString::FromInt(State.Capacity));
        Keys.Emplace(TEXT("mode"), Mode);
        break;
    case EPlace::Match:
        Keys.Emplace(TEXT("steam_display"), TEXT("#Status_Match"));
        Keys.Emplace(TEXT("status"), FString::Printf(TEXT("In Match (%s) — Mom Is Home!"), *Mode));
        Keys.Emplace(TEXT("mode"), Mode);
        break;
    default:
        Keys.Emplace(TEXT("steam_display"), TEXT("#Status_Home"));
        Keys.Emplace(TEXT("status"), TEXT("On the Home Screen"));
        break;
    }
    // Only a public lobby, outside Streamer Mode, is offered to the friends list. Invites work either way.
    const bool bAdvertised = (State.Place == EPlace::Lobby || State.Place == EPlace::Match) && State.LobbyId && State.bPublic && !State.bStreamer;
    const FString Lobby = FString::Printf(TEXT("%llu"), State.LobbyId);
    Keys.Emplace(TEXT("steam_player_group"), bAdvertised ? Lobby : FString());
    Keys.Emplace(TEXT("steam_player_group_size"), bAdvertised ? FString::FromInt(State.Players) : FString());
    Keys.Emplace(TEXT("connect"), bAdvertised ? TEXT("+connect_lobby ") + Lobby : FString());
    return Keys;
}

void HouseSteam::PublishPresence(const FPresenceState& State)
{
    IOnlineSubsystem* Steam = IsReady() ? IOnlineSubsystem::Get(STEAM_SUBSYSTEM) : nullptr;
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    const IOnlinePresencePtr Presence = Steam ? Steam->GetPresenceInterface() : nullptr;
    const FUniqueNetIdPtr Player = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    if (!Presence || !Player)
    {
        return;
    }
    FOnlineUserPresenceStatus Status;
    for (const TPair<FString, FString>& Key : DescribePresence(State))
    {
        if (Key.Key == TEXT("steam_display")) { Status.StatusStr = Key.Value; }
        else { Status.Properties.Add(Key.Key, FVariantData(Key.Value)); }
    }
    Presence->SetPresence(*Player, Status);
}
