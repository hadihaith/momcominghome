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

/**
 * Comedic emotes on keys 4 to 7. FloorFlop is a tantrum for kids and a finger-wag for Mom.
 * Toot is the lobby's X key: it only exists on the lobby stage. In a round, X is AHouseHider's real fart.
 */
UENUM(BlueprintType)
enum class EHouseEmote : uint8
{
    None, PointAndLaugh, FloorFlop, VictoryDance, SpinTPose, Toot
};

/** A player's latest emote. It lives on the player state, so it also works where there is no pawn (lobby, results). */
USTRUCT()
struct FHouseEmoteEvent
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseEmote Emote = EHouseEmote::None;

    /** Bumped for every press, so repeating the same emote replicates too. */
    UPROPERTY()
    uint8 Sequence = 0;

    /** Keeps players who join later from replaying old emotes. */
    UPROPERTY()
    double ServerTime = -100.0;
};

namespace HouseEmoteTuning
{
    /** Spam is the point, but not every frame. */
    inline constexpr float MinIntervalSeconds = 0.25f;
    /** Toots leave a cloud and a sound behind, so the lobby gets a little more air between them. */
    inline constexpr float TootIntervalSeconds = 1.1f;
    inline constexpr float StaleSeconds = 1.5f;
    inline constexpr float BlendInSeconds = 0.12f;
    inline constexpr float BlendOutSeconds = 0.18f;
    /** Moving or jumping drops the pose this fast. */
    inline constexpr float CancelSeconds = 0.06f;
}

namespace HouseVoiceTuning
{
    inline constexpr float MuffledLowPassHz = 850.f;
    inline constexpr float MuffledVolume = 0.58f;
    inline constexpr float EchoLowPassHz = 1700.f;
    inline constexpr float EchoVolume = 0.78f;
    inline constexpr float BabySemitones = 4.5f;
    /** Microphone amplitudes mapped to a still head and a full bob. */
    inline constexpr float QuietAmplitude = 0.02f;
    inline constexpr float LoudAmplitude = 0.35f;
    inline constexpr float PacketHoldSeconds = 0.2f;
    /** Full-volume bob: how far the head tips back, wags and swells, and how far the jaw drops. */
    inline constexpr float HeadBackDegrees = 15.f;
    inline constexpr float HeadWagDegrees = 8.f;
    inline constexpr float HeadSwell = 0.08f;
    inline constexpr float JawDegrees = 20.f;
    inline constexpr float BodyBobHeight = 2.6f;
}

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

/** House mischief: Lego spills, noisy appliances and squeaky toys. */
namespace HouseMischiefTuning
{
    inline constexpr int32 MinBuckets = 3;
    inline constexpr int32 MaxBuckets = 4;
    inline constexpr int32 MinToys = 3;
    inline constexpr int32 MaxToys = 4;

    inline constexpr float BucketRange = 200.f;
    inline constexpr float ApplianceRange = 240.f;
    /** Extra reach the server allows, because the kid keeps moving while the request travels. */
    inline constexpr float ServerRangeSlack = 70.f;

    inline constexpr float LegoRadius = 130.f;
    inline constexpr float LegoSeconds = 25.f;
    /** Mom can walk off a patch dropped right at her feet. */
    inline constexpr float LegoArmSeconds = 0.35f;
    inline constexpr float LegoScatterSeconds = 1.2f;
    inline constexpr float LegoHopSeconds = 2.0f;
    inline constexpr float LegoSlowMultiplier = 0.55f;
    inline constexpr float LegoFumbleSeconds = 1.0f;
    /** After a hop Mom treads carefully for this long, so patches cannot be chained into a stun-lock. */
    inline constexpr float LegoImmunitySeconds = 4.0f;
    inline constexpr float LegoHopsPerSecond = 2.f;

    inline constexpr float ApplianceRunSeconds = 10.f;
    /** Counted from the moment it is switched on, even if Mom silences it early. */
    inline constexpr float ApplianceCooldownSeconds = 20.f;

    inline constexpr float ToyRadius = 16.f;
    inline constexpr float ToyCooldownSeconds = 0.6f;
}

UENUM()
enum class EHouseChaosEvent : uint8
{
    None, PowerOutage, FloorIsLego, CandyDelivery, PhoneCall
};

/** Everything clients need to play out a round's chaos. Server times; see UHouseChaosEventComponent. */
USTRUCT()
struct FHouseChaosState
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseChaosEvent Event = EHouseChaosEvent::None;

    UPROPERTY()
    double StartedAt = 0.0;

    UPROPERTY()
    double EndsAt = 0.0;

    /** When Bedtime Overdrive began, or 0. */
    UPROPERTY()
    double OverdriveAt = 0.0;
};

UENUM()
enum class EHouseBoost : uint8
{
    None, SugarRush, PhonePrank
};

/** A bonked kid's tumble. Unsettled from the bonk until the server lays them to rest on valid floor. */
USTRUCT()
struct FHouseTumble
{
    GENERATED_BODY()

