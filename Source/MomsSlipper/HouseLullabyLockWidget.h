#pragma once

#include "CoreMinimal.h"
#include "HouseCage.h"
#include "Widgets/SCompoundWidget.h"

class AHouseHUD;
class SBorder;
struct FSlateRoundedBoxBrush;

class SHouseLullabyLockWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseLullabyLockWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    enum class EDisplayMode : uint8
    {
        Hidden,
        Prompt,
        Solver,
        Detained,
        Grace
    };

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    EDisplayMode Mode = EDisplayMode::Hidden;
    FHouseLockVisual Visual;
    TArray<uint8> Sequence;
    int32 PrisonerCount = 0;
    FString RescuerName;
    float GraceRemaining = 0.f;
    bool bKeyOneDown = false;
    bool bKeyTwoDown = false;
    bool bKeyThreeDown = false;
    bool bKeyEDown = false;
    bool bKeyEscDown = false;
    bool bKeyVDown = false;
};
