#include "HouseGameInstance.h"
#include "HouseInputDevice.h"
#include "HouseUIStyle.h"
#include "HouseBots.h"
#include "HouseGameState.h"
#include "HouseController.h"
#include "HouseHUD.h"
#include "HouseHighlightCapture.h"
#include "HouseLogoScreen.h"
#include "HouseModeration.h"
#include "HouseSocialSettings.h"
#include "HouseToast.h"
#include "HouseTutorial.h"
#include "HouseVoiceClips.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlinePresenceInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "TimerManager.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

#if PLATFORM_WINDOWS
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END
#endif

namespace
{
    constexpr int32 LocalUser = 0;
    constexpr int32 HouseCapacity = 8;
    const FName HouseVersion(TEXT("MOMS_COMING_HOME"));
    const FString PrototypeVersion(TEXT("v19"));
    const FName HouseMap(TEXT("/Game/House/L_House"));
    const FName HouseOpenSlots(TEXT("HOUSE_OPEN"));
    constexpr TCHAR CodeOption[] = TEXT("HouseCode");
    constexpr TCHAR CodePrefix[] = TEXT("MCH-");
    constexpr int32 CodePayloadSize = 24;

    int32 GetOpenSlots(const FOnlineSession& Session)
    {
        int32 GameOpenSlots = Session.NumOpenPublicConnections;
        Session.SessionSettings.Get(HouseOpenSlots, GameOpenSlots);
        return FMath::Max(0, FMath::Min(GameOpenSlots, Session.NumOpenPublicConnections));
    }

    /**
     * Lobby data written past the engine. It reads a key's type from the letter after the last underscore, and drops the
     * whole lobby from searches and invites when it does not know the type.
     */
    constexpr ANSICHAR OpenSlotsKey[] = "HOUSE_OPEN_i";
    constexpr ANSICHAR PublicLobbyKey[] = "HOUSE_PUBLIC_i";
    template <int32 Size>
    constexpr bool IsLobbyInteger(const ANSICHAR (&Key)[Size]) { return Size > 3 && Key[Size - 3] == '_' && Key[Size - 2] == 'i'; }
    static_assert(IsLobbyInteger(OpenSlotsKey) && IsLobbyInteger(PublicLobbyKey), "Steam lobby keys must end in _i.");
    /** The engine joins a boot invite on its own; only when it has not within this long does the game look itself. */
    constexpr double BootLobbyGraceSeconds = 2.0;

    bool IsHouseLobby(const FOnlineSessionSearchResult& Result)
    {
        FString Version;
        return Result.IsValid() && Result.Session.SessionSettings.Get(HouseVersion, Version) &&
            Version == PrototypeVersion && GetOpenSlots(Result.Session) > 0;
    }

    uint64 ReadSteamAccountAddress(const FString& Address)
    {
        FString Account = Address;
        Account.RemoveFromStart(TEXT("steam."));
        int32 PortSeparator = INDEX_NONE;
        if (Account.FindChar(TEXT(':'), PortSeparator))
        {
            Account.LeftInline(PortSeparator);
        }
        if (Account.IsEmpty() || Account.Len() > 20)
        {
            return 0;
        }
        for (const TCHAR Digit : Account)
        {
            if (Digit < TEXT('0') || Digit > TEXT('9'))
            {
                return 0;
            }
        }
        return FCString::Strtoui64(*Account, nullptr, 10);
    }

    /** Without the port, which is another one every time. */
    FString MakeBanAddress(const FString& Address)
    {
        int32 First = INDEX_NONE, Last = INDEX_NONE;
        const bool bPort = Address.FindChar(TEXT(':'), First) && Address.FindLastChar(TEXT(':'), Last) && First == Last;
        return bPort ? Address.Left(First) : Address;
    }

    FString MakeJoinCode(uint64 Account, uint16 Port)
    {
        uint8 Payload[CodePayloadSize] = {};
        for (int32 Index = 0; Index < 8; ++Index)
        {
            Payload[Index] = static_cast<uint8>(Account >> (56 - 8 * Index));
        }
        Payload[8] = static_cast<uint8>(Port >> 8);
        Payload[9] = static_cast<uint8>(Port);
        const FGuid Secret = FGuid::NewGuid();
        FMemory::Memcpy(Payload + 10, &Secret, CodePayloadSize - 10);
        return CodePrefix + FBase64::Encode(Payload, CodePayloadSize, EBase64Mode::UrlSafe);
    }

    bool DecodeJoinCode(const FString& Code, uint64& Account, uint16& Port)
    {
        if (!Code.StartsWith(CodePrefix, ESearchCase::CaseSensitive) || Code.Len() != 36)
        {
            return false;
        }
        const FString Encoded = Code.Mid(UE_ARRAY_COUNT(CodePrefix) - 1);
        TArray<uint8> Payload;
        if (!FBase64::Decode(Encoded, Payload, EBase64Mode::UrlSafe) ||
            Payload.Num() != CodePayloadSize || !Encoded.Equals(FBase64::Encode(Payload, EBase64Mode::UrlSafe), ESearchCase::CaseSensitive))
        {
            return false;
        }
        Account = 0;
        for (int32 Index = 0; Index < 8; ++Index)
        {
            Account = (Account << 8) | Payload[Index];
        }
        Port = (static_cast<uint16>(Payload[8]) << 8) | Payload[9];
#if PLATFORM_WINDOWS
        const CSteamID SteamId(Account);
        return SteamId.IsValid() && SteamId.BIndividualAccount() && Port != 0;
#else
        return false;
#endif
    }

    /** Empty when a friend's lobby can be joined, otherwise the toast's title. */
    FString DescribeInviteProblem(const bool bSuccess, const FOnlineSessionSearchResult& Result)
    {
        FString Version;
        if (!bSuccess || !Result.IsValid())
        {
            return TEXT("Lobby no longer exists");
        }
        if (!Result.Session.SessionSettings.Get(HouseVersion, Version) || Version != PrototypeVersion)
        {
            return TEXT("Version mismatch");
        }
        return GetOpenSlots(Result.Session) > 0 ? FString() : TEXT("Lobby is full");
    }

    void SetLobbyPublic(const uint64 Lobby, const bool bPublic)
    {
#if PLATFORM_WINDOWS
        if (ISteamMatchmaking* Matchmaking = SteamMatchmaking(); Matchmaking && Lobby)
        {
            Matchmaking->SetLobbyData(CSteamID(Lobby), PublicLobbyKey, bPublic ? "1" : "0");
        }
#endif
    }
}

void UHouseGameInstance::Init()
{
    Super::Init();
    FHouseInputDevice::StartListening();
    FHouseUiSettings::Get().Apply();
    GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::NetworkFailed);
    GEngine->OnTravelFailure().AddUObject(this, &ThisClass::TravelFailed);
    bUsingLan = FParse::Param(FCommandLine::Get(), TEXT("nosteam")) || FParse::Param(FCommandLine::Get(), TEXT("lan"));
    CheckSteamAtStartup();
    QueueBootLobby(FCommandLine::Get());
    EnsureSteamInviteDelegate();
    OnlineTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::TickOnline), 0.25f);

    // The engine starts everyone on Epic. Measure the PC once instead, unless the player has already picked a preset.
    UGameUserSettings* Settings = GEngine->GetGameUserSettings();
    if (!GIsEditor && FApp::CanEverRender() && Settings && Settings->GetLastGPUBenchmarkResult() < 0.f && GetVideoPreset(Scalability::GetQualityLevels()) == 3)
    {
        ApplyRecommendedVideo(*Settings);
    }
    if (!GIsEditor)
    {
        Scalability::OnScalabilitySettingsChanged.AddUObject(this, &ThisClass::ChooseUpscaler);
        ChooseUpscaler(Scalability::GetQualityLevels());
    }
    if (FHouseLogoScreen::IsWanted()) { Logos = MakeShared<FHouseLogoScreen>(*this); }
}