    UPROPERTY()
    double StartedAt = -100.0;

    UPROPERTY()
    bool bSettled = true;
};

/** A kid's temporary burst of speed. */
USTRUCT()
struct FHouseSpeedBoost
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseBoost Kind = EHouseBoost::None;

    UPROPERTY()
    double Until = 0.0;
};

/** The mid-round chaos event and the final-45-seconds Bedtime Overdrive. */
namespace HouseChaosTuning
{
    /** The event lands somewhere in this window on the Hunt clock: 1:45 to 1:15 left. */
    inline constexpr float EventEarliestSecondsLeft = 105.f;
    inline constexpr float EventLatestSecondsLeft = 75.f;
    inline constexpr float EventBannerSeconds = 3.4f;

    inline constexpr float PowerOutageSeconds = 18.f;
    inline constexpr float PowerFlickerSeconds = 1.3f;
    inline constexpr float PowerRestoreSeconds = 1.6f;
    /** What is left of the sun and the sky in a blackout. Every lamp goes out completely. */
    inline constexpr float OutageMoonlight = 0.02f;
    inline constexpr float OutageSkyLight = 0.10f;
    inline constexpr float FlashlightCandelas = 900.f;

    inline constexpr float FloorIsLegoSeconds = 18.f;
    inline constexpr int32 MinLegoPatches = 5;
    inline constexpr int32 MaxLegoPatches = 6;

    inline constexpr float CandyDeliverySeconds = 20.f;
    inline constexpr float CandyBurstSeconds = 1.6f;
    inline constexpr int32 CandyCount = 3;
    inline constexpr float CandySpread = 105.f;
    inline constexpr float SugarRushMultiplier = 1.35f;
    inline constexpr float SugarRushSeconds = 6.f;

    inline constexpr float PhoneCallSeconds = 15.f;
    inline constexpr float PhonePrankMultiplier = 1.28f;
    inline constexpr float PhonePrankSeconds = 3.f;
    inline constexpr float SonarSeconds = 4.f;
    inline constexpr float PickupRange = 190.f;

    inline constexpr float OverdriveSeconds = 45.f;
    inline constexpr float OverdriveBannerSeconds = 2.f;
    inline constexpr float OverdriveKidMultiplier = 1.10f;
    inline constexpr float OverdriveSlipperCooldown = 0.80f;
    inline constexpr float ChaseTopPitch = 1.15f;

    inline constexpr float GetEventSeconds(const EHouseChaosEvent Event)
    {
        return Event == EHouseChaosEvent::PowerOutage ? PowerOutageSeconds : Event == EHouseChaosEvent::FloorIsLego ? FloorIsLegoSeconds :
            Event == EHouseChaosEvent::CandyDelivery ? CandyDeliverySeconds : PhoneCallSeconds;
    }
    inline constexpr float GetBoostSeconds(const EHouseBoost Kind) { return Kind == EHouseBoost::SugarRush ? SugarRushSeconds : PhonePrankSeconds; }
    inline constexpr float GetBoostMultiplier(const EHouseBoost Kind)
    {
        return Kind == EHouseBoost::SugarRush ? SugarRushMultiplier : Kind == EHouseBoost::PhonePrank ? PhonePrankMultiplier : 1.f;
    }
}

/** Sugar stash, decoy plushies and the stair-tumble. The rush itself is in HouseChaosTuning, shared with the pinata's candy. */
namespace HouseSlapstickTuning
{
    inline constexpr int32 MinSnacks = 3;
    inline constexpr int32 MaxSnacks = 4;
    inline constexpr float SugarCameraFovBoost = 8.f;
    inline constexpr float SugarCrashSeconds = 2.f;
    inline constexpr float SugarCrashMultiplier = 0.75f;
    inline constexpr float SparkleSeconds = 0.7f;
    inline constexpr int32 SparkleCount = 20;

    inline constexpr int32 MinDecoys = 1;
    inline constexpr int32 MaxDecoys = 2;
    inline constexpr float RustleMinSeconds = 8.f;
    inline constexpr float RustleMaxSeconds = 15.f;
    inline constexpr float BurstSeconds = 5.f;
    inline constexpr float BamboozledSeconds = 2.6f;

    inline constexpr float TumbleSeconds = 1.2f;
    /** A kid still rolling down a flight or falling gets this long before being laid down anyway. */
    inline constexpr float TumbleMaxSeconds = 3.4f;
    inline constexpr float TumbleSpin = 7.5f;
    inline constexpr float TumbleSlopePush = 1500.f;
    inline constexpr float TumbleTopSpeed = 520.f;
    /** How far a drop is looked for, and the drop in height that counts as one. */
    inline constexpr float TumbleDropReach = 270.f;
    inline constexpr float TumbleMinDrop = 45.f;
    /** Pelvis height of a kid lying on the floor. */
    inline constexpr float LyingHeight = 17.f;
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

    /** The outfit colour, from HouseKidColors. */
    UPROPERTY(BlueprintReadOnly)
    uint8 ColorIndex = 255;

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
