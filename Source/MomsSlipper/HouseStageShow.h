#pragma once

#include "CoreMinimal.h"

/**
 * One loop of the home screen's living-room comedy, in seconds. Mom's animation is authored from these times
 * (UHouseEditorTools::AuthorEmote, kind MomWait), and AHouseLobbyStage ducks the kids by them. After a change, rerun
 * Scripts/create_emotes.py.
 */
namespace HouseStageShow
{
    struct FWindow
    {
        double Start = 0.0;
        double End = 0.0;
    };

    inline constexpr double LoopSeconds = 16.0;
    /** Mom's head takes this long to come round, and to turn back. */
    inline constexpr double GlanceEase = 0.30;
    /** Sofa and coffee table, on the left of the screen. */
    inline constexpr FWindow SofaLooks[] = {{3.5, 5.2}, {13.3, 14.5}};
    /** Playpen and toy cupboard, on the right. */
    inline constexpr FWindow PlaypenLooks[] = {{8.5, 10.2}};
    /** The slipper leaves her hand and lands back in it. */
    inline constexpr FWindow Tosses[] = {{0.9, 1.9}, {6.5, 7.6}, {11.2, 12.4}};
    /** When the puff leaves, in the toot animation. */
    inline constexpr float TootAt = 0.5f;
    /** Mom slapping the slipper into her palm: how long one slap takes, and when in it the sole lands. */
    inline constexpr double SlapEvery = 0.55;
    inline constexpr double SlapAt = 0.40;

    /** 1 with the slipper down on her palm, 0 with it back over her shoulder. */
    inline double GetSlap(const double Time)
    {
        const double Beat = FMath::Fmod(Time, SlapEvery);
        return FMath::SmoothStep(SlapAt - 0.13, SlapAt, Beat) * (1.0 - FMath::SmoothStep(SlapAt + 0.05, SlapEvery, Beat));
    }

    /** True from Lead seconds before any window until Tail seconds after it. */
    template <int32 Num>
    bool Covers(const FWindow (&Windows)[Num], const double Time, const double Lead = 0.0, const double Tail = 0.0)
    {
        for (const FWindow& Window : Windows)
        {
            if (Time >= Window.Start - Lead && Time <= Window.End + Tail) { return true; }
        }
        return false;
    }

    /** 1 inside a window, easing in before it and out after it. */
    template <int32 Num>
    double Weight(const FWindow (&Windows)[Num], const double Time, const double Ease)
    {
        double Best = 0.0;
        for (const FWindow& Window : Windows)
        {
            Best = FMath::Max(Best, FMath::SmoothStep(Window.Start - Ease, Window.Start, Time) *
                (1.0 - FMath::SmoothStep(Window.End, Window.End + Ease, Time)));
        }
        return Best;
    }
}
