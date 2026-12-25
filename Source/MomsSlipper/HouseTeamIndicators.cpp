#include "HouseTeamIndicators.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseHudOverlay.h"
#include "HouseKidColors.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"

using EAlign = FHouseHudPainter::EAlign;

namespace
{
    const FName TagBone(TEXT("head"));
    constexpr float AboveHead = 28.f;
    constexpr double SightEvery = 0.1;
    constexpr double NameEvery = 1.0;
    constexpr float OpenSeconds = 0.12f;
    constexpr float WaveWidth = 13.f;
    constexpr float TagHeight = 24.f;
    /** Looking straight at somebody opens their name at any distance. */
    const double LookedAt = FMath::Cos(FMath::DegreesToRadians(6.0));

    const FSlateFontInfo& NameFont()
    {
        using namespace HouseHud;
        static const FSlateFontInfo Font = BodyFont(FHouseUIStyle::SmallestText);
        return Font;
    }

    /** The body has to be the right one too: it is swapped a moment before or after the role when a kid changes sides. */
    bool MatchesRole(const AHousePlayerState& Player, const APawn* Body)
    {
        return Player.HouseRole == EHouseRole::Seeker ? Body && Body->IsA<AHouseSeeker>() : Body && Body->IsA<AHouseHider>();
    }

    FString WriteName(const AHousePlayerState& Member)
    {
        using namespace HouseHud;
        const bool bMasked = FHouseSocialSettings::Get().HidesLobbyNames();
        const FString Name = !bMasked ? Shorten(Member.GetSafeName()) : Member.IsMom() ? FString(TEXT("Mom")) : FString(HouseKidColors::GetName(Member.ColorIndex));
        return Member.bAutoPilot ? Name + TEXT(" [AUTO]") : Name;
    }
}

bool ShouldShowTeammateTooltip(const AHousePlayerState* Viewer, const AHousePlayerState* Target)
{
    return Viewer && Target && Viewer != Target && Viewer->HouseRole == Target->HouseRole &&
        (Viewer->HouseRole == EHouseRole::Hider || Viewer->HouseRole == EHouseRole::Seeker);
}

void SHouseTeamIndicators::Clear()
{
    for (FTag& Mark : Tags)
    {
        Mark.PlayerId = INDEX_NONE;
    }
}

int32 SHouseTeamIndicators::Num() const
{
    int32 Count = 0;
    for (const FTag& Mark : Tags) { Count += Mark.PlayerId != INDEX_NONE ? 1 : 0; }
    return Count;
}

const SHouseTeamIndicators::FTag* SHouseTeamIndicators::Find(const int32 PlayerId) const
{
    for (const FTag& Mark : Tags)
    {
        if (Mark.PlayerId == PlayerId) { return &Mark; }
    }
    return nullptr;
}

