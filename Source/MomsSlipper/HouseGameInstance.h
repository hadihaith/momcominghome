#pragma once

#include "Engine/GameInstance.h"
#include "Scalability.h"
#include "Engine/TimerHandle.h"
#include "Containers/Ticker.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "HouseSteam.h"
#include "HouseGameInstance.generated.h"

class FHouseLogoScreen;
class FOnlineSessionSearch;
enum class EHouseSentHome : uint8;
class UGameUserSettings;

/** Why a host turned a guest away who had neither a current code nor an invite. */
inline constexpr TCHAR HouseJoinCodeRefusal[] = TEXT("This lobby requires a current join code or a Steam invite.");

/** Why a host turned away somebody who was sent home before. The guest's own screen says the same. */
inline constexpr TCHAR HouseBanRefusal[] = TEXT("You were removed from that house.");

struct FHouseLobbyInfo
{
    FString HostName;
    int32 OpenSlots = 0;
    int32 MaxSlots = 8;
    int32 PingMs = 0;
    bool bFriendLobby = false;
};

UCLASS()
class UHouseGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:
    virtual void Init() override;
    virtual void Shutdown() override;
    virtual void LoadComplete(const float LoadTime, const FString& MapName) override;
    /** The game is still opening: the home screen is up, but the logos are in front of it. */
    bool IsBehindLogos() const;

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void HostLobby();

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void FindLobbies();

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void JoinLobby(int32 Index);

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void JoinLobbyWithCode(const FString& Code);

    /** Back to the home screen. A host tells everybody first, so their games leave at once instead of timing out. */
    UFUNCTION(BlueprintCallable, Category = "Lobby")
    void LeaveLobby();
    /** Quits the game; a host closes the house for everybody first. */
    void QuitToDesktop();
    /** A guest's host is closing the house: back to the home screen straight away. */
    void HostClosedSession();
    /** The host, or a vote, has sent this guest home. Unlike a drop, it says why. */
    void SentHome(EHouseSentHome Why);
    /** Stops a join that is on its way, and frees the lobby buttons. */
    void CancelJoin();
    /** How long a join may take before it is given up. */
    static constexpr double JoinWatchdogSeconds = 15.0;
    /** What a dropped connection or failed join means for the player, in their words. */
    static FString DescribeNetworkFailure(ENetworkFailure::Type Type, const FString& Reason);
    static FString DescribeTravelFailure(ETravelFailure::Type Type, const FString& Reason);
    bool IsRecoveringFromNetworkFailure() const { return bIsRecoveringFromNetworkFailure; }

    /** House Boot Camp, in a standalone house of its own. Only from the home screen. */
    void PlayTutorial();
    void LeaveTutorial();

    /** Steam's invite dialog, or a toast saying why it cannot open. */
    void InviteFriends();
    /** Remembers the lobby a "+connect_lobby <id>" on the command line names, to join once the house is ready. */
    void QueueBootLobby(const TCHAR* CommandLine);
    /** The lobby a friend's invite started the game for. 0 once it is joined or given up on. */
    uint64 GetPendingBootLobby() const { return PendingBootSteamLobbyId; }
    /** Why online play is off on this PC, for the home screen. Empty when Steam is fine, and on LAN. */
    const FString& GetSteamBanner() const { return SteamBanner; }
    /** Host: turns this player away for as long as the lobby is open, by account and by network address. A LAN has only the latter to go by. */
    void BanFromSession(const FUniqueNetIdRepl& Player, const FString& Address);
    bool IsBannedFromSession(const FUniqueNetIdRepl& Player, const FString& Address) const;
    /** Whether ShowSteamProfile has a profile to show: never on a LAN. */
    bool HasSteamProfile(const FUniqueNetIdRepl& Player) const;
    /** In the Steam overlay, or a toast saying why it cannot open. */
    void ShowSteamProfile(const FUniqueNetIdRepl& Player);
    /** On Steam, whether this player is on my friends list. Nobody is on a LAN. */
    static bool IsFriend(const FUniqueNetIdRepl& Player);
    UFUNCTION(Exec)
    void ToggleLobbyVisibility();
    bool IsHostedLobbyPublic() const { return bHostedLobbyPublic; }
    const FString& GetHostedLobbyCode() const { return HostedLobbyCode; }

    /** The resolution scale that goes with each quality preset, Low to Cinematic. */
    static constexpr float PresetResolutionScales[] = {70.f, 80.f, 90.f, 100.f, 100.f};
    /**
     * The preset every group is on, or INDEX_NONE for a mix. The engine's own version also wants its default resolution
     * scale, which is a separate option here and which is still 0 on a fresh install.
     */
    static int32 GetVideoPreset(const Scalability::FQualityLevels& Levels);
    /** Measures this PC and applies the best preset it runs smoothly. Takes a second or two. */
    static void ApplyRecommendedVideo(UGameUserSettings& Settings);
    /** Low and Medium use TAA, the others TSR. */
    void ChooseUpscaler(const Scalability::FQualityLevels& Levels);
    bool CanJoinHostedLobby(const FString& SteamAddress, const FString& Options) const;
    void UpdateHostedLobbySlots(int32 PlayerCount);
    FString GetLobbyStatus() const;
    bool IsLanPlay() const { return bUsingLan; }
    bool IsLobbyBusy() const { return Operation != EOperation::Idle; }
    bool IsHosting() const { return Operation == EOperation::Hosting || bOpeningHost; }
    bool IsSearching() const
    {
        return Operation == EOperation::Searching || Operation == EOperation::ReadingFriends ||
            Operation == EOperation::SearchingFriend;
    }
    bool IsJoining() const
    {
        return Operation == EOperation::Joining || Operation == EOperation::Connecting || Operation == EOperation::ResolvingInvite || bJoiningFriend;
    }
    int32 GetLobbyCount() const;
    bool IsOnlineServiceReady();
    TArray<FHouseLobbyInfo> GetLobbyInfos() const;

