#include "HouseAchievements.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "HouseController.h"
#include "HouseGameState.h"
#include "HouseRulesConfig.h"
#include "HouseSteam.h"
#include "HouseToast.h"
#include "HouseTutorial.h"
#include "Interfaces/OnlineAchievementsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "OnlineStats.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"

namespace HouseAchievementSave
{
    constexpr TCHAR Section[] = TEXT("/Script/MomsSlipper.Achievements");
    constexpr TCHAR Key[] = TEXT("Unlocked");
}

const FHouseAchievementInfo& HouseAchievements::GetInfo(const EHouseAchievement Achievement)
{
    static const FHouseAchievementInfo Table[] = {
        {TEXT("ACH_BOOT_CAMP"), TEXT("House Trained"), TEXT("Complete the Interactive Tutorial."), false},
        {TEXT("ACH_FIRST_WIN_KID"), TEXT("Past Bedtime"), TEXT("Survive a full round and win as a Kid."), false},
        {TEXT("ACH_FIRST_WIN_MOM"), TEXT("Lights Out"), TEXT("Lock every Kid in the Playpen to win as Mom."), false},
        {TEXT("ACH_BANK_SHOT"), TEXT("Geometry Mom"), TEXT("Bonk a Kid with a Tactical Slipper after it bounces off a wall or furniture."), false},
        {TEXT("ACH_LONG_SNIPE"), TEXT("Sniper Chancla"), TEXT("Bonk a sprinting Kid from over 12 meters away."), false},
        {TEXT("ACH_CLUTCH_RESCUE"), TEXT("Master Jailbreaker"), TEXT("Crack the Lullaby Lock and free 2 or more Kids at once."), false},
        {TEXT("ACH_BUZZER_SAVE"), TEXT("Not On My Watch"), TEXT("Free a Kid from the Playpen in the final 30 seconds."), false},
        {TEXT("ACH_IRON_NOSTRILS"), TEXT("Iron Nostrils"), TEXT("Hold in 3 sneezes inside hiding spots in one round without getting busted."), false},
        {TEXT("ACH_BAMBOOZLER"), TEXT("Bamboozled!"), TEXT("Trick Mom into checking or slipper-hitting your Decoy Plushie."), false},
        {TEXT("ACH_LEGO_TRAP"), TEXT("War Crime"), TEXT("Make Mom step on your Lego patch."), true},
        {TEXT("ACH_FACE_FART"), TEXT("Biological Warfare"), TEXT("Catch Mom in a Fart Cloud, or fart while she carries you."), true},
        {TEXT("ACH_DODGE_MASTER"), TEXT("Untouchable Toddler"), TEXT("Dodge Roll through an incoming Tactical Slipper."), false},
        {TEXT("ACH_SUGAR_ESCAPE"), TEXT("Zoomies!"), TEXT("Eat Candy for a Sugar Rush and escape a chase without getting bonked."), false},
        {TEXT("ACH_CHUTE_TRAMPOLINE"), TEXT("Parkour Prodigy"), TEXT("Ride the Laundry Chute or bounce on the Backyard Trampoline in a match."), false},
        {TEXT("ACH_COOKIE_HEIST"), TEXT("Cookie Monster"), TEXT("Win a round of Cookie Heist as the Kids."), false},
        {TEXT("ACH_PROP_SURVIVOR"), TEXT("Nothing But a Lamp"), TEXT("Survive an entire round of Toy Prop Hunt as a Kid."), false},
        {TEXT("ACH_VOICE_STAR"), TEXT("Soundboard Gremlin"), TEXT("Record a Custom Mic Clip in the lobby and hear it in a match."), false},
        {TEXT("ACH_FLAWLESS_MOM"), TEXT("Grounded Forever"), TEXT("Win as Mom in under 90 seconds without a single Playpen Jailbreak."), true},
        {TEXT("ACH_OSCAR_SLEEPER"), TEXT("Oscar-Winning Sleeper"), TEXT("Fool Mom into checking your bed and walking away convinced you're asleep."), false},
    };
    static_assert(UE_ARRAY_COUNT(Table) == Count);
    return Table[FMath::Clamp(static_cast<int32>(Achievement), 0, Count - 1)];
}

bool HouseAchievements::IsAllowedIn(const EHouseAchievement Achievement, const UWorld* World)
{
    if (!World)
    {
        return false;
    }
    if (UHouseTutorialDirector::Get(World) || Achievement == EHouseAchievement::BootCamp)
    {
        return Achievement == EHouseAchievement::BootCamp;
    }
    // A real match: a listen server with its clients, never the home screen on its own, and not the warm-up lobby.
    const AHouseGameState* State = World->GetGameState<AHouseGameState>();
    return World->GetNetMode() != NM_Standalone && !(State && State->Round.Phase == EHousePhase::Lobby) && IsEarnedUnder(Achievement, HouseRules::Get(World));
}

bool HouseAchievements::IsEarnedUnder(const EHouseAchievement Achievement, const FHouseRulesConfig& Rules)
{
    switch (Achievement)
    {
    case EHouseAchievement::FlawlessMom:
    case EHouseAchievement::LongSnipe:
        return Rules.IsStandardOrHarderForMom();
    case EHouseAchievement::ClutchRescue:
    case EHouseAchievement::BuzzerSave:
    case EHouseAchievement::DodgeMaster:
    case EHouseAchievement::SugarEscape:
    case EHouseAchievement::PropSurvivor:
        return Rules.IsStandardOrHarderForKids();
    default:
        return true;
    }
}

void HouseAchievements::Award(const APlayerState* Player, const EHouseAchievement Achievement)
{
    AHouseController* Owner = Player ? Cast<AHouseController>(Player->GetOwner()) : nullptr;
    if (Owner && Owner->HasAuthority() && IsAllowedIn(Achievement, Owner->GetWorld()))
    {
        Owner->ClientUnlockAchievement(static_cast<uint8>(Achievement));
    }
}

