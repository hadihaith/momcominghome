#include "HouseLogoScreen.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "HouseHighlightCapture.h"
#include "HouseUIStyle.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

namespace HouseLogos
{
    /** Studio.png holds the pictures of the studio's animation row by row, as opacity. */
    constexpr int32 Columns = 5, Rows = 4, Pictures = Columns * Rows;
    constexpr float PicturesPerSecond = 30.f;
    /** How much of a picture's height the logo in it takes up, and its width over that height. */
    constexpr float StudioShare = 440.f / 480.f, StudioAspect = 454.f / 440.f;
    constexpr float UnrealAspect = 100.f / 120.f;

    constexpr float FadeInSeconds = 0.35f, FadeOutSeconds = 0.45f;
    /** By now the animation has reached its last picture, where it stays. */
    constexpr float PlayedSeconds = FadeInSeconds + Pictures / PicturesPerSecond + 0.15f;
    constexpr float LeastSeconds = 2.8f;
    /** A hitch holds the animation up instead of skipping through it. */
    constexpr double LongestStep = 1.0 / 30.0;

    constexpr int32 FramesBeforeWarmUp = 8, SmoothFramesWanted = 6;
    constexpr double SmoothFrameSeconds = 0.05;
    /** A slow computer never gets any smoother than this. */
    constexpr double LongestWait = 4.0;
}

/** What both copies of the widget show. */
struct FHouseLogoReel
{
    FHouseLogoReel()
        : Studio(FName(FPaths::ProjectContentDir() / TEXT("Slate/Logos/Studio.png")), FVector2f(480.f))
        , Unreal(FPaths::ProjectContentDir() / TEXT("Slate/Logos/UnrealEngine.svg"), FVector2f(100.f, 120.f))
    {
    }

    void Advance()
    {
        const double Now = FPlatformTime::Seconds();
        const float Step = LastTick > 0.0 ? static_cast<float>(FMath::Min(Now - LastTick, HouseLogos::LongestStep)) : 0.f;
        LastTick = Now;
        Age += Step;
        LeavingFor += bLeaving ? Step : 0.f;
    }
    bool IsGone() const { return LeavingFor >= HouseLogos::FadeOutSeconds; }

    FSlateDynamicImageBrush Studio;
    FSlateVectorImageBrush Unreal;
    FSlateColorBrush Black = FSlateColorBrush(FLinearColor::Black);
    double LastTick = 0.0;
    float Age = 0.f;
    float LeavingFor = 0.f;
    bool bLeaving = false;
};

namespace HouseLogos
{
    class SLogos final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SLogos) {} SLATE_END_ARGS()

        void Construct(const FArguments&, const TSharedRef<FHouseLogoReel>& InReel) { Reel = InReel; }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
        virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(EMouseCursor::None); }

        virtual void Tick(const FGeometry&, double, float) override
        {
            Reel->Advance();
            Invalidate(EInvalidateWidgetReason::Paint);
        }

        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, const int32 Layer,
            const FWidgetStyle&, bool) const override
        {
            const float Opacity = 1.f - FMath::Clamp(Reel->LeavingFor / FadeOutSeconds, 0.f, 1.f);
            const FLinearColor Tint(1.f, 1.f, 1.f, Opacity * FHouseUIStyle::EaseOut(FMath::Clamp(Reel->Age / FadeInSeconds, 0.f, 1.f)));
            const auto Draw = [&](const FSlateBrush& Brush, const FVector2f& Middle, const FVector2f& Size, const int32 Above, const FLinearColor& Color)
            {
                FSlateDrawElement::MakeBox(Elements, Layer + Above, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Middle - 0.5f * Size)), &Brush, ESlateDrawEffect::None, Color);
            };
            const FVector2f Screen = Geometry.GetLocalSize();
            const FVector2f Middle = 0.5f * Screen;
            Draw(Reel->Black, Middle, Screen, 0, FLinearColor(0.f, 0.f, 0.f, Opacity));

            const int32 Picture = FMath::Clamp(FMath::FloorToInt32((Reel->Age - FadeInSeconds) * PicturesPerSecond), 0, Pictures - 1);
            const FVector2f Cell(1.f / Columns, 1.f / Rows);
            const FVector2f Corner(Picture % Columns * Cell.X, Picture / Columns * Cell.Y);
            Reel->Studio.SetUVRegion(FBox2f(Corner, Corner + Cell));

            // The same height for both, and the pair in the middle.
            const float Height = FMath::Min(0.3f * Screen.Y, 0.19f * Screen.X);
            const float Gap = 0.55f * Height;
            const float Left = Middle.X - 0.5f * (Height * (StudioAspect + UnrealAspect) + Gap);
            Draw(Reel->Studio, FVector2f(Left + 0.5f * Height * StudioAspect, Middle.Y), FVector2f(Height / StudioShare), 1, Tint);
            Draw(Reel->Unreal, FVector2f(Left + Height * (StudioAspect + 0.5f * UnrealAspect) + Gap, Middle.Y), FVector2f(Height * UnrealAspect, Height), 1, Tint);
            return Layer + 1;
        }

    private:
        TSharedPtr<FHouseLogoReel> Reel;
    };

    /** Keeps every key and click from the home screen until it can be seen. */
    class FSkip final : public IInputProcessor
    {
    public:
        explicit FSkip(bool& InPressed) : Pressed(InPressed) {}
        virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
        virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override { return Event.GetKey().IsModifierKey() ? false : Press(); }
        virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { return Press(); }
        virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication&, const FPointerEvent&) override { return Press(); }

    private:
        bool Press()
        {
            Pressed = true;
            return true;
        }
        bool& Pressed;
    };
}

