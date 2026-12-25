#include "HouseGameplayHud.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HouseBots.h"
#include "HouseChaosEvents.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseHudOverlay.h"
#include "HouseBindings.h"
#include "HouseKeycapWidget.h"
#include "HouseKidColors.h"
#include "HouseNannyCam.h"
#include "HouseNannyMonitor.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"
#include "HouseTeamIndicators.h"
#include "InputCoreTypes.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using EAlign = FHouseHudPainter::EAlign;

namespace
{
    constexpr float ClockMiddle = SHouseMatchClock::Top + 0.5f * SHouseMatchClock::Height;
    /** Room for 0:00 at the clock's size, with the capsule's end on its left. */
    constexpr float ClockRoom = 78.f;
    constexpr float DotRadius = 4.5f;
    constexpr float DotStep = 16.f;
    /** Between the last dot and the end of the capsule. */
    constexpr float DotsEnd = 8.f;
    constexpr float ScoreMiddle = 68.f;
    constexpr float ScoreHeight = 26.f;
    constexpr float NewsTop = 58.f;
    constexpr float NewsHeight = 30.f;
    constexpr float ArrivalSeconds = 0.35f;
}

// ---------------------------------------------------------------------------------------------------------------
// The clock and the kids
// ---------------------------------------------------------------------------------------------------------------

void SHouseHudZone::Construct(const FArguments&)
{
    SetVisibility(EVisibility::HitTestInvisible);
    SetCanTick(false);
    ForceVolatile(true);
}

int32 SHouseHudZone::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
    const int32 Layer, const FWidgetStyle& Style, bool) const
{
    const FHouseHudPainter Painter(Geometry, Elements, Layer, Style);
    PaintZone(Painter);
    return Painter.GetTopLayer();
}

void SHouseMatchClock::Advance(const FHouseHudView& View, const AHouseHUD&, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    Phase = View.Phase;
    Mood = View.Mood;
    bPractice = View.bPractice;
    const int32 Second = FMath::CeilToInt(View.SecondsLeft);
    SinceSecond = Second != ShownSecond ? 0.f : SinceSecond + DeltaSeconds;
    ShownSecond = Second;
    TArray<FPip, TInlineAllocator<8>> Next;
    for (const FHouseKidPip& Kid : View.Kids)
    {
        // A first look at the row is not news; a change or a newcomer is.
        const FPip* Before = Pips.FindByPredicate([&Kid](const FPip& Pip) { return Pip.Kid.PlayerId == Kid.PlayerId; });
        const float Age = Pips.IsEmpty() ? 10.f : Before && Before->Kid.Status == Kid.Status ? Before->Age + DeltaSeconds : 0.f;
        Next.Add({Kid, Age});
    }
    Pips = MoveTemp(Next);
}

float SHouseMatchClock::GetStep() const { return FMath::Min(DotStep, (MostWidth - ClockRoom - DotsEnd) / FMath::Max(1, Pips.Num())); }
float SHouseMatchClock::GetWidth() const { return ClockRoom + (Pips.IsEmpty() ? 0.f : GetStep() * Pips.Num() + DotsEnd); }

void SHouseMatchClock::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    const float Width = GetWidth();
    const float Left = 0.5f * (Painter.GetSize().X - Width);
    Painter.Box(FVector2f(Left, Top), FVector2f(Width, Height), 0.5f * Height, Ink.CopyWithNewOpacity(PanelOpacity), Line, 1.f);
    // Minty while there is time to hide, cream in the hunt, amber from 0:45 and red at the end.
    const bool bCritical = Mood == EHouseClockMood::Critical;
    const FLinearColor Color = bCritical ? FMath::Lerp(Coral, Cream, 0.35f * Pulse(Time, 2.f)) : Mood == EHouseClockMood::Warning ? Amber
        : Phase == EHousePhase::Chaos ? Mint : Cream;
    const FVector2f Middle(Left + 0.5f * ClockRoom, ClockMiddle);
    // One heartbeat for every second of the last ten.
    const float Thump = bCritical ? FMath::Exp(-7.f * SinceSecond) : 0.f;
    Painter.Above(1).Group(FVector2f::ZeroVector, 1.f + 0.12f * Thump, Middle).Clock(ShownSecond, TitleFont(21), Middle, Color, EAlign::Center);
    float X = Left + ClockRoom + 0.5f * GetStep() - 4.f;
    for (const FPip& Pip : Pips)
    {
        PaintPip(Painter.Above(1), Pip, FVector2f(X, ClockMiddle));
        X += GetStep();
    }
}

void SHouseMatchClock::PaintPip(const FHouseHudPainter& Painter, const FPip& Pip, const FVector2f Center) const
{
    using namespace HouseHud;
    const FLinearColor Color = Readable(HouseKidColors::Get(Pip.Kid.ColorIndex));
    const EHouseKidStatus Status = Pip.Kid.Status;
    // Springs when the status changes.
    const float Spring = Pip.Age < 1.2f ? 1.f + 0.6f * FMath::Exp(-6.f * Pip.Age) * FMath::Cos(Pip.Age * 16.f) : 1.f;
    const FHouseHudPainter Body = Painter.Group(FVector2f::ZeroVector, Spring, Center);
    Body.Disc(Center, DotRadius + 1.5f, Ink.CopyWithNewOpacity(0.75f));
    if (Status == EHouseKidStatus::Caged)
    {
        // Behind bars: an empty ring with a line through it.
        Body.Above(1).Ring(Center, DotRadius, 1.5f, 1.f, Color.CopyWithNewOpacity(0.75f));
        Body.Above(1).Stroke(Center + FVector2f(-3.5f, 3.5f), Center + FVector2f(3.5f, -3.5f), 1.5f, Color.CopyWithNewOpacity(0.75f));
        return;
    }
    Body.Above(1).Disc(Center, DotRadius, Color);
    if (Status == EHouseKidStatus::Down || Status == EHouseKidStatus::Carried)
    {
        const FLinearColor Alarm = Status == EHouseKidStatus::Carried ? Coral : Gold;
        Body.Above(2).Ring(Center, DotRadius + 3.f, 2.f, 1.f, Alarm.CopyWithNewOpacity(0.35f + 0.65f * Pulse(Time, 1.8f)));
    }
    else if (Pip.Kid.bMe)
    {
        Body.Above(2).Ring(Center, DotRadius + 2.f, 1.5f, 1.f, Cream);
    }
}

