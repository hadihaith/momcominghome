#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "HouseGameplayHud.h"
#include "HouseTutorial.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;
class SVerticalBox;

/** Over the whole tutorial: confetti, and the big title between the two halves. */
class SHouseTutorialFx final : public SHouseHudZone
{
public:
    /** Place is in this widget's own units. */
    void Burst(FVector2f Place, int32 Count, float Speed);
    void Clear() { Bits.Reset(); }
    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    struct FBit
    {
        FVector2f Place = FVector2f::ZeroVector;
        FVector2f Speed = FVector2f::ZeroVector;
        FLinearColor Color = FLinearColor::White;
        float Size = 8.f;
        float Spin = 0.f;
        float Age = 0.f;
        float Life = 1.f;
    };
    TArray<FBit> Bits;
    FHouseTutorialSplash Splash;
};

/** House Boot Camp's own screen: the objective card, the slipper warning and the finish. Only exists in the tutorial. */
class SHouseTutorialWidget final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseTutorialWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    struct FRow
    {
        TSharedPtr<SWidget> Check;
        /** Seconds since it was ticked off; negative until then. */
        float DoneAge = -1.f;
    };
    const UHouseTutorialDirector* GetDirector() const;
    bool IsFinished() const { return Step == EHouseTutorialStep::Done; }
    FLinearColor GetAccent() const;
    TSharedRef<SWidget> BuildCard();
    TSharedRef<SWidget> BuildFinish();
    TSharedRef<SWidget> BuildRow(const FHouseTutorialTask& Task, int32 Index);
    void WriteCard(const UHouseTutorialDirector& Director);
    FVector2f FindPlace(const SWidget& Widget) const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    FHouseHudView View;
    TSharedPtr<SHouseTutorialFx> Fx;
    TSharedPtr<SVerticalBox> Lines;
    TSharedPtr<STextBlock> Title;
    TSharedPtr<STextBlock> Act;
    TSharedPtr<STextBlock> Hint;
    TArray<FRow> Rows;
    FSlateRoundedBoxBrush CardBrush = FSlateRoundedBoxBrush(FLinearColor::White, 16.f);
    FSlateRoundedBoxBrush CalloutBrush = FSlateRoundedBoxBrush(FLinearColor::White, 24.f);
    EHouseTutorialStep Step = EHouseTutorialStep::Waiting;
    int32 Written = INDEX_NONE;
    float CardAge = 0.f;
    float FinishAge = 0.f;
    float NextRain = 0.f;
    double Time = 0.0;
    bool bSlipperComing = false;
};
