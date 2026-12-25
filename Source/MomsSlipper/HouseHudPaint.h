#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "HouseUIStyle.h"
#include "Layout/Geometry.h"
#include "Styling/SlateTypes.h"

class FSlateWindowElementList;
enum class EHouseChaosEvent : uint8;
class FWidgetStyle;
struct FSlateBrush;

/** Vector icons in Content/Slate/Hud, one SVG each, drawn sharp at any size. */
enum class EHouseIcon : uint8
{
    Kid, Bars, Lock, Alert, Cookie, CookieBitten, Feather, Bolt, Candy, Dizzy, Brick, Phone, Stink, House, Moon, Key, Mask,
    Megaphone, Slipper, Pillow, Eye, Door, Wave, Star, Cloud, Count
};

/** What the HUD draws with, on top of FHouseUIStyle. */
namespace HouseHud
{
    inline constexpr FLinearColor Ink = FHouseUIStyle::Ink;
    inline constexpr FLinearColor Line = FHouseUIStyle::Line;
    inline constexpr FLinearColor Cream = FHouseUIStyle::Cream;
    inline constexpr FLinearColor Gold = FHouseUIStyle::Gold;
    inline constexpr FLinearColor Amber = FHouseUIStyle::Amber;
    inline constexpr FLinearColor Coral = FHouseUIStyle::Coral;
    inline constexpr FLinearColor Mint = FHouseUIStyle::Mint;
    inline constexpr FLinearColor Muted = FHouseUIStyle::Muted;
    inline constexpr float PanelOpacity = FHouseUIStyle::GlassOpacity;
    /** The glow round the playpen's view and the pill below it breathe together. */
    inline constexpr float RescuePulse = 0.9f;
    inline constexpr float FadeInSeconds = FHouseUIStyle::FadeInSeconds;
    inline constexpr float FadeOutSeconds = FHouseUIStyle::FadeOutSeconds;

    inline FSlateFontInfo TitleFont(const int32 Size, const int32 Outline = 0) { return FHouseUIStyle::Display(Size, Outline); }
    inline FSlateFontInfo BodyFont(const int32 Size, const bool bStrong = true) { return bStrong ? FHouseUIStyle::Action(Size) : FHouseUIStyle::Meta(Size); }
    const FSlateBrush* GetIcon(EHouseIcon Icon);
    /** A white rounded box to tint, for widgets built from borders. Radius is 4, 8, 12, 14 or 16. */
    const FSlateBrush* GetRoundBrush(int32 Radius);
    /** A chaos event's emblem; None is Bedtime Overdrive's. */
    EHouseIcon GetEventIcon(EHouseChaosEvent Event);

    /** An outfit colour made bright enough to read on a dark panel. */
    FLinearColor Readable(const FLinearColor& Color);
    /** The most of a name that the HUD ever shows. Steam allows 32 letters. */
    inline constexpr int32 NameLength = 14;
    FString Shorten(const FString& Name);
    /** Gold for Mom, the outfit for everybody else. */
    FLinearColor PlayerColor(bool bMom, uint8 ColorIndex);
    inline float Fade(const float Value, const bool bOn, const float DeltaSeconds, const float In = FadeInSeconds, const float Out = FadeOutSeconds)
    {
        return FMath::FInterpConstantTo(Value, bOn ? 1.f : 0.f, DeltaSeconds, 1.f / (bOn ? In : Out));
    }
    inline float EaseOut(const float Alpha) { return FHouseUIStyle::EaseOut(Alpha); }
    /** Overshoots a little, then settles on 1. */
    inline float EaseOutBack(const float Alpha) { const float Back = FMath::Clamp(Alpha, 0.f, 1.f) - 1.f; return 1.f + 2.4f * Back * Back * Back + 1.4f * Back * Back; }
    /** 0 to 1 and back, Speed times a second. */
    inline float Pulse(const double Time, const float Speed) { return 0.5f + 0.5f * static_cast<float>(FMath::Sin(Time * UE_TWO_PI * Speed)); }
}