void SHouseModeScore::Advance(const FHouseHudView& View, const AHouseHUD&, const float DeltaSeconds)
{
    using namespace HouseHud;
    Mode = View.Mode;
    CookiesStolen = View.CookiesStolen;
    Tattletales = View.Tattletales;
    if (Event != View.Event)
    {
        Event = View.Event;
        EventTitle = UHouseChaosEventComponent::GetTitle(Event);
    }
    EventSeconds = View.EventSeconds;
    Peek = Fade(Peek, View.bPeek && !View.bPractice, DeltaSeconds);
}

void SHouseModeScore::PaintZone(const FHouseHudPainter& Screen) const
{
    using namespace HouseHud;
    const FHouseHudPainter Painter = Screen.Group(FVector2f::ZeroVector, 1.f, FVector2f::ZeroVector, Peek);
    static const FString Unit = TEXT("s"), Nothing;
    constexpr float CookieStep = 19.f;
    constexpr float Gap = 18.f;
    const FSlateFontInfo Font = TitleFont(15, 1);
    const bool bTattle = Mode == EHouseMatchMode::Tattletale;
    const float ScoreWidth = Mode == EHouseMatchMode::CookieHeist ? CookieStep * HouseHeistTuning::JarCount : bTattle ? 32.f : 0.f;
    const float EventWidth = Event != EHouseChaosEvent::None ? 56.f + Painter.GetTextWidth(EventTitle, Font) : 0.f;
    float X = 0.5f * (Painter.GetSize().X - ScoreWidth - EventWidth - (ScoreWidth > 0.f && EventWidth > 0.f ? Gap : 0.f));
    if (bTattle)
    {
        Painter.Icon(EHouseIcon::Megaphone, FVector2f(X + 8.f, ScoreMiddle), 16.f, Coral);
        Painter.Number(static_cast<float>(Tattletales), false, Nothing, Font, FVector2f(X + 21.f, ScoreMiddle), Cream);
    }
    else
    {
        for (int32 Index = 0; ScoreWidth > 0.f && Index < HouseHeistTuning::JarCount; ++Index)
        {
            const bool bGone = Index < CookiesStolen;
            Painter.Icon(bGone ? EHouseIcon::CookieBitten : EHouseIcon::Cookie, FVector2f(X + CookieStep * (Index + 0.5f), ScoreMiddle), 16.f,
                bGone ? Gold : Cream.CopyWithNewOpacity(0.45f));
        }
    }
    if (EventWidth > 0.f)
    {
        X += ScoreWidth > 0.f ? ScoreWidth + Gap : 0.f;
        const FLinearColor Accent = UHouseChaosEventComponent::GetAccent(Event);
        Painter.Icon(GetEventIcon(Event), FVector2f(X + 8.f, ScoreMiddle), 16.f, Accent);
        Painter.Text(EventTitle, Font, FVector2f(X + 21.f, ScoreMiddle), Cream);
        Painter.Number(EventSeconds, false, Unit, Font, FVector2f(X + EventWidth, ScoreMiddle), Accent, EAlign::Right);
    }
}

void SHouseSnackPill::Advance(const FHouseHudView& View, const AHouseHUD&, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    const int32 Now = FMath::Min(View.SnacksEaten, View.SnacksWanted);
    SinceBite = Now > Eaten && Wanted > 0 ? 0.f : SinceBite + DeltaSeconds;
    if (Now != Eaten || View.SnacksWanted != Wanted)
    {
        Line = Now < View.SnacksWanted ? FString::Printf(TEXT("%d/%d"), Now, View.SnacksWanted) : FString(TEXT("BACK TO BED!"));
    }
    Eaten = Now;
    Wanted = View.SnacksWanted;
    Hunger = View.HungerSeconds;
}