bool UHouseGameInstance::IsBehindLogos() const { return Logos && Logos->IsCovering(); }

void UHouseGameInstance::ChooseUpscaler(const Scalability::FQualityLevels& Levels)
{
    // TSR alone costs an integrated GPU more than half of its frame. The preset files are not allowed to change this variable.
    if (IConsoleVariable* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
    {
        Method->Set(Levels.AntiAliasingQuality <= 1 ? AAM_TemporalAA : AAM_TSR, ECVF_SetByGameSetting);
    }
}

int32 UHouseGameInstance::GetVideoPreset(const Scalability::FQualityLevels& Levels)
{
    const int32 Preset = Levels.ViewDistanceQuality;
    for (const int32 Group : {Levels.AntiAliasingQuality, Levels.ShadowQuality, Levels.GlobalIlluminationQuality, Levels.ReflectionQuality,
        Levels.PostProcessQuality, Levels.TextureQuality, Levels.EffectsQuality, Levels.FoliageQuality, Levels.ShadingQuality, Levels.LandscapeQuality})
    {
        if (Group != Preset) { return INDEX_NONE; }
    }
    return Preset;
}

void UHouseGameInstance::ApplyRecommendedVideo(UGameUserSettings& Settings)
{
    Settings.RunHardwareBenchmark();
    // One preset for everything, so Options shows its name. Shadows follow the weaker of CPU and GPU, lighting follows the GPU.
    const int32 Level = FMath::Clamp(FMath::Min(Settings.GetGlobalIlluminationQuality(), Settings.GetShadowQuality()), 0, 3);
    Settings.SetOverallScalabilityLevel(Level);
    Settings.SetResolutionScaleValueEx(PresetResolutionScales[Level]);
    Settings.ApplyHardwareBenchmarkResults();
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home picked video preset %d (GPU %.0f, CPU %.0f)"), Level,
        Settings.GetLastGPUBenchmarkResult(), Settings.GetLastCPUBenchmarkResult());
}

void UHouseGameInstance::EnsureSteamInviteDelegate()
{
    if (bUsingLan)
    {
        return;
    }
    if (!SteamInvites)
    {
        IOnlineSubsystem* Steam = GetWorld() ? Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM) : IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
        if (Steam)
        {
            SteamInvites = Steam->GetSessionInterface();
        }
    }
    if (SteamInvites && !InviteDelegate.IsValid())
    {
        InviteDelegate = SteamInvites->AddOnSessionUserInviteAcceptedDelegate_Handle(
            FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &ThisClass::OnInviteAccepted));
    }
}

IOnlineSessionPtr UHouseGameInstance::GetSessions()
{
    IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld(), bUsingLan ? NULL_SUBSYSTEM : STEAM_SUBSYSTEM);
    if (!Subsystem)
    {
        return nullptr;
    }
    const IOnlineIdentityPtr Identity = Subsystem->GetIdentityInterface();
    if (!bUsingLan && (!Identity || Identity->GetLoginStatus(LocalUser) != ELoginStatus::LoggedIn))
    {
        return nullptr;
    }
    return Subsystem->GetSessionInterface();
}

void UHouseGameInstance::HostLobby()
{
    if (Operation != EOperation::Idle || !GetWorld() || GetWorld()->GetNetMode() != NM_Standalone)
    {
        return;
    }
    EnsureSteamInviteDelegate();
    if (ClearStaleSession([this] { HostLobby(); }))
    {
        return;
    }
    Search.Reset();
    FriendLobbyIds.Reset();
    Sessions = GetSessions();
    if (!Sessions)
    {
        LobbyStatus = bUsingLan ? TEXT("LAN lobby service unavailable.") : TEXT("Steam unavailable. Start Steam and reopen the game.");
        return;
    }
    if (Sessions->GetNamedSession(NAME_GameSession))
    {
        LobbyStatus = TEXT("Lobby service unavailable or an existing session needs to be left.");
        return;
    }
    HostedSteamLobbyId = 0;
    HostedLobbyCode.Reset();
    bHostedLobbyPublic = false;

    FOnlineSessionSettings Settings;
    Settings.NumPublicConnections = HouseCapacity;
    Settings.bIsLANMatch = bUsingLan;
    Settings.bShouldAdvertise = true;
    Settings.bUsesPresence = !bUsingLan;
    Settings.bUseLobbiesIfAvailable = !bUsingLan;
    Settings.bAllowJoinViaPresence = !bUsingLan;
    Settings.bAllowJoinViaPresenceFriendsOnly = !bUsingLan;
    Settings.bAllowInvites = !bUsingLan;
    Settings.bAllowJoinInProgress = true;
    Settings.Set(HouseVersion, PrototypeVersion, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(SETTING_MAPNAME, FString(TEXT("L_House")), EOnlineDataAdvertisementType::ViaOnlineService);

    LobbyStatus = bUsingLan ? TEXT("Unlocking the LAN front door...") : TEXT("Mom is unlocking the front door...");
    Operation = EOperation::Hosting;
    Delegate = Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnCreated));
    if (!Sessions->CreateSession(LocalUser, NAME_GameSession, Settings))
    {
        if (Operation == EOperation::Hosting)
        {
            OnCreated(NAME_GameSession, false);
        }
    }
}

void UHouseGameInstance::FindLobbies()
{
    if (Operation != EOperation::Idle || !GetWorld() || GetWorld()->GetNetMode() != NM_Standalone)
    {
        return;
    }
    EnsureSteamInviteDelegate();
    Sessions = GetSessions();
    if (!Sessions)
    {
        LobbyStatus = bUsingLan ? TEXT("LAN lobby service unavailable.") : TEXT("Steam unavailable. Start Steam and reopen the game.");
        return;
    }

    Search = MakeShared<FOnlineSessionSearch>();
    FriendLobbyIds.Reset();
    Search->bIsLanQuery = bUsingLan;
    Search->MaxSearchResults = 100;
    if (!bUsingLan)
    {
        Search->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
        Search->QuerySettings.Set(HouseVersion, PrototypeVersion, EOnlineComparisonOp::Equals);
    }

    LobbyStatus = bUsingLan ? TEXT("Searching nearby LAN houses...") : TEXT("Searching for open houses...");
    Operation = EOperation::Searching;
    Delegate = Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::OnFound));
    if (!Sessions->FindSessions(LocalUser, Search.ToSharedRef()) && Operation == EOperation::Searching)
    {
        OnFound(false);
    }
}

void UHouseGameInstance::JoinLobby(int32 Index)
{
    if (Operation != EOperation::Idle || !GetWorld() || GetWorld()->GetNetMode() != NM_Standalone ||
        !Search || !Search->SearchResults.IsValidIndex(Index))
    {
        return;
    }
    JoinResult(Search->SearchResults[Index]);
}

void UHouseGameInstance::JoinLobbyWithCode(const FString& Code)
{
    if (bUsingLan || Operation != EOperation::Idle || !GetWorld() || GetWorld()->GetNetMode() != NM_Standalone)
    {
        return;
    }
    const FString CleanCode = Code.TrimStartAndEnd();
    uint64 Account = 0;
    uint16 Port = 0;
    if (!DecodeJoinCode(CleanCode, Account, Port))
    {
        LobbyStatus = TEXT("Invalid join code. Paste the full code from the host.");
        return;
    }
    if (ClearStaleSession([this, CleanCode] { JoinLobbyWithCode(CleanCode); }))
    {
        return;
    }
    const IOnlineSessionPtr SessionInterface = GetSessions();
    if (!SessionInterface || SessionInterface->GetNamedSession(NAME_GameSession))
    {
        LobbyStatus = TEXT("Steam is unavailable or you are already in a lobby.");
        return;
    }
    ConnectToLobby(FString::Printf(TEXT("steam.%llu:%u?%s=%s"), Account, static_cast<uint32>(Port), CodeOption, *CleanCode));
}

