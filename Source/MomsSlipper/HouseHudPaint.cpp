#include "HouseHudPaint.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HouseChaosEvents.h"
#include "HouseKidColors.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
    const TCHAR* IconNames[] = {
        TEXT("Kid"), TEXT("Bars"), TEXT("Lock"), TEXT("Alert"), TEXT("Cookie"), TEXT("CookieBitten"), TEXT("Feather"), TEXT("Bolt"),
        TEXT("Candy"), TEXT("Dizzy"), TEXT("Brick"), TEXT("Phone"), TEXT("Stink"), TEXT("House"), TEXT("Moon"), TEXT("Key"), TEXT("Mask"),
        TEXT("Megaphone"), TEXT("Slipper"), TEXT("Pillow"), TEXT("Eye"), TEXT("Door"), TEXT("Wave"), TEXT("Star"), TEXT("Cloud")};
    static_assert(UE_ARRAY_COUNT(IconNames) == static_cast<int32>(EHouseIcon::Count));

    /** '0' to '9', then ':' and '.'. */
    constexpr uint8 ColonGlyph = 10;
    constexpr uint8 PointGlyph = 11;
    const FString& Glyph(const uint8 Index)
    {
        static const FString Glyphs[] = {TEXT("0"), TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"), TEXT(":"), TEXT(".")};
        return Glyphs[Index];
    }
}

const FSlateBrush* HouseHud::GetIcon(const EHouseIcon Icon)
{
    static const TArray<TUniquePtr<FSlateVectorImageBrush>> Brushes = []
    {
        TArray<TUniquePtr<FSlateVectorImageBrush>> Made;
        for (const TCHAR* Name : IconNames)
        {
            Made.Add(MakeUnique<FSlateVectorImageBrush>(FPaths::ProjectContentDir() / TEXT("Slate/Hud") / Name + TEXT(".svg"), FVector2f(48.f, 48.f)));
        }
        return Made;
    }();
    return Brushes[static_cast<int32>(Icon)].Get();
}

const FSlateBrush* HouseHud::GetRoundBrush(const int32 Radius)
{
    static const FSlateRoundedBoxBrush Brushes[] = {FSlateRoundedBoxBrush(FLinearColor::White, 4.f), FSlateRoundedBoxBrush(FLinearColor::White, 8.f),
        FSlateRoundedBoxBrush(FLinearColor::White, 12.f), FSlateRoundedBoxBrush(FLinearColor::White, 14.f), FSlateRoundedBoxBrush(FLinearColor::White, 16.f)};
    return &Brushes[Radius <= 4 ? 0 : Radius <= 8 ? 1 : Radius <= 12 ? 2 : Radius <= 14 ? 3 : 4];
}

EHouseIcon HouseHud::GetEventIcon(const EHouseChaosEvent Event)
{
    switch (Event)
    {
    case EHouseChaosEvent::PowerOutage: return EHouseIcon::Bolt;
    case EHouseChaosEvent::FloorIsLego: return EHouseIcon::Brick;
    case EHouseChaosEvent::CandyDelivery: return EHouseIcon::Candy;
    case EHouseChaosEvent::PhoneCall: return EHouseIcon::Phone;
    default: return EHouseIcon::Moon;
    }
}

FLinearColor HouseHud::Readable(const FLinearColor& Color)
{
    const float Level = Color.GetLuminance();
    return Level >= 0.32f ? Color : FMath::Lerp(Color, FLinearColor::White, (0.32f - Level) / FMath::Max(0.01f, 1.f - Level));
}

FString HouseHud::Shorten(const FString& Name)
{
    return Name.Len() <= NameLength ? Name : Name.Left(NameLength - 1).TrimEnd() + TEXT("…");
}

FLinearColor HouseHud::PlayerColor(const bool bMom, const uint8 ColorIndex) { return bMom ? Gold : Readable(HouseKidColors::Get(ColorIndex)); }

FHouseHudPainter::FHouseHudPainter(const FGeometry& InGeometry, FSlateWindowElementList& InElements, const int32 InLayer, const FWidgetStyle& Style)
    : Geometry(InGeometry), Elements(InElements), Layer(InLayer), Opacity(Style.GetColorAndOpacityTint().A), OwnTopLayer(InLayer), TopLayer(&OwnTopLayer)
{
}