void SHouseSnackPill::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    constexpr float Height = 28.f;
    constexpr float Gap = 8.f;
    const float Middle = 0.5f * Painter.GetSize().X;
    const bool bDone = Eaten >= Wanted;
    const FSlateFontInfo Font = TitleFont(bDone ? 15 : 17);
    const float Width = 44.f + Painter.GetTextWidth(Line, Font);
    const FVector2f At(Middle + 0.5f * Beside + Gap, ClockMiddle - 0.5f * Height);
    const float Flash = bDone ? Pulse(Time, 2.2f) : 0.f;
    const float Bump = 0.22f * FMath::Exp(-6.f * SinceBite);
    const FHouseHudPainter Body = Painter.Group(FVector2f::ZeroVector, 1.f + Bump, At + FVector2f(0.5f * Width, 0.5f * Height));
    Body.Box(At, FVector2f(Width, Height), 0.5f * Height, FMath::Lerp(Ink, Gold, 0.55f * Flash).CopyWithNewOpacity(PanelOpacity), bDone ? Gold : HouseHud::Line, 1.f);
    Body.Above(1).Icon(EHouseIcon::Cookie, At + FVector2f(17.f, 0.5f * Height), 17.f, Gold);
    Body.Above(1).Text(Line, Font, At + FVector2f(30.f, 0.5f * Height), bDone ? FMath::Lerp(Gold, Cream, Flash) : Cream);
    if (IsHungry())
    {
        // Faster and faster, until everybody can hear it.
        const float Urgency = 1.f - Hunger / HouseBedtimeTuning::HungerWarningSeconds;
        const float Beat = Pulse(Time, 1.f + 1.6f * Urgency);
        const FVector2f Tummy(Middle - 0.5f * Beside - Gap - 0.5f * Height, ClockMiddle);
        const FHouseHudPainter Icon = Painter.Group(FVector2f::ZeroVector, 0.92f + 0.16f * Beat, Tummy);
        Icon.Disc(Tummy, 0.5f * Height, Ink.CopyWithNewOpacity(PanelOpacity));
        Icon.Above(1).Icon(EHouseIcon::CookieBitten, Tummy, 17.f, Amber.CopyWithNewOpacity(0.55f + 0.45f * Beat));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Personal status
// ---------------------------------------------------------------------------------------------------------------

namespace
{
    struct FEffectLook
    {
        FString Title;
        FString Variant;
        EHouseIcon Icon;
        FLinearColor Color;
    };

    /** In EHouseEffect's order. */
    const FEffectLook& GetLook(const int32 Effect)
    {
        using namespace HouseHud;
        static const FEffectLook Looks[] = {
            {TEXT("GETTING UP"), FString(), EHouseIcon::Dizzy, Gold},
            {TEXT("GROUNDED"), FString(), EHouseIcon::Megaphone, Coral},
            {TEXT("PASSED OUT"), TEXT("TRIPPED"), EHouseIcon::Dizzy, Coral},
            {TEXT("LEGO!"), TEXT("FUMBLED!"), EHouseIcon::Brick, FLinearColor(1.f, 0.72f, 0.12f)},
            {TEXT("STINK!"), TEXT("FUMBLED!"), EHouseIcon::Stink, FLinearColor(0.52f, 1.f, 0.20f)},
            {TEXT("SAFE"), FString(), EHouseIcon::Key, Gold},
            {TEXT("SUGAR RUSH"), FString(), EHouseIcon::Candy, FLinearColor(1.f, 0.36f, 0.68f)},
            {TEXT("RUN!"), FString(), EHouseIcon::Phone, FLinearColor(1.f, 0.42f, 0.30f)},
            {TEXT("SUGAR CRASH"), FString(), EHouseIcon::Candy, FLinearColor(0.50f, 0.54f, 0.72f)},
            {TEXT("STEALING"), FString(), EHouseIcon::CookieBitten, Gold},
            {TEXT("ACHOO...?"), FString(), EHouseIcon::Feather, Mint},
            {TEXT("GIGGLE IN"), TEXT("LOCKED"), EHouseIcon::Mask, Mint},
            {TEXT("WRIGGLING"), FString(), EHouseIcon::Kid, Gold},
            {TEXT("SHHH..."), FString(), EHouseIcon::Moon, FLinearColor(0.62f, 0.70f, 1.f)},
        };
        static_assert(UE_ARRAY_COUNT(Looks) == FHouseHudView::EffectCount);
        return Looks[Effect];
    }

    constexpr float PillHeight = 32.f;
    constexpr float PillGap = 6.f;
    /** Clear of whatever the keys, their prompt or the Lullaby Lock are showing. */
    constexpr float PillMargin = 14.f;
}

void SHouseStatusPills::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    using namespace HouseHud;
    Time += DeltaSeconds;
    const float WantedBase = HUD.GetBottomUsed() + PillMargin;
    Base = Base <= 0.f ? WantedBase : FMath::FInterpTo(Base, WantedBase, DeltaSeconds, 14.f);
    float Y = 0.f;
    for (int32 Effect = 0; Effect < FHouseHudView::EffectCount; ++Effect)
    {
        FPill& Pill = Pills[Effect];
        const FHouseEffectState& State = View.Effects[Effect];
        const bool bNew = State.bOn && Pill.Show <= 0.f;
        if (State.bOn)
        {
            Pill.State = State;
        }
        Pill.Age = bNew ? 0.f : Pill.Age + DeltaSeconds;
        Pill.Show = Fade(Pill.Show, State.bOn, DeltaSeconds);
        // A new pill appears in its place; the ones above it glide up to make room, and down once it has faded.
        Pill.Y = bNew ? Y : FMath::FInterpTo(Pill.Y, Y, DeltaSeconds, 16.f);
        Y += Pill.Show > 0.f ? PillHeight + PillGap : 0.f;
    }
}

int32 SHouseStatusPills::CountShown() const
{
    int32 Count = 0;
    for (const FPill& Pill : Pills) { Count += Pill.Show > 0.f ? 1 : 0; }
    return Count;
}

void SHouseStatusPills::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    static const FString Unit = TEXT("s");
    const FSlateFontInfo Font = TitleFont(15);
    const FVector2f Size = Painter.GetSize();
    for (int32 Effect = 0; Effect < FHouseHudView::EffectCount; ++Effect)
    {
        const FPill& Pill = Pills[Effect];
        if (Pill.Show <= 0.f)
        {
            continue;
        }
        const FEffectLook& Look = GetLook(Effect);
        const FHouseEffectState& State = Pill.State;
        const EHouseEffect Kind = static_cast<EHouseEffect>(Effect);
        const bool bNose = Kind == EHouseEffect::Nose;
        const bool bSeconds = !bNose && Kind != EHouseEffect::Robbing;
        const FString& Title = State.bVariant && !Look.Variant.IsEmpty() ? Look.Variant : Look.Title;
        // The tickle goes from minty to angry red.
        const FLinearColor Color = !bNose ? Look.Color : State.Ratio < 0.5f ? FMath::Lerp(Mint, Gold, 2.f * State.Ratio) : FMath::Lerp(Gold, Coral, 2.f * State.Ratio - 1.f);
        const float TitleWidth = Painter.GetTextWidth(Title, Font);
        constexpr float BarWidth = 84.f;
        const float Width = 36.f + TitleWidth + (bSeconds ? 56.f : BarWidth + 10.f) + 12.f;

        // Slides in, but only fades out.
        const float In = EaseOut(Pill.Age / FadeInSeconds);
        const float Wobble = static_cast<float>(Time);
        const float Shake = State.bUrgent ? 2.6f * FMath::Exp(-2.5f * Pill.Age) * FMath::Sin(Wobble * 48.f) : 0.f;
        const FVector2f At(0.5f * (Size.X - Width), Size.Y - Base - Pill.Y - PillHeight);
        const FVector2f Middle(0.5f * Size.X, At.Y + 0.5f * PillHeight);
        const FHouseHudPainter Body = Painter.Group(FVector2f(Shake, 12.f * (1.f - In)), 1.f + 0.10f * FMath::Exp(-9.f * Pill.Age), Middle, Pill.Show);
        const float Flash = State.bUrgent ? Pulse(Time, 2.6f) : 0.f;
        Body.Panel(At, FVector2f(Width, PillHeight), 0.5f * PillHeight, Color.CopyWithNewOpacity(0.45f + 0.55f * Flash), State.bUrgent ? 2.f : 1.f);
        const FHouseHudPainter Content = Body.Above(3);
        Content.Box(At + FVector2f(3.f), FVector2f(Width - 6.f, PillHeight - 6.f), 0.5f * PillHeight, Color.CopyWithNewOpacity(0.04f + 0.12f * Flash));

        const FHouseHudPainter Front = Content.Above(1);
        const FHouseHudPainter Top = Content.Above(2);
        const FVector2f Emblem(At.X + 18.f, Middle.Y);
        const float Tilt = bNose ? 16.f * (0.3f + State.Ratio) * FMath::Sin(Wobble * (6.f + 14.f * State.Ratio))
            : Kind == EHouseEffect::Robbing ? 14.f * FMath::Sin(Wobble * 22.f) : 0.f;
        if (bSeconds)
        {
            Front.Ring(Emblem, 10.5f, 2.5f, 1.f, Cream.CopyWithNewOpacity(0.13f));
            Top.Ring(Emblem, 10.5f, 2.5f, State.Ratio, Color);
        }
        Top.Icon(Look.Icon, Emblem, bSeconds ? 11.f : 18.f, Color, Tilt);
        Top.Text(Title, Font, FVector2f(At.X + 36.f, Middle.Y), Cream);
        if (bSeconds)
        {
            Top.Number(State.Seconds, true, Unit, Font, FVector2f(At.X + Width - 13.f, Middle.Y), Color, EAlign::Right);
        }
        else
        {
            const FVector2f Bar(At.X + 36.f + TitleWidth + 10.f, Middle.Y - 3.f);
            Front.Box(Bar, FVector2f(BarWidth, 6.f), 3.f, Cream.CopyWithNewOpacity(0.13f));
            Top.Box(Bar, FVector2f(FMath::Max(6.f, BarWidth * State.Ratio), 6.f), 3.f, Color);
        }
    }
}

