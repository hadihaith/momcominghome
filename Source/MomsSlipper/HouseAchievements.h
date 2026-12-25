#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HouseAchievements.generated.h"

class APlayerState;
struct FHouseRulesConfig;

/** In the order of the Steamworks spec sheet, Docs/STEAMWORKS_PORTAL_SETUP.md. */
enum class EHouseAchievement : uint8
{
    BootCamp, FirstWinKid, FirstWinMom, BankShot, LongSnipe, ClutchRescue, BuzzerSave, IronNostrils, Bamboozler,
    LegoTrap, FaceFart, DodgeMaster, SugarEscape, ChuteTrampoline, CookieHeist, PropSurvivor, VoiceStar, FlawlessMom, OscarSleeper, Count
};

struct FHouseAchievementInfo
{
    /** The API name in Steamworks, and in DefaultEngine.ini's Achievement_N_Id lines. */
    const TCHAR* Id;
    const TCHAR* Name;
    const TCHAR* Description;
    /** Steam shows hidden ones as "???" until unlocked. */
    bool bHidden;
};

namespace HouseAchievements
{
    inline constexpr int32 Count = static_cast<int32>(EHouseAchievement::Count);
    /** How far a slipper must fly to count as a snipe. */
    inline constexpr double SnipeDistance = 1200.0;
    /** A kid at three quarters of full speed or more is sprinting. */
    inline constexpr double SprintSpeed = 450.0;
    /** "Not On My Watch": a jailbreak with this little time left. */
    inline constexpr float BuzzerSeconds = 30.f;
    inline constexpr int32 NostrilSneezes = 3;
    /** "Grounded Forever": the hunt is over this quickly, with nobody broken out. */
    inline constexpr int32 FlawlessSeconds = 90;
    /** Mom this close at some point during a sugar rush makes it a chase. */
    inline constexpr double ChaseDistance = 800.0;

    const FHouseAchievementInfo& GetInfo(EHouseAchievement Achievement);
    /** House Boot Camp only ever earns "House Trained"; everything else needs a real match with other players. */
    bool IsAllowedIn(EHouseAchievement Achievement, const UWorld* World);
    /** Feats that easy house rules would give away need rules at least as hard as usual for that side. Tricks count under any. */
    bool IsEarnedUnder(EHouseAchievement Achievement, const FHouseRulesConfig& Rules);
    /** Server: unlocks an achievement on that player's own machine, where their Steam account is. */
    void Award(const APlayerState* Player, EHouseAchievement Achievement);
}

/**
 * Every achievement, unlocked once. Steam is asked what is already unlocked when the game starts, and the answer and
 * every unlock are kept in GameUserSettings.ini too, so nothing is ever written to Steam twice. In Play In Editor,
 * with -nosteam and on the Spacewar test app, where these achievements do not exist, a toast in the corner shows the
 * unlock instead.
 */
UCLASS()
class UHouseAchievementSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static UHouseAchievementSubsystem* Get(const UObject* WorldContext);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** True only the first time. Refused outside a match, or in House Boot Camp, by HouseAchievements::IsAllowedIn. */
    bool Unlock(EHouseAchievement Achievement);
    bool IsUnlocked(EHouseAchievement Achievement) const { return Unlocked[static_cast<int32>(Achievement)]; }
    /** Unlocks are written to Steam, which shows its own pop-up, rather than shown with the toast. */
    bool UsesSteam() const;
    /** How many toasts this session has put up. */
    int32 GetToastCount() const { return ToastCount; }

#if WITH_DEV_AUTOMATION_TESTS
    /** Forgets an unlock, here and in GameUserSettings.ini. */
    void ForgetForTest(EHouseAchievement Achievement);
#endif

private:
    void LoadSaved();
    void Save() const;
    void QuerySteam();
    void WriteToSteam(EHouseAchievement Achievement);
    void ShowToast(EHouseAchievement Achievement);

    bool Unlocked[HouseAchievements::Count] = {};
    bool bSteamQueried = false;
    bool bSteamQuerying = false;
    int32 ToastCount = 0;
};
