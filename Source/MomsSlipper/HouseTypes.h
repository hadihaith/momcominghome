#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.generated.h"

UENUM(BlueprintType)
enum class EHousePhase : uint8
{
    Lobby,
    /** Everybody watches who is Mom this time. Takes the place of Glance unless the host has it switched off. */
    IntroCutscene,
    /** Mom looks the house over while the kids wait in the dark. */
    Glance,
    /** The kids' head start. */
    Chaos,
    Hunt, Results
};

/** The host's lobby setting for the cutscene that opens a round. Fast leaves out the first shot. */
UENUM(BlueprintType)
enum class EHouseIntro : uint8
{
    On, Fast, Off
};

/** How well the bots play. */
UENUM(BlueprintType)
enum class EHouseBotSkill : uint8
{
    Chill, Rowdy, Menace
};

/** The host's lobby setting for who gets to be Mom. */
UENUM(BlueprintType)
enum class EHouseRolePreference : uint8
{
    HostAsMom, HumansAsKids,
    /** Drawn as the round starts. */
    Random,
    /** Somebody was made Mom from the roster. */
    HandPicked
};

UENUM(BlueprintType)
enum class EHouseRole : uint8
{
    Waiting, Hider, Seeker
};

/** The rules a round is played by, picked by the host in the lobby. See HouseMatchRules.h. */
UENUM(BlueprintType)
enum class EHouseMatchMode : uint8
{
    Classic, CookieHeist, Tattletale, ToyPropHunt, MidnightSnack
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
    None, Enter, Exit, SneezeSuppress, SneezeFail, RestlessTell, MomCheckStart, MomCheckEmpty, FlushedSlipper, FlushedManual, Fart,
    /** Midnight Snack: an empty stomach under the blanket, and Mom convinced that everybody is asleep. */
    TummyRumble, TuckedIn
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
    /** Of AHouseCharacter::GetVoiceLevel: below this somebody counts as silent. */
    inline constexpr float AudibleLevel = 0.05f;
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
    /** The most a remote player's connection can count for: a throw made this long ago, or a dodge the server has yet to hear of. */
    inline constexpr double MaxGraceSeconds = 0.12;
}

UENUM()
enum class EHouseMantleTier : uint8
{
    None, LowVault, HighMantle
};

/** How far off a small lamp still shines. The rooms are lit by Scripts/optimize_house_performance.py. */
namespace HouseLamps
{
    inline constexpr float DrawDistance = 2600.f, FadeRange = 500.f;
}

/** How the server keeps bodies from being lost under the house. */
namespace HouseFooting
{
    /** Nobody in play is ever this far down. The basement's floor is at -640. */
    inline constexpr double MapMinPlayableZ = -715.0;
    inline constexpr float RememberSeconds = 0.5f;
    /** Tag of the invisible slabs under the floors, laid by Scripts/settle_house.py. Whoever stands on one has fallen through. */
    inline constexpr const TCHAR* SafetySlabTag = TEXT("SafetySlab");
}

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
    /** Holding a gamepad's roll button this long crouches as well. */
    inline constexpr float PadCrouchHold = 0.25f;
    inline constexpr float DodgeRollCancelFraction = 0.75f;
    inline constexpr float DodgeRollStartSpeed = 520.f;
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

/** What a detained kid tosses out of the playpen. A nuisance, never a weapon. */
namespace HousePlaypenToyTuning
{
    inline constexpr float TossSpeed = 1150.f;
    /** Above where the kid looks. */
    inline constexpr float LiftDegrees = 20.f;
    inline constexpr float GravityScale = 1.f;
    inline constexpr float Bounciness = 0.65f;
    inline constexpr int32 MaxBounces = 3;
    inline constexpr float Radius = 9.f;
    inline constexpr float CooldownSeconds = 1.2f;
    /** However short the house rules make cooldowns. */
    inline constexpr float ShortestCooldown = 0.75f;
    /** A toy tossed this much early was on time on the kid's own clock. */
    inline constexpr float CooldownSlack = 0.05f;
    inline constexpr int32 MaxActiveToys = 6;
    inline constexpr float LandedSeconds = 6.f;
    /** How far off one is heard, and how long AI Mom ignores them after she has gone to look. */
    inline constexpr float NoiseReach = 800.f;
    inline constexpr double CuriositySeconds = 10.0;
    /** Direct hits on Mom in one round that are worth a Polaroid. */
    inline constexpr int32 PolaroidHits = 3;
}