void SHouseCapturedPill::Construct(const FArguments&)
{
    SetCanTick(false);
    ForceVolatile(true);
}

int32 SHouseCapturedPill::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
    const int32 Layer, const FWidgetStyle& Style, bool) const
{
    using namespace HouseHud;
    static const FString Title = TEXT("CAPTURED!"), Unit = TEXT("s");
    const FHouseHudPainter Painter(Geometry, Elements, Layer, Style);
    const FSlateFontInfo Font = TitleFont(14);
    const FVector2f Size = Painter.GetSize();
    const FVector2f Middle = 0.5f * Size;
    const float Beat = Pulse(Time, 1.7f);
    const FHouseHudPainter Body = Painter.Group(FVector2f::ZeroVector, 1.f + 0.025f * Beat, Middle);
    Body.Box(FVector2f(-3.f), Size + FVector2f(6.f), 0.5f * Size.Y + 3.f, Coral.CopyWithNewOpacity(0.35f * Beat));
    Body.Above(1).Box(FVector2f::ZeroVector, Size, 0.5f * Size.Y, FMath::Lerp(FLinearColor(0.62f, 0.05f, 0.06f), Coral, Beat));
    const FHouseHudPainter Front = Body.Above(2);
    const FHouseHudPainter Top = Body.Above(3);
    // Until the kid wriggles free.
    const FVector2f Emblem(21.f, Middle.Y);
    Front.Ring(Emblem, 12.f, 3.f, 1.f, Ink.CopyWithNewOpacity(0.45f));
    Top.Ring(Emblem, 12.f, 3.f, Seconds / HousePlaypenTiming::Knockdown, Cream);
    Top.Icon(EHouseIcon::Alert, Emblem, 12.f, Cream);
    Top.Text(Title, Font, FVector2f(41.f, Middle.Y), Cream);
    Top.Number(Seconds, true, Unit, Font, FVector2f(Size.X - 15.f, Middle.Y), Cream, EAlign::Right);
    return Painter.GetTopLayer();
}

// ---------------------------------------------------------------------------------------------------------------
// News
// ---------------------------------------------------------------------------------------------------------------

void SHouseEventPill::Push(FHouseNewsText Text)
{
    using namespace HouseHud;
    if (IsShowing() && Text.Weight < Shown.Weight && Age < ShowSeconds)
    {
        if (Waiting.Line.IsEmpty() || Text.Weight >= Waiting.Weight)
        {
            Waiting = MoveTemp(Text);
            WaitingAge = 0.f;
        }
        return;
    }
    // Two at once: the first one comes back for its turn, unless this is more of the same.
    if (IsShowing() && Age < FadeInSeconds && Waiting.Line.IsEmpty() && Shown.Icon != Text.Icon)
    {
        Waiting = Shown;
        WaitingAge = Age;
    }
    Replace(MoveTemp(Text));
}

void SHouseEventPill::Replace(FHouseNewsText Text)
{
    if (IsShowing())
    {
        Leaving = MoveTemp(Shown);
        LeavingAge = 0.f;
    }
    Shown = MoveTemp(Text);
    Age = 0.f;
}

void SHouseEventPill::Clear()
{
    Shown = Waiting = Leaving = FHouseNewsText();
    LeavingAge = 10.f;
}

void SHouseEventPill::Advance(const FHouseHudView&, const AHouseHUD&, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    Age += DeltaSeconds;
    LeavingAge += DeltaSeconds;
    WaitingAge += DeltaSeconds;
    if (!Waiting.Line.IsEmpty() && (!IsShowing() || Age >= ReadSeconds))
    {
        FHouseNewsText Next = MoveTemp(Waiting);
        Waiting = FHouseNewsText();
        if (WaitingAge < StaleSeconds) { Replace(MoveTemp(Next)); }
    }
    if (IsShowing() && Age >= ShowSeconds)
    {
        Shown = FHouseNewsText();
    }
}

