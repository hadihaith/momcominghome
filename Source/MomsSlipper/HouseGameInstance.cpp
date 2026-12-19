#include "HouseGameInstance.h"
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
    const FString PrototypeVersion(TEXT("v9"));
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
}

void UHouseGameInstance::Init()
{
    Super::Init();
    GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::NetworkFailed);
    GEngine->OnTravelFailure().AddUObject(this, &ThisClass::TravelFailed);
    bUsingLan = FParse::Param(FCommandLine::Get(), TEXT("nosteam"));
    EnsureSteamInviteDelegate();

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
}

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
    Sessions = GetSessions();
    if (!Sessions || Sessions->GetNamedSession(NAME_GameSession))
    {
        LobbyStatus = Sessions ? TEXT("Leave your current session with F4 before joining.") : TEXT("Lobby service unavailable.");
        return;
    }

    Result.Session.SessionSettings.bUsesPresence = !bUsingLan;
    Result.Session.SessionSettings.bUseLobbiesIfAvailable = !bUsingLan;
    LobbyStatus = TEXT("Joining lobby...");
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
        LobbyStatus = bHostedLobbyPublic ? TEXT("Public lobby. Anyone can find and join it.") :
            TEXT("Private lobby. Friends, invitees, and players with the code can join.");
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
            Matchmaking->SetLobbyData(CSteamID(HostedSteamLobbyId), "HOUSE_OPEN_i", TCHAR_TO_UTF8(*Slots));
        }
    }
#endif
}

void UHouseGameInstance::OnInviteAccepted(bool bSuccess, int32, FUniqueNetIdPtr, const FOnlineSessionSearchResult& Result)
{
    if (!GetWorld() || GetWorld()->GetNetMode() != NM_Standalone)
    {
        return;
    }
    if (!bSuccess || !IsHouseLobby(Result))
    {
        LobbyStatus = TEXT("Invite expired, lobby full, or game builds differ.");
        return;
    }
    if (Operation == EOperation::Idle)
    {
        JoinResult(Result);
    }
    else if (Operation == EOperation::Searching || Operation == EOperation::ReadingFriends || Operation == EOperation::SearchingFriend)
    {
        PendingInvite = MakeShared<FOnlineSessionSearchResult>(Result);
    }
}

void UHouseGameInstance::LeaveLobby()
{
    if (Operation != EOperation::Idle)
    {
        return;
    }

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
        LobbyStatus = bUsingLan ? TEXT("Select a lobby to join.") : TEXT("Select a lobby to join, or enter a join code.");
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

    RecoverConnection(FString::Printf(TEXT("Join failed (%s). Press F2 to refresh."), LexToString(Result)));
}

void UHouseGameInstance::ConnectToLobby(const FString& Address)
{
    APlayerController* Player = GetFirstLocalPlayerController();
    if (!Player)
    {
        RecoverConnection(TEXT("Join failed. No local player found."));
        return;
    }
    Operation = EOperation::Connecting;
    LobbyStatus = TEXT("Connecting to the host...");
    Search.Reset();
    FriendLobbyIds.Reset();
    Player->ClientTravel(Address, TRAVEL_Absolute);
}