FHouseHudPainter::FHouseHudPainter(const FHouseHudPainter& Other, const FGeometry& InGeometry, const int32 InLayer, const float InOpacity)
    : Geometry(InGeometry), Elements(Other.Elements), Layer(InLayer), Opacity(InOpacity), OwnTopLayer(InLayer), TopLayer(Other.TopLayer)
{
}

FHouseHudPainter FHouseHudPainter::Group(const FVector2f Offset, const float Scale, const FVector2f Pivot, const float Alpha) const
{
    const FVector2f Size = Geometry.GetLocalSize();
    const FVector2f Unit(Pivot.X / FMath::Max(1.f, Size.X), Pivot.Y / FMath::Max(1.f, Size.Y));
    return FHouseHudPainter(*this, Geometry.MakeChild(Size, FSlateLayoutTransform(), FSlateRenderTransform(FScale2f(Scale), Offset), Unit), Layer, Opacity * Alpha);
}

FHouseHudPainter FHouseHudPainter::Above(const int32 Steps) const
{
    return FHouseHudPainter(*this, Geometry, Layer + Steps, Opacity);
}

FPaintGeometry FHouseHudPainter::Place(const FVector2f Position, const FVector2f Size) const
{
    return Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position));
}

int32 FHouseHudPainter::Touch() const
{
    *TopLayer = FMath::Max(*TopLayer, Layer);
    return Layer;
}

void FHouseHudPainter::Box(const FVector2f Position, const FVector2f Size, const float Radius, const FLinearColor& Fill, const FLinearColor& Outline, const float OutlineWidth) const
{
    if (Size.X <= 0.f || Size.Y <= 0.f)
    {
        return;
    }
    // Slate copies what it needs out of the brush while making the element, so one brush serves every box.
    static FSlateRoundedBoxBrush Brush(FLinearColor::White, 4.f);
    Brush.OutlineSettings.CornerRadii = FVector4(FMath::Min(Radius, 0.5f * FMath::Min(Size.X, Size.Y)));
    Brush.OutlineSettings.CornerRadii.Y = Brush.OutlineSettings.CornerRadii.Z = Brush.OutlineSettings.CornerRadii.W = Brush.OutlineSettings.CornerRadii.X;
    Brush.OutlineSettings.Color = FSlateColor(Faded(Outline));
    Brush.OutlineSettings.Width = OutlineWidth;
    FSlateDrawElement::MakeBox(Elements, Touch(), Place(Position, Size), &Brush, ESlateDrawEffect::None, Faded(Fill));
}

void FHouseHudPainter::Disc(const FVector2f Center, const float Radius, const FLinearColor& Fill, const FLinearColor& Outline, const float OutlineWidth) const
{
    Box(Center - FVector2f(Radius), FVector2f(2.f * Radius), Radius, Fill, Outline, OutlineWidth);
}

void FHouseHudPainter::Panel(const FVector2f Position, const FVector2f Size, const float Radius, const FLinearColor& Outline, const float OutlineWidth) const
{
    for (int32 Step = 3; Step > 0; --Step)
    {
        const float Spread = 2.5f * Step;
        Box(Position + FVector2f(-Spread, 4.f - Spread), Size + FVector2f(2.f * Spread), Radius + Spread, FLinearColor(0.f, 0.f, 0.f, 0.10f));
    }
    const FHouseHudPainter Face = Above(1);
    Face.Box(Position, Size, Radius, HouseHud::Ink.CopyWithNewOpacity(HouseHud::PanelOpacity), Outline, OutlineWidth);
    // Light catching the top edge.
    Above(2).Box(Position + FVector2f(Radius, 1.5f), FVector2f(Size.X - 2.f * Radius, 1.f), 0.5f, HouseHud::Cream.CopyWithNewOpacity(0.10f));
}

void FHouseHudPainter::Icon(const EHouseIcon Icon, const FVector2f Center, const float Size, const FLinearColor& Color, const float Degrees) const
{
    Image(*HouseHud::GetIcon(Icon), Center - FVector2f(0.5f * Size), FVector2f(Size), Color, Degrees);
}

void FHouseHudPainter::Image(const FSlateBrush& Brush, const FVector2f Position, const FVector2f Size, const FLinearColor& Color, const float Degrees) const
{
    if (Degrees == 0.f)
    {
        FSlateDrawElement::MakeBox(Elements, Touch(), Place(Position, Size), &Brush, ESlateDrawEffect::None, Faded(Color));
    }
    else
    {
        FSlateDrawElement::MakeRotatedBox(Elements, Touch(), Place(Position, Size), &Brush, ESlateDrawEffect::None, FMath::DegreesToRadians(Degrees),
            0.5f * Size, FSlateDrawElement::RelativeToElement, Faded(Color));
    }
}