void SHouseEventPill::PaintPill(const FHouseHudPainter& Painter, const FHouseNewsText& Text, const float Alpha, const float Lift) const
{
    using namespace HouseHud;
    const FSlateFontInfo Font = BodyFont(16);
    const float Width = 46.f + Painter.GetTextWidth(Text.Line, Font);
    const FVector2f At(0.5f * (Painter.GetSize().X - Width), NewsTop + Drop);
    const FHouseHudPainter Body = Painter.Group(FVector2f(0.f, Lift), 1.f, FVector2f::ZeroVector, Alpha);
    Body.Box(At, FVector2f(Width, NewsHeight), 0.5f * NewsHeight, Ink.CopyWithNewOpacity(PanelOpacity), Text.Accent.CopyWithNewOpacity(0.55f), 1.f);
    Body.Above(1).Icon(Text.Icon, At + FVector2f(18.f, 0.5f * NewsHeight), 16.f, Text.Accent);
    Body.Above(1).Text(Text.Line, Font, At + FVector2f(32.f, 0.5f * NewsHeight), Cream);
}

void SHouseEventPill::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    if (LeavingAge < FadeInSeconds)
    {
        const float Out = EaseOut(LeavingAge / FadeInSeconds);
        PaintPill(Painter, Leaving, 1.f - Out, 10.f * Out);
    }
    if (IsShowing())
    {
        const float In = EaseOut(Age / FadeInSeconds);
        PaintPill(Painter.Above(2), Shown, In * FMath::Clamp((ShowSeconds - Age) / FadeOutSeconds, 0.f, 1.f), -10.f * (1.f - In));
    }
}

void SHouseSignalChip::Advance(const FHouseHudView& View, const AHouseHUD&, const float DeltaSeconds)
{
    using namespace HouseHud;
    Time += DeltaSeconds;
    // It fades in, but a host that speaks again takes it away at once.
    const bool bQuiet = View.bVisible && View.HostSilenceSeconds > QuietSeconds;
    Show = bQuiet ? Fade(Show, true, DeltaSeconds, 0.35f) : 0.f;
}

void SHouseSignalChip::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    if (Show <= 0.f)
    {
        return;
    }
    static const FString Caption = TEXT("CONNECTION UNSTABLE");
    const FSlateFontInfo Font = BodyFont(FHouseUIStyle::SmallestText);
    const FVector2f At(24.f, 24.f);
    const FVector2f Size(54.f + Painter.GetTextWidth(Caption, Font), 34.f);
    const FHouseHudPainter Chip = Painter.Group(FVector2f::ZeroVector, 1.f, FVector2f::ZeroVector, EaseOut(Show));
    Chip.Panel(At, Size, 12.f, Amber.CopyWithNewOpacity(0.7f));
    const float Middle = At.Y + 0.5f * Size.Y;
    Chip.Above(3).Icon(EHouseIcon::Wave, FVector2f(At.X + 21.f, Middle), 18.f, Amber.CopyWithNewOpacity(0.55f + 0.45f * Pulse(Time, 1.4f)));
    Chip.Above(3).Text(Caption, Font, FVector2f(At.X + 38.f, Middle), Gold);
}

// ---------------------------------------------------------------------------------------------------------------
// The parent receiver
// ---------------------------------------------------------------------------------------------------------------

void SHouseMonitorScreen::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    using namespace HouseHud;
    Time += DeltaSeconds;
    const AHouseSeeker* Mom = Cast<AHouseSeeker>(HUD.GetOwningPlayerController()->GetPawn());
    const UHouseNannyMonitor* Receiver = Mom && View.Phase == EHousePhase::Hunt && Mom->GetMonitor().IsOpen() ? &Mom->GetMonitor() : nullptr;
    Show = Fade(Show, Receiver != nullptr, DeltaSeconds);
    // Nothing may hold on to a picture whose owner is gone.
    Picture.SetResourceObject(Receiver ? Receiver->GetScreen() : nullptr);
    const AHouseNannyCam* Cam = Receiver ? Receiver->GetCam() : nullptr;
    if (!Receiver)
    {
        return;
    }
    Trouble = !Cam ? TEXT("NO CAMS UP") : nullptr;
    if (const int32 Number = Cam ? Cam->GetNumber() : 0; Number != CamNumber || (Cam && Room.IsEmpty()))
    {
        CamNumber = Number;
        Label = Cam ? FString::Printf(TEXT("CAM %02d"), Number) : FString();
        Room = Cam ? HouseRooms::Find(Cam->GetActorLocation()).Name : FString();
    }
}

void SHouseMonitorScreen::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    constexpr float Rim = 9.f, Head = 25.f;
    static const FLinearColor Shell(0.62f, 0.60f, 0.53f), Shade(0.20f, 0.19f, 0.165f), Lamp(1.f, 0.05f, 0.03f), Phosphor(0.42f, 1.f, 0.52f);
    const FVector2f Frame = Painter.GetSize(), Size = GetPictureSize(Frame.X);
    const FVector2f Case = Size + FVector2f(2.f * Rim, Rim + Head);
    const FVector2f At = Frame - Case - FVector2f(Margin, Bottom);
    const float In = EaseOut(Show);
    // It comes up from the hip.
    const FHouseHudPainter Body = Painter.Group(FVector2f(0.f, 70.f * (1.f - In)), 1.f, FVector2f::ZeroVector, In);
    Body.Box(At + FVector2f(Case.X - 34.f, -24.f), FVector2f(7.f, 32.f), 3.5f, Shade);
    Body.Above(1).Box(At, Case, 15.f, Shell, Shade, 2.f);
    const FHouseHudPainter Front = Body.Above(2);
    const FVector2f Screen = At + FVector2f(Rim, Head);
    Front.Box(Screen - FVector2f(3.f, 3.f), Size + FVector2f(6.f, 6.f), 5.f, FLinearColor(0.004f, 0.006f, 0.005f));
    if (Picture.GetResourceObject()) { Body.Above(3).Image(Picture, Screen, Size, FLinearColor::White); }

    const FHouseHudPainter Words = Body.Above(4);
    const FSlateFontInfo Font = TitleFont(FHouseUIStyle::SmallestText);
    const float Middle = At.Y + 0.5f * Head;
    Words.Disc(FVector2f(At.X + Case.X - 17.f, Middle), 3.6f, Lamp.CopyWithNewOpacity(FMath::Frac(static_cast<float>(Time)) < 0.6f ? 1.f : 0.25f));
    // Three slots of a small loudspeaker.
    for (int32 Slot = 0; Slot < 3; ++Slot) { Words.Box(FVector2f(At.X + Case.X - 62.f + 9.f * Slot, Middle - 5.f), FVector2f(4.f, 10.f), 2.f, Shade); }
    if (Trouble)
    {
        Words.Text(Trouble, Font, Screen + 0.5f * Size, Phosphor, EAlign::Center);
        return;
    }
    Words.Text(Label, Font, FVector2f(At.X + 15.f, Middle), FLinearColor(0.02f, 0.02f, 0.018f));
    Words.Text(Room, BodyFont(FHouseUIStyle::SmallestText), Screen + FVector2f(9.f, Size.Y - 13.f), Phosphor, EAlign::Left, true);
}