void SHouseTeamIndicators::Advance(const FHouseHudView& View, const AHouseHUD& HUD, const float DeltaSeconds)
{
    Time += DeltaSeconds;
    const APlayerController* Player = HUD.GetOwningPlayerController();
    Viewer = Player;
    const AHousePlayerState* Me = Player->GetPlayerState<AHousePlayerState>();
    const EHouseTeamIndicators Wanted = FHouseSocialSettings::Get().TeamIndicators;
    const bool bPlaying = View.Phase == EHousePhase::Chaos || View.Phase == EHousePhase::Hunt;
    if (Wanted == EHouseTeamIndicators::Off || !bPlaying || View.bBlackout || HUD.IsPauseOpen() || !Me || !MatchesRole(*Me, Me->GetPawn()))
    {
        Clear();
        return;
    }
    bool bKept[HouseBots::MostPlayers] = {};
    for (const APlayerState* Base : Player->GetWorld()->GetGameState()->PlayerArray)
    {
        const AHousePlayerState* Member = Cast<AHousePlayerState>(Base);
        const AHouseCharacter* Body = Member ? Cast<AHouseCharacter>(Member->GetPawn()) : nullptr;
        if (!ShouldShowTeammateTooltip(Me, Member) || Member->IsInactive() || !Body || Body->IsHidden() || !MatchesRole(*Member, Body))
        {
            continue;
        }
        int32 Slot = INDEX_NONE;
        for (int32 Index = 0; Index < HouseBots::MostPlayers; ++Index)
        {
            if (Tags[Index].PlayerId == Member->GetPlayerId()) { Slot = Index; break; }
            if (Slot == INDEX_NONE && Tags[Index].PlayerId == INDEX_NONE) { Slot = Index; }
        }
        if (Slot == INDEX_NONE)
        {
            continue;
        }
        FTag& Mark = Tags[Slot];
        if (Mark.PlayerId != Member->GetPlayerId())
        {
            Mark.PlayerId = Member->GetPlayerId();
            Mark.Open = Mark.Voice = Mark.Level = 0.f;
            Mark.NextName = 0.0;
            // Spread out, so the house is never searched for everybody in one frame.
            Mark.NextLook = Time + SightEvery * Slot / HouseBots::MostPlayers;
            Mark.bInSight = false;
        }
        bKept[Slot] = true;
        Follow(Mark, *Member, *Body, View, *Player, Wanted == EHouseTeamIndicators::Full, DeltaSeconds);
    }
    for (int32 Index = 0; Index < HouseBots::MostPlayers; ++Index)
    {
        if (!bKept[Index]) { Tags[Index].PlayerId = INDEX_NONE; }
    }
}

void SHouseTeamIndicators::Follow(FTag& Mark, const AHousePlayerState& Member, const AHouseCharacter& Body, const FHouseHudView& View,
    const APlayerController& Player, const bool bNames, const float DeltaSeconds)
{
    using namespace HouseHud;
    if (Time >= Mark.NextName)
    {
        Mark.NextName = Time + NameEvery;
        if (FString Name = WriteName(Member); Name != Mark.Name) { Mark.Name = MoveTemp(Name); }
    }
    Mark.Color = PlayerColor(Member.IsMom(), Member.ColorIndex);
    const FHouseKidPip* Kid = View.FindKid(Mark.PlayerId);
    Mark.Status = Kid ? Kid->Status : EHouseKidStatus::Free;

    // A kid in a hiding spot has no head to go by.
    const AHouseHider* Hider = Cast<AHouseHider>(&Body);
    const USkeletalMeshComponent* Mesh = Body.GetVisibleBody();
    const bool bHead = (!Hider || !Hider->HideSpot) && Mesh && Mesh->GetBoneIndex(TagBone) != INDEX_NONE;
    const FVector Head = bHead ? Mesh->GetSocketLocation(TagBone)
        : Body.GetActorLocation() + FVector(0, 0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    Mark.Place = Head + FVector(0, 0, AboveHead);

    FVector Eye;
    FRotator Look;
    Player.GetPlayerViewPoint(Eye, Look);
    Mark.Distance = static_cast<float>(FVector::Distance(Eye, Head));
    if (Time >= Mark.NextLook)
    {
        Mark.NextLook = Time + SightEvery;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTeamSight), false, Player.GetPawn());
        Query.AddIgnoredActor(&Body);
        Mark.bInSight = !Player.GetWorld()->LineTraceTestByChannel(Eye, Head, ECC_Visibility, Query);
    }
    const bool bClose = Mark.Distance <= NearDistance && Mark.bInSight;
    const bool bLookedAt = FVector::DotProduct((Mark.Place - Eye).GetSafeNormal(), Look.Vector()) > LookedAt;
    Mark.Open = Fade(Mark.Open, bNames && (bClose || bLookedAt), DeltaSeconds, OpenSeconds, OpenSeconds);

    const float Level = Body.GetVoiceLevel();
    // Lingers through the gaps between words.
    Mark.Voice = Fade(Mark.Voice, Level > HouseVoiceTuning::AudibleLevel, DeltaSeconds, 0.08f, 0.5f);
    Mark.Level = FMath::FInterpTo(Mark.Level, Level, DeltaSeconds, 18.f);
}