/** Things on a wall or a shelf that E works on: nanny cams, light switches and door latches. */
namespace HouseFixtureTuning
{
    /** Along the floor, and from the middle of the body up or down: a kid on tiptoe gets at anything Mom put up. */
    inline constexpr float Range = 175.f;
    inline constexpr float MomRange = 215.f;
    inline constexpr float Height = 240.f;
    /** How far a kid stretches before reaching out, so the edge of a shelf is not in the way. */
    inline constexpr float Tiptoe = 145.f;
    /** Cosine: only what a player looks at within about 28 degrees takes their E. */
    inline constexpr float Looking = 0.88f;
}

/** Mom's nanny cams: see HouseNannyCam.h. */
namespace HouseNannyCamTuning
{
    /** For all seekers together. */
    inline constexpr int32 MaxActiveCams = 2;
    inline constexpr float PlaceRange = 260.f;
    inline constexpr float PlaceEverySeconds = 0.8f;
    /** Above the floor Mom stands on. No lower than a kid's knee, no higher than a kid can reach. */
    inline constexpr float MinHeight = 30.f;
    inline constexpr float MaxHeight = 325.f;
    inline constexpr float MountSeconds = 0.35f;
    inline constexpr float RecallSeconds = 0.25f;

    inline constexpr float WatchSeconds = 0.1f;
    inline constexpr float NoiseRange = 800.f;
    /** A floor in between keeps a cam from hearing anything. */
    inline constexpr float StoreyHeight = 350.f;
    /** A kid on their feet is running from here on, and walking from there. */
    inline constexpr float RunSpeed = 330.f;
    inline constexpr float WalkSpeed = 40.f;
    inline constexpr float SightRange = 1000.f;
    inline constexpr float ConeDegrees = 65.f;
    inline constexpr float AlertCooldownSeconds = 4.f;
    inline constexpr float PingSeconds = 2.f;

    inline constexpr float StickerSeconds = 0.8f;
    inline constexpr float FogSeconds = 8.f;
    /** How close to the lens a fart has to go off, along the floor. */
    inline constexpr float FogRange = 190.f;
}

/** The screen Mom watches her nanny cams on: see HouseNannyMonitor.h. */
namespace HouseMonitorTuning
{
    inline constexpr int32 Width = 512;
    inline constexpr int32 Height = 384;
    inline constexpr float FrameSeconds = 0.05f;
    /** Of the screen's safe frame. */
    inline constexpr float WidthShare = 0.28f;
    inline constexpr float WalkScale = 0.75f;
    /** Held this long, the key shows the monitor only for as long as it is down. A tap leaves it up. */
    inline constexpr float HoldSeconds = 0.35f;
    /** Nothing beyond this is drawn. */
    inline constexpr float ViewDistance = 2600.f;
}

/** Wet, floury and muddy soles: see HouseFootprints.h. */
namespace HouseFootprintTuning
{
    inline constexpr int32 MaxDecals = 48;
    inline constexpr float CoatedSeconds = 7.f;
    inline constexpr float FadeSeconds = 6.f;
    inline constexpr float CrouchedBrightness = 0.5f;
    /** How many times as fast soles dry on a rug. */
    inline constexpr float RugWipe = 2.f;
    /** A kid's print, half of it to a side, and how far each foot is from the middle. */
    inline constexpr float HalfLength = 13.f;
    inline constexpr float HalfWidth = 7.f;
    inline constexpr float FootApart = 11.f;
    /** AI Mom follows prints she can see from this close. */
    inline constexpr float TrackRange = 900.f;
}

/** Light switches: see HouseRoomLights.h. */
namespace HouseSwitchTuning
{
    inline constexpr float CooldownSeconds = 1.5f;
}

/** Mom's child-proof latches: see HouseLatchDoor.h. */
namespace HouseLatchTuning
{
    inline constexpr int32 MaxLatched = 2;
    inline constexpr float UnlatchSeconds = 1.4f;
    /** Long enough that E twice in a row is not latched, unlatched, latched. */
    inline constexpr float CooldownSeconds = 0.8f;
    inline constexpr float SlideSeconds = 0.4f;
    /** The leaves step aside for Mom, who is tall enough for the latch, when she is this close. */
    inline constexpr float MomOpensRange = 230.f;
}