// ---------------------------------------------------------------------------------------------------------------
// Voices, briefing and spectating
// ---------------------------------------------------------------------------------------------------------------

void SHouseVoiceChips::Advance(const FHouseHudView& View, const AHouseHUD&, const float DeltaSeconds)
{
    using namespace HouseHud;
    Time += DeltaSeconds;
    for (FChip& Chip : Chips) { Chip.bTalking = false; }
    for (const FHouseVoiceChip& Voice : View.Voices)
    {
        FChip* Chip = Chips.FindByPredicate([&Voice](const FChip& Known) { return Known.PlayerId == Voice.PlayerId; });
        if (!Chip)
        {
            // The local player always comes first, nearest the corner.
            Chip = &Chips[Chips.Insert(FChip(), Voice.bMe ? 0 : Chips.Num())];
            Chip->PlayerId = Voice.PlayerId;
            // Nobody needs their own name to know that their microphone is open.
            Chip->Name = Voice.bMe || !Voice.Player ? FString() : Voice.bMom ? FString(TEXT("Mom"))
                : FHouseSocialSettings::Get().DisplayPlayerName(Shorten(Voice.Player->GetPlayerName()), Voice.ColorIndex, false);
            Chip->Color = PlayerColor(Voice.bMom, Voice.ColorIndex);
        }
        Chip->bTalking = true;
        Chip->Level = FMath::FInterpTo(Chip->Level, Voice.Level, DeltaSeconds, 18.f);
    }
    for (FChip& Chip : Chips)
    {
        // Lingers through the gaps between words.
        Chip.Show = Fade(Chip.Show, Chip.bTalking, DeltaSeconds);
        if (!Chip.bTalking) { Chip.Level = FMath::FInterpTo(Chip.Level, 0.f, DeltaSeconds, 10.f); }
    }
    Chips.RemoveAll([](const FChip& Chip) { return Chip.Show <= 0.f; });
}

void SHouseVoiceChips::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    static constexpr float Weights[] = {0.55f, 0.85f, 1.f, 0.75f, 0.5f};
    const FSlateFontInfo Font = BodyFont(FHouseUIStyle::SmallestText);
    float Bottom = Painter.GetSize().Y - 24.f;
    for (const FChip& Chip : Chips)
    {
        const float In = EaseOut(Chip.Show * 2.f);
        const FVector2f At(24.f, Bottom - 34.f);
        const float Middle = At.Y + 17.f;
        const FHouseHudPainter Body = Painter.Group(FVector2f(-30.f * (1.f - In), 0.f), 1.f, FVector2f::ZeroVector, In);
        Body.Panel(At, FVector2f(Chip.Name.IsEmpty() ? 56.f : 62.f + Painter.GetTextWidth(Chip.Name, Font), 34.f), 17.f, Chip.Color.CopyWithNewOpacity(0.35f + 0.6f * Chip.Level));
        const FHouseHudPainter Content = Body.Above(3);
        for (int32 Bar = 0; Bar < UE_ARRAY_COUNT(Weights); ++Bar)
        {
            const float Wave = 0.55f + 0.45f * FMath::Sin(static_cast<float>(Time) * (9.f + 2.3f * Bar) + 1.7f * Bar);
            const float Height = 4.f + 16.f * Weights[Bar] * Wave * FMath::Max(0.12f, Chip.Level);
            Content.Box(FVector2f(At.X + 15.f + 5.5f * Bar, Middle - 0.5f * Height), FVector2f(3.5f, Height), 1.75f, Chip.Color);
        }
        Content.Text(Chip.Name, Font, FVector2f(At.X + 47.f, Middle), Cream);
        Bottom -= 42.f * In;
    }
}

void SHouseBriefCard::Advance(const FHouseHudView& View, const AHouseHUD&, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    bBlackout = View.bBlackout;
    bGlance = View.Phase == EHousePhase::Glance;
    const bool bBedtime = View.Mode == EHouseMatchMode::MidnightSnack;
    const TCHAR* Wanted = View.bWaiting ? TEXT("YOU'RE IN NEXT") : View.bMomSide ? (bBedtime ? TEXT("YOU DOZED OFF ON THE COUCH") : TEXT("THE KIDS ARE HIDING"))
        : bBedtime ? TEXT("MOM IS TURNING IN") : TEXT("MOM IS PARKING");
    if (Written != Wanted)
    {
        Written = Wanted;
        Headline = Wanted;
    }
}

void SHouseBriefCard::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    if (!bBlackout)
    {
        return;
    }
    const FVector2f Size = Painter.GetSize();
    const FVector2f Middle(0.5f * Size.X, 0.5f * Size.Y - 40.f);
    Painter.Box(FVector2f(-2.f), Size + FVector2f(4.f), 0.f, FLinearColor(0.004f, 0.002f, 0.007f));
    const FHouseHudPainter Front = Painter.Above(1);
    Front.Disc(Middle, 38.f, Coral);
    Front.Above(1).Icon(bGlance ? EHouseIcon::House : EHouseIcon::Moon, Middle + FVector2f(0.f, 3.f * FMath::Sin(static_cast<float>(Time) * 2.4f)), 42.f, Cream);
    Front.Text(Headline, TitleFont(28), Middle + FVector2f(0.f, 78.f), Cream, EAlign::Center);
    for (int32 Dot = 0; Dot < 3; ++Dot)
    {
        Front.Disc(Middle + FVector2f(18.f * (Dot - 1), 116.f), 4.f, Cream.CopyWithNewOpacity(0.2f + 0.7f * Pulse(Time - 0.18 * Dot, 0.9f)));
    }
}