private:
    enum class EOperation
    {
        Idle, Hosting, UpdatingVisibility, Searching, ReadingFriends, SearchingFriend, ResolvingInvite, Joining, Connecting, Leaving, Recovering,
        /** A session left over from a drop is being destroyed before a new one is made or joined. */
        Clearing,
        /** A host is telling everybody the house is closing. */
        Closing
    };
    void NetworkFailed(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Reason);
    void TravelFailed(UWorld* World, ETravelFailure::Type Type, const FString& Reason);
    void RecoverConnection(const FString& Message, bool bReturnToLobby = false, const FString& Detail = FString());
    void ScheduleMenuReturn();
    void ReturnToMenu();
    void EnsureSteamInviteDelegate();
    IOnlineSessionPtr GetSessions();
    void FindSteamFriends();
    void OnFriendsRead(int32 LocalUser, bool bSuccess, const FString& ListName, const FString& Error);
    void FindNextFriendLobby();
    void OnFriendLobbyFound(int32 LocalUser, bool bSuccess, const TArray<FOnlineSessionSearchResult>& Results);
    void CompleteSearch();
    void JoinResult(FOnlineSessionSearchResult Result);
    void ConnectToLobby(const FString& Address);
    void OnInviteAccepted(bool bSuccess, int32 LocalUser, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& Result);
    /** A friend's lobby to join, from any screen: the home screen joins it, anywhere else is left first. */
    void AcceptInvite(const FOnlineSessionSearchResult& Result);
    /** "Lobby is full" and the like, on the status line and as a toast. */
    void InviteFailed(const FString& Problem);
    /** Finds the friend whose lobby the boot invite names, and that lobby. */
    void ResolveBootLobby();
    void OnBootLobbyFound(int32 LocalUser, bool bSuccess, const TArray<FOnlineSessionSearchResult>& Results);
    /** Everything a match leaves behind goes before the house is left for another: voice clips, menus, slow motion. */
    void LeaveForInvite();
    bool TickOnline(float DeltaSeconds);
    /** Joins the invite waiting for the home screen and Steam to be ready. */
    void TryPendingInvite();
    /** Rich presence, sent to Steam only when what friends would read changes. */
    void UpdatePresence();
    HouseSteam::FPresenceState DescribePresence();
    void CheckSteamAtStartup();
    void FinishOperation();
    void OnCreated(FName SessionName, bool bSuccess);
    void OnVisibilityUpdated(FName SessionName, bool bSuccess);
    void OnFound(bool bSuccess);
    void OnJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
    void OnDestroyed(FName SessionName, bool bSuccess);
    void OpenHouse(bool bListen);
    /** The rest of LeaveLobby, once a host's guests have been told. */
    void LeaveHouse();
    /**
     * Everything a lobby or a match can leave behind on this machine, gone: voice clips, slow motion, pause, menus,
     * the HUD and its input, and the rich presence. Reason, if any, is shown as a toast.
     */
    void ResetClientToCleanTitleState(const FString& Reason, const FString& Detail = FString());
    /** False, with a toast that ends in Advice, while the Steam overlay is switched off. */
    bool CanUseOverlay(const TCHAR* Problem, const TCHAR* Advice);
    /** Gives up the join on its way: the pending connection, the session and the waiting invite. */
    void AbortJoin(const FString& Message);
    /** Destroys a session left over from a drop, then runs Then. False, with Then not run, when there is none. */
    bool ClearStaleSession(TFunction<void()> Then);
    /** Tells every guest the house is closing, gives the message a moment to leave, then runs Then. */
    void CloseHouseForEveryone(TFunction<void()> Then);
    /** The lobby is over. The world wipes them as well when it goes, but that can take a few seconds. */
    void WipeVoiceClips() const;

    EOperation Operation = EOperation::Idle;
    IOnlineSessionPtr Sessions;
    IOnlineSessionPtr SteamInvites;
    TSharedPtr<FOnlineSessionSearch> Search;
    TSharedPtr<FOnlineSessionSearchResult> PendingInvite;
    TArray<FUniqueNetIdRef> FriendsToSearch;
    TSet<FString> FriendLobbyIds;
    /** Accounts and network addresses that may not come back to the lobby hosted now. */
    TSet<FString> SessionBannedPlayerIds;
    FDelegateHandle Delegate;
    FDelegateHandle InviteDelegate;
    FTimerHandle MenuReturnTimer;
    FString LobbyStatus;
    FString HostedLobbyCode;
    FString SteamBanner;
    FTSTicker::FDelegateHandle OnlineTicker;
    TSharedPtr<FHouseLogoScreen> Logos;
    TOptional<HouseSteam::FPresenceState> PublishedPresence;
    TFunction<void()> AfterSessionCleared;
    /** When the join on its way is given up, or 0. */
    double JoinDeadline = 0.0;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseLobbySlateTest;
    friend struct FHouseSteamTestAccess;
    friend struct FHouseRecoveryTestAccess;
    friend struct FHouseModerationTestAccess;
#endif
    uint64 PendingBootSteamLobbyId = 0;
    /** When the invite was first waited for, to give up on a lobby or a Steam sign-in that never comes. */
    double BootLobbyWaitStarted = 0.0;
    /** The house is loaded on its own, with nobody connected: the home screen, where invites are joined. */
    bool bHomeReady = false;
    /** An accepted invite waits for the home screen; the status says so meanwhile. */
    bool bJoiningFriend = false;
    /** The house is being left for an invite; set until the next map is in. */
    bool bLeavingForInvite = false;
    /** Set from the first sign of a drop until the home screen is back, so the engine's repeated failures recover once. */
    bool bIsRecoveringFromNetworkFailure = false;
    uint64 HostedSteamLobbyId = 0;
    bool bHostedLobbyPublic = false;
    bool bPublicSearchSucceeded = false;
    bool bUsingLan = false;
    bool bOpeningHost = false;
    bool bPendingMenuReturn = false;
};
