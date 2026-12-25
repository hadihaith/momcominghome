#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"

class APlayerController;
class APlayerState;

enum class EHouseKidStatus : uint8
{
    Free, Down, Carried, Caged
};

/** One dot in the row under the clock. */
struct FHouseKidPip
{
    int32 PlayerId = 0;
    uint8 ColorIndex = 255;
    EHouseKidStatus Status = EHouseKidStatus::Free;
    bool bMe = false;
};

enum class EHouseClockMood : uint8
{
    Calm, Warning, Critical
};

/** Anything temporary that is happening to the local player. Each one has a pill while it lasts. */
enum class EHouseEffect : uint8
{
    Down, Grounded, Stunned, Lego, Stink, Grace, Sugar, Prank, Crash, Robbing, Nose, Giggle, Carrying, Tiptoe, Count
};

struct FHouseEffectState
{
    bool bOn = false;
    /** Flashing: do something now. */
    bool bUrgent = false;
    /** Changes the wording: fumbling the slipper, or a locked disguise. */
    bool bVariant = false;
    float Seconds = 0.f;
    float Ratio = 0.f;
};

struct FHouseVoiceChip
{
    int32 PlayerId = 0;
    uint8 ColorIndex = 255;
    bool bMom = false;
    bool bMe = false;
    float Level = 0.f;
    const APlayerState* Player = nullptr;
};

/**
 * Everything the gameplay HUD shows this frame, read from replicated state on this machine. No text and no Slate, so it
 * costs no allocations and tests can read it on every player's world.
 */
struct FHouseHudView
{
    static constexpr int32 EffectCount = static_cast<int32>(EHouseEffect::Count);

    /** False on the home screen, in the lobby and on the victory screen. */
    bool bVisible = false;
    EHousePhase Phase = EHousePhase::Lobby;
    EHouseMatchMode Mode = EHouseMatchMode::Classic;
    /** Mom, or one of her tattletales. */
    bool bMomSide = false;
    bool bMom = false;
    bool bWaiting = false;
    /** Mom while the kids hide, unless she is out on the porch, and the kids while she looks round the house. */
    bool bBlackout = false;
    /** House Boot Camp: no clock, no score and no round announcements. */
    bool bPractice = false;
    /** Holding TAB, for the mode's score and the running event. */
    bool bPeek = false;

    float SecondsLeft = 0.f;
    EHouseClockMood Mood = EHouseClockMood::Calm;
    bool bOverdrive = false;

    /** In a fixed order, so a pip never changes places while its kid is in the house. */
    TArray<FHouseKidPip, TInlineAllocator<8>> Kids;
    int32 CookiesStolen = 0;
    int32 Tattletales = 0;
    /** Midnight Snack Run: eaten so far, and how many it takes. */
    int32 SnacksEaten = 0;
    int32 SnacksWanted = 0;
    /** My own tummy, for nobody else to see: seconds until it gives me away, or -1 while all is well. */
    float HungerSeconds = -1.f;

    EHouseChaosEvent Event = EHouseChaosEvent::None;
    float EventSeconds = 0.f;

    FHouseEffectState Effects[EffectCount];
    /** Carried by Mom: shown beside the cry and fart keys rather than with the other effects. */
    bool bCarried = false;
    TArray<FHouseVoiceChip, TInlineAllocator<8>> Voices;
    /** Over whose shoulder a waiting player or a kid in the playpen is looking, or null for the house camera and the kid's own eyes. */
    const APlayerState* Spectated = nullptr;
    /** In the playpen, on their feet and free to toss toys. */
    bool bCaged = false;
    /** There is a friend to look in on. */
    bool bCanWatchTeam = false;
    /** Somebody is at the lock this very moment. */
    bool bRescueInProgress = false;
    /** On a guest's machine, how long since the host was last heard from. 0 on the host and offline. */
    float HostSilenceSeconds = 0.f;

    const FHouseEffectState& Get(const EHouseEffect Effect) const { return Effects[static_cast<int32>(Effect)]; }
    const FHouseKidPip* FindKid(int32 PlayerId) const;

    /** In Boot Camp TAB skips a step instead. */
    static bool IsPeeking(const APlayerController& Player);
    /** Reads everything again. */
    void Update(const APlayerController& Player);

private:
    FHouseEffectState& At(const EHouseEffect Effect) { return Effects[static_cast<int32>(Effect)]; }
    void Set(EHouseEffect Effect, float Seconds, float Total, bool bUrgent = false, bool bVariant = false);
    void ReadPlayers(const APlayerController& Player);
    void ReadKidEffects(const class AHouseHider& Kid, double ServerNow);
    void ReadMomEffects(const class AHouseSeeker& Mom, double ServerNow);
};
