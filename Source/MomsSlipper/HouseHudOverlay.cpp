#include "HouseHudOverlay.h"
#include "Algo/Count.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseCookieHeist.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseTutorial.h"
#include "HouseWorldRegistry.h"
#include "SceneView.h"

using EAlign = FHouseHudPainter::EAlign;

namespace
{
    const FLinearColor SonarColor(0.35f, 1.f, 0.65f);

    /** Full in the middle, fading over In seconds at the start and Out at the end. */
    float Envelope(const float Age, const float Left, const float In, const float Out)
    {
        return FMath::Clamp(Age / In, 0.f, 1.f) * FMath::Clamp(Left / Out, 0.f, 1.f);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Screen effects
// ---------------------------------------------------------------------------------------------------------------

void SHouseScreenFx::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    StinkLeft = View.Get(EHouseEffect::Stink).Seconds;
    StinkAge = HouseFartTuning::MomSlowSeconds - StinkLeft;
    LegoLeft = View.Get(EHouseEffect::Lego).Seconds;
    LegoAge = HouseMischiefTuning::LegoHopSeconds - LegoLeft;
    const AHouseSeeker* Mom = Cast<AHouseSeeker>(HUD.GetOwningPlayerController()->GetPawn());
    SonarLeft = Mom && View.Phase == EHousePhase::Hunt ? static_cast<float>(Mom->SonarUntil - HUD.GetWorld()->GetTimeSeconds()) : 0.f;
    SonarAge = HouseChaosTuning::SonarSeconds - SonarLeft;
    if (VignetteBrush.GetResourceObject() != HUD.GetStinkVignette())
    {
        VignetteBrush.SetResourceObject(HUD.GetStinkVignette());
    }
    if (EdgeBrush.GetResourceObject() != HUD.GetEdgeVignette())
    {
        EdgeBrush.SetResourceObject(HUD.GetEdgeVignette());
    }
    Tension = View.bBlackout ? 0.f : HUD.GetTension().GetAmount();
    Thump = HUD.GetTension().GetThump();
    Rescue = HouseHud::Fade(Rescue, View.bRescueInProgress, DeltaSeconds, 0.35f, 0.35f);
}

void SHouseScreenFx::PaintStink(const FHouseHudPainter& Painter) const
{
    static const FLinearColor Greens[] = {
        FLinearColor(0.036f, 0.30f, 0.002f), FLinearColor(0.14f, 0.50f, 0.010f), FLinearColor(0.010f, 0.14f, 0.001f)};
    const FVector2f Size = Painter.GetSize();
    const float Strength = Envelope(StinkAge, StinkLeft, 0.15f, 0.5f);
    Painter.Box(FVector2f::ZeroVector, Size, 0.f, FLinearColor(0.10f, 0.50f, 0.01f, 0.05f * Strength));
    if (!VignetteBrush.GetResourceObject())
    {
        return;
    }
    // Three layers breathing out of phase, each slightly rotated, give the rim a wavy, sloshing motion.
    for (int32 Layer = 0; Layer < 3; ++Layer)
    {
        const float Phase = static_cast<float>(Time) * (2.3f + Layer * 0.9f) + Layer * 2.1f;
        const FVector2f Grown = Size * (1.08f + 0.06f * FMath::Sin(Phase) + Layer * 0.05f);
        const FVector2f Wobble(FMath::Sin(Phase * 0.7f) * 0.018f * Size.X, FMath::Cos(Phase * 0.9f) * 0.022f * Size.Y);
        Painter.Above(1 + Layer).Image(VignetteBrush, 0.5f * (Size - Grown) + Wobble, Grown,
            Greens[Layer].CopyWithNewOpacity((Layer == 0 ? 0.42f : 0.24f) * Strength), FMath::Sin(Phase * 0.6f) * 2.5f);
    }
}

void SHouseScreenFx::PaintLegos(const FHouseHudPainter& Painter) const
{
    static const FLinearColor Colors[] = {
        FLinearColor(0.91f, 0.15f, 0.15f), FLinearColor(0.12f, 0.42f, 0.92f), FLinearColor(1.f, 0.80f, 0.10f), FLinearColor(0.12f, 0.68f, 0.30f)};
    const FVector2f Size = Painter.GetSize();
    const float Strength = Envelope(LegoAge, LegoLeft, 0.08f, 0.35f);
    Painter.Box(FVector2f::ZeroVector, Size, 0.f, FLinearColor(1.f, 0.12f, 0.05f, 0.34f * FMath::Clamp(1.f - LegoAge / 0.35f, 0.f, 1.f)));
    // Bricks pop up from the bottom corners and tumble back down, clear of the crosshair.
    for (int32 Index = 0; Index < 18; ++Index)
    {
        const float Age = LegoAge * 1.25f - 0.03f * Index;
        if (Age <= 0.f)
        {
            continue;
        }
        const float Side = (Index % 2) ? 1.f : -1.f;
        const float Spread = FMath::Frac(Index * 0.618f);
        const FVector2f Brick(44.f + 20.f * Spread, 25.f);
        const FVector2f At(Size.X * (0.5f + Side * (0.46f - 0.20f * Spread * Age)), Size.Y * (1.02f - (1.15f + 0.45f * Spread) * Age + 0.95f * Age * Age));
        const FLinearColor Color = Colors[Index % UE_ARRAY_COUNT(Colors)].CopyWithNewOpacity(Strength);
        for (int32 Stud = 0; Stud < 3; ++Stud)
        {
            Painter.Above(1).Box(At + FVector2f(Brick.X * (0.1f + 0.3f * Stud), -7.f), FVector2f(Brick.X * 0.2f, 10.f), 2.5f, Color);
        }
        Painter.Above(2).Box(At, Brick, 4.f, Color);
        Painter.Above(3).Box(At + FVector2f(3.f, 3.f), FVector2f(Brick.X - 6.f, 3.f), 1.5f, FLinearColor(1.f, 1.f, 1.f, 0.28f * Strength));
    }
}

void SHouseScreenFx::PaintTension(const FHouseHudPainter& Painter) const
{
    // Closes in a little with every beat, and never reaches the middle.
    const FVector2f Size = Painter.GetSize();
    const FVector2f Grown = Size * (1.10f - 0.05f * Tension - 0.03f * Thump * Tension);
    const FVector2f Corner = 0.5f * (Size - Grown);
    const FLinearColor Warm(0.055f, 0.008f, 0.004f, Tension * (0.42f + 0.20f * Thump));
    Painter.Image(EdgeBrush, Corner, Grown, Warm);
}

void SHouseScreenFx::PaintZone(const FHouseHudPainter& Painter) const
{
    if (Tension > 0.f && EdgeBrush.GetResourceObject()) { PaintTension(Painter); }
    if (Rescue > 0.f && EdgeBrush.GetResourceObject())
    {
        const FVector2f Grown = Painter.GetSize() * 1.03f;
        const float Glow = Rescue * (0.30f + 0.25f * HouseHud::Pulse(Time, HouseHud::RescuePulse));
        Painter.Image(EdgeBrush, 0.5f * (Painter.GetSize() - Grown), Grown, HouseHud::Gold.CopyWithNewOpacity(Glow));
    }
    if (StinkLeft > 0.f) { PaintStink(Painter); }
    if (LegoLeft > 0.f) { PaintLegos(Painter.Above(4)); }
    for (int32 Wave = 0; Wave < 3 && SonarLeft > 0.f; ++Wave)
    {
        const float Reach = FMath::Frac(SonarAge * 0.8f + Wave / 3.f);
        Painter.Ring(0.5f * Painter.GetSize(), 60.f + 440.f * Reach, 3.f, 1.f, SonarColor.CopyWithNewOpacity(0.45f * (1.f - Reach)));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// World markers
// ---------------------------------------------------------------------------------------------------------------

FHouseHudLens::FHouseHudLens(const APlayerController* InPlayer, const FVector2f InSize) : Size(InSize)
{
    const ULocalPlayer* Local = InPlayer ? InPlayer->GetLocalPlayer() : nullptr;
    FSceneViewProjectionData Projection;
    if (Local && Local->ViewportClient && Local->GetProjectionData(Local->ViewportClient->Viewport, Projection))
    {
        bValid = true;
        ToScreen = Projection.ComputeViewProjectionMatrix();
        InPlayer->GetPlayerViewPoint(Eye, Look);
    }
}

bool FHouseHudLens::Find(const FVector& Place, FVector2f& OutPoint) const
{
    const FVector4 Seen = ToScreen.TransformFVector4(FVector4(Place, 1.0));
    if (Seen.W <= 0.0)
    {
        return false;
    }
    OutPoint = Size * FVector2f(static_cast<float>(0.5 + 0.5 * Seen.X / Seen.W), static_cast<float>(0.5 - 0.5 * Seen.Y / Seen.W));
    return true;
}

bool FHouseHudLens::Hold(const FVector& Place, const FVector2f Reach, FVector2f& OutPoint) const
{
    const FVector2f Middle = 0.5f * Size;
    const bool bInFront = Find(Place, OutPoint);
    if (bInFront && FMath::Abs(OutPoint.X - Middle.X) <= Reach.X && FMath::Abs(OutPoint.Y - Middle.Y) <= Reach.Y)
    {
        return true;
    }
    const FVector Seen = Look.UnrotateVector(Place - Eye);
    FVector2f Way = bInFront ? OutPoint - Middle : FVector2f(static_cast<float>(Seen.Y), -static_cast<float>(Seen.Z));
    if (Way.IsNearlyZero()) { Way = FVector2f(0.f, 1.f); }
    OutPoint = Middle + Way * FMath::Min(Reach.X / FMath::Max(1.f, FMath::Abs(Way.X)), Reach.Y / FMath::Max(1.f, FMath::Abs(Way.Y)));
    return false;
}

int32 SHouseWorldMarkers::Count(const EHouseIcon Icon) const
{
    return Algo::CountIf(Markers, [Icon](const FMarker& Marker) { return Marker.Icon == Icon; });
}

void SHouseWorldMarkers::AddDistance(FMarker Marker, const FVector& Eye)
{
    static const FString Meters = TEXT("m");
    Marker.Number = FMath::Max(1.f, FMath::RoundToFloat(static_cast<float>(FVector::Distance(Marker.Place, Eye)) / 100.f));
    Marker.Unit = &Meters;
    Markers.Add(Marker);
}

void SHouseWorldMarkers::AddMomMarkers(const AHouseSeeker& Mom, const FHouseHudView& View, const double Now)
{
    using namespace HouseHud;
    static const FString Playpen = TEXT("PLAYPEN!"), Achoo = TEXT("ACHOO!");
    const UWorld* World = Mom.GetWorld();
    const auto Shout = [this](const FVector& Place, const FString& Label, const FLinearColor& Color, const EHouseIcon Icon)
    {
        Markers.Add({EStyle::Shout, Icon, Place, Color, &Label});
    };
    if (const AHouseCage* Cage = AHouseCage::FindAny(World); Cage && Cage->HasActiveMomAlert(Now))
    {
        Shout(Cage->GetLockWorldLocation() + FVector(0, 0, 55), Playpen, Coral, EHouseIcon::Lock);
    }
    for (const AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(World))
    {
        if (Spot->HasActiveSneezeAlert(Now))
        {
            Shout(Spot->GetActorLocation() + FVector(0, 0, 75), Achoo, Coral, EHouseIcon::Feather);
        }
    }
    if (View.Phase == EHousePhase::Hunt && Now < Mom.SonarUntil)
    {
        if (SonarRoom != Mom.SonarRoom)
        {
            SonarRoom = Mom.SonarRoom;
        }
        // The middle of a room the neighbours named, not a kid.
        Markers.Add({EStyle::Waypoint, EHouseIcon::Phone, Mom.SonarCenter, SonarColor, &SonarRoom});
    }
    for (int32 Index = 0; Index < HouseNannyCamTuning::MaxActiveCams; ++Index)
    {
        // The room it happened in, for as long as the chime takes. Not the kid.
        const FHouseCamPing& Ping = Mom.GetCamPing(Index);
        if (View.Phase == EHousePhase::Hunt && Now < Ping.Until)
        {
            Markers.Add({EStyle::Waypoint, Ping.bPanic ? EHouseIcon::Alert : EHouseIcon::Eye, Ping.Center, Ping.bPanic ? Coral : Mint, &Ping.Label});
        }
    }
    PopLeft = static_cast<float>(Mom.BamboozledUntil - Now);
    if (PopLeft > 0.f)
    {
        PopAge = HouseSlapstickTuning::BamboozledSeconds - PopLeft;
        PopAt = Mom.BamboozledAt;
        if (PopLine != Mom.BamboozledLine)
        {
            PopLine = Mom.BamboozledLine;
        }
    }
}

void SHouseWorldMarkers::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    using namespace HouseHud;
    static const FString Seconds = TEXT("s");
    Time += DeltaSeconds;
    Markers.Reset();
    PopLeft = 0.f;
    const APlayerController* Player = HUD.GetOwningPlayerController();
    Viewer = Player;
    if (View.bBlackout || View.Phase == EHousePhase::Glance)
    {
        return;
    }
    const double Now = HUD.GetWorld()->GetTimeSeconds();
    FVector Eye;
    FRotator Look;
    Player->GetPlayerViewPoint(Eye, Look);
    const APawn* Me = Player->GetPawn();
    for (const AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(HUD.GetWorld()))
    {
        if (const AHouseCookieJar* Jar = Cast<AHouseCookieJar>(Pickup))
        {
            // The jar in your own hands needs no pointing out.
            if (Jar->IsStolen() || (Me && Jar->GetHolder() == Me))
            {
                continue;
            }
            const FVector Place = Jar->GetInteractPoint() + FVector(0, 0, 115);
            const float Heat = Jar->GetHeatRemaining();
            // Muted with a countdown while it is too hot to steal.
            Markers.Add({EStyle::Small, EHouseIcon::Cookie, Place, Heat > 0.f ? Muted : Gold, nullptr, Heat > 0.f ? Heat : -1.f, &Seconds});
        }
        else if (View.Phase == EHousePhase::Hunt && Pickup->IsAvailable() && Pickup->ShowsWaypoint())
        {
            const bool bPhone = Pickup->IsA<AHouseEventPhone>();
            AddDistance({EStyle::Waypoint, bPhone ? EHouseIcon::Phone : EHouseIcon::Candy, Pickup->GetInteractPoint() + FVector(0, 0, 45),
                UHouseChaosEventComponent::GetAccent(bPhone ? EHouseChaosEvent::PhoneCall : EHouseChaosEvent::CandyDelivery)}, Eye);
        }
    }
    if (const UHouseTutorialDirector* Lesson = UHouseTutorialDirector::Get(HUD.GetWorld()); Lesson && Lesson->HasMarker())
    {
        AddDistance({EStyle::Waypoint, Lesson->GetMarkerIcon(), Lesson->GetMarkerPlace(), Gold, &Lesson->GetMarkerLabel()}, Eye);
    }
    if (const AHouseSeeker* Mom = Cast<AHouseSeeker>(Me))
    {
        AddMomMarkers(*Mom, View, Now);
    }
}

void SHouseWorldMarkers::PaintMarker(const FHouseHudPainter& Painter, const FMarker& Marker, const FVector2f Point) const
{
    using namespace HouseHud;
    const FSlateFontInfo Font = TitleFont(Marker.Style == EStyle::Small ? 10 : 12);
    const float Beat = Pulse(Time, 0.8f);
    const float LabelWidth = Marker.Label ? Painter.GetTextWidth(*Marker.Label, Font) : 0.f;
    const float NumberWidth = Marker.Number >= 0.f ? Painter.GetNumberWidth(Marker.Number, *Marker.Unit, Font) : 0.f;
    const float Space = LabelWidth > 0.f && NumberWidth > 0.f ? 6.f : 0.f;
    const float Words = LabelWidth + Space + NumberWidth;

    if (Marker.Style == EStyle::Shout)
    {
        const float Width = 44.f + Words;
        const FVector2f At(Point.X - 0.5f * Width, Point.Y - 17.f - 9.f * FMath::Abs(FMath::Sin(static_cast<float>(Time) * 11.f)));
        Painter.Panel(At, FVector2f(Width, 34.f), 17.f, Marker.Color, 2.f);
        const FHouseHudPainter Content = Painter.Above(3);
        Content.Icon(Marker.Icon, At + FVector2f(20.f, 17.f), 17.f, Marker.Color);
        Content.Text(*Marker.Label, Font, At + FVector2f(34.f, 17.f), Cream);
        return;
    }

    const bool bWaypoint = Marker.Style == EStyle::Waypoint;
    const float Radius = bWaypoint ? 17.f : 13.f + 0.8f * Beat;
    if (bWaypoint)
    {
        const float Ripple = FMath::Frac(static_cast<float>(Time) * 1.2f);
        Painter.Ring(Point, Radius + 18.f * Ripple, 2.5f, 1.f, Marker.Color.CopyWithNewOpacity(0.9f * (1.f - Ripple)));
    }
    Painter.Above(1).Disc(Point, Radius, Ink.CopyWithNewOpacity(0.88f), Marker.Color, bWaypoint ? 2.5f : 1.5f);
    Painter.Above(2).Icon(Marker.Icon, Point, 1.15f * Radius, Marker.Color);
    if (Words <= 0.f)
    {
        return;
    }
    const FVector2f Plate(Words + 18.f, bWaypoint ? 24.f : 19.f);
    const FVector2f At(Point.X - 0.5f * Plate.X, Point.Y + Radius + 6.f);
    const float Middle = At.Y + 0.5f * Plate.Y;
    Painter.Above(1).Box(At, Plate, 0.5f * Plate.Y, Ink.CopyWithNewOpacity(0.80f));
    if (LabelWidth > 0.f)
    {
        Painter.Above(2).Text(*Marker.Label, Font, FVector2f(At.X + 9.f, Middle), Cream);
    }
    if (NumberWidth > 0.f)
    {
        Painter.Above(2).Number(Marker.Number, false, *Marker.Unit, Font, FVector2f(At.X + 9.f + LabelWidth + Space, Middle), Marker.Color);
    }
}

void SHouseWorldMarkers::PaintBamboozled(const FHouseHudPainter& Painter, const FHouseHudLens& Lens) const
{
    using namespace HouseHud;
    const FSlateFontInfo Font = TitleFont(50, 4);
    const FVector2f Size = Painter.GetSize();
    const float Room = FMath::Min(0.5f * Painter.GetTextWidth(PopLine, Font) + 24.f, 0.5f * Size.X);
    FVector2f Place(0.5f * Size.X, 0.40f * Size.Y);
    if (FVector2f Seen; Lens.Find(PopAt + FVector(0, 0, 26.f * PopAge), Seen))
    {
        // Over the pillow, but always whole and clear of the clock.
        Place.X = FMath::Clamp(Seen.X, Room, Size.X - Room);
        Place.Y = FMath::Clamp(Seen.Y, 0.27f * Size.Y, 0.44f * Size.Y);
    }
    Place.X += 5.f * FMath::Sin(static_cast<float>(Time) * 13.f);
    // Springs up out of the feathers, then floats away.
    const float Pop = FMath::Max(0.1f, 1.f + 0.9f * FMath::Exp(-PopAge * 7.f) * FMath::Cos(PopAge * 20.f));
    Painter.Group(FVector2f::ZeroVector, Pop, Place, Envelope(PopAge, PopLeft, 0.06f, 0.6f))
        .Text(PopLine, Font, Place, FMath::Lerp(Gold, FLinearColor(1.f, 0.35f, 0.6f), Pulse(Time, 1.6f)), EAlign::Center);
}

void SHouseWorldMarkers::PaintZone(const FHouseHudPainter& Painter) const
{
    const FHouseHudLens Lens(Viewer.Get(), Painter.GetSize());
    if (!Lens.IsValid())
    {
        return;
    }
    const FHouseUiFrame Frame = FHouseUiFrame::Fit(Painter.GetSize());
    const FVector2f Reach = 0.5f * FVector2f(Frame.GetSafeWidth(), Frame.GetSafeHeight()) - FVector2f(170.f, 200.f);
    for (const FMarker& Marker : Markers)
    {
        FVector2f Point;
        if (Marker.Style == EStyle::Waypoint) { Lens.Hold(Marker.Place, Reach, Point); }
        else if (!Lens.Find(Marker.Place, Point)) { continue; }
        PaintMarker(Painter, Marker, Point);
    }
    if (PopLeft > 0.f)
    {
        PaintBamboozled(Painter.Above(6), Lens);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Visual sound cues
// ---------------------------------------------------------------------------------------------------------------

void SHouseSoundCueRing::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    Arcs.Reset();
    if (View.bBlackout)
    {
        return;
    }
    FVector Eye;
    FRotator Look;
    HUD.GetOwningPlayerController()->GetPlayerViewPoint(Eye, Look);
    for (const FHouseSoundCues::FCue& Cue : HUD.GetSoundCues().GetCues())
    {
        if (Cue.IsLive())
        {
            const double Yaw = FMath::FindDeltaAngleDegrees(Look.Yaw, (Cue.Where - Eye).Rotation().Yaw);
            Arcs.Add({Cue.Kind, static_cast<float>(Yaw / 360.0), 0.35f + 0.65f * FMath::Sqrt(Cue.Loudness), Cue.Age});
        }
    }
}

void SHouseSoundCueRing::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    static const FLinearColor Tears(0.46f, 0.74f, 1.f);
    static const struct { EHouseIcon Icon; const FLinearColor& Color; } Looks[] = {
        {EHouseIcon::Slipper, Coral}, {EHouseIcon::Cloud, Cream}, {EHouseIcon::Bolt, Gold}, {EHouseIcon::Key, Mint}, {EHouseIcon::Dizzy, Tears}};
    constexpr float Share = 0.10f;
    const FVector2f Middle = 0.5f * Painter.GetSize();
    for (const FArc& Arc : Arcs)
    {
        const auto& Style = Looks[static_cast<int32>(Arc.Kind)];
        const float Show = 0.85f * Arc.Strength * Envelope(Arc.Age + 0.03f, HouseSensesTuning::CueSeconds - Arc.Age, 0.06f, 0.6f);
        const float Reach = Radius + 5.f * EaseOut(Arc.Age / 0.3f);
        const float Start = Arc.Turn - 0.5f * Share;
        Painter.Ring(Middle, Reach, 8.f, Share, Ink.CopyWithNewOpacity(0.75f * Show), Start);
        Painter.Above(1).Ring(Middle, Reach, 4.f, Share, Style.Color.CopyWithNewOpacity(Show), Start);
        const float Angle = UE_TWO_PI * Arc.Turn;
        const FVector2f Badge = Middle + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * (Reach + 19.f);
        // Pale walls would swallow a pale icon.
        Painter.Disc(Badge, 13.f, Ink.CopyWithNewOpacity(0.75f * Show));
        Painter.Above(1).Icon(Style.Icon, Badge, 17.f, Style.Color.CopyWithNewOpacity(Show));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Mom's aim
// ---------------------------------------------------------------------------------------------------------------

void SHouseReticle::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    using namespace HouseHud;
    Time += DeltaSeconds;
    const AHouseSeeker* Mom = Cast<AHouseSeeker>(HUD.GetOwningPlayerController()->GetPawn());
    bShown = Mom && !View.bBlackout && View.Phase != EHousePhase::Glance;
    if (!bShown)
    {
        return;
    }
    Charge = Mom->GetChargeAlpha();
    Cooldown = Mom->GetSlipperCooldownRatio(HUD.GetWorld()->GetGameState()->GetServerWorldTimeSeconds());
    RingShow = Fade(RingShow, Cooldown > 0.001f, DeltaSeconds);
    bInFlight = Mom->Slipper && Mom->Slipper->bInFlight;
    bStunned = View.Get(EHouseEffect::Stunned).bOn;
    Bloom = HUD.GetSlipperBloom();
    Hit = HUD.GetHitmarker(bGoldHit);
}

void SHouseReticle::PaintZone(const FHouseHudPainter& Painter) const
{
    using namespace HouseHud;
    if (!bShown)
    {
        return;
    }
    const FVector2f Middle = 0.5f * Painter.GetSize();
    const FHouseHudPainter Front = Painter.Above(1);
    const bool bCharging = Charge > 0.02f;
    const FLinearColor Color = bCharging ? FMath::Lerp(Cream, Gold, Charge) : Cream.CopyWithNewOpacity(bInFlight || Cooldown > 0.f ? 0.55f : 1.f);
    const float Gap = 8.f + 18.f * Bloom - 4.f * Charge + (bInFlight ? 8.f : 0.f);
    const float Length = 11.f + 3.f * Charge;
    for (const FVector2f& Way : {FVector2f(-1.f, 0.f), FVector2f(1.f, 0.f), FVector2f(0.f, -1.f), FVector2f(0.f, 1.f)})
    {
        const FVector2f Center = Middle + Way * (Gap + 0.5f * Length);
        const FVector2f Size = Way.Y == 0.f ? FVector2f(Length, 3.f) : FVector2f(3.f, Length);
        // A dark edge keeps it readable on white walls.
        Painter.Box(Center - 0.5f * Size - FVector2f(1.f), Size + FVector2f(2.f), 2.5f, Ink.CopyWithNewOpacity(0.45f * Color.A));
        Front.Box(Center - 0.5f * Size, Size, 1.5f, Color);
    }
    Painter.Disc(Middle, 2.8f, Ink.CopyWithNewOpacity(0.45f * Color.A));
    Front.Disc(Middle, 1.8f, Color);

    if (bCharging)
    {
        const FVector2f Bar(Middle.X - 37.f, Middle.Y + 38.f);
        Painter.Box(Bar - FVector2f(2.f), FVector2f(78.f, 10.f), 5.f, Ink.CopyWithNewOpacity(0.85f));
        Front.Box(Bar, FVector2f(FMath::Max(6.f, 74.f * Charge), 6.f), 3.f, Color);
    }
    if (RingShow > 0.f)
    {
        Painter.Ring(Middle, 30.f, 3.f, 1.f, Ink.CopyWithNewOpacity(0.50f * RingShow));
        Front.Ring(Middle, 30.f, 3.f, 1.f - Cooldown, (bStunned ? Coral : Gold).CopyWithNewOpacity(RingShow));
    }
    if (Hit > 0.f)
    {
        const float Inner = 8.f + 6.f * (1.f - Hit);
        const FLinearColor Tint = (bGoldHit ? Gold : FLinearColor::White).CopyWithNewOpacity(Hit);
        for (const FVector2f& Way : {FVector2f(-1.f, -1.f), FVector2f(1.f, -1.f), FVector2f(-1.f, 1.f), FVector2f(1.f, 1.f)})
        {
            Front.Stroke(Middle + Way * Inner, Middle + Way * (Inner + 11.f), bGoldHit ? 4.5f : 3.f, Tint);
        }
    }
}
