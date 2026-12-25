#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "HouseHudPaint.h"
#include "HouseHudView.h"
#include "HouseNews.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AHouseGameState;
class AHouseHUD;
class SHouseReticle;
class SHouseSoundCueRing;
class SHouseScreenFx;
class SHouseTeamIndicators;
class SHouseWorldMarkers;
class STextBlock;
class APlayerController;
class APlayerState;
enum class EHouseAction : uint8;

/** One part of the gameplay HUD. It paints itself over the whole screen or the safe frame; SHouseGameplayHUD moves it on once a frame. */
class SHouseHudZone : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseHudZone) {} SLATE_END_ARGS()
    void Construct(const FArguments&);

    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) = 0;
    /** Nothing to draw: SHouseGameplayHUD collapses it until there is. */
    virtual bool IsResting() const { return false; }
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const final;

protected:
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    virtual void PaintZone(const FHouseHudPainter& Painter) const = 0;

    /** Seconds this zone has been running, for wobbles and pulses. */
    double Time = 0.0;
};

/** Top centre, and all there is while nothing happens: how long is left, and a dot for every kid in their outfit colour. */
class SHouseMatchClock final : public SHouseHudZone
{
public:
    static constexpr float Top = 14.f;
    static constexpr float Height = 36.f;
    static constexpr float MostWidth = 180.f;

    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    /** House Boot Camp has no clock. */
    virtual bool IsResting() const override { return bPractice; }
    EHouseClockMood GetMood() const { return Mood; }
    /** Of the capsule around it all, never more than MostWidth. */
    float GetWidth() const;

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    struct FPip
    {
        FHouseKidPip Kid;
        /** Seconds since the status last changed. */
        float Age = 10.f;
    };
    void PaintPip(const FHouseHudPainter& Painter, const FPip& Pip, FVector2f Center) const;
    /** From one dot to the next. A full house moves closer together. */
    float GetStep() const;

    TArray<FPip, TInlineAllocator<8>> Pips;
    EHousePhase Phase = EHousePhase::Lobby;
    EHouseClockMood Mood = EHouseClockMood::Calm;
    int32 ShownSecond = INDEX_NONE;
    float SinceSecond = 10.f;
    bool bPractice = false;
};

/** Under the clock while TAB is held: the mode's score and the running event. */
class SHouseModeScore final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Peek <= 0.f; }
    /** How far it has come in, for whatever has to make room. */
    float GetPeek() const { return Peek; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    EHouseMatchMode Mode = EHouseMatchMode::Classic;
    int32 CookiesStolen = 0;
    int32 Tattletales = 0;
    EHouseChaosEvent Event = EHouseChaosEvent::None;
    FString EventTitle;
    float EventSeconds = 0.f;
    float Peek = 0.f;
};

/** Midnight Snack Run, right beside the clock: a cookie and how far along the raid is. On its other side, my own rumbling tummy. */
class SHouseSnackPill final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Wanted <= 0; }
    bool IsHungry() const { return Hunger >= 0.f; }
    /** "3/8", or BACK TO BED! */
    const FString& GetLine() const { return Line; }
    /** The clock it stands next to. */
    void SetBeside(const float ClockWidth) { Beside = ClockWidth; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    FString Line;
    int32 Eaten = 0;
    int32 Wanted = 0;
    float Hunger = -1.f;
    float SinceBite = 10.f;
    float Beside = 0.f;
};

/** Above the keys: a pill for everything temporary that is happening to the local player. */
class SHouseStatusPills final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return CountShown() == 0; }
    /** Includes pills still fading away. */
    int32 CountShown() const;

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    struct FPill
    {
        FHouseEffectState State;
        float Show = 0.f;
        float Y = 0.f;
        float Age = 0.f;
    };
    FPill Pills[FHouseHudView::EffectCount];
    float Base = 0.f;
};

/**
 * Under the clock: the one thing that has just changed the round for everybody. Anything as important takes its place at
 * once. Lesser news waits until it has been read, and is dropped when it has gone stale by then.
 */