void UHouseGameInstance::JoinResult(FOnlineSessionSearchResult Result)
{
    const bool bFriend = bJoiningFriend;
    if (ClearStaleSession([this, Result, bFriend] { bJoiningFriend = bFriend; JoinResult(Result); }))
    {
        return;
    }
    bJoiningFriend = false;
    Sessions = GetSessions();
    if (!Sessions || Sessions->GetNamedSession(NAME_GameSession))
    {
        LobbyStatus = Sessions ? TEXT("Leave your current session before joining another.") : TEXT("Lobby service unavailable.");
        return;
    }
    JoinDeadline = FPlatformTime::Seconds() + JoinWatchdogSeconds;

    Result.Session.SessionSettings.bUsesPresence = !bUsingLan;
    Result.Session.SessionSettings.bUseLobbiesIfAvailable = !bUsingLan;
    LobbyStatus = bFriend ? TEXT("Joining friend's house...") : TEXT("Joining lobby...");
    Operation = EOperation::Joining;
    Delegate = Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnJoined));
    if (!Sessions->JoinSession(LocalUser, NAME_GameSession, Result) && Operation == EOperation::Joining)
    {
        OnJoined(NAME_GameSession, EOnJoinSessionCompleteResult::UnknownError);
    }
}

void UHouseGameInstance::InviteFriends()
{
    if (bUsingLan || !GetWorld() || GetWorld()->GetNetMode() != NM_ListenServer)
    {
        return;
    }
    EnsureSteamInviteDelegate();
    if (!CanUseOverlay(TEXT("Steam Overlay is disabled — use Copy Join Code instead!"),
        TEXT("Turn it back on in Steam > Settings > In Game to invite from the friends list.")))
    {
        LobbyStatus = TEXT("Steam Overlay is disabled. Use Copy Join Code instead!");
        return;
    }
    if (IOnlineSubsystem* Steam = Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM))
    {
        if (const IOnlineExternalUIPtr UI = Steam->GetExternalUIInterface())
        {
            if (UI->ShowInviteUI(LocalUser, NAME_GameSession))
            {
                LobbyStatus = TEXT("Steam lobby is open.");
                return;
            }
        }
    }
    LobbyStatus = TEXT("Steam invite overlay unavailable.");
}

bool UHouseGameInstance::CanUseOverlay(const TCHAR* Problem, const TCHAR* Advice)
{
    if (HouseSteam::IsOverlayEnabled())
    {
        return true;
    }
    if (UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(this)) { Toasts->ShowNotice(Problem, Advice); }
    return false;
}

bool UHouseGameInstance::HasSteamProfile(const FUniqueNetIdRepl& Player) const
{
    return !bUsingLan && Player.IsValid() && Player->GetType() == STEAM_SUBSYSTEM && Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM);
}

void UHouseGameInstance::ShowSteamProfile(const FUniqueNetIdRepl& Player)
{
    if (!HasSteamProfile(Player) || !CanUseOverlay(TEXT("Steam Overlay is disabled, so profiles can't open."),
        TEXT("Turn it back on in Steam > Settings > In Game.")))
    {
        return;
    }
    const IOnlineSubsystem* Steam = Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM);
    const IOnlineExternalUIPtr UI = Steam->GetExternalUIInterface();
    const IOnlineIdentityPtr Identity = Steam->GetIdentityInterface();
    if (const FUniqueNetIdPtr Me = Identity ? Identity->GetUniquePlayerId(LocalUser) : nullptr; UI && Me)
    {
        UI->ShowProfileUI(*Me, *Player);
    }
}

void UHouseGameInstance::BanFromSession(const FUniqueNetIdRepl& Player, const FString& Address)
{
    if (Player.IsValid()) { SessionBannedPlayerIds.Add(Player->ToString()); }
    if (!Address.IsEmpty()) { SessionBannedPlayerIds.Add(MakeBanAddress(Address)); }
}

bool UHouseGameInstance::IsBannedFromSession(const FUniqueNetIdRepl& Player, const FString& Address) const
{
    return (Player.IsValid() && SessionBannedPlayerIds.Contains(Player->ToString())) || SessionBannedPlayerIds.Contains(MakeBanAddress(Address));
}

void UHouseGameInstance::ToggleLobbyVisibility()
{
    if (!HostedSteamLobbyId || HostedLobbyCode.IsEmpty() || Operation != EOperation::Idle ||
        !GetWorld() || GetWorld()->GetNetMode() != NM_ListenServer)
    {
        return;
    }
    Sessions = GetSessions();
    const FNamedOnlineSession* Session = Sessions ? Sessions->GetNamedSession(NAME_GameSession) : nullptr;
    if (!Session)
    {
        LobbyStatus = TEXT("Could not change visibility. The Steam lobby is unavailable.");
        return;
    }

    FOnlineSessionSettings UpdatedSettings = Session->SessionSettings;
    UpdatedSettings.bAllowJoinViaPresenceFriendsOnly = bHostedLobbyPublic;
    Operation = EOperation::UpdatingVisibility;
    LobbyStatus = TEXT("Updating lobby visibility...");
    Delegate = Sessions->AddOnUpdateSessionCompleteDelegate_Handle(
        FOnUpdateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnVisibilityUpdated));
    if (!Sessions->UpdateSession(NAME_GameSession, UpdatedSettings, true) && Operation == EOperation::UpdatingVisibility)
    {
        OnVisibilityUpdated(NAME_GameSession, false);
    }
}

void UHouseGameInstance::OnVisibilityUpdated(FName SessionName, bool bSuccess)
{
    if (SessionName != NAME_GameSession || Operation != EOperation::UpdatingVisibility)
    {
        return;
    }
    if (bSuccess)
    {
        bHostedLobbyPublic = !bHostedLobbyPublic;
        SetLobbyPublic(HostedSteamLobbyId, bHostedLobbyPublic);
        LobbyStatus = bHostedLobbyPublic ? TEXT("Anyone can join.") : TEXT("Friends and codes only.");
    }
    else
    {
        if (FNamedOnlineSession* Session = Sessions->GetNamedSession(SessionName))
        {
            Session->SessionSettings.bAllowJoinViaPresenceFriendsOnly = !bHostedLobbyPublic;
        }
        LobbyStatus = TEXT("Could not change lobby visibility. Try again.");
    }
    FinishOperation();
}

bool UHouseGameInstance::CanJoinHostedLobby(const FString& SteamAddress, const FString& Options) const
{
    if (!HostedSteamLobbyId)
    {
        return true;
    }
    if (Operation == EOperation::Leaving || Operation == EOperation::Recovering)
    {
        return false;
    }
    const FString Code = UGameplayStatics::ParseOption(Options, CodeOption);
    if (!Code.IsEmpty())
    {
        return !HostedLobbyCode.IsEmpty() && HostedLobbyCode.Equals(Code, ESearchCase::CaseSensitive);
    }
    if (bHostedLobbyPublic)
    {
        return true;
    }
#if PLATFORM_WINDOWS
    const CSteamID Peer(ReadSteamAccountAddress(SteamAddress));
    if (!Peer.IsValid() || !Peer.BIndividualAccount())
    {
        return false;
    }
    if (ISteamFriends* Friends = SteamFriends(); Friends && Friends->HasFriend(Peer, k_EFriendFlagImmediate))
    {
        return true;
    }
    if (ISteamMatchmaking* Matchmaking = SteamMatchmaking())
    {
        const CSteamID Lobby(HostedSteamLobbyId);
        const int32 Members = Matchmaking->GetNumLobbyMembers(Lobby);
        for (int32 Index = 0; Index < Members; ++Index)
        {
            if (Matchmaking->GetLobbyMemberByIndex(Lobby, Index) == Peer)
            {
                return true;
            }
        }
    }
#endif
    return false;
}