/** Over a teammate's shoulder, from the playpen or while waiting for the next round. */
namespace HouseSpectatorTuning
{
    inline constexpr float BlendSeconds = 0.28f;
    /** Back in one's own body, or out of the playpen. */
    inline constexpr float ReturnSeconds = 0.2f;
    inline constexpr float ArmLength = 240.f;
    inline constexpr float ProbeRadius = 12.f;
    inline constexpr float LagSpeed = 12.f;
    inline constexpr float HeadHeight = 45.f;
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

    /** When Bedtime Overdrive begins, or began. Announced as the hunt starts, so nobody hears of it late. 0 while there is none. */
    UPROPERTY()
    double OverdriveTriggerServerTime = 0.0;
};

UENUM()
enum class EHouseBoost : uint8
{
    None, SugarRush, PhonePrank,
    /** A midnight snack has gone down well. */
    FullTummy
};

/** What there is to raid in Midnight Snack Run. */
UENUM()
enum class EHouseSnack : uint8
{
    None, Cake, CookieJar, IceCream, ChocolateMilk, Sandwich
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

    inline constexpr float PowerOutageSeconds = 18.f;
    inline constexpr float PowerFlickerSeconds = 1.3f;
    inline constexpr float PowerRestoreSeconds = 1.6f;
    /** What is left of the sun and the sky in a blackout. Every lamp goes out completely. */
    inline constexpr float OutageMoonlight = 0.02f;
    inline constexpr float OutageSkyLight = 0.10f;
    /** The haze over the neighbourhood glows by itself, so it has to go dark as well. */
    inline constexpr float OutageHaze = 0.05f;
    inline constexpr float FlashlightCandelas = 900.f;
    /** Bounced light trails the lamps by many seconds. While they change, and this long after, it is refreshed so many times as often. */
    inline constexpr float BounceCatchupSpeed = 4.f;
    inline constexpr float BounceCatchupSeconds = 3.f;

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
    inline constexpr float OverdriveKidMultiplier = 1.10f;
    inline constexpr float OverdriveSlipperCooldown = 0.80f;
    inline constexpr float ChaseTopPitch = 1.15f;