void SHouseTeamIndicators::PaintWave(const FHouseHudPainter& Painter, const FTag& Mark, const FVector2f Left) const
{
    using namespace HouseHud;
    for (int32 Bar = 0; Bar < 3; ++Bar)
    {
        const float Wave = 0.55f + 0.45f * FMath::Sin(static_cast<float>(Time) * (10.f + 3.f * Bar) + 1.7f * Bar);
        const float Height = 3.f + 9.f * Wave * FMath::Max(0.25f, Mark.Level);
        const FVector2f At(Left.X + 4.5f * Bar, Left.Y - 0.5f * Height);
        Painter.Box(At - FVector2f(1.f), FVector2f(5.f, Height + 2.f), 2.5f, Ink.CopyWithNewOpacity(0.7f * Mark.Voice));
        Painter.Above(1).Box(At, FVector2f(3.f, Height), 1.5f, Mint.CopyWithNewOpacity(Mark.Voice));
    }
}

void SHouseTeamIndicators::PaintMark(const FHouseHudPainter& Painter, const FTag& Mark, const FVector2f Point, const float Width, const float Open) const
{
    using namespace HouseHud;
    static const FString Call = TEXT("CARRIED"), Meters = TEXT("m");
    const bool bCarried = Mark.Status == EHouseKidStatus::Carried;
    const bool bCaged = Mark.Status == EHouseKidStatus::Caged;
    const FLinearColor Alarm = FMath::Lerp(Amber, Gold, Pulse(Time, 1.6f));
    const float Middle = Point.Y - 0.5f * TagHeight;
    if (Open < 1.f)
    {
        const FHouseHudPainter Small = Painter.Group(FVector2f::ZeroVector, 1.f, FVector2f::ZeroVector, 1.f - Open);
        if (bCarried)
        {
            const FSlateFontInfo Font = TitleFont(14);
            const float Badge = 25.f + Painter.GetTextWidth(Call, Font);
            const float Left = Point.X - 0.5f * Badge;
            Small.Box(FVector2f(Left, Middle - 11.f), FVector2f(Badge, 22.f), 11.f, Alarm, Ink.CopyWithNewOpacity(0.7f), 1.f);
            Small.Above(1).Icon(EHouseIcon::Alert, FVector2f(Left + 11.f, Middle), 11.f, Ink);
            Small.Above(1).Text(Call, Font, FVector2f(Left + 18.f, Middle), Ink);
        }
        else if (bCaged)
        {
            const FSlateFontInfo Font = TitleFont(14, 1);
            const float Far = FMath::Max(1.f, Mark.Distance / 100.f);
            const float Left = Point.X - 0.5f * (20.f + Painter.GetNumberWidth(Far, Meters, Font));
            Small.Disc(FVector2f(Left + 8.f, Middle), 8.f, Ink.CopyWithNewOpacity(0.8f), Mark.Color, 1.5f);
            Small.Above(1).Icon(EHouseIcon::Lock, FVector2f(Left + 8.f, Middle), 9.f, Cream);
            Small.Above(1).Number(Far, false, Meters, Font, FVector2f(Left + 20.f, Middle), Cream);
        }
        else
        {
            for (int32 Pass = 0; Pass < 2; ++Pass)
            {
                const FHouseHudPainter Arrow = Small.Above(Pass);
                const FLinearColor Color = Pass == 0 ? Ink.CopyWithNewOpacity(0.7f) : Mark.Color;
                const float Thickness = Pass == 0 ? 5.f : 2.8f;
                Arrow.Stroke(Point + FVector2f(-6.f, -7.f), Point + FVector2f(0.f, -1.f), Thickness, Color);
                Arrow.Stroke(Point + FVector2f(6.f, -7.f), Point + FVector2f(0.f, -1.f), Thickness, Color);
            }
        }
        if (Mark.Voice > 0.f) { PaintWave(Small, Mark, FVector2f(Point.X + 0.5f * Width + 4.f, Middle + 3.f)); }
    }
    if (Open > 0.f)
    {
        const FHouseHudPainter Pill = Painter.Group(FVector2f::ZeroVector, 1.f, FVector2f::ZeroVector, Open);
        const float Left = Point.X - 0.5f * Width;
        Pill.Box(FVector2f(Left, Middle - 0.5f * TagHeight), FVector2f(Width, TagHeight), 0.5f * TagHeight, Ink.CopyWithNewOpacity(0.66f),
            (bCarried ? Alarm : Mark.Color).CopyWithNewOpacity(bCarried ? 1.f : 0.45f), bCarried ? 1.5f : 1.f);
        const FHouseHudPainter Front = Pill.Above(1);
        const FVector2f Dot(Left + 11.f, Middle);
        if (Mark.NeedsHelp()) { Front.Icon(bCarried ? EHouseIcon::Alert : EHouseIcon::Lock, Dot, 11.f, bCarried ? Alarm : Mark.Color); }
        else { Front.Disc(Dot, 3.5f, Mark.Color); }
        const float Text = Front.Text(Mark.Name, NameFont(), FVector2f(Left + 19.f, Middle), Cream);
        if (Mark.Voice > 0.f) { PaintWave(Front, Mark, FVector2f(Left + 25.f + Text, Middle)); }
    }
}