void UHouseGameInstance::UpdateHostedLobbySlots(int32 PlayerCount)
{
#if PLATFORM_WINDOWS
    if (HostedSteamLobbyId && Operation != EOperation::Leaving && Operation != EOperation::Recovering)
    {
        if (ISteamMatchmaking* Matchmaking = SteamMatchmaking())
        {
            const FString Slots = FString::FromInt(FMath::Clamp(HouseCapacity - PlayerCount, 0, HouseCapacity));
            Matchmaking->SetLobbyData(CSteamID(HostedSteamLobbyId), OpenSlotsKey, TCHAR_TO_UTF8(*Slots));
        }
    }
#endif
}

void UHouseGameInstance::OnInviteAccepted(bool bSuccess, int32, FUniqueNetIdPtr, const FOnlineSessionSearchResult& Result)
{
    // Steam's own boot invite and an in-game "Join Game" both land here, so the command line's lobby is dealt with.
    PendingBootSteamLobbyId = 0;
    const FString Problem = DescribeInviteProblem(bSuccess, Result);
    if (!Problem.IsEmpty())
    {
        InviteFailed(Problem);
        return;
    }
    // An invite to the house this player is already in, as its host or a guest, needs nothing doing.
    const IOnlineSessionPtr Current = GetSessions();
    const FNamedOnlineSession* Here = Current ? Current->GetNamedSession(NAME_GameSession) : nullptr;
    if (Here && Here->GetSessionIdStr() == Result.GetSessionIdStr())
    {
        return;
    }
    AcceptInvite(Result);
}

void UHouseGameInstance::AcceptInvite(const FOnlineSessionSearchResult& Result)
{
    PendingInvite = MakeShared<FOnlineSessionSearchResult>(Result);
    BootLobbyWaitStarted = 0.0;
    bJoiningFriend = true;
    TickOnline(0.f);
}

void UHouseGameInstance::InviteFailed(const FString& Problem)
{
    bJoiningFriend = false;
    PendingInvite.Reset();
    const TCHAR* Line = Problem == TEXT("Lobby is full") ? TEXT("Every spot in your friend's house is taken. Try again after this round.")
        : Problem == TEXT("Version mismatch") ? TEXT("You and your friend have different versions of the game. Both of you should update.")
        : Problem == TEXT("Steam is not signed in") ? TEXT("Start Steam and go online, then accept the invite again.")
        : TEXT("Your friend's house closed before you got there.");
    LobbyStatus = FString::Printf(TEXT("%s. %s"), *Problem, Line);
    if (UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(this))
    {
        Toasts->ShowNotice(Problem, Line);
    }
}

void UHouseGameInstance::QueueBootLobby(const TCHAR* CommandLine)
{
    const uint64 Lobby = bUsingLan ? 0 : HouseSteam::ParseConnectLobby(CommandLine);
    if (Lobby)
    {
        PendingBootSteamLobbyId = Lobby;
        BootLobbyWaitStarted = 0.0;
        bJoiningFriend = true;
    }
}

FString UHouseGameInstance::GetLobbyStatus() const
{
    return bJoiningFriend ? TEXT("Joining friend's house...") : LobbyStatus;
}

bool UHouseGameInstance::TickOnline(float)
{
    UpdatePresence();
    // A Steam hole punch that never gets through, or a host that died mid-handshake, never says so by itself.
    if (JoinDeadline > 0.0 && FPlatformTime::Seconds() >= JoinDeadline &&
        (Operation == EOperation::Joining || Operation == EOperation::Connecting || Operation == EOperation::ResolvingInvite))
    {
        AbortJoin(TEXT("Connection timed out while joining house."));
        return true;
    }
    if (!bJoiningFriend || Operation != EOperation::Idle || bLeavingForInvite)
    {
        return true;
    }
    const UWorld* World = GetWorld();
    if (World && (World->GetNetMode() != NM_Standalone || UHouseTutorialDirector::Get(World)))
    {
        CloseHouseForEveryone([this] { LeaveForInvite(); });
    }
    else if (bHomeReady && GetSessions())
    {
        TryPendingInvite();
    }
    else if (bHomeReady)
    {
        // Steam is offline or still signing in. It gets as long as a join does, not forever.
        const double Now = FPlatformTime::Seconds();
        BootLobbyWaitStarted = BootLobbyWaitStarted > 0.0 ? BootLobbyWaitStarted : Now;
        if (Now - BootLobbyWaitStarted >= JoinWatchdogSeconds)
        {
            PendingBootSteamLobbyId = 0;
            InviteFailed(TEXT("Steam is not signed in"));
        }
    }
    return true;
}

void UHouseGameInstance::TryPendingInvite()
{
    if (PendingInvite)
    {
        const TSharedPtr<FOnlineSessionSearchResult> Invite = MoveTemp(PendingInvite);
        JoinResult(*Invite);
        return;
    }
    if (!PendingBootSteamLobbyId)
    {
        bJoiningFriend = false;
        return;
    }
    const double Now = FPlatformTime::Seconds();
    if (BootLobbyWaitStarted <= 0.0)
    {
        BootLobbyWaitStarted = Now;
    }
    else if (Now - BootLobbyWaitStarted >= BootLobbyGraceSeconds)
    {
        ResolveBootLobby();
    }
}

void UHouseGameInstance::ResolveBootLobby()
{
    const uint64 Lobby = PendingBootSteamLobbyId;
    PendingBootSteamLobbyId = 0;
    IOnlineSubsystem* Steam = Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM);
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    FUniqueNetIdPtr Host;
#if PLATFORM_WINDOWS
    // Invites come from friends, and a friend in a lobby says which one.
    ISteamFriends* Friends = SteamFriends();
    const int32 Count = Friends ? Friends->GetFriendCount(k_EFriendFlagImmediate) : 0;
    for (int32 Index = 0; Index < Count && Identity && !Host; ++Index)
    {
        const CSteamID Friend = Friends->GetFriendByIndex(Index, k_EFriendFlagImmediate);
        FriendGameInfo_t Game;
        if (Friends->GetFriendGamePlayed(Friend, &Game) && Game.m_steamIDLobby.ConvertToUint64() == Lobby)
        {
            Host = Identity->CreateUniquePlayerId(LexToString(Friend.ConvertToUint64()));
        }
    }
#endif
    Sessions = GetSessions();
    if (!Host || !Sessions)
    {
        Sessions.Reset();
        InviteFailed(TEXT("Lobby no longer exists"));
        return;
    }
    Operation = EOperation::ResolvingInvite;
    JoinDeadline = FPlatformTime::Seconds() + JoinWatchdogSeconds;
    Delegate = Sessions->AddOnFindFriendSessionCompleteDelegate_Handle(LocalUser,
        FOnFindFriendSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnBootLobbyFound));
    if (!Sessions->FindFriendSession(LocalUser, *Host) && Operation == EOperation::ResolvingInvite)
    {
        OnBootLobbyFound(LocalUser, false, {});
    }
}

void UHouseGameInstance::OnBootLobbyFound(int32, bool bSuccess, const TArray<FOnlineSessionSearchResult>& Results)
{
    if (Operation != EOperation::ResolvingInvite)
    {
        return;
    }
    FinishOperation();
    // Steam's own copy of the invite may have arrived meanwhile.
    if (PendingInvite)
    {
        return;
    }
    const FOnlineSessionSearchResult* Found = Results.IsEmpty() ? nullptr : &Results[0];
    const FString Problem = DescribeInviteProblem(bSuccess && Found, Found ? *Found : FOnlineSessionSearchResult());
    if (Problem.IsEmpty()) { AcceptInvite(*Found); }
    else { InviteFailed(Problem); }
}