void FHouseHudPainter::Stroke(const FVector2f From, const FVector2f To, const float Thickness, const FLinearColor& Color) const
{
    const FVector2f Way = To - From;
    const FVector2f Size(Way.Size() + Thickness, Thickness);
    static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 1.f);
    FSlateDrawElement::MakeRotatedBox(Elements, Touch(), Place(0.5f * (From + To) - 0.5f * Size, Size), &Brush, ESlateDrawEffect::None,
        FMath::Atan2(Way.Y, Way.X), 0.5f * Size, FSlateDrawElement::RelativeToElement, Faded(Color));
}

void FHouseHudPainter::Ring(const FVector2f Center, const float Radius, const float Thickness, const float Ratio, const FLinearColor& Color, const float Start) const
{
    const float Share = FMath::Clamp(Ratio, 0.f, 1.f);
    FSlateRenderer* Renderer = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer() : nullptr;
    if (Share <= 0.f || Color.A * Opacity <= 0.f || !Renderer)
    {
        return;
    }
    // A strip of quads: solid in the middle, fading to nothing over a pixel on either side.
    static TArray<FSlateVertex> Vertices;
    static TArray<SlateIndex> Indices;
    Vertices.Reset();
    Indices.Reset();
    const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
    const float Feather = 1.f / FMath::Max(0.1f, Geometry.Scale);
    const float Half = 0.5f * FMath::Max(Thickness, Feather);
    const float Edges[] = {Radius + Half + Feather, Radius + Half, Radius - Half, Radius - Half - Feather};
    const FColor Solid = Faded(Color).ToFColor(true);
    const FColor Clear(Solid.R, Solid.G, Solid.B, 0);
    const int32 Steps = FMath::Clamp(FMath::CeilToInt(64.f * Share), 2, 64);
    for (int32 Step = 0; Step <= Steps; ++Step)
    {
        float Sine = 0.f, Cosine = 0.f;
        FMath::SinCos(&Sine, &Cosine, UE_TWO_PI * (Start + Share * Step / Steps) - UE_HALF_PI);
        for (int32 Edge = 0; Edge < 4; ++Edge)
        {
            Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + FVector2f(Cosine, Sine) * Edges[Edge], FVector2f::ZeroVector,
                Edge == 1 || Edge == 2 ? Solid : Clear));
        }
        for (int32 Edge = 0; Step < Steps && Edge < 3; ++Edge)
        {
            const SlateIndex First = static_cast<SlateIndex>(4 * Step + Edge);
            const SlateIndex Corners[] = {First, static_cast<SlateIndex>(First + 1), static_cast<SlateIndex>(First + 4),
                static_cast<SlateIndex>(First + 1), static_cast<SlateIndex>(First + 5), static_cast<SlateIndex>(First + 4)};
            Indices.Append(Corners, UE_ARRAY_COUNT(Corners));
        }
    }
    FSlateDrawElement::MakeCustomVerts(Elements, Touch(), Renderer->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush")), Vertices, Indices, nullptr, 0, 0);
}

float FHouseHudPainter::GetTextWidth(const FString& Value, const FSlateFontInfo& Font) const
{
    const float Scale = FMath::Max(0.1f, Geometry.Scale);
    return static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font, Scale).X) / Scale;
}

float FHouseHudPainter::GetTextHeight(const FSlateFontInfo& Font) const
{
    const float Scale = FMath::Max(0.1f, Geometry.Scale);
    return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->GetMaxCharacterHeight(Font, Scale) / Scale;
}

float FHouseHudPainter::Text(const FString& Value, const FSlateFontInfo& Font, const FVector2f Anchor, const FLinearColor& Color, const EAlign Align, const bool bShadow) const
{
    const float Width = GetTextWidth(Value, Font);
    if (Value.IsEmpty() || Color.A * Opacity <= 0.f)
    {
        return Width;
    }
    const FVector2f Size(Width, GetTextHeight(Font));
    const FVector2f Position(Anchor.X - (Align == EAlign::Center ? 0.5f * Width : Align == EAlign::Right ? Width : 0.f), Anchor.Y - 0.5f * Size.Y);
    if (bShadow)
    {
        FSlateDrawElement::MakeText(Elements, Touch(), Place(Position + FVector2f(0.f, 2.f), Size), Value, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.5f * Color.A * Opacity));
    }
    const FHouseHudPainter Face = bShadow ? Above(1) : *this;
    FSlateDrawElement::MakeText(Elements, Face.Touch(), Place(Position, Size), Value, Font, ESlateDrawEffect::None, Faded(Color));
    return Width;
}

