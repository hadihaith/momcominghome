#pragma once

#include "Engine/GameInstance.h"
#include "Scalability.h"
#include "Engine/TimerHandle.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "HouseGameInstance.generated.h"

class FOnlineSessionSearch;
class UGameUserSettings;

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

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void HostLobby();

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void FindLobbies();

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void JoinLobby(int32 Index);

    UFUNCTION(Exec, BlueprintCallable, Category = "Lobby")
    void JoinLobbyWithCode(const FString& Code);

    UFUNCTION(BlueprintCallable, Category = "Lobby")
    void LeaveLobby();

    void InviteFriends();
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
    FString GetLobbyStatus() const { return LobbyStatus; }
    bool IsLanPlay() const { return bUsingLan; }
    bool IsLobbyBusy() const { return Operation != EOperation::Idle; }
    bool IsHosting() const { return Operation == EOperation::Hosting || bOpeningHost; }
    bool IsSearching() const
    {
        return Operation == EOperation::Searching || Operation == EOperation::ReadingFriends ||
            Operation == EOperation::SearchingFriend;
    }
    bool IsJoining() const { return Operation == EOperation::Joining || Operation == EOperation::Connecting; }
    int32 GetLobbyCount() const;
    bool IsOnlineServiceReady();
    TArray<FString> GetLobbyNames() const;
    TArray<FHouseLobbyInfo> GetLobbyInfos() const;

private:
    enum class EOperation { Idle, Hosting, UpdatingVisibility, Searching, ReadingFriends, SearchingFriend, Joining, Connecting, Leaving, Recovering };
    void NetworkFailed(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Reason);
    void TravelFailed(UWorld* World, ETravelFailure::Type Type, const FString& Reason);
    void RecoverConnection(const FString& Message, bool bReturnToLobby = false);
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
    void FinishOperation();
    void OnCreated(FName SessionName, bool bSuccess);
    void OnVisibilityUpdated(FName SessionName, bool bSuccess);
    void OnFound(bool bSuccess);
    void OnJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
    void OnDestroyed(FName SessionName, bool bSuccess);
    void OpenHouse(bool bListen);

    EOperation Operation = EOperation::Idle;
    IOnlineSessionPtr Sessions;
    IOnlineSessionPtr SteamInvites;
    TSharedPtr<FOnlineSessionSearch> Search;
    TSharedPtr<FOnlineSessionSearchResult> PendingInvite;
    TArray<FUniqueNetIdRef> FriendsToSearch;
    TSet<FString> FriendLobbyIds;
    FDelegateHandle Delegate;
    FDelegateHandle InviteDelegate;
    FTimerHandle MenuReturnTimer;
    FString LobbyStatus;
    FString HostedLobbyCode;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseLobbySlateTest;
#endif
    uint64 HostedSteamLobbyId = 0;
    bool bHostedLobbyPublic = false;
    bool bPublicSearchSucceeded = false;
    bool bUsingLan = false;
    bool bOpeningHost = false;
    bool bPendingMenuReturn = false;
};
