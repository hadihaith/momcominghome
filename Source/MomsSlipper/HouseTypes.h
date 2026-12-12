#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.generated.h"

UENUM(BlueprintType)
enum class EHousePhase : uint8
{
    Lobby, Glance, Chaos, Hunt, Results
};

UENUM(BlueprintType)
enum class EHouseRole : uint8
{
    Waiting, Hider, Seeker
};

UENUM(BlueprintType)
enum class EHouseVoice : uint8
{
    Open, Muffled, Echo
};

UENUM()
enum class EHouseDetention : uint8
{
    Free, Downed, Carried, Caged
};

UENUM()
enum class EPlaypenLockState : uint8
{
    Idle, ShowingCues, AwaitingInput, CooldownPenalty, UnlockedBurst
};

namespace HousePlaypenTiming
{
    inline constexpr float Knockdown = 20.f;
    inline constexpr float Lift = 0.68f;
    inline constexpr float Place = 0.70f;
    inline constexpr float GateRise = 0.26f;
    inline constexpr float Rescue = 0.53f;
    inline constexpr float Wriggle = 0.47f;
    inline constexpr float CueOnSeconds = 0.45f;
    inline constexpr float CueGapSeconds = 0.18f;
    inline constexpr float CueStepSeconds = CueOnSeconds + CueGapSeconds;
    inline constexpr float InputWindowSeconds = 8.0f;
    inline constexpr float WrongCooldownSeconds = 1.5f;
    inline constexpr float UnlockBurstSeconds = 2.2f;
    inline constexpr float JailbreakGrace = 2.25f;
    inline constexpr float JailbreakSpeedMultiplier = 1.28f;
    inline constexpr float CarryForward = 19.f;
    inline constexpr float CarryUp = 14.f;
}

USTRUCT(BlueprintType)
struct FHouseRound
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    EHousePhase Phase = EHousePhase::Lobby;

    UPROPERTY(BlueprintReadOnly)
    double EndsAt = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 HidersRemaining = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 MomWins = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 KidsWins = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 RoundNumber = 0;

    UPROPERTY(BlueprintReadOnly)
    FString Result;

    UPROPERTY(BlueprintReadOnly)
    FString LastEvent;

    UPROPERTY(BlueprintReadOnly)
    double LastEventUntil = 0;
};