TSharedRef<SWidget> SHouseDock::MakeKey(const EHouseAction Action)
{
    return SNew(SKeycapBadge).Action(Action).Compact(true).Style(EHouseKeycapStyle::Highlight)
        .bPressed_Lambda([this, Action] { return Owner.IsValid() && HouseKeys::IsDown(*Owner, Action); })
        .CooldownSeconds_Lambda([this, Action] { return Action == EHouseAction::TossToy ? TossSeconds : 0.f; })
        .CooldownRatio_Lambda([this, Action] { return Action == EHouseAction::TossToy ? TossRatio : 0.f; });
}

TSharedRef<SWidget> SHouseDock::MakeWords(const TCHAR* Words) const
{
    return SNew(STextBlock).Font(HouseHud::BodyFont(FHouseUIStyle::SmallestText)).Text(FText::FromString(Words)).ColorAndOpacity(HouseHud::Cream);
}

void SHouseDock::Construct(const FArguments&)
{
    using namespace HouseHud;
    SetVisibility(EVisibility::HitTestInvisible);
    PanelBrush.OutlineSettings.Color = FSlateColor(Line);
    PanelBrush.OutlineSettings.Width = 1.f;
    const auto Gap = [this](const TAttribute<EVisibility>& Shows)
    {
        return SNew(STextBlock).Font(BodyFont(FHouseUIStyle::SmallestText)).Text(FText::FromString(TEXT("·"))).ColorAndOpacity(Muted).Visibility(Shows);
    };
    const auto When = [](TFunction<bool()> Test)
    {
        return TAttribute<EVisibility>::CreateLambda([Test = MoveTemp(Test)] { return Test() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; });
    };
    const auto Arrow = [](const TCHAR* Sign) { return SNew(STextBlock).Font(TitleFont(16)).Text(FText::FromString(Sign)).ColorAndOpacity(Muted); };
    const TAttribute<EVisibility> CanWatch = When([this] { return bCanWatch; }), CanReturn = When([this] { return bDetained; });
    ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, Bottom)
    [
        SNew(SBox).MaxDesiredWidth(MaxWidth).Visibility(When([this] { return Mode != EMode::Hidden; }))
        [
            SNew(SBackgroundBlur).BlurStrength(4.f).CornerRadius(FVector4(17.f))
            [
                SNew(SBorder).BorderImage(&PanelBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(0.62f)).Padding(FMargin(8.f, 4.f))
                [
                    SNew(SOverlay)
                    + SOverlay::Slot().HAlign(HAlign_Center)
                    [
                        SNew(SHorizontalBox).Visibility(When([this] { return Mode == EMode::Toss; }))
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeKey(EHouseAction::TossToy)]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)[MakeWords(TEXT("Toss Toy"))]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0)[Gap(CanWatch)]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).Visibility(CanWatch)[MakeKey(EHouseAction::WatchTeam)]]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 2, 0)[SNew(SBox).Visibility(CanWatch)[MakeWords(TEXT("Watch Teammates"))]]
                    ]
                    + SOverlay::Slot()
                    [
                        SNew(SHorizontalBox).Visibility(When([this] { return Mode == EMode::Watch; }))
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeKey(EHouseAction::WatchPrevious)]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 4, 0)[Arrow(TEXT("‹"))]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
                        [
                            SNew(SBox).WidthOverride(9.f).HeightOverride(9.f)
                            [SNew(SBorder).BorderImage(GetRoundBrush(4)).BorderBackgroundColor_Lambda([this] { return FSlateColor(NameColor); })]
                        ]
                        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                        [
                            SAssignNew(Name, STextBlock).Font(BodyFont(FHouseUIStyle::SmallestText)).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                            .ColorAndOpacity_Lambda([this] { return FSlateColor(NameColor); })
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 3, 0)[Arrow(TEXT("›"))]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeKey(EHouseAction::WatchNext)]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[SNew(SBox).Visibility(CanReturn)[MakeKey(EHouseAction::WatchTeam)]]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 2, 0)[SNew(SBox).Visibility(CanReturn)[MakeWords(TEXT("Return"))]]
                    ]
                ]
            ]
        ]
    ];
}

void SHouseDock::Update(const FHouseHudView& View, const APlayerController& Player, const bool bMenuOpen)
{
    using namespace HouseHud;
    Owner = &Player;
    bDetained = View.bCaged;
    bCanWatch = View.bCanWatchTeam;
    const bool bShows = View.bVisible && !bMenuOpen && !View.bBlackout;
    Mode = !bShows ? EMode::Hidden : View.bWaiting || (bDetained && View.Spectated) ? EMode::Watch : bDetained ? EMode::Toss : EMode::Hidden;
    if (const AHouseHider* Kid = Mode == EMode::Toss ? Cast<AHouseHider>(Player.GetPawn()) : nullptr)
    {
        TossSeconds = Kid->GetToyCooldownRemaining();
        TossRatio = FMath::Clamp(TossSeconds / Kid->GetToyCooldown(), 0.f, 1.f);
    }
    const FHouseSocialSettings& Social = FHouseSocialSettings::Get();
    if (Mode != EMode::Watch || (bWritten && Shown.Get() == View.Spectated && bNameHidden == Social.HidesLobbyNames()))
    {
        return;
    }
    bWritten = true;
    bNameHidden = Social.HidesLobbyNames();
    Shown = View.Spectated;
    const AHousePlayerState* Seen = Cast<AHousePlayerState>(View.Spectated);
    // The label over their head already says who is an AI player.
    FString Called = Seen ? Seen->GetPlayerName() : FString();
    Called.RemoveFromStart(HouseBots::NameTag);
    Name->SetText(FText::FromString(!Seen ? FString(TEXT("THE HOUSE")) : Seen->IsMom() ? FString(TEXT("MOM"))
        : Social.DisplayPlayerName(Shorten(Called), Seen->ColorIndex, false)));
    NameColor = Seen ? PlayerColor(Seen->IsMom(), Seen->ColorIndex) : Cream;
}

