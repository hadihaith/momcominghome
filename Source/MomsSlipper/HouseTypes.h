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

namespace HousePlaypenTiming
{
    inline constexpr float Knockdown = 20.f;
    inline constexpr float Lift = 0.68f;
    inline constexpr float Place = 0.70f;
    inline constexpr float GateRise = 0.26f;
    inline constexpr float Rescue = 0.53f;
    inline constexpr float Wriggle = 0.47f;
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