FVector2f FHouseHudPainter::MeasureDigits(const FSlateFontInfo& Font) const
{
    float Cell = 0.f;
    for (uint8 Digit = 0; Digit < 10; ++Digit) { Cell = FMath::Max(Cell, GetTextWidth(Glyph(Digit), Font)); }
    return FVector2f(Cell, FMath::Max(GetTextWidth(Glyph(ColonGlyph), Font), GetTextWidth(Glyph(PointGlyph), Font)));
}

float FHouseHudPainter::GetClockWidth(const FSlateFontInfo& Font) const
{
    const FVector2f Digits = MeasureDigits(Font);
    return 3.f * Digits.X + Digits.Y;
}

float FHouseHudPainter::GetNumberWidth(const float Value, const FString& Suffix, const FSlateFontInfo& Font) const
{
    const int32 Whole = FMath::CeilToInt(Value);
    return (Whole >= 100 ? 3.f : Whole >= 10 ? 2.f : 1.f) * MeasureDigits(Font).X + (Suffix.IsEmpty() ? 0.f : GetTextWidth(Suffix, Font) + 1.f);
}

float FHouseHudPainter::Glyphs(const TConstArrayView<uint8> Run, const FString* Suffix, const FSlateFontInfo& Font, const FVector2f Anchor, const FLinearColor& Color, const EAlign Align) const
{
    const FVector2f Digits = MeasureDigits(Font);
    const float Cell = Digits.X;
    const float Mark = Digits.Y;
    const float Tail = Suffix && !Suffix->IsEmpty() ? GetTextWidth(*Suffix, Font) + 1.f : 0.f;
    float Width = Tail;
    for (const uint8 Index : Run) { Width += Index < 10 ? Cell : Mark; }
    float X = Anchor.X - (Align == EAlign::Center ? 0.5f * Width : Align == EAlign::Right ? Width : 0.f);
    for (const uint8 Index : Run)
    {
        const float Advance = Index < 10 ? Cell : Mark;
        Text(Glyph(Index), Font, FVector2f(X + 0.5f * Advance, Anchor.Y), Color, EAlign::Center);
        X += Advance;
    }
    if (Tail > 0.f)
    {
        Text(*Suffix, Font, FVector2f(X + 1.f, Anchor.Y), Color);
    }
    return Width;
}

float FHouseHudPainter::Clock(const int32 Seconds, const FSlateFontInfo& Font, const FVector2f Anchor, const FLinearColor& Color, const EAlign Align) const
{
    const int32 Shown = FMath::Clamp(Seconds, 0, 599);
    const uint8 Run[] = {static_cast<uint8>(Shown / 60), ColonGlyph, static_cast<uint8>(Shown % 60 / 10), static_cast<uint8>(Shown % 10)};
    return Glyphs(Run, nullptr, Font, Anchor, Color, Align);
}

float FHouseHudPainter::Number(const float Value, const bool bTenths, const FString& Suffix, const FSlateFontInfo& Font, const FVector2f Anchor, const FLinearColor& Color, const EAlign Align) const
{
    const int32 Shown = FMath::Clamp(bTenths ? FMath::CeilToInt(Value * 10.f) : FMath::CeilToInt(Value), 0, 9999);
    const int32 Whole = bTenths ? Shown / 10 : Shown;
    TArray<uint8, TInlineAllocator<8>> Run;
    if (Whole >= 100) { Run.Add(static_cast<uint8>(Whole / 100 % 10)); }
    if (Whole >= 10) { Run.Add(static_cast<uint8>(Whole / 10 % 10)); }
    Run.Add(static_cast<uint8>(Whole % 10));
    if (bTenths)
    {
        Run.Add(PointGlyph);
        Run.Add(static_cast<uint8>(Shown % 10));
    }
    return Glyphs(Run, &Suffix, Font, Anchor, Color, Align);
}