    inline constexpr float GetEventSeconds(const EHouseChaosEvent Event)
    {
        return Event == EHouseChaosEvent::PowerOutage ? PowerOutageSeconds : Event == EHouseChaosEvent::FloorIsLego ? FloorIsLegoSeconds :
            Event == EHouseChaosEvent::CandyDelivery ? CandyDeliverySeconds : PhoneCallSeconds;
    }
    inline constexpr float FullTummyMultiplier = 1.2f;
    inline constexpr float FullTummySeconds = 3.f;
    inline constexpr float GetBoostSeconds(const EHouseBoost Kind)
    {
        return Kind == EHouseBoost::SugarRush ? SugarRushSeconds : Kind == EHouseBoost::FullTummy ? FullTummySeconds : PhonePrankSeconds;
    }
    inline constexpr float GetBoostMultiplier(const EHouseBoost Kind)
    {
        return Kind == EHouseBoost::SugarRush ? SugarRushMultiplier : Kind == EHouseBoost::PhonePrank ? PhonePrankMultiplier :
            Kind == EHouseBoost::FullTummy ? FullTummyMultiplier : 1.f;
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

/** Cookie Heist: kids empty five giant cookie jars. */
namespace HouseHeistTuning
{
    inline constexpr int32 JarCount = 5;
    /** How long E is held at a jar. */
    inline constexpr float HeistSeconds = 3.f;
    /** Counted from Mom walking in. Jars cool off one at a time, so kids cannot camp all five and finish at once. */
    inline constexpr float FirstJarSeconds = 8.f;
    inline constexpr float JarIntervalSeconds = 14.f;
}

/** Tattletale: kids who land in the playpen switch sides. */
namespace HouseTattletaleTuning
{
    inline constexpr float GroundedSeconds = 3.f;
    /** Between a kid's 520 and Mom's 780. */
    inline constexpr float WalkSpeed = 610.f;
    inline constexpr float ThrowSpeedScale = 1.45f;
    inline constexpr float HitCooldownSeconds = 0.35f;
    inline constexpr float StunSeconds = 1.8f;
}

/** Toy Prop Hunt: kids turn into things lying around the house. */
namespace HouseDisguiseTuning
{
    inline constexpr float CooldownSeconds = 6.f;
    inline constexpr float Reach = 330.f;
    /** How far off the middle of the screen a prop may be and still count as looked at. */
    inline constexpr float LookDegrees = 13.f;
    /** Half the size of the largest thing a kid can be. */
    inline constexpr float MaxHalfSize = 85.f;
    inline constexpr float TauntMinSeconds = 17.f;
    inline constexpr float TauntMaxSeconds = 23.f;
    /** "Just a lamp!": what hitting an innocent prop costs Mom, instead of passing out. */
    inline constexpr float RecoilSeconds = 1.f;
}

/** Midnight Snack Run: out of bed for a snack, and back under the blanket before Mom looks in. */
namespace HouseBedtimeTuning
{
    /** Long enough to slip out of bed before Mom wakes up. */
    inline constexpr float HeadStartSeconds = 10.f;
    inline constexpr int32 SnacksPerKid = 2;
    /** With this much of the quota eaten, sunrise is the kids' win. */
    inline constexpr float SunriseShare = 0.5f;
    /** So many snacks are out at a time, and a stolen one is replaced elsewhere after so long. */
    inline constexpr int32 SnacksOut = 5;
    inline constexpr float RestockSeconds = 5.f;
    inline constexpr float LarderOpenSeconds = 4.f;

    inline constexpr float HungerSeconds = 38.f;
    /** One kid after the other, or every tummy in the room would go off together. */
    inline constexpr float HungerStaggerSeconds = 2.5f;
    inline constexpr float HungerWarningSeconds = 8.f;
    inline constexpr float RumbleSeconds = 7.f;
    inline constexpr float RumbleRange = 1200.f;
    /** Left on the clock of a kid who comes out of the playpen. */
    inline constexpr float FreshAirSeconds = 12.f;

    inline constexpr float EatSeconds = 2.2f;
    /** Faster than this and the snack is not eaten but carried. */
    inline constexpr float EatWalkSpeed = 90.f;
    inline constexpr float SmudgeSeconds = 6.f;
    inline constexpr float WipeSeconds = 0.9f;

    /** Anything faster than sneaking takes a kid's breath away. */
    inline constexpr float RunSpeed = 330.f;
    /** Diving into bed so soon after a run means panting under the blanket. */
    inline constexpr float BreathlessSeconds = 3.f;
    inline constexpr float PantSeconds = 3.5f;
    /** With Mom this close to the bed, one foot stays outside. */
    inline constexpr float PanicRange = 600.f;
    inline constexpr float SockSeconds = 2.5f;
    inline constexpr float RumbleGuiltSeconds = 4.f;

    /** Mom leaves on tiptoe, and leaves that bed alone for a while. */
    inline constexpr float TiptoeSeconds = 2.2f;
    inline constexpr float TiptoeScale = 0.45f;
    inline constexpr float BedRestSeconds = 5.f;
    /** How far the sun gets before the clock runs out, and what the night leaves of it and of the sky. */
    inline constexpr float DawnShare = 0.8f;
    inline constexpr float Moonlight = 0.13f;
    inline constexpr float NightSkyLight = 0.26f;
    inline constexpr float MoonTemperature = 11500.f;
    inline constexpr FLinearColor NightSkyColor(0.55f, 0.72f, 1.f);
    /** From the way a kid stands on the mattress to the way they lie on it. */
    inline const FVector LyingOffset(-50, 9, 28);
    /** So early the first light comes up in the windows. */
    inline constexpr float DawnSeconds = 25.f;
}

namespace HouseCryTuning
{
    inline constexpr float FadeOutSeconds = 0.25f;
    /** A carried kid's click-to-cry: minimum time between bursts, and how long the tears keep flying. */
    inline constexpr float BurstCooldownSeconds = 1.5f;
    inline constexpr float BurstSeconds = 1.4f;
}

/** What a foot landed on. Read from StepSurface.* actor tags (Scripts/tag_step_surfaces.py). */
enum class EHouseStepSurface : uint8
{
    Wood, Carpet, Tile, Stairs, Grass, Concrete, Water
};

/** The backyard and basement toys: see HouseContraptions.h. */
namespace HouseYardTuning
{
    /** A trampoline bounce on the spot. Lower than the fall that knocks a kid over. */
    inline constexpr float HopHeight = 270.f;
    /** How far an aimed bounce rises above its landing: at least enough to clear the edge, at most a soft landing. */
    inline constexpr float MinArc = 90.f;
    inline constexpr float MaxArc = 270.f;
    inline constexpr float RepeatSeconds = 0.25f;
    /** Cosine: steer within about 60 degrees of a landing to be carried there. */
    inline constexpr float AimFacing = 0.5f;

    inline constexpr float ChuteRideSeconds = 1.5f;
    /** A kid shuffling about in a bush rustles it at most this often. */
    inline constexpr float WiggleSeconds = 0.8f;
}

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
    /** The longest tune there is: two prisoners with hardcore kids. */
    inline constexpr int32 MaxCues = 6;
    inline constexpr float WrongCooldownSeconds = 1.5f;
    inline constexpr float UnlockBurstSeconds = 2.2f;
    inline constexpr float JailbreakGrace = 2.25f;
    inline constexpr float JailbreakSpeedMultiplier = 1.28f;
    inline constexpr float CarryForward = 19.f;
    inline constexpr float CarryUp = 14.f;
}

namespace HouseRoundEndTiming
{
    inline constexpr float ClimaxHoldSeconds = 0.35f;
    inline constexpr float ClimaxTotalSeconds = 0.60f;
    inline constexpr float ClimaxMinDilation = 0.25f;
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
    HouseMvp,
    CookieMonster,
    OriginalMom,
    TopTattletale,
    MasterOfDisguise,
    AnkleBiter,
    BottomlessTummy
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