class SHouseEventPill final : public SHouseHudZone
{
public:
    static constexpr float ShowSeconds = 2.2f;
    /** Read by now: whatever waits may follow. */
    static constexpr float ReadSeconds = 1.f;
    static constexpr float StaleSeconds = 4.f;

    void Push(FHouseNewsText Text);
    void Clear();
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return !IsShowing() && LeavingAge >= FHouseUIStyle::FadeInSeconds; }
    bool IsShowing() const { return !Shown.Line.IsEmpty(); }
    const FString& GetLine() const { return Shown.Line; }
    /** Makes room for the line that TAB brings up. */
    void SetDrop(const float InDrop) { Drop = InDrop; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    void Replace(FHouseNewsText Text);
    void PaintPill(const FHouseHudPainter& Painter, const FHouseNewsText& Text, float Alpha, float Lift) const;

    FHouseNewsText Shown;
    FHouseNewsText Leaving;
    FHouseNewsText Waiting;
    float Age = 0.f;
    float LeavingAge = 10.f;
    float WaitingAge = 0.f;
    float Drop = 0.f;
};

/** Bottom left: your own open microphone. Somebody waiting for the next round sees everyone who talks. */
class SHouseVoiceChips final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Chips.IsEmpty(); }
    int32 Num() const { return Chips.Num(); }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    struct FChip
    {
        int32 PlayerId = 0;
        FString Name;
        FLinearColor Color = FLinearColor::White;
        float Level = 0.f;
        float Show = 0.f;
        bool bTalking = false;
    };
    TArray<FChip> Chips;
};

/** Top left, on a guest's machine: the host has gone quiet. Gone again the moment it speaks. */
class SHouseSignalChip final : public SHouseHudZone
{
public:
    /** This long without a word from the host, and the chip comes up. */
    static constexpr float QuietSeconds = 2.f;

    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return !IsShowing(); }
    bool IsShowing() const { return Show > 0.f; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    float Show = 0.f;
};

/** Covers the view while the other side gets ready. */
class SHouseBriefCard final : public SHouseHudZone
{
public:
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return !bBlackout; }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    bool bBlackout = false;
    bool bGlance = false;
    const TCHAR* Written = nullptr;
    FString Headline;
};

/** Bottom right, in a seeker's own hand: the parent receiver with the feed of one nanny cam. */
class SHouseMonitorScreen final : public SHouseHudZone
{
public:
    /** Above the keys. */
    static constexpr float Bottom = 66.f;
    static constexpr float Margin = 22.f;

    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Show <= 0.f; }
    /** CAM 01, or nothing while no cam is up. */
    const FString& GetLabel() const { return Label; }
    /** Of the picture, for a safe frame this wide. */
    static FVector2f GetPictureSize(const float FrameWidth)
    {
        const float Width = FrameWidth * HouseMonitorTuning::WidthShare;
        return FVector2f(Width, Width * HouseMonitorTuning::Height / HouseMonitorTuning::Width);
    }

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    FSlateBrush Picture;
    FString Label;
    FString Room;
    const TCHAR* Trouble = nullptr;
    int32 CamNumber = 0;
    float Show = 0.f;
};

/**
 * Bottom centre, one small capsule. In the playpen it says what the hands are good for; over somebody's shoulder it says whose,
 * between the keys that move on. Nobody else ever sees it.
 */
class SHouseDock final : public SCompoundWidget
{
public:
    static constexpr float MaxWidth = 360.f;
    static constexpr float Bottom = 26.f;

    SLATE_BEGIN_ARGS(SHouseDock) {} SLATE_END_ARGS()
    void Construct(const FArguments&);
    void Update(const FHouseHudView& View, const APlayerController& Player, bool bMenuOpen);

    bool IsTossing() const { return Mode == EMode::Toss; }
    bool IsWatching() const { return Mode == EMode::Watch; }
    FText GetShownName() const;
    /** From the bottom of the safe frame to the top of the capsule. */
    float GetBottomUsed() const { return Mode == EMode::Hidden ? 0.f : 68.f; }

private:
    enum class EMode : uint8 { Hidden, Toss, Watch };
    TSharedRef<SWidget> MakeKey(EHouseAction Action);
    TSharedRef<SWidget> MakeWords(const TCHAR* Words) const;