void UHouseGameInstance::LeaveForInvite()
{
    bLeavingForInvite = true;
    bHomeReady = false;
    ResetClientToCleanTitleState(FString());
    Sessions = GetSessions();
    if (Sessions && Sessions->GetNamedSession(NAME_GameSession))
    {
        Operation = EOperation::Leaving;
        Delegate = Sessions->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroyed));
        if (!Sessions->DestroySession(NAME_GameSession) && Operation == EOperation::Leaving)
        {
            OnDestroyed(NAME_GameSession, false);
        }
        return;
    }
    Sessions.Reset();
    OpenHouse(false);
}

void UHouseGameInstance::UpdatePresence()
{
    const HouseSteam::FPresenceState State = DescribePresence();
    if (!PublishedPresence || *PublishedPresence != State)
    {
        PublishedPresence = State;
        HouseSteam::PublishPresence(State);
    }
}

HouseSteam::FPresenceState UHouseGameInstance::DescribePresence()
{
    using HouseSteam::EPlace;
    HouseSteam::FPresenceState State;
    const UWorld* World = GetWorld();
    // On the way out of a house, friends already see the home screen.
    const bool bLeaving = bIsRecoveringFromNetworkFailure || bLeavingForInvite || bPendingMenuReturn ||
        Operation == EOperation::Leaving || Operation == EOperation::Closing;
    if (!World || World->GetNetMode() == NM_Standalone || bLeaving)
    {
        State.Place = World && UHouseTutorialDirector::Get(World) ? EPlace::Tutorial : EPlace::Home;
        return State;
    }
    const AHouseGameState* Game = World->GetGameState<AHouseGameState>();
    State.Place = Game && Game->Round.Phase != EHousePhase::Lobby ? EPlace::Match : EPlace::Lobby;
    State.Mode = Game ? Game->MatchMode : EHouseMatchMode::Classic;
    State.Players = Game ? FMath::Max(1, HouseBots::CountHumans(World)) : 1;
    State.Capacity = HouseCapacity;
    State.bStreamer = FHouseSocialSettings::Get().bStreamerMode;
    State.LobbyId = HostedSteamLobbyId;
    State.bPublic = bHostedLobbyPublic;
    if (!State.LobbyId && !bUsingLan)
    {
        const IOnlineSessionPtr Joined = GetSessions();
        const FNamedOnlineSession* Session = Joined ? Joined->GetNamedSession(NAME_GameSession) : nullptr;
        State.LobbyId = Session ? ReadSteamAccountAddress(Session->GetSessionIdStr()) : 0;
#if PLATFORM_WINDOWS
        ISteamMatchmaking* Matchmaking = SteamMatchmaking();
        State.bPublic = State.LobbyId && Matchmaking && FCStringAnsi::Strcmp(Matchmaking->GetLobbyData(CSteamID(State.LobbyId), PublicLobbyKey), "1") == 0;
#endif
    }
    return State;
}

void UHouseGameInstance::CheckSteamAtStartup()
{
    if (bUsingLan)
    {
        return;
    }
#if UE_BUILD_SHIPPING && PLATFORM_WINDOWS
    // A Shipping build has no steam_appid.txt. Started any other way than by Steam, Steam starts it again, properly.
    int32 ShippingAppId = 0;
    GConfig->GetInt(TEXT("OnlineSubsystemSteam"), TEXT("SteamShippingAppId"), ShippingAppId, GEngineIni);
    if (ShippingAppId > 0 && static_cast<uint32>(ShippingAppId) != HouseSteam::TestAppId && SteamAPI_RestartAppIfNecessary(ShippingAppId))
    {
        FPlatformMisc::RequestExit(false, TEXT("Relaunching through Steam"));
        return;
    }
#endif
    if (!GIsEditor && !HouseSteam::IsReady())
    {
        SteamBanner = TEXT("Steam isn't running, so online play is off. Start Steam and reopen the game to host or join friends. "
            "The tutorial works without it, and so does LAN play with -lan.");
    }
}

bool UHouseGameInstance::IsFriend(const FUniqueNetIdRepl& Player)
{
#if PLATFORM_WINDOWS
    if (Player.IsValid() && Player->GetType() == STEAM_SUBSYSTEM && Player->GetSize() == sizeof(uint64))
    {
        ISteamFriends* Friends = SteamFriends();
        return Friends && Friends->HasFriend(CSteamID(*reinterpret_cast<const uint64*>(Player->GetBytes())), k_EFriendFlagImmediate);
    }
#endif
    return false;
}

void UHouseGameInstance::WipeVoiceClips() const
{
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->Close(); }
}

void UHouseGameInstance::LeaveLobby()
{
    if (Operation == EOperation::Idle)
    {
        CloseHouseForEveryone([this] { LeaveHouse(); });
    }
}

void UHouseGameInstance::QuitToDesktop()
{
    if (Operation == EOperation::Closing)
    {
        return;
    }
    CloseHouseForEveryone([this]
    {
        ResetClientToCleanTitleState(FString());
        UKismetSystemLibrary::QuitGame(this, GetFirstLocalPlayerController(), EQuitPreference::Quit, false);
    });
}

void UHouseGameInstance::CloseHouseForEveryone(TFunction<void()> Then)
{
    UWorld* World = GetWorld();
    bool bTold = false;
    if (World && World->GetNetMode() == NM_ListenServer)
    {
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            if (AHouseController* Guest = Cast<AHouseController>(It->Get()); Guest && !Guest->IsLocalController())
            {
                Guest->ClientNotifyHostClosingSession();
                bTold = true;
            }
        }
    }
    if (!bTold)
    {
        Then();
        return;
    }
    // A moment for the message to go out before the connections close under it, in real time, whatever the slow motion.
    FinishOperation();
    Operation = EOperation::Closing;
    constexpr float FlushSeconds = 0.15f;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Then = MoveTemp(Then)](float)
    {
        if (Operation == EOperation::Closing)
        {
            FinishOperation();
            Then();
        }
        return false;
    }), FlushSeconds);
}

void UHouseGameInstance::HostClosedSession()
{
    if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !bIsRecoveringFromNetworkFailure)
    {
        RecoverConnection(TEXT("The Host closed the lobby."), true);
    }
}

void UHouseGameInstance::SentHome(const EHouseSentHome Why)
{
    if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !bIsRecoveringFromNetworkFailure)
    {
        RecoverConnection(HouseBanRefusal, true, HouseModeration::DescribeSentHome(Why));
    }
}

void UHouseGameInstance::LeaveHouse()
{
    ResetClientToCleanTitleState(FString());
    Sessions = GetSessions();
    Search.Reset();
    FriendLobbyIds.Reset();
    if (Sessions && Sessions->GetNamedSession(NAME_GameSession))
    {
        Operation = EOperation::Leaving;
        Delegate = Sessions->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroyed));
        if (!Sessions->DestroySession(NAME_GameSession) && Operation == EOperation::Leaving)
        {
            OnDestroyed(NAME_GameSession, false);
        }
        return;
    }
    LobbyStatus.Reset();
    OpenHouse(false);
}

void UHouseGameInstance::OnCreated(FName SessionName, bool bSuccess)
{
    if (SessionName != NAME_GameSession || Operation != EOperation::Hosting || !Sessions)
    {
        return;
    }
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home %s lobby creation: %s"), bUsingLan ? TEXT("LAN") : TEXT("Steam"),
        bSuccess ? TEXT("succeeded") : TEXT("failed"));
#endif
    if (bSuccess && !bUsingLan)
    {
        const FNamedOnlineSession* Session = Sessions->GetNamedSession(SessionName);
        HostedSteamLobbyId = Session ? ReadSteamAccountAddress(Session->GetSessionIdStr()) : 0;
        SetLobbyPublic(HostedSteamLobbyId, false);
    }
    FinishOperation();
    LobbyStatus = bSuccess ? TEXT("Opening the house for chaos...") :
        TEXT("Could not create the lobby.");
    if (bSuccess)
    {
        bOpeningHost = true;
        OpenHouse(true);
    }
}

