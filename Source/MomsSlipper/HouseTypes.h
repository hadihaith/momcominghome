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

UENUM(BlueprintType)
enum class EHidingSpotState : uint8
{
    Empty, Entering, Occupied, Exiting, FlushedOpen, CheckedEmpty
};

UENUM(BlueprintType)
enum class EHidingSpotArchetype : uint8
{
    Auto, HingedDoor, SlidingCurtain, LiftLid, UnderCover
};

UENUM(BlueprintType)
enum class EHidingSpotEvent : uint8
{
    None, Enter, Exit, SneezeSuppress, SneezeFail, RestlessTell, MomCheckStart, MomCheckEmpty, FlushedSlipper, FlushedManual, Fart
};

UENUM()
enum class EHouseSlipperImpact : uint8
{
    None, KidBonk, SpotFlush, SpotEmpty, Bounce, PropHit
};

namespace HouseSlipperTuning
{
    inline constexpr float BaseThrowSpeed = 1900.f;
    inline constexpr float ChargedThrowSpeed = 2450.f;
    inline constexpr float BaseGravityScale = 0.42f;
    inline constexpr float ChargedGravityScale = 0.22f;
    inline constexpr float MaxChargeSeconds = 0.45f;
    inline constexpr float HitCooldownSeconds = 0.55f;
    inline constexpr uint8 MaxLethalBounces = 1;
    inline constexpr uint8 MaxTotalBounces = 2;
    inline constexpr float MinLethalSpeedSq = 380.f * 380.f;
    inline constexpr float DodgeRollIFrameSeconds = 0.24f;
}

UENUM()
enum class EHouseMantleTier : uint8
{
    None, LowVault, HighMantle
};

namespace HouseMovementTuning
{
    inline constexpr float CoyoteTime = 0.12f;
    inline constexpr float JumpBufferTime = 0.12f;
    inline constexpr float LowVaultMinHeight = 30.f;
    inline constexpr float LowVaultMaxHeight = 62.f;
    inline constexpr float HighMantleMaxHeight = 118.f;
    inline constexpr float AirMantleMinHeight = 10.f;
    inline constexpr float LowVaultDuration = 0.25f;
    inline constexpr float HighMantleDuration = 0.40f;
    inline constexpr float DodgeRollDuration = 0.52f;
    inline constexpr float DodgeRollCooldown = 2.5f;
    inline constexpr float DodgeRollCancelFraction = 0.75f;
    inline constexpr float DodgeRollStartSpeed = 520.f;
    inline constexpr float BaseCameraFov = 90.f;
    inline constexpr float BurstCameraFovBoost = 5.f;
}

namespace HouseHidingTiming
{
    inline constexpr float EnterDuration = 0.30f;
    inline constexpr float ExitDuration = 0.24f;
    inline constexpr float MomCheckWindup = 0.35f;
    inline constexpr float MomCheckEmptyRecovery = 0.60f;
    inline constexpr float FlushedOpenDuration = 1.60f;
    inline constexpr float EmptyCheckFlashDuration = 0.60f;
    inline constexpr float PeekCameraBlend = 0.25f;
    inline constexpr float PeekExitBlend = 0.22f;
    inline constexpr float PeekMaxYawDeg = 35.f;
    inline constexpr float PeekMaxPitchDeg = 15.f;
    inline constexpr float RestlessStartSeconds = 20.f;
    inline constexpr float RestlessIntervalSeconds = 4.5f;
    inline constexpr float SneezeAlertDuration = 3.2f;
    inline constexpr float BustedBannerDuration = 1.5f;
}

namespace HouseFartTuning
{
    inline constexpr float CooldownSeconds = 9.0f;
    inline constexpr float StinkCloudSeconds = 2.5f;
    inline constexpr float StinkCloudRadius = 160.f;
    inline constexpr float StinkCloudHeight = 220.f;
    /** "Stink Stagger": Mom walks at 70% speed for this long. */
    inline constexpr float MomSlowMultiplier = 0.70f;
    inline constexpr float MomSlowSeconds = 2.0f;
    /** Mom fumbles the slipper and cannot charge or throw for this long. */
    inline constexpr float ThrowFumbleSeconds = 0.8f;
    /** After a stagger ends Mom shrugs off stink for this long, so kids cannot stun-lock her. */
    inline constexpr float MomImmunitySeconds = 4.0f;
    inline constexpr float PitchMin = 0.92f;
    inline constexpr float PitchMax = 1.08f;
    inline constexpr float ReplayWindowSeconds = 1.5f;
}

