#include "HouseUIStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/UserInterfaceSettings.h"
#include "Fonts/CompositeFont.h"
#include "Layout/ArrangedChildren.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

namespace
{
    constexpr TCHAR UiSection[] = TEXT("/Script/MomsSlipper.UiSettings");

    FSlateFontInfo MakeFace(const TCHAR* Face, const int32 Size, const int32 Tracking)
    {
        static const TSharedRef<FCompositeFont> Family = []
        {
            const TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
            const FString Folder = FPaths::ProjectContentDir() / TEXT("Slate/Fonts");
            const auto Add = [&](const TCHAR* Name, const TCHAR* File)
            {
                Composite->DefaultTypeface.Fonts.Emplace(FName(Name), Folder / File, EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            };
            Add(TEXT("Meta"), TEXT("Barlow-Regular.ttf"));
            Add(TEXT("Action"), TEXT("Barlow-SemiBold.ttf"));
            Add(TEXT("Display"), TEXT("LilitaOne-Regular.ttf"));
            Add(TEXT("Logo"), TEXT("BarlowCondensed-ExtraBold.ttf"));
            Add(TEXT("Marker"), TEXT("FridgeMarker-Regular.ttf"));
            return Composite;
        }();
        FSlateFontInfo Font(Family, FMath::Max(Size, FHouseUIStyle::SmallestText), FName(Face));
        Font.LetterSpacing = Tracking;
        return Font;
    }
}

FHouseUiSettings& FHouseUiSettings::Get()
{
    static FHouseUiSettings Settings = []
    {
        FHouseUiSettings Loaded;
        if (GConfig)
        {
            GConfig->GetFloat(UiSection, TEXT("Scale"), Loaded.Scale, GGameUserSettingsIni);
            GConfig->GetFloat(UiSection, TEXT("SafeMargin"), Loaded.SafeMargin, GGameUserSettingsIni);
        }
        Loaded.Scale = FMath::Clamp(Loaded.Scale, MinScale, MaxScale);
        Loaded.SafeMargin = FMath::Clamp(Loaded.SafeMargin, 0.f, MaxMargin);
        return Loaded;
    }();
    return Settings;
}

void FHouseUiSettings::Save() const
{
    if (GConfig)
    {
        GConfig->SetFloat(UiSection, TEXT("Scale"), Scale, GGameUserSettingsIni);
        GConfig->SetFloat(UiSection, TEXT("SafeMargin"), SafeMargin, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}

void FHouseUiSettings::Apply() const
{
    // The engine remembers a rule's answer for as long as the window keeps its size, but multiplies by this every time.
    GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = Scale;
}

FSlateFontInfo FHouseUIStyle::Display(const int32 Size, const int32 Outline)
{
    FSlateFontInfo Font = MakeFace(TEXT("Display"), Size, 20);
    if (Outline > 0)
    {
        Font.OutlineSettings.OutlineSize = Outline;
        Font.OutlineSettings.OutlineColor = Ink;
    }
    return Font;
}

FSlateFontInfo FHouseUIStyle::Action(const int32 Size) { return MakeFace(TEXT("Action"), Size, 20); }
FSlateFontInfo FHouseUIStyle::Marker(const int32 Size) { return MakeFace(TEXT("Marker"), Size, 0); }
FSlateFontInfo FHouseUIStyle::Meta(const int32 Size) { return MakeFace(TEXT("Meta"), Size, 10); }
FSlateFontInfo FHouseUIStyle::Logo(const int32 Size, const int32 Tracking) { return MakeFace(TEXT("Logo"), Size, Tracking); }

const FSlateBrush* FHouseUIStyle::GetGlass()
{
    static const FSlateRoundedBoxBrush Brush(Ink.CopyWithNewOpacity(GlassOpacity), PanelRadius, Line, 1.f);
    return &Brush;
}

const FSlateBrush* FHouseUIStyle::GetFocusBrush()
{
    static const FSlateRoundedBoxBrush Brush(FLinearColor::Transparent, ButtonRadius, Gold, 2.f);
    return &Brush;
}

float FHouseUIStyle::EaseOut(const float Alpha)
{
    const float Left = 1.f - FMath::Clamp(Alpha, 0.f, 1.f);
    return 1.f - Left * Left * Left;
}

float FHouseUiFrame::GetScale(const FIntPoint Pixels)
{
    const float Fit = FMath::Min(Pixels.X / 1920.f, Pixels.Y / 1080.f);
    // Text stays readable down to 1280x720. A window dragged even smaller shrinks everything along with it.
    const float Lowest = LowestScale * FMath::Min3(1.f, Pixels.X / 1280.f, Pixels.Y / 720.f);
    return FMath::Max(.1f, FMath::Clamp(Fit, Lowest, HighestScale));
}

FHouseUiFrame FHouseUiFrame::Fit(const FVector2f Canvas, const float Margin)
{
    const FVector2f Whole(FMath::Min(Canvas.X, Canvas.Y * WidestAspect), Canvas.Y);
    const FVector2f Kept = Whole * (1.f - 2.f * FMath::Clamp(Margin, 0.f, FHouseUiSettings::MaxMargin));
    const FVector2f Corner = .5f * (Canvas - Kept);
    FHouseUiFrame Frame;
    Frame.Safe = FSlateRect(Corner.X, Corner.Y, Corner.X + Kept.X, Corner.Y + Kept.Y);
    const float Left = Frame.Safe.Left + FHouseUIStyle::EdgeX;
    const float Right = Frame.Safe.Right - FHouseUIStyle::EdgeX;
    const float Top = Frame.Safe.Top + FHouseUIStyle::EdgeY;
    const float Bottom = Frame.Safe.Bottom - FHouseUIStyle::EdgeY;
    const float RailRight = FMath::Min(Left + RailWidth, Left + .5f * (Right - Left));
    Frame.Rail = FSlateRect(Left, Top, RailRight, Bottom);
    Frame.Pane = FSlateRect(RailRight + PaneGap, Top, FMath::Min(RailRight + PaneGap + PaneWidth, Right), Bottom);
    return Frame;
}

void SHouseSafeZoneContainer::Construct(const FArguments& Args)
{
    Area = Args._Area;
    ChildSlot[Args._Content.Widget];
}

void SHouseSafeZoneContainer::OnArrangeChildren(const FGeometry& Geometry, FArrangedChildren& Arranged) const
{
    const TSharedRef<SWidget> Content = ChildSlot.GetWidget();
    if (Arranged.Accepts(Content->GetVisibility()))
    {
        const FHouseUiFrame Frame = FHouseUiFrame::Fit(Geometry.GetLocalSize());
        const FSlateRect& Place = Area == EHouseUiArea::Rail ? Frame.Rail : Area == EHouseUiArea::Pane ? Frame.Pane : Frame.Safe;
        Arranged.AddWidget(Geometry.MakeChild(Content, Place.GetSize(), FSlateLayoutTransform(Place.GetTopLeft())));
    }
}