void UHouseGameInstance::OnFound(bool bSuccess)
{
    if (Operation != EOperation::Searching || !Search)
    {
        return;
    }
    Search->SearchResults.RemoveAll([](const FOnlineSessionSearchResult& Result) { return !IsHouseLobby(Result); });
    bPublicSearchSucceeded = bSuccess;
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home %s lobby search: %s, %d compatible lobbies"),
        bUsingLan ? TEXT("LAN") : TEXT("Steam public"), bSuccess ? TEXT("succeeded") : TEXT("failed"),
        Search->SearchResults.Num());
#endif
    FinishOperation();
    if (!bUsingLan && !PendingInvite)
    {
        FindSteamFriends();
        return;
    }
    CompleteSearch();
}

void UHouseGameInstance::FindSteamFriends()
{
    IOnlineSubsystem* Steam = Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM);
    const IOnlineFriendsPtr Friends = Steam ? Steam->GetFriendsInterface() : nullptr;
    if (!Friends)
    {
        CompleteSearch();
        return;
    }

    LobbyStatus = TEXT("Checking Steam friends' lobbies...");
    Operation = EOperation::ReadingFriends;
    if (!Friends->ReadFriendsList(LocalUser, EFriendsLists::ToString(EFriendsLists::InGamePlayers),
        FOnReadFriendsListComplete::CreateUObject(this, &ThisClass::OnFriendsRead)) && Operation == EOperation::ReadingFriends)
    {
        CompleteSearch();
    }
}

void UHouseGameInstance::OnFriendsRead(int32, bool bSuccess, const FString& ListName, const FString&)
{
    if (Operation != EOperation::ReadingFriends)
    {
        return;
    }
    IOnlineSubsystem* Steam = Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM);
    const IOnlineFriendsPtr Friends = Steam ? Steam->GetFriendsInterface() : nullptr;
    TArray<TSharedRef<FOnlineFriend>> OnlineFriends;
    if (!bSuccess || !Friends || !Friends->GetFriendsList(LocalUser, ListName, OnlineFriends))
    {
        CompleteSearch();
        return;
    }

    TSet<FString> SeenLobbies;
    for (const TSharedRef<FOnlineFriend>& Friend : OnlineFriends)
    {
        const FUniqueNetIdPtr& LobbyId = Friend->GetPresence().SessionId;
        if (LobbyId && LobbyId->IsValid() && !SeenLobbies.Contains(LobbyId->ToString()))
        {
            SeenLobbies.Add(LobbyId->ToString());
            FriendsToSearch.Add(Friend->GetUserId());
        }
    }

#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home found %d active Steam friend lobbies"), FriendsToSearch.Num());
#endif
    Sessions = GetSessions();
    if (!Sessions)
    {
        CompleteSearch();
        return;
    }
    Operation = EOperation::SearchingFriend;
    Delegate = Sessions->AddOnFindFriendSessionCompleteDelegate_Handle(LocalUser,
        FOnFindFriendSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnFriendLobbyFound));
    FindNextFriendLobby();
}

void UHouseGameInstance::FindNextFriendLobby()
{
    if (Operation != EOperation::SearchingFriend || !Search || !Sessions)
    {
        return;
    }
    if (FriendsToSearch.IsEmpty() || PendingInvite)
    {
        CompleteSearch();
        return;
    }

    const FUniqueNetIdRef Friend = FriendsToSearch.Pop();
    Sessions->FindFriendSession(LocalUser, *Friend);
}

void UHouseGameInstance::OnFriendLobbyFound(int32, bool bSuccess, const TArray<FOnlineSessionSearchResult>& Results)
{
    if (Operation != EOperation::SearchingFriend || !Search)
    {
        return;
    }
    if (bSuccess)
    {
        for (const FOnlineSessionSearchResult& Result : Results)
        {
            if (IsHouseLobby(Result))
            {
                const FString LobbyId = Result.GetSessionIdStr();
                const int32 ExistingIndex = Search->SearchResults.IndexOfByPredicate([&LobbyId](const FOnlineSessionSearchResult& Entry)
                {
                    return Entry.GetSessionIdStr() == LobbyId;
                });
                if (ExistingIndex == INDEX_NONE)
                {
                    Search->SearchResults.Add(Result);
                }
                else
                {
                    Search->SearchResults[ExistingIndex] = Result;
                }
                FriendLobbyIds.Add(LobbyId);
            }
        }
    }
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &ThisClass::FindNextFriendLobby));
    }
}

void UHouseGameInstance::CompleteSearch()
{
    FinishOperation();
    FriendsToSearch.Reset();
    if (!Search)
    {
        return;
    }
    Search->SearchResults.StableSort([this](const FOnlineSessionSearchResult& A, const FOnlineSessionSearchResult& B)
    {
        return FriendLobbyIds.Contains(A.GetSessionIdStr()) && !FriendLobbyIds.Contains(B.GetSessionIdStr());
    });
    Search->SearchState = EOnlineAsyncTaskState::Done;
    if (PendingInvite)
    {
        const TSharedPtr<FOnlineSessionSearchResult> Invite = MoveTemp(PendingInvite);
        JoinResult(*Invite);
        return;
    }
    if (!Search->SearchResults.IsEmpty())
    {
        LobbyStatus.Reset();
    }
    else if (bUsingLan)
    {
        LobbyStatus = bPublicSearchSucceeded ? TEXT("No open LAN lobbies found.") : TEXT("LAN lobby search failed.");
    }
    else
    {
        LobbyStatus = TEXT("No Steam lobby found. Ask your host for a join code or invite.");
    }
}

void UHouseGameInstance::OnJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
    if (SessionName != NAME_GameSession || Operation != EOperation::Joining || !Sessions)
    {
        return;
    }
    FString Address;
    const bool bHasAddress = Result == EOnJoinSessionCompleteResult::Success &&
        Sessions->GetResolvedConnectString(SessionName, Address);

#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home join result: %s, resolved address: %s"),
        LexToString(Result), bHasAddress ? *Address : TEXT("<none>"));
#endif
    FinishOperation();
    if (bHasAddress)
    {
        ConnectToLobby(Address);
        return;
    }

    RecoverConnection(FString::Printf(TEXT("Join failed (%s). Refresh the list and try again."), LexToString(Result)));
}

void UHouseGameInstance::ConnectToLobby(const FString& Address)
{
    WipeVoiceClips();
    bHomeReady = false;
    APlayerController* Player = GetFirstLocalPlayerController();
    if (!Player)
    {
        RecoverConnection(TEXT("Join failed. No local player found."));
        return;
    }
    Operation = EOperation::Connecting;
    JoinDeadline = FPlatformTime::Seconds() + JoinWatchdogSeconds;
    LobbyStatus = TEXT("Connecting to the host...");
    Search.Reset();
    FriendLobbyIds.Reset();
    Player->ClientTravel(Address, TRAVEL_Absolute);
}