void UHouseGameInstance::LoadComplete(const float LoadTime, const FString& MapName)
{
    Super::LoadComplete(LoadTime, MapName);
    UWorld* World = GetWorld();
    if (!World) return;
    if (World->GetNetMode() == NM_Standalone)
    {
        bPendingMenuReturn = false;
    }
    EnsureSteamInviteDelegate();
    if (bOpeningHost)
    {
        bOpeningHost = false;
        UNetDriver* Driver = World->GetNetDriver();
        if (World->GetNetMode() != NM_ListenServer || !Driver ||
            (!bUsingLan && Driver->GetClass()->GetPathName() != TEXT("/Script/SteamSockets.SteamSocketsNetDriver")))
        {
            RecoverConnection(TEXT("Host connection driver unavailable. Reopen the game and try F1 again."));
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
        LobbyStatus = bUsingLan ? TEXT("House is open on LAN! Tell the kids to join.") :
            TEXT("Steam lobby is open. Friends can join or you can share the code.");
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

void UHouseGameInstance::NetworkFailed(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Reason)
{
    if ((World && World != GetWorld()) || Operation == EOperation::Recovering || bPendingMenuReturn)
    {
        return;
    }
    if (World && World->GetNetMode() == NM_Client)
    {
        const bool bInGame = Operation == EOperation::Idle;
        RecoverConnection(bInGame ? TEXT("Mom left the house (probably to get milk). Returning to lobby...") :
            FString::Printf(TEXT("Connection failed (%s). Returning to the lobby..."), ENetworkFailure::ToString(Type)), true);
    }
    else if (Operation == EOperation::Connecting || bOpeningHost)
    {
        const FString Message = Reason.Contains(TEXT("This lobby requires a current join code or a Steam invite."))
            ? TEXT("This lobby requires a current join code or a Steam invite.")
            : FString::Printf(TEXT("Connection failed (%s). Check the code or refresh the lobby list."), ENetworkFailure::ToString(Type));
        RecoverConnection(Message);
    }
}

void UHouseGameInstance::TravelFailed(UWorld* World, ETravelFailure::Type Type, const FString& Reason)
{
    if ((World && World != GetWorld()) || Operation == EOperation::Recovering || bPendingMenuReturn)
    {
        return;
    }
    if (World && World->GetNetMode() == NM_Client)
    {
        RecoverConnection(FString::Printf(TEXT("Map connection failed (%s). Returning to the lobby..."), ETravelFailure::ToString(Type)), true);
    }
    else if (Operation == EOperation::Connecting || bOpeningHost)
    {
        RecoverConnection(FString::Printf(TEXT("Map connection failed (%s). Press F2 to retry."), ETravelFailure::ToString(Type)));
    }
}

void UHouseGameInstance::RecoverConnection(const FString& Message, bool bReturnToLobby)
{
    bOpeningHost = false;
    FinishOperation();
    LobbyStatus = Message;
    bPendingMenuReturn = bReturnToLobby;
    UE_LOG(LogTemp, Warning, TEXT("Mom's Coming Home: %s"), *Message);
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
    if (!bPendingMenuReturn || !World)
    {
        return;
    }
    if (World->GetNetMode() == NM_Standalone)
    {
        bPendingMenuReturn = false;
        return;
    }
    World->GetTimerManager().ClearTimer(MenuReturnTimer);
    World->GetTimerManager().SetTimer(MenuReturnTimer, this, &ThisClass::ReturnToMenu, 0.35f, false);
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
    if (SessionName != NAME_GameSession || (Operation != EOperation::Leaving && Operation != EOperation::Recovering))
    {
        return;
    }
    const bool bRecovering = Operation == EOperation::Recovering;
    FinishOperation();
    if (bSuccess)
    {
        HostedSteamLobbyId = 0;
        HostedLobbyCode.Reset();
        bHostedLobbyPublic = false;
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

TArray<FString> UHouseGameInstance::GetLobbyNames() const
{
    TArray<FString> Names;
    if (Search && Search->SearchState == EOnlineAsyncTaskState::Done)
    {
        for (const FOnlineSessionSearchResult& Result : Search->SearchResults)
        {
            Names.Add(FString::Printf(TEXT("%s   %d open"), *Result.Session.OwningUserName, GetOpenSlots(Result.Session)));
        }
    }
    return Names;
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

void UHouseGameInstance::OpenHouse(bool bListen)
{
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
        case EOperation::SearchingFriend: Sessions->ClearOnFindFriendSessionCompleteDelegate_Handle(LocalUser, Delegate); break;
        case EOperation::Joining: Sessions->ClearOnJoinSessionCompleteDelegate_Handle(Delegate); break;
        case EOperation::Recovering:
        case EOperation::Leaving: Sessions->ClearOnDestroySessionCompleteDelegate_Handle(Delegate); break;
        default: break;
        }
    }
    Delegate.Reset();
    Sessions.Reset();
    Operation = EOperation::Idle;
}

void UHouseGameInstance::Shutdown()
{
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