    /** Started as a kid and finished as one of Mom's helpers. */
    UPROPERTY(BlueprintReadOnly)
    bool bTattletale = false;

    UPROPERTY(BlueprintReadOnly)
    int32 CookiesStolen = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 SnacksEaten = 0;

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

    /** Server time. */
    UPROPERTY(BlueprintReadOnly)
    double PhaseStartServerTime = 0.0;

    /** Likewise, or 0 while the phase has no end. Every clock on screen counts down to this. */
    UPROPERTY(BlueprintReadOnly)
    double PhaseEndServerTime = 0.0;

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
    bool bMomWon = false;

    UPROPERTY(BlueprintReadOnly)
    int32 RoundDurationSeconds = 0;

    UPROPERTY(BlueprintReadOnly)
    FString ClimaxBanner;

    /** The line under MOM WINS! or KIDS WIN!. */
    UPROPERTY(BlueprintReadOnly)
    FString Subtitle;

    /** Cookie Heist: jars emptied so far. */
    UPROPERTY(BlueprintReadOnly)
    int32 CookiesStolen = 0;

    /** Midnight Snack: eaten so far, and how many it takes. No target means another mode. */
    UPROPERTY(BlueprintReadOnly)
    int32 StolenSnacks = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 TargetSnacks = 0;

    UPROPERTY(BlueprintReadOnly)
    double ResultsStartedAt = 0.0;

    /**
     * Server time at which the round's intro, or later its victory cutscene, began, or 0 while there is none. Skipping
     * moves it back, so every machine jumps to the same moment.
     */
    UPROPERTY(BlueprintReadOnly)
    double CutsceneStartedAt = 0.0;

    /** The intro waits on its first frame until every machine has set its stage. */
    UPROPERTY(BlueprintReadOnly)
    bool bStageHeld = false;

    /** The host, or enough of the house, has seen enough. */
    UPROPERTY(BlueprintReadOnly)
    bool bCutsceneSkipped = false;

    UPROPERTY(BlueprintReadOnly)
    uint8 SkipVotes = 0;

    UPROPERTY(BlueprintReadOnly)
    bool bAutoReturnPaused = false;

    UPROPERTY(BlueprintReadOnly)
    bool bAutoRotateMom = false;

    UPROPERTY(BlueprintReadOnly)
    TArray<FHouseAward> Awards;

    /** Who is who: written as a round starts, for its intro, and again with everybody's numbers as it ends. */
    UPROPERTY(BlueprintReadOnly)
    TArray<FHousePlayerSummary> RosterSummary;
};