bool FHouseLogoScreen::IsWanted()
{
    return !GIsEditor && FApp::CanEverRender() && !IsRunningDedicatedServer() && FSlateApplication::IsInitialized();
}

FHouseLogoScreen::FHouseLogoScreen(UGameInstance& InGame)
    : Game(&InGame)
    , Reel(MakeShared<FHouseLogoReel>())
    , Skip(MakeShared<HouseLogos::FSkip>(bSkipped))
{
    FSlateApplication::Get().RegisterInputPreProcessor(Skip);
    FLoadingScreenAttributes Loading;
    Loading.WidgetLoadingScreen = SNew(HouseLogos::SLogos, Reel.ToSharedRef());
    // The first frame after loading can take a while, so the animation has to be over by then.
    Loading.MinimumLoadingScreenDisplayTime = HouseLogos::PlayedSeconds;
    GetMoviePlayer()->SetupLoadingScreen(Loading);
}

FHouseLogoScreen::~FHouseLogoScreen()
{
    FTSTicker::RemoveTicker(Ticker);
    StopListening();
    if (UGameViewportClient* Viewport = Cover && Game.IsValid() ? Game->GetGameViewportClient() : nullptr)
    {
        Viewport->RemoveViewportWidgetContent(Cover.ToSharedRef());
    }
}

void FHouseLogoScreen::StopListening()
{
    if (Skip && FSlateApplication::IsInitialized()) { FSlateApplication::Get().UnregisterInputPreProcessor(Skip); }
    Skip.Reset();
}

bool FHouseLogoScreen::IsCovering() const { return Reel && !Reel->bLeaving; }

void FHouseLogoScreen::Attach()
{
    UGameViewportClient* Viewport = Reel && !Reel->IsGone() && Game.IsValid() ? Game->GetGameViewportClient() : nullptr;
    if (!Viewport)
    {
        return;
    }
    if (!Cover) { Cover = SNew(HouseLogos::SLogos, Reel.ToSharedRef()); }
    Viewport->RemoveViewportWidgetContent(Cover.ToSharedRef());
    Viewport->AddViewportWidgetContent(Cover.ToSharedRef(), 100);
    if (!Ticker.IsValid()) { Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FHouseLogoScreen::Tick)); }
}

bool FHouseLogoScreen::IsHomeReady()
{
    const double Now = FPlatformTime::Seconds();
    const double Step = Now - LastTick;
    LastTick = Now;
    if (WarmedAt == 0.0)
    {
        if (++FramesBehind >= HouseLogos::FramesBeforeWarmUp)
        {
            if (UHouseHighlightCaptureSubsystem* Photos = UHouseHighlightCaptureSubsystem::Get(Game->GetWorld())) { Photos->WarmUp(); }
            WarmedAt = Now;
        }
        return false;
    }
    SmoothFrames = Step < HouseLogos::SmoothFrameSeconds ? SmoothFrames + 1 : 0;
    return SmoothFrames >= HouseLogos::SmoothFramesWanted || Now - WarmedAt > HouseLogos::LongestWait;
}

bool FHouseLogoScreen::Tick(float)
{
    if (!Game.IsValid())
    {
        return false;
    }
    // A minimized window draws no widgets.
    Reel->Advance();
    if (Reel->IsGone())
    {
        if (FramesGone == 0)
        {
            if (UGameViewportClient* Viewport = Game->GetGameViewportClient()) { Viewport->RemoveViewportWidgetContent(Cover.ToSharedRef()); }
            Cover.Reset();
        }
        // The graphics thread may still be busy with the last frame that showed them.
        if (++FramesGone < 5)
        {
            return true;
        }
        Reel.Reset();
        return false;
    }
    if (!Reel->bLeaving && Reel->Age >= HouseLogos::PlayedSeconds && IsHomeReady() && (bSkipped || Reel->Age >= HouseLogos::LeastSeconds))
    {
        Reel->bLeaving = true;
        Cover->SetVisibility(EVisibility::HitTestInvisible);
        StopListening();
    }
    return true;
}
