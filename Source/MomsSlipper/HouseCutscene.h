#pragma once

#include "CoreMinimal.h"
#include "HouseTypes.h"

/** What the intro and the victory cutscene share. Every machine counts real seconds from the one start time the server replicates. */
namespace HouseCutscene
{
    /** Each black bar's share of the screen's height, and how long the bars take to come and go. */
    inline constexpr float BarShare = 0.10f;
    inline constexpr float BarInSeconds = 0.25f;
    inline constexpr float BarOutSeconds = 0.30f;

    /** For a shot framed for 16:9: a wider screen sees more to the sides, rather than less of everybody's head. */
    float Widen(const UWorld& World, float FieldOfView);
}

/** The victory cutscene's clock, from the moment the slow motion ends. Its music (Scripts/create_cutscene_audio.py) hits these same cuts. */
namespace HouseVictory
{
    enum class EShot : uint8 { None, First, Second, Hero };

    inline constexpr double CutTwo = 1.8;
    inline constexpr double CutHero = 3.8;
    /** The hero shot comes to rest and the results slide in. It stays up, breathing, until the players move on. */
    inline constexpr double Settle = 6.0;

    inline constexpr EShot GetShot(const double Time)
    {
        return Time < 0.0 ? EShot::None : Time < CutTwo ? EShot::First : Time < CutHero ? EShot::Second : EShot::Hero;
    }

    /** More than half of the house skips it. */
    inline constexpr int32 GetVotesNeeded(const int32 Players) { return Players / 2 + 1; }
}

/** The intro's clock, from the start of the round. Its music hits these same cuts too. */
namespace HouseIntro
{
    enum class EShot : uint8 { None, Party, Door, Reveal, Scatter };

    /** The headlights swing in, and a moment later every kid has noticed. */
    inline constexpr double Headlights = 0.90;
    inline constexpr double Gasp = 1.14;
    inline constexpr double CutDoor = 1.7;
    /** The banner lands here. */
    inline constexpr double CutReveal = 2.4;
    inline constexpr double CutScatter = 3.5;
    /** The bars go and every camera glides into its own player. Skipping comes here. */
    inline constexpr double HandOff = 4.4;
    /** Everybody can move, on the same tick of the server's clock. */
    inline constexpr double End = 5.0;
    inline constexpr float BlendSeconds = 0.55f;

    /** How long the first frame waits for a machine that is still setting its stage. */
    inline constexpr float StageWaitSeconds = 2.5f;

    /** Where the short version joins in. */
    inline constexpr double FastStart = CutDoor;
    inline constexpr double GetStart(const EHouseIntro Intro) { return Intro == EHouseIntro::Fast ? FastStart : 0.0; }

    inline constexpr EShot GetShot(const double Time)
    {
        return Time < 0.0 ? EShot::None : Time < CutDoor ? EShot::Party : Time < CutReveal ? EShot::Door : Time < CutScatter ? EShot::Reveal : EShot::Scatter;
    }

    /** Half of the house skips it. */
    inline constexpr int32 GetVotesNeeded(const int32 Players) { return (Players + 1) / 2; }
}