namespace HouseCryTuning
{
    inline constexpr float FadeInSeconds = 0.08f;
    inline constexpr float FadeOutSeconds = 0.25f;
    /** A carried kid's click-to-cry: minimum time between bursts, and how long the tears keep flying. */
    inline constexpr float BurstCooldownSeconds = 1.5f;
    inline constexpr float BurstSeconds = 1.4f;
}

/** What a foot landed on. Read from StepSurface.* actor tags (Scripts/tag_step_surfaces.py). */
enum class EHouseStepSurface : uint8
{
    Wood, Carpet, Tile, Stairs
};

/** How a character's footsteps sound at its current speed. */
struct FHouseStepProfile
{
    float StrideDistance = 110.f;
    float Volume = 0.4f;
    float Pitch = 1.f;
};

namespace HouseFootstepTuning
{
    /** Mom is heard across the house, muffled through walls and floors; kids only up close. */
    inline constexpr float MomInnerRadius = 450.f;
    inline constexpr float MomFalloff = 3400.f;
    inline constexpr float KidInnerRadius = 200.f;
    inline constexpr float KidFalloff = 1500.f;
    inline constexpr float OcclusionLowPassHz = 900.f;
    inline constexpr float OcclusionVolume = 0.42f;
    inline constexpr float CrouchVolume = 0.11f;
}

namespace HousePlaypenGeometry
{
    inline constexpr double RailTop = 244.0;
}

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

namespace HouseRoundEndTiming
{
    inline constexpr float ClimaxHoldSeconds = 0.80f;
    inline constexpr float ClimaxTotalSeconds = 1.25f;
    inline constexpr float ClimaxMinDilation = 0.25f;
    inline constexpr float CameraBlendSeconds = 0.60f;
    inline constexpr float AwardStaggerSeconds = 0.15f;
    inline constexpr float AwardBaseDelaySeconds = 0.35f;
    inline constexpr float DefaultResultsSeconds = 15.0f;
}

UENUM(BlueprintType)
enum class EHouseAwardId : uint8
{
    None,
    SlipperSniper,
    MasterJailbreaker,
    GhostOfLivingRoom,
    AgentOfChaos,
    IronNostrils,
    SpeedySweeper,
    LastKidStanding,
    HouseMvp
};

USTRUCT(BlueprintType)
struct FHouseAward
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    EHouseAwardId Id = EHouseAwardId::None;

    UPROPERTY(BlueprintReadOnly)
    FString Title;

    UPROPERTY(BlueprintReadOnly)
    FString WinnerName;

    UPROPERTY(BlueprintReadOnly)
    FString StatLine;

    UPROPERTY(BlueprintReadOnly)
    bool bMomAward = false;
};

USTRUCT(BlueprintType)
struct FHousePlayerSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int32 PlayerId = 0;

    UPROPERTY(BlueprintReadOnly)
    FString PlayerName;

    UPROPERTY(BlueprintReadOnly)
    EHouseRole Role = EHouseRole::Waiting;

    UPROPERTY(BlueprintReadOnly)
    bool bDetained = false;

    UPROPERTY(BlueprintReadOnly)
    int32 SlipperBonks = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 KidsRescued = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 PropsYeeted = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 SneezesSuppressed = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 SecondsSurvived = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 SecondsHidden = 0;
};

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

    UPROPERTY(BlueprintReadOnly)
    bool bMomWon = false;

    UPROPERTY(BlueprintReadOnly)
    int32 RoundDurationSeconds = 0;

    UPROPERTY(BlueprintReadOnly)
    FString ClimaxBanner;

    UPROPERTY(BlueprintReadOnly)
    double ResultsStartedAt = 0.0;

    UPROPERTY(BlueprintReadOnly)
    bool bAutoReturnPaused = false;

    UPROPERTY(BlueprintReadOnly)
    bool bAutoRotateMom = false;

    UPROPERTY(BlueprintReadOnly)
    TArray<FHouseAward> Awards;

    UPROPERTY(BlueprintReadOnly)
    TArray<FHousePlayerSummary> RosterSummary;
};