void SHouseTeamIndicators::PaintZone(const FHouseHudPainter& Painter) const
{
    const FHouseHudLens Lens(Viewer.Get(), Painter.GetSize());
    if (!Lens.IsValid())
    {
        return;
    }
    const FVector2f Middle = 0.5f * Painter.GetSize();
    const FHouseUiFrame Frame = FHouseUiFrame::Fit(Painter.GetSize());
    const FVector2f Reach = 0.5f * FVector2f(Frame.GetSafeWidth(), Frame.GetSafeHeight()) - FVector2f(60.f, 90.f);
    FVector2f Points[HouseBots::MostPlayers];
    float Widths[HouseBots::MostPlayers];
    int32 Placed = 0;
    for (const FTag& Mark : Tags)
    {
        FVector2f Point;
        if (Mark.PlayerId == INDEX_NONE)
        {
            continue;
        }
        // Only a kid in trouble is pointed at from the edge of the screen.
        const bool bInView = Mark.NeedsHelp() ? Lens.Hold(Mark.Place, Reach, Point) : Lens.Find(Mark.Place, Point);
        if (!bInView && !Mark.NeedsHelp())
        {
            continue;
        }
        const float Open = bInView ? Mark.Open : 0.f;
        const float Named = Open <= 0.f ? 0.f : 29.f + Painter.GetTextWidth(Mark.Name, NameFont()) + (Mark.Voice > 0.f ? 6.f + WaveWidth : 0.f);
        const float Width = FMath::Lerp(Mark.Status == EHouseKidStatus::Carried ? 92.f : Mark.Status == EHouseKidStatus::Caged ? 58.f : 14.f, Named, Open);
        // Two friends side by side: one tag goes on top of the other.
        for (int32 Index = 0; Index < Placed; ++Index)
        {
            if (FMath::Abs(Points[Index].X - Point.X) < 0.5f * (Widths[Index] + Width) && FMath::Abs(Points[Index].Y - Point.Y) < TagHeight + 2.f)
            {
                Point.Y = Points[Index].Y - TagHeight - 2.f;
            }
        }
        Points[Placed] = Point;
        Widths[Placed++] = Width;
        // Whatever is right where the player aims shows through.
        const FVector2f Off(FMath::Max(0.f, FMath::Abs(Point.X - Middle.X) - 0.5f * Width), FMath::Max(0.f, FMath::Abs(Point.Y - 0.5f * TagHeight - Middle.Y) - 0.5f * TagHeight));
        const float Alpha = FMath::GetMappedRangeValueClamped(FVector2f(6.f, 34.f), FVector2f(0.25f, 1.f), Off.Size());
        PaintMark(Painter.Group(FVector2f::ZeroVector, 1.f, FVector2f::ZeroVector, Alpha), Mark, Point, Width, Open);
    }
}