    FSlateRoundedBoxBrush PanelBrush = FSlateRoundedBoxBrush(FLinearColor::White, 17.f);
    TSharedPtr<STextBlock> Name;
    TWeakObjectPtr<const APlayerState> Shown;
    TWeakObjectPtr<const APlayerController> Owner;
    FLinearColor NameColor = FLinearColor::White;
    EMode Mode = EMode::Hidden;
    bool bDetained = false;
    bool bCanWatch = false;
    bool bWritten = false;
    bool bNameHidden = false;
    /** Until the next toy is at hand. */
    float TossSeconds = 0.f;
    float TossRatio = 0.f;
};

/** A captured kid's pill. It stands beside the keys for crying and farting. */
class SHouseCapturedPill final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseCapturedPill) {} SLATE_END_ARGS()
    void Construct(const FArguments&);
    void Update(float InSeconds, double InTime) { Seconds = InSeconds; Time = InTime; }
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

protected:
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(216.f, 38.f); }

private:
    float Seconds = 0.f;
    double Time = 0.0;
};

/**
 * Everything drawn over the game during a round, apart from the keys and the Lullaby Lock. Each frame it reads one
 * FHouseHudView and hands it to its zones. Hidden on the home screen, in the lobby and on the victory screen.
 */
class SHouseGameplayHUD final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseGameplayHUD) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
    /** The whole per-frame update, without the painting. */
    void Refresh(float DeltaSeconds);

    const FHouseHudView& GetView() const { return View; }
    const SHouseMatchClock& GetClock() const { return *Clock; }
    const SHouseStatusPills& GetPills() const { return *Pills; }
    const SHouseModeScore& GetScore() const { return *Score; }
    const SHouseSnackPill& GetSnacks() const { return *Snacks; }
    const SHouseEventPill& GetEventPill() const { return *EventPill; }
    const SHouseVoiceChips& GetVoices() const { return *Voices; }
    const SHouseDock& GetDock() const { return *Dock; }
    const SHouseSignalChip& GetSignalChip() const { return *Signal; }
    const SHouseMonitorScreen& GetMonitorScreen() const { return *Monitor; }
    const SHouseTeamIndicators& GetTeam() const { return *Team; }
    const SHouseWorldMarkers& GetMarkers() const { return *Markers; }
    /** Parts on screen right now: with nothing happening, the clock alone, and Mom's aim if she is the one playing. */
    int32 CountZonesShown() const;

private:
    template <typename ZoneType> TSharedRef<SWidget> AddZone(TSharedPtr<ZoneType>& Zone);
    void ReadNews(const AHouseGameState& State, const APlayerController& Player);
    /** The clock's own news, which every machine works out for itself. */
    void AnnounceMoments();

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    FHouseHudView View;
    TArray<TSharedRef<SHouseHudZone>> Zones;
    TSharedPtr<SHouseScreenFx> ScreenFx;
    TSharedPtr<SHouseWorldMarkers> Markers;
    TSharedPtr<SHouseTeamIndicators> Team;
    TSharedPtr<SHouseReticle> Reticle;
    TSharedPtr<SHouseSoundCueRing> SoundRing;
    TSharedPtr<SHouseBriefCard> Brief;
    TSharedPtr<SHouseStatusPills> Pills;
    TSharedPtr<SHouseVoiceChips> Voices;
    TSharedPtr<SHouseEventPill> EventPill;
    TSharedPtr<SHouseModeScore> Score;
    TSharedPtr<SHouseSnackPill> Snacks;
    TSharedPtr<SHouseMatchClock> Clock;
    TSharedPtr<SHouseDock> Dock;
    TSharedPtr<SHouseSignalChip> Signal;
    TSharedPtr<SHouseMonitorScreen> Monitor;

    int32 LastNewsId = 0;
    EHousePhase LastPhase = EHousePhase::Lobby;
    /** 0 as the intro ends, 1 once the panels are all the way in. */
    float Arrival = 1.f;
    EHouseChaosEvent LastEvent = EHouseChaosEvent::None;
    bool bWasOverdrive = false;
};
