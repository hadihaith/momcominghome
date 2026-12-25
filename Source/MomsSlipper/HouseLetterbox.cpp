#include "HouseLetterbox.h"
#include "HouseBindings.h"
#include "HouseBots.h"
#include "HouseCutscene.h"
#include "HouseCutsceneDirector.h"
#include "HouseGameState.h"
#include "HouseKeycapWidget.h"
#include "HouseMenuKit.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SHouseLetterbox::Construct(const FArguments&)
{
    SetVisibility(EVisibility::HitTestInvisible);
    ChildSlot.HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(TAttribute<FMargin>::CreateLambda([this]
    {
        const FVector2f Size = GetTickSpaceGeometry().GetLocalSize();
        const FSlateRect Safe = FHouseUiFrame::Fit(Size).Safe;
        return FMargin(0.f, 0.f, FMath::Max(0.f, Size.X - Safe.Right) + FHouseUIStyle::EdgeX, FMath::Max(0.f, Size.Y - Safe.Bottom));
    }))
    [
        // As tall as the bar, so the prompt sits in the middle of it.
        SAssignNew(Prompt, SBox).HeightOverride_Lambda([this] { return GetTickSpaceGeometry().GetLocalSize().Y * HouseCutscene::BarShare; }).VAlign(VAlign_Center)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)[SKeycapBadge::MakeRow({EHouseAction::SkipScene}, true)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).Font(HouseMenu::Font(15, true)).ColorAndOpacity(HouseMenu::Cream).Text_Lambda([this] { return SkipText; })]
        ]
    ];
    Reset();
}

void SHouseLetterbox::Reset()
{
    Cover = 0.f;
    Prompt->SetVisibility(EVisibility::Collapsed);
}

void SHouseLetterbox::Update(const UHouseCutsceneDirector* Director, const AHouseGameState* State, const float DeltaSeconds)
{
    const bool bPlaying = Director && Director->IsPlaying();
    const float Step = DeltaSeconds / (bPlaying ? HouseCutscene::BarInSeconds : HouseCutscene::BarOutSeconds);
    Cover = FMath::Clamp(Cover + (bPlaying ? Step : -Step), 0.f, 1.f);
    Prompt->SetVisibility(bPlaying ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    Prompt->SetRenderOpacity(0.75f * Cover);
    if (bPlaying && State)
    {
        const int32 Votes = State->Round.SkipVotes;
        SkipText = FText::FromString(Votes == 0 ? FString(Director->HasAskedToSkip() ? TEXT("SKIPPING...") : TEXT("SKIP"))
            : FString::Printf(TEXT("%s  %d/%d"), Director->HasAskedToSkip() ? TEXT("WAITING") : TEXT("SKIP"), Votes, Director->GetVotesNeeded(HouseBots::CountHumans(State->GetWorld()))));
    }
}

int32 SHouseLetterbox::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Elements,
    int32 Layer, const FWidgetStyle& Style, const bool bParentEnabled) const
{
    if (Cover > 0.f)
    {
        const FVector2f Size = Geometry.GetLocalSize();
        const float Height = Size.Y * HouseCutscene::BarShare * FMath::SmoothStep(0.f, 1.f, Cover);
        for (const float Top : {0.f, Size.Y - Height})
        {
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(Size.X, Height), FSlateLayoutTransform(FVector2f(0.f, Top))),
                FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor::Black);
        }
    }
    return SCompoundWidget::OnPaint(Args, Geometry, Culling, Elements, Layer + 1, Style, bParentEnabled);
}
