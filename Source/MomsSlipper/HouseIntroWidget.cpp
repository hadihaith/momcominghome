#include "HouseIntroWidget.h"
#include "GameFramework/PlayerController.h"
#include "HouseCutscene.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHudPaint.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseLetterbox.h"
#include "HouseMatchRules.h"
#include "HousePlayerState.h"
#include "HouseSocialSettings.h"

void SHouseIntroWidget::Construct(const FArguments& Args)
{
    OwnerHUD = Args._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);
    ChildSlot[SAssignNew(Letterbox, SHouseLetterbox)];
}

void SHouseIntroWidget::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
    SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
    Refresh(DeltaTime);
}

void SHouseIntroWidget::Refresh(const float DeltaSeconds)
{
    const APlayerController* Player = OwnerHUD.IsValid() ? OwnerHUD->GetOwningPlayerController() : nullptr;
    const AHouseGameState* State = Player ? Player->GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const UHouseIntroCutsceneDirector* Director = Player ? UHouseIntroCutsceneDirector::Get(Player->GetWorld()) : nullptr;
    Letterbox->Update(Director, State, DeltaSeconds);
    const bool bPlaying = State && Director && Director->IsPlaying();
    if (bPlaying && WrittenRound != State->Round.RoundNumber)
    {
        Write(*State, Player->PlayerState ? Player->PlayerState->GetPlayerId() : INDEX_NONE);
    }
    const bool bUp = bPlaying && Director->GetTime() >= HouseIntro::CutReveal;
    if (bUp)
    {
        Since = static_cast<float>(Director->GetTime() - HouseIntro::CutReveal);
        Leave = 0.f;
    }
    else if (Since >= 0.f)
    {
        // Out with the bars.
        Leave += DeltaSeconds / HouseCutscene::BarOutSeconds;
        if (Leave >= 1.f || !State || State->Round.Phase == EHousePhase::Lobby) { Since = -1.f; }
    }
    if (!bPlaying && Since < 0.f)
    {
        WrittenRound = INDEX_NONE;
    }
}

FString SHouseIntroWidget::DescribeSeekers(const TArray<FHousePlayerSummary>& Roster, const int32 LocalPlayerId)
{
    TArray<FString> Names;
    for (const FHousePlayerSummary& Row : Roster)
    {
        if (Row.Role == EHouseRole::Seeker)
        {
            Names.Add(FHouseSocialSettings::Get().DisplayPlayerName(Row.PlayerName, Row.ColorIndex, Row.PlayerId == LocalPlayerId).ToUpper());
        }
    }
    return Names.Num() > 1 ? FString::Join(Names, TEXT(" & ")) + TEXT(" ARE HOME!") : Names.Num() == 1 ? Names[0] + TEXT(" IS MOM!") : FString(TEXT("MOM IS HOME!"));
}

void SHouseIntroWidget::Write(const AHouseGameState& State, const int32 LocalPlayerId)
{
    const FHouseModeInfo& Info = HouseMatch::GetInfo(State.MatchMode);
    WrittenRound = State.Round.RoundNumber;
    Headline = DescribeSeekers(State.Round.RosterSummary, LocalPlayerId);
    Mode = FString(Info.Title).ToUpper();
    Objective = Info.Objective;
    RulesTag = State.GetHouseRules().DescribeTag();
}

int32 SHouseIntroWidget::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Elements,
    int32 Layer, const FWidgetStyle& Style, const bool bParentEnabled) const
{
    using namespace HouseHud;
    using EAlign = FHouseHudPainter::EAlign;
    const int32 Bars = SCompoundWidget::OnPaint(Args, Geometry, Culling, Elements, Layer, Style, bParentEnabled);
    if (Since < 0.f)
    {
        return Bars;
    }
    const FHouseHudPainter Screen(Geometry, Elements, Bars + 1, Style);
    const FVector2f Size = Screen.GetSize();
    // Room for a third line only when there is one.
    const float Lift = RulesTag.IsEmpty() ? 0.f : 28.f;
    const FVector2f Middle(0.5f * Size.X, Size.Y * (1.f - HouseCutscene::BarShare) - 118.f - Lift);
    const float Alpha = (1.f - EaseOut(Leave)) * FMath::Clamp(Since * 12.f, 0.f, 1.f);
    const FHouseHudPainter Banner = Screen.Group(FVector2f(0.f, 60.f * EaseOut(Leave)), 1.7f - 0.7f * EaseOutBack(Since / 0.22f), Middle, Alpha);

    // As big as the name allows.
    FSlateFontInfo Big = TitleFont(58, 3);
    Big.OutlineSettings.OutlineColor.A *= Alpha;
    const float Width = Banner.GetTextWidth(Headline, Big);
    const float Fit = FMath::Min(1.f, (FHouseUiFrame::Fit(Size).GetSafeWidth() - 160.f) / FMath::Max(1.f, Width));
    const float Plate = Width * Fit + 110.f;
    Banner.Box(FVector2f(Middle.X - 0.5f * Plate, Middle.Y - 46.f), FVector2f(Plate, 92.f), 20.f, Coral.CopyWithNewOpacity(0.94f), Cream, 3.f);
    Banner.Above(1).Group(FVector2f::ZeroVector, Fit, Middle).Text(Headline, Big, Middle, Cream, EAlign::Center, true);

    // The mode and what it asks of everybody, a beat later.
    const float Late = FMath::Clamp((Since - 0.18f) / 0.2f, 0.f, 1.f);
    const FHouseHudPainter Orders = Screen.Group(FVector2f(0.f, 22.f * (1.f - EaseOut(Late)) + 60.f * EaseOut(Leave)), 1.f, Middle, Late * (1.f - EaseOut(Leave)));
    const FSlateFontInfo PillFont = TitleFont(17), LineFont = BodyFont(19);
    const float PillWidth = Orders.GetTextWidth(Mode, PillFont) + 32.f, LineWidth = Orders.GetTextWidth(Objective, LineFont);
    const float Whole = PillWidth + 14.f + LineWidth;
    const FVector2f At(Middle.X - 0.5f * Whole, Middle.Y + 74.f);
    Orders.Panel(FVector2f(At.X - 10.f, At.Y - 24.f), FVector2f(Whole + 34.f, 48.f), 24.f);
    const FHouseHudPainter Words = Orders.Above(3);
    Words.Box(FVector2f(At.X - 2.f, At.Y - 16.f), FVector2f(PillWidth, 32.f), 16.f, Gold);
    Words.Above(1).Text(Mode, PillFont, FVector2f(At.X - 2.f + 0.5f * PillWidth, At.Y), Ink, EAlign::Center);
    Words.Text(Objective, LineFont, FVector2f(At.X + PillWidth + 12.f, At.Y), Cream);
    if (!RulesTag.IsEmpty())
    {
        Orders.Text(RulesTag, TitleFont(15), FVector2f(Middle.X, At.Y + 40.f), Gold, EAlign::Center, true);
    }
    return Screen.GetTopLayer();
}