void UHouseGameInstance::LoadComplete(const float LoadTime, const FString& MapName)
{
    Super::LoadComplete(LoadTime, MapName);
    if (Logos) { Logos->Attach(); }
    UWorld* World = GetWorld();
    if (!World) return;
    if (World->GetNetMode() == NM_Standalone)
    {
        bPendingMenuReturn = false;
        bIsRecoveringFromNetworkFailure = false;
    }
    bLeavingForInvite = false;
    bHomeReady = World->GetNetMode() == NM_Standalone;
    EnsureSteamInviteDelegate();
    if (bOpeningHost)
    {
        bOpeningHost = false;
        UNetDriver* Driver = World->GetNetDriver();
        if (World->GetNetMode() != NM_ListenServer || !Driver ||
            (!bUsingLan && Driver->GetClass()->GetPathName() != TEXT("/Script/SteamSockets.SteamSocketsNetDriver")))
        {
            RecoverConnection(TEXT("Host connection driver unavailable. Reopen the game and host again."));
            if (World->GetNetMode() == NM_ListenServer) OpenHouse(false);
            return;
        }
#if !UE_BUILD_SHIPPING
        UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home host ready using %s"), *Driver->GetClass()->GetName());
#endif
        if (!bUsingLan)
        {
            FString Address;
            const IOnlineSessionPtr SessionInterface = GetSessions();
            if (!HostedSteamLobbyId || !SessionInterface || !SessionInterface->GetResolvedConnectString(NAME_GameSession, Address))
            {
                RecoverConnection(TEXT("Could not open the Steam lobby. Try hosting again."), true);
                return;
            }
            const uint64 Account = ReadSteamAccountAddress(Address);
            const TSharedPtr<const FInternetAddr> LocalAddress = Driver->GetLocalAddr();
            const int32 Port = LocalAddress ? LocalAddress->GetPort() : World->URL.Port;
            if (!Account || Port <= 0 || Port > MAX_uint16)
            {
                RecoverConnection(TEXT("Could not create a join code. Try hosting again."), true);
                return;
            }
            HostedLobbyCode = MakeJoinCode(Account, static_cast<uint16>(Port));
            UpdateHostedLobbySlots(1);
        }
        LobbyStatus = bUsingLan ? TEXT("House open on LAN!") : TEXT("House open to friends!");
    }
    else if (Operation == EOperation::Connecting && World->GetNetMode() == NM_Client)
    {
        FinishOperation();
        LobbyStatus.Reset();
#if !UE_BUILD_SHIPPING
        UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home client entered host map %s"), *MapName);
#endif
    }
}

FString UHouseGameInstance::DescribeNetworkFailure(const ENetworkFailure::Type Type, const FString& Reason)
{
    // The server's own words come first: they say why it turned the player away.
    if (Reason.Contains(HouseBanRefusal))
    {
        return HouseBanRefusal;
    }
    if (Reason.Contains(TEXT("server full")) || Reason.Contains(TEXT("kicked")))
    {
        return TEXT("That house is already full!");
    }
    if (Reason.Contains(HouseJoinCodeRefusal))
    {
        return HouseJoinCodeRefusal;
    }
    switch (Type)
    {
    case ENetworkFailure::ConnectionLost:
    case ENetworkFailure::FailureReceived: return TEXT("The Host left the house.");
    case ENetworkFailure::ConnectionTimeout: return TEXT("Lost connection to the Host (Timed Out).");
    case ENetworkFailure::PendingConnectionFailure: return TEXT("Couldn't reach that house. The lobby may have closed.");
    case ENetworkFailure::OutdatedClient:
    case ENetworkFailure::OutdatedServer:
    case ENetworkFailure::NetGuidMismatch:
    case ENetworkFailure::NetChecksumMismatch: return TEXT("Game version mismatch — make sure everyone updated on Steam!");
    default: return TEXT("Lost connection to the Host.");
    }
}

FString UHouseGameInstance::DescribeTravelFailure(const ETravelFailure::Type, const FString& Reason)
{
    return Reason.Contains(TEXT("server full")) ? TEXT("That house is already full!") : TEXT("Couldn't reach that house. The lobby may have closed.");
}

void UHouseGameInstance::NetworkFailed(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Reason)
{
    // One drop shows up several times in a frame, from the game's driver, the pending one and travel. It recovers once.
    if ((World && World != GetWorld()) || bIsRecoveringFromNetworkFailure || Operation == EOperation::Recovering || bPendingMenuReturn)
    {
        return;
    }
    if (World && World->GetNetMode() == NM_Client)
    {
        RecoverConnection(DescribeNetworkFailure(Type, Reason), true);
    }
    else if (bOpeningHost)
    {
        RecoverConnection(TEXT("Couldn't open the house. Try hosting again."));
    }
    else if (Operation == EOperation::Connecting || Operation == EOperation::Joining)
    {
        RecoverConnection(DescribeNetworkFailure(Type, Reason));
    }
}

void UHouseGameInstance::TravelFailed(UWorld* World, ETravelFailure::Type Type, const FString& Reason)
{
    if ((World && World != GetWorld()) || bIsRecoveringFromNetworkFailure || Operation == EOperation::Recovering || bPendingMenuReturn)
    {
        return;
    }
    if (World && World->GetNetMode() == NM_Client)
    {
        RecoverConnection(DescribeTravelFailure(Type, Reason), true);
    }
    else if (bOpeningHost)
    {
        RecoverConnection(TEXT("Couldn't open the house. Try hosting again."));
    }
    else if (Operation == EOperation::Connecting || Operation == EOperation::Joining)
    {
        RecoverConnection(DescribeTravelFailure(Type, Reason));
    }
}

void UHouseGameInstance::CancelJoin()
{
    if (IsJoining())
    {
        AbortJoin(TEXT("Join cancelled."));
    }
}

void UHouseGameInstance::AbortJoin(const FString& Message)
{
    bJoiningFriend = false;
    PendingInvite.Reset();
    PendingBootSteamLobbyId = 0;
    if (const FWorldContext* Context = GetWorldContext(); Context && Context->PendingNetGame && GetWorld() && Operation == EOperation::Connecting)
    {
        GEngine->CancelPending(GetWorld());
    }
    RecoverConnection(Message);
}

void UHouseGameInstance::ResetClientToCleanTitleState(const FString& Reason, const FString& Detail)
{
    WipeVoiceClips();
    if (UWorld* World = GetWorld())
    {
        // A drop during the round-end slow motion, or a paused lesson, must not follow the player home.
        UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
        UGameplayStatics::SetGamePaused(World, false);
        if (UHouseHighlightCaptureSubsystem* Fridge = UHouseHighlightCaptureSubsystem::Get(World)) { Fridge->Reset(); }
        // On the home screen already, as after a failed join, the screen stays as it is; anywhere else a new map follows.
        const bool bAway = World->GetNetMode() != NM_Standalone || UHouseTutorialDirector::Get(World);
        if (APlayerController* Player = bAway ? GetFirstLocalPlayerController(World) : nullptr)
        {
            if (AHouseHUD* HUD = Player->GetHUD<AHouseHUD>())
            {
                HUD->ResetForTitle();
            }
            else
            {
                Player->FlushPressedKeys();
                Player->SetShowMouseCursor(true);
                Player->SetInputMode(FInputModeGameAndUI());
            }
        }
    }
    // Friends must not be offered a lobby that is going away.
    PublishedPresence = HouseSteam::FPresenceState();
    HouseSteam::PublishPresence(*PublishedPresence);
    if (!Reason.IsEmpty())
    {
        if (UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(this))
        {
            Toasts->ShowNotice(Reason, Detail);
        }
    }
}

bool UHouseGameInstance::ClearStaleSession(TFunction<void()> Then)
{
    Sessions = GetSessions();
    if (Operation != EOperation::Idle || !Sessions || !Sessions->GetNamedSession(NAME_GameSession))
    {
        Sessions.Reset();
        return false;
    }
    AfterSessionCleared = MoveTemp(Then);
    Operation = EOperation::Clearing;
    LobbyStatus = TEXT("Tidying up the last house...");
    Delegate = Sessions->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroyed));
    if (!Sessions->DestroySession(NAME_GameSession) && Operation == EOperation::Clearing)
    {
        OnDestroyed(NAME_GameSession, false);
    }
    return true;
}

void UHouseGameInstance::RecoverConnection(const FString& Message, bool bReturnToLobby, const FString& Detail)
{
    bIsRecoveringFromNetworkFailure = true;
    bOpeningHost = false;
    FinishOperation();
    LobbyStatus = Message;
    bPendingMenuReturn = bReturnToLobby;
    UE_LOG(LogTemp, Warning, TEXT("Mom's Coming Home: %s"), *Message);
    ResetClientToCleanTitleState(Message, Detail);
    Sessions = GetSessions();
    if (Sessions && Sessions->GetNamedSession(NAME_GameSession))
    {
        Operation = EOperation::Recovering;
        Delegate = Sessions->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroyed));
        if (!Sessions->DestroySession(NAME_GameSession) && Operation == EOperation::Recovering)
        {
            OnDestroyed(NAME_GameSession, false);
        }
    }
    else
    {
        ScheduleMenuReturn();
    }
}

