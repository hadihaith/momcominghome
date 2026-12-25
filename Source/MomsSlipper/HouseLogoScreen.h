#pragma once

#include "Containers/Ticker.h"
#include "UObject/WeakObjectPtrTemplates.h"

class IInputProcessor;
class SWidget;
class UGameInstance;
struct FHouseLogoReel;

/**
 * The studio's logo and Unreal's, side by side on black, from the moment the window opens until the home screen behind them
 * is ready to be seen. Any key or click cuts it short. There is one in a game of its own, never in the editor or on a server.
 */
class FHouseLogoScreen final : public TSharedFromThis<FHouseLogoScreen>
{
public:
    /** Before the first map loads: the logos play on the loading screen. */
    explicit FHouseLogoScreen(UGameInstance& InGame);
    ~FHouseLogoScreen();
    static bool IsWanted();

    /** After every map load, which empties the viewport: puts the logos back on top. */
    void Attach();
    /** Nothing behind the logos can be seen yet. */
    bool IsCovering() const;

private:
    bool Tick(float DeltaSeconds);
    /** The house has been drawn, and everything a photo needs is made, while nobody can see it stutter. */
    bool IsHomeReady();
    void StopListening();

    TWeakObjectPtr<UGameInstance> Game;
    TSharedPtr<FHouseLogoReel> Reel;
    /** The copy above the home screen. The loading screen has one of its own, which another thread draws. */
    TSharedPtr<SWidget> Cover;
    TSharedPtr<IInputProcessor> Skip;
    FTSTicker::FDelegateHandle Ticker;
    double LastTick = 0.0;
    double WarmedAt = 0.0;
    int32 FramesBehind = 0;
    int32 SmoothFrames = 0;
    int32 FramesGone = 0;
    bool bSkipped = false;
};
