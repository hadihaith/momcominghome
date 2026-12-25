#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"

class AController;
class AHousePlayerState;
class APlayerState;

/** Something a bot can hear. Each has its own reach, about how far off a person makes it out. */
enum class EHouseNoise : uint8
{
    Footsteps, Rustle, Sneeze, Fart, Cry, Squeak, ToySqueak, LockChime, LockAlarm, Crunch, Appliance, Phone,
    /** A nanny cam going off. Mom has the receiver on her, so she hears it anywhere, and kids never do. */
    CamPing,
    /** A door latch being picked. */
    Latch,
    /** An empty stomach, and the refrigerator door. */
    Rumble, Larder,
    /** Footprints: nothing to hear, but a lead all the same. */
    Tracks
};

struct FHouseNoise
{
    EHouseNoise Kind = EHouseNoise::Footsteps;
    FVector Where = FVector::ZeroVector;
    /** Whoever or whatever made it: a kid, a hiding spot, an appliance. */
    TWeakObjectPtr<AActor> Source;
};

/** How good a bot is at everything it does. */
struct FHouseBotSkill
{
    // Kids.
    float HoldSneeze;
    float DodgeChance;
    float RollReaction;
    float LockStepSeconds;
    float LockMistake;
    float PanicFart;
    float BaitChance;
    /** Kids stay clear of a playpen that Mom has been seen near this recently. */
    float RescueNerveSeconds;
    // Mom.
    float ThrowReaction;
    float AimErrorDegrees;
    float WildThrowChance;
    float LeadShare;
    float ThrowRange;
    float RicochetChance;
    float ScanSeconds;
    /** How far off the mark she takes a noise to be. */
    float HearingBlur;
};

namespace HouseBots
{
    /** Bots fill a house up to here. Past it they make way for people. */
    inline constexpr int32 FullHouse = 6;
    /** As many bodies as the level has starts for kids. */
    inline constexpr int32 MostPlayers = 8;
    /** Bots notice, decide and change their minds this often, each at its own moment. */
    inline constexpr float ThinkSeconds = 0.1f;
    /** A person has to have walked this far in a round with bots before its win counts for an achievement. */
    inline constexpr float TookPartDistance = 3000.f;
    /** In front of every AI player's name. */
    inline constexpr const TCHAR* NameTag = TEXT("[BOT] ");
    inline constexpr const TCHAR* MomName = TEXT("[BOT] Mama Rosa");

    const FHouseBotSkill& GetSkill(EHouseBotSkill Skill);
    const TCHAR* GetSkillName(EHouseBotSkill Skill);
    const TCHAR* GetRolesName(EHouseRolePreference Roles);
    /** The first name nobody in the house goes by. */
    FString PickName(const UWorld& World);

    bool IsBot(const AController* Player);
    /** People, not bots, on any machine. */
    int32 CountHumans(const UWorld* World, const APlayerState* Leaving = nullptr);
    /** Server: people and bots alike, everybody who takes part. */
    TArray<AController*, TInlineAllocator<16>> GetPlayers(const UWorld& World, const AController* Leaving = nullptr);

    float GetReach(EHouseNoise Noise);
    /** How far a sound at To has to travel to From, with floors in the way. */
    double GetEarshot(const FVector& From, const FVector& To);
    /** Server: lets every bot within reach hear it. */
    void MakeNoise(const AActor& Source, const FVector& Where, EHouseNoise Noise);

    /** Game-thread milliseconds that all bots together took to notice, decide and steer, averaged over recent frames. */
    float GetMilliseconds();
    /** Adds up one bot's share of the current frame. */
    struct FCost
    {
        FCost();
        ~FCost();
        uint64 StartedAt;
    };
}
