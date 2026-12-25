#pragma once

#include "CoreMinimal.h"
#include "HouseCage.h"
#include "Widgets/SCompoundWidget.h"

class AHouseHUD;

class SHouseLullabyLockWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseLullabyLockWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

    /** From the bottom of the screen to the top of whatever is showing. */
    float GetBottomUsed() const { return Mode == EDisplayMode::Solver ? 296.f : Mode == EDisplayMode::Detained ? 104.f : 0.f; }

private:
    enum class EDisplayMode : uint8
    {
        Hidden,
        Solver,
        Detained
    };

    /** Everything the status line depends on. */
    struct FStatusKey
    {
        EDisplayMode Mode = EDisplayMode::Hidden;
        EPlaypenLockState State = EPlaypenLockState::Idle;
        int32 Countdown = 0;

        bool operator==(const FStatusKey&) const = default;
    };
    void UpdateStatusLine();

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    EDisplayMode Mode = EDisplayMode::Hidden;
    FHouseLockVisual Visual;
    TArray<uint8> Sequence;
    FStatusKey StatusKey;
    FText StatusLine;
    bool bKeyOneDown = false;
    bool bKeyTwoDown = false;
    bool bKeyThreeDown = false;
};