UHouseAchievementSubsystem* UHouseAchievementSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
    return Instance ? Instance->GetSubsystem<UHouseAchievementSubsystem>() : nullptr;
}

void UHouseAchievementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UHouseToastSubsystem>();
    LoadSaved();
    QuerySteam();
}

bool UHouseAchievementSubsystem::Unlock(const EHouseAchievement Achievement)
{
    if (IsUnlocked(Achievement) || !HouseAchievements::IsAllowedIn(Achievement, GetGameInstance()->GetWorld()))
    {
        return false;
    }
    Unlocked[static_cast<int32>(Achievement)] = true;
    Save();
    if (UsesSteam())
    {
        // Until Steam has said what is already unlocked, the write waits for its answer. Steam may have signed in late.
        if (bSteamQueried) { WriteToSteam(Achievement); }
        else { QuerySteam(); }
    }
    else
    {
        ShowToast(Achievement);
    }
    return true;
}

bool UHouseAchievementSubsystem::UsesSteam() const
{
    // The Spacewar test app has none of these achievements, so they would only fail there.
    return !GIsEditor && !FParse::Param(FCommandLine::Get(), TEXT("nosteam")) && HouseSteam::IsReady() &&
        HouseSteam::GetAppId() != HouseSteam::TestAppId;
}

void UHouseAchievementSubsystem::LoadSaved()
{
    FString Saved;
    if (GConfig && GConfig->GetString(HouseAchievementSave::Section, HouseAchievementSave::Key, Saved, GGameUserSettingsIni))
    {
        TArray<FString> Ids;
        Saved.ParseIntoArray(Ids, TEXT(","));
        for (int32 Index = 0; Index < HouseAchievements::Count; ++Index)
        {
            Unlocked[Index] = Ids.Contains(HouseAchievements::GetInfo(static_cast<EHouseAchievement>(Index)).Id);
        }
    }
}

void UHouseAchievementSubsystem::Save() const
{
    if (!GConfig)
    {
        return;
    }
    TArray<FString> Ids;
    for (int32 Index = 0; Index < HouseAchievements::Count; ++Index)
    {
        if (Unlocked[Index]) { Ids.Add(HouseAchievements::GetInfo(static_cast<EHouseAchievement>(Index)).Id); }
    }
    GConfig->SetString(HouseAchievementSave::Section, HouseAchievementSave::Key, *FString::Join(Ids, TEXT(",")), GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void UHouseAchievementSubsystem::QuerySteam()
{
    IOnlineSubsystem* Steam = UsesSteam() ? IOnlineSubsystem::Get(STEAM_SUBSYSTEM) : nullptr;
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    const IOnlineAchievementsPtr Achievements = Steam ? Steam->GetAchievementsInterface() : nullptr;
    const FUniqueNetIdPtr Player = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    if (!Achievements || !Player || bSteamQuerying)
    {
        return;
    }
    bSteamQuerying = true;
    Achievements->QueryAchievements(*Player, FOnQueryAchievementsCompleteDelegate::CreateWeakLambda(this, [this, Achievements](const FUniqueNetId& Id, const bool bSuccess)
    {
        bSteamQuerying = false;
        if (!bSuccess)
        {
            return;
        }
        TArray<FOnlineAchievement> Known;
        Achievements->GetCachedAchievements(Id, Known);
        bool SteamHas[HouseAchievements::Count] = {};
        for (const FOnlineAchievement& Each : Known)
        {
            for (int32 Index = 0; Index < HouseAchievements::Count; ++Index)
            {
                if (Each.Id == HouseAchievements::GetInfo(static_cast<EHouseAchievement>(Index)).Id && Each.Progress >= 100.0)
                {
                    SteamHas[Index] = true;
                }
            }
        }
        bSteamQueried = true;
        for (int32 Index = 0; Index < HouseAchievements::Count; ++Index)
        {
            // Earned while Steam was away: written now, once.
            if (Unlocked[Index] && !SteamHas[Index]) { WriteToSteam(static_cast<EHouseAchievement>(Index)); }
            Unlocked[Index] |= SteamHas[Index];
        }
        Save();
    }));
}

void UHouseAchievementSubsystem::WriteToSteam(const EHouseAchievement Achievement)
{
    IOnlineSubsystem* Steam = IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    const IOnlineAchievementsPtr Achievements = Steam ? Steam->GetAchievementsInterface() : nullptr;
    const FUniqueNetIdPtr Player = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    if (Achievements && Player)
    {
        FOnlineAchievementsWriteRef Write = MakeShared<FOnlineAchievementsWrite, ESPMode::ThreadSafe>();
        Write->SetFloatStat(HouseAchievements::GetInfo(Achievement).Id, 100.f);
        Achievements->WriteAchievements(*Player, Write);
    }
}

void UHouseAchievementSubsystem::ShowToast(const EHouseAchievement Achievement)
{
    ++ToastCount;
    if (UHouseToastSubsystem* Toasts = GetGameInstance()->GetSubsystem<UHouseToastSubsystem>())
    {
        const FHouseAchievementInfo& Info = HouseAchievements::GetInfo(Achievement);
        Toasts->Show({TEXT("ACHIEVEMENT UNLOCKED!"), Info.Name, Info.Description, EHouseIcon::Slipper, HouseHud::Gold});
    }
}

#if WITH_DEV_AUTOMATION_TESTS
void UHouseAchievementSubsystem::ForgetForTest(const EHouseAchievement Achievement)
{
    Unlocked[static_cast<int32>(Achievement)] = false;
    Save();
}
#endif