FText SHouseDock::GetShownName() const { return Name->GetText(); }

// ---------------------------------------------------------------------------------------------------------------
// The whole HUD
// ---------------------------------------------------------------------------------------------------------------

template <typename ZoneType>
TSharedRef<SWidget> SHouseGameplayHUD::AddZone(TSharedPtr<ZoneType>& Zone)
{
    SAssignNew(Zone, ZoneType);
    Zones.Add(Zone.ToSharedRef());
    return Zone.ToSharedRef();
}

void SHouseGameplayHUD::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);
    SetRenderTransformPivot(FVector2D(0.5, 0.5));
    ChildSlot
    [
        // Back to front. What belongs to the world or covers it fills the screen; everything else keeps to the safe frame.
        SNew(SOverlay)
        .Visibility_Lambda([this] { return View.bVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        + SOverlay::Slot()[AddZone(ScreenFx)]
        + SOverlay::Slot()[AddZone(Markers)]
        + SOverlay::Slot()[AddZone(Team)]
        + SOverlay::Slot()[AddZone(SoundRing)]
        + SOverlay::Slot()[AddZone(Reticle)]
        + SOverlay::Slot()[AddZone(Brief)]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer)
            [
                SNew(SOverlay)
                + SOverlay::Slot()[AddZone(Pills)]
                + SOverlay::Slot()[AddZone(Voices)]
                + SOverlay::Slot()[AddZone(Monitor)]
                + SOverlay::Slot()[SAssignNew(Dock, SHouseDock)]
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, SHouseMatchClock::Top, 0.f, 0.f)
                [
                    SNew(SBackgroundBlur).BlurStrength(4.f).CornerRadius(FVector4(0.5f * SHouseMatchClock::Height))
                    .Visibility_Lambda([this] { return Clock->IsResting() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
                    [SNew(SBox).HeightOverride(SHouseMatchClock::Height).WidthOverride_Lambda([this] { return Clock->GetWidth(); })]
                ]
                + SOverlay::Slot()[AddZone(Score)]
                + SOverlay::Slot()[AddZone(EventPill)]
                + SOverlay::Slot()[AddZone(Clock)]
                + SOverlay::Slot()[AddZone(Snacks)]
                + SOverlay::Slot()[AddZone(Signal)]
            ]
        ]
    ];
}

void SHouseGameplayHUD::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Refresh(InDeltaTime);
}

void SHouseGameplayHUD::Refresh(const float DeltaSeconds)
{
    using namespace HouseHud;
    const AHouseHUD* HUD = OwnerHUD.Get();
    const APlayerController* Player = HUD ? HUD->GetOwningPlayerController() : nullptr;
    const AHouseGameState* State = Player && Player->GetWorld() ? Player->GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    if (!State)
    {
        View = FHouseHudView();
        return;
    }
    View.Update(*Player);
    Dock->Update(View, *Player, HUD->IsPauseOpen());
    ReadNews(*State, *Player);
    // The panels come in as the intro's bars go out.
    Arrival = LastPhase == EHousePhase::IntroCutscene ? 0.f : FMath::Min(1.f, Arrival + DeltaSeconds / ArrivalSeconds);
    SetRenderOpacity(EaseOut(Arrival));
    SetRenderTransform(FSlateRenderTransform(1.f + 0.06f * (1.f - EaseOut(Arrival))));
    if (View.bVisible)
    {
        AnnounceMoments();
        for (const TSharedRef<SHouseHudZone>& Zone : Zones)
        {
            Zone->Advance(View, *HUD, DeltaSeconds);
            Zone->SetVisibility(Zone->IsResting() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
        }
        EventPill->SetDrop(ScoreHeight * Score->GetPeek());
        Snacks->SetBeside(Clock->GetWidth());
    }
    else
    {
        EventPill->Clear();
        Team->Clear();
    }
    LastPhase = State->Round.Phase;
}

int32 SHouseGameplayHUD::CountZonesShown() const
{
    int32 Count = 0;
    for (const TSharedRef<SHouseHudZone>& Zone : Zones) { Count += Zone->GetVisibility() != EVisibility::Collapsed ? 1 : 0; }
    return Count;
}

void SHouseGameplayHUD::ReadNews(const AHouseGameState& State, const APlayerController& Player)
{
    const AHousePlayerState* Me = Player.GetPlayerState<AHousePlayerState>();
    const double Now = State.GetServerWorldTimeSeconds();
    for (const FHouseNews& News : State.GetNews())
    {
        if (News.Id <= LastNewsId)
        {
            continue;
        }
        LastNewsId = News.Id;
        // Old news still reaches people who have just joined, and nobody reads the news behind a blackout.
        if (!View.bVisible || View.bBlackout || View.bPractice || Now - News.At > HouseNews::FreshSeconds)
        {
            continue;
        }
        EventPill->Push(HouseNews::Describe(News, Me && News.PlayerId == Me->GetPlayerId()));
    }
}

void SHouseGameplayHUD::AnnounceMoments()
{
    using namespace HouseHud;
    if (!View.bPractice)
    {
        if (View.Phase == EHousePhase::Hunt && LastPhase == EHousePhase::Chaos)
        {
            const bool bNight = View.Mode == EHouseMatchMode::MidnightSnack;
            EventPill->Push({View.bMomSide ? TEXT("FIND THE KIDS!") : bNight ? TEXT("MOM IS AWAKE!") : TEXT("MOM IS HOME!"), Coral, bNight ? EHouseIcon::Slipper : EHouseIcon::Door, 1});
        }
        if (View.Event != LastEvent && View.Event != EHouseChaosEvent::None)
        {
            EventPill->Push({UHouseChaosEventComponent::GetTitle(View.Event), UHouseChaosEventComponent::GetAccent(View.Event), GetEventIcon(View.Event), 3});
        }
        if (View.bOverdrive && !bWasOverdrive)
        {
            EventPill->Push({TEXT("0:45 OVERDRIVE"), Amber, GetEventIcon(EHouseChaosEvent::None), 3});
        }
    }
    LastEvent = View.Event;
    bWasOverdrive = View.bOverdrive;
}