/**
 * Draws a HUD zone straight into Slate's element list. Shapes are Slate's own anti-aliased rounded boxes and vector icons,
 * numbers come from ready-made digits, and nothing here allocates. Positions are in the zone's own units, which Slate scales
 * for the window, so it is equally sharp at 1080p and 4K.
 */
class FHouseHudPainter
{
public:
    FHouseHudPainter(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& Style);

    /** The same painter for a moved, scaled or faded group. Scale is about Pivot, and is a transform only, so text stays cached. */
    FHouseHudPainter Group(FVector2f Offset, float Scale = 1.f, FVector2f Pivot = FVector2f::ZeroVector, float Alpha = 1.f) const;
    /** Draws above everything this painter has drawn so far when Steps is positive. */
    FHouseHudPainter Above(int32 Steps) const;

    void Box(FVector2f Position, FVector2f Size, float Radius, const FLinearColor& Fill,
        const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f) const;
    void Disc(FVector2f Center, float Radius, const FLinearColor& Fill, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f) const;
    /** The dark rounded panel with its hairline and soft shadow. Takes three layers: draw its contents with Above(3). */
    void Panel(FVector2f Position, FVector2f Size, float Radius, const FLinearColor& Outline = HouseHud::Line, float OutlineWidth = 1.f) const;
    void Icon(EHouseIcon Icon, FVector2f Center, float Size, const FLinearColor& Color, float Degrees = 0.f) const;
    void Image(const FSlateBrush& Brush, FVector2f Position, FVector2f Size, const FLinearColor& Color, float Degrees = 0.f) const;
    /** A bar between two points. */
    void Stroke(FVector2f From, FVector2f To, float Thickness, const FLinearColor& Color) const;
    /** Part of a ring, clockwise from the top or from Start, which like Ratio is a share of a whole turn. Ratio 1 closes it. */
    void Ring(FVector2f Center, float Radius, float Thickness, float Ratio, const FLinearColor& Color, float Start = 0.f) const;

    enum class EAlign : uint8 { Left, Center, Right };
    /** Text whose middle is at Anchor.Y. Returns its width. */
    float Text(const FString& Value, const FSlateFontInfo& Font, FVector2f Anchor, const FLinearColor& Color, EAlign Align = EAlign::Left, bool bShadow = false) const;
    float GetTextWidth(const FString& Value, const FSlateFontInfo& Font) const;
    float GetTextHeight(const FSlateFontInfo& Font) const;
    float GetClockWidth(const FSlateFontInfo& Font) const;
    /** Of a whole number and its suffix. */
    float GetNumberWidth(float Value, const FString& Suffix, const FSlateFontInfo& Font) const;

    /** 1:57. Every digit has the same width, so the clock never jitters. */
    float Clock(int32 Seconds, const FSlateFontInfo& Font, FVector2f Anchor, const FLinearColor& Color, EAlign Align = EAlign::Left) const;
    /** 14.2 with bTenths, 14 without, then Suffix. */
    float Number(float Value, bool bTenths, const FString& Suffix, const FSlateFontInfo& Font, FVector2f Anchor, const FLinearColor& Color, EAlign Align = EAlign::Left) const;

    FVector2f GetSize() const { return Geometry.GetLocalSize(); }
    int32 GetTopLayer() const { return *TopLayer; }

private:
    FHouseHudPainter(const FHouseHudPainter& Other, const FGeometry& InGeometry, int32 InLayer, float InOpacity);
    /** How wide every digit is, and how wide a colon or point. */
    FVector2f MeasureDigits(const FSlateFontInfo& Font) const;
    float Glyphs(TConstArrayView<uint8> Run, const FString* Suffix, const FSlateFontInfo& Font, FVector2f Anchor, const FLinearColor& Color, EAlign Align) const;
    FLinearColor Faded(const FLinearColor& Color) const { return Color.CopyWithNewOpacity(Color.A * Opacity); }
    FPaintGeometry Place(FVector2f Position, FVector2f Size) const;
    int32 Touch() const;

    FGeometry Geometry;
    FSlateWindowElementList& Elements;
    int32 Layer = 0;
    float Opacity = 1.f;
    int32 OwnTopLayer = 0;
    /** Shared by a painter and every group made from it. */
    int32* TopLayer = nullptr;
};