void UHouseGameInstance::ScheduleMenuReturn()
{
    UWorld* World = GetWorld();
    if (World && World->GetNetMode() == NM_Standalone)
    {
        // Home already, as after a join that failed. No map is on its way that would say so.
        bPendingMenuReturn = false;
        bIsRecoveringFromNetworkFailure = false;
        bHomeReady = true;
        return;
    }
    if (!bPendingMenuReturn || !World)
    {
        return;
    }
    // Before the host's connection closes under us, which would otherwise be reported as a drop.
    World->GetTimerManager().ClearTimer(MenuReturnTimer);
    MenuReturnTimer = World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::ReturnToMenu);
}

void UHouseGameInstance::ReturnToMenu()
{
    if (!bPendingMenuReturn)
    {
        return;
    }
    bPendingMenuReturn = false;
    OpenHouse(false);
}

void UHouseGameInstance::OnDestroyed(FName SessionName, bool bSuccess)
{
    if (SessionName != NAME_GameSession || (Operation != EOperation::Leaving && Operation != EOperation::Recovering && Operation != EOperation::Clearing))
    {
        return;
    }
    const bool bRecovering = Operation == EOperation::Recovering;
    const bool bClearing = Operation == EOperation::Clearing;
    FinishOperation();
    if (bSuccess)
    {
        HostedSteamLobbyId = 0;
        HostedLobbyCode.Reset();
        bHostedLobbyPublic = false;
        SessionBannedPlayerIds.Reset();
    }
    if (bClearing)
    {
        const TFunction<void()> Then = MoveTemp(AfterSessionCleared);
        AfterSessionCleared = nullptr;
        LobbyStatus = bSuccess ? FString() : TEXT("Couldn't tidy up the last house. Try again in a moment.");
        if (bSuccess && Then) { Then(); }
        return;
    }
    if (bRecovering)
    {
        if (!bSuccess) LobbyStatus += TEXT(" Restart the game to clear the session.");
        ScheduleMenuReturn();
        return;
    }
    LobbyStatus = bSuccess ? FString() : TEXT("Lobby cleanup failed. Restart the game before hosting again.");
    OpenHouse(false);
}

int32 UHouseGameInstance::GetLobbyCount() const
{
    return Search && Search->SearchState == EOnlineAsyncTaskState::Done ? Search->SearchResults.Num() : 0;
}

bool UHouseGameInstance::IsOnlineServiceReady()
{
    return GetSessions().IsValid();
}

TArray<FHouseLobbyInfo> UHouseGameInstance::GetLobbyInfos() const
{
    TArray<FHouseLobbyInfo> Infos;
    if (Search && Search->SearchState == EOnlineAsyncTaskState::Done)
    {
        for (const FOnlineSessionSearchResult& Result : Search->SearchResults)
        {
            FHouseLobbyInfo Info;
            Info.HostName = Result.Session.OwningUserName;
            Info.OpenSlots = GetOpenSlots(Result.Session);
            Info.MaxSlots = Result.Session.SessionSettings.NumPublicConnections;
            Info.PingMs = Result.PingInMs;
            Info.bFriendLobby = FriendLobbyIds.Contains(Result.GetSessionIdStr());
            Infos.Add(MoveTemp(Info));
        }
    }
    return Infos;
}

void UHouseGameInstance::PlayTutorial()
{
    if (Operation == EOperation::Idle && GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
    {
        WipeVoiceClips();
        bHomeReady = false;
        LobbyStatus.Reset();
        UGameplayStatics::OpenLevel(this, HouseMap, true, TEXT("game=/Script/MomsSlipper.HouseTutorialMode"));
    }
}

void UHouseGameInstance::LeaveTutorial() { OpenHouse(false); }

void UHouseGameInstance::OpenHouse(bool bListen)
{
    WipeVoiceClips();
    SessionBannedPlayerIds.Reset();
    bHomeReady = false;
    UGameplayStatics::OpenLevel(this, HouseMap, true, bListen ? TEXT("listen") : TEXT(""));
}

void UHouseGameInstance::FinishOperation()
{
    if (Sessions && Delegate.IsValid())
    {
        switch (Operation)
        {
        case EOperation::Hosting: Sessions->ClearOnCreateSessionCompleteDelegate_Handle(Delegate); break;
        case EOperation::UpdatingVisibility: Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(Delegate); break;
        case EOperation::Searching: Sessions->ClearOnFindSessionsCompleteDelegate_Handle(Delegate); break;
        case EOperation::SearchingFriend:
        case EOperation::ResolvingInvite: Sessions->ClearOnFindFriendSessionCompleteDelegate_Handle(LocalUser, Delegate); break;
        case EOperation::Joining: Sessions->ClearOnJoinSessionCompleteDelegate_Handle(Delegate); break;
        case EOperation::Recovering:
        case EOperation::Clearing:
        case EOperation::Leaving: Sessions->ClearOnDestroySessionCompleteDelegate_Handle(Delegate); break;
        default: break;
        }
    }
    Delegate.Reset();
    Sessions.Reset();
    Operation = EOperation::Idle;
    JoinDeadline = 0.0;
}

void UHouseGameInstance::Shutdown()
{
    WipeVoiceClips();
    Logos.Reset();
    FHouseInputDevice::StopListening();
    FTSTicker::GetCoreTicker().RemoveTicker(OnlineTicker);
    OnlineTicker.Reset();
    if (GEngine)
    {
        GEngine->OnNetworkFailure().RemoveAll(this);
        GEngine->OnTravelFailure().RemoveAll(this);
    }
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(MenuReturnTimer);
    }
    FinishOperation();
    if (SteamInvites && InviteDelegate.IsValid())
    {
        SteamInvites->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteDelegate);
    }
    InviteDelegate.Reset();
    SteamInvites.Reset();
    bPendingMenuReturn = false;
    Super::Shutdown();
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseJoinCodeTest, "MomsSlipper.Lobby.JoinCode",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHouseJoinCodeTest::RunTest(const FString& Parameters)
{
    constexpr uint64 HostAccount = 0x011000010000002A;
    constexpr uint16 HostPort = 17777;
    const FString Code = MakeJoinCode(HostAccount, HostPort);
    uint64 ParsedAccount = 0;
    uint16 ParsedPort = 0;
    TestTrue(TEXT("A generated code decodes"), DecodeJoinCode(Code, ParsedAccount, ParsedPort));
    TestEqual(TEXT("The Steam account survives the round trip"), ParsedAccount, HostAccount);
    TestEqual(TEXT("The listening port survives the round trip"), ParsedPort, HostPort);
    TestFalse(TEXT("A truncated code is rejected"), DecodeJoinCode(Code.LeftChop(1), ParsedAccount, ParsedPort));
    TestFalse(TEXT("A foreign prefix is rejected"), DecodeJoinCode(TEXT("XYZ-") + Code.Mid(4), ParsedAccount, ParsedPort));
    TestFalse(TEXT("A zero port is rejected"), DecodeJoinCode(MakeJoinCode(HostAccount, 0), ParsedAccount, ParsedPort));
    TestFalse(TEXT("A missing Steam account is rejected"), DecodeJoinCode(MakeJoinCode(0, HostPort), ParsedAccount, ParsedPort));
    TestTrue(TEXT("A reopened lobby gets a new code"), !Code.Equals(MakeJoinCode(HostAccount, HostPort), ESearchCase::CaseSensitive));
    return true;
}
#endif
