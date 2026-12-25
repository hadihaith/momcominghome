#include "HouseAlerts.h"
#include "HouseBindings.h"
#include "HouseController.h"
#include "HouseHUD.h"
#include "HouseHudPaint.h"
#include "HouseKeycapWidget.h"
#include "HousePlayerState.h"
#include "HouseSocialSettings.h"
#include "HouseTypes.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SHouseAlerts::Construct(const FArguments& Args)
{
    using namespace HouseHud;
    OwnerHUD = Args._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);
    PillBrush = *GetRoundBrush(16);
    PillBrush.OutlineSettings.Color = FSlateColor(Line);
    PillBrush.OutlineSettings.Width = 1.f;
    BannerBrush = *GetRoundBrush(16);
    BannerBrush.OutlineSettings.Color = FSlateColor(Cream.CopyWithNewOpacity(0.6f));
    BannerBrush.OutlineSettings.Width = 1.5f;
    ChildSlot
    [
        SNew(SHouseSafeZoneContainer)
        [SNew(SOverlay)
        // Clear of the toasts that come and go in the corner.
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 116, FHouseUIStyle::EdgeY, 0)[BuildVote()]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 132, 0, 0)[BuildBanner()]]
    ];
}

TSharedRef<SWidget> SHouseAlerts::BuildVote()
{
    using namespace HouseHud;
    const auto Choice = [](const EHouseAction Action, const TCHAR* Caption)
    {
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SKeycapBadge).Action(Action).Compact(true).Style(EHouseKeycapStyle::Highlight)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 12, 0)
            [SNew(STextBlock).Font(BodyFont(14)).ColorAndOpacity(Cream).Text(FText::FromString(Caption))];
    };
    return SNew(SBorder).BorderImage(&PillBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(0.92f)).Padding(FMargin(16, 8, 16, 8))
        .Visibility_Lambda([this] { return bVote ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
            [SAssignNew(VoteText, STextBlock).Font(BodyFont(14)).ColorAndOpacity(Cream)]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SHorizontalBox)
                .Visibility_Lambda([this] { return bCanAnswer ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                + SHorizontalBox::Slot().AutoWidth()[Choice(EHouseAction::VoteYes, TEXT("Yes"))]
                + SHorizontalBox::Slot().AutoWidth()[Choice(EHouseAction::VoteNo, TEXT("No"))]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SAssignNew(VoteCount, STextBlock).Font(BodyFont(14)).ColorAndOpacity(Gold)]
        ];
}

TSharedRef<SWidget> SHouseAlerts::BuildBanner()
{
    using namespace HouseHud;
    return SAssignNew(BannerBox, SBorder).BorderImage(&BannerBrush).Padding(FMargin(26, 12)).RenderTransformPivot(FVector2D(0.5, 0.5))
        .Visibility_Lambda([this] { return Banner == EBanner::None ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
        [SAssignNew(BannerText, STextBlock).ColorAndOpacity(Cream).Justification(ETextJustify::Center)];
}

FString SHouseAlerts::GetBannerText() const { return BannerText->GetText().ToString(); }
FString SHouseAlerts::GetVoteText() const { return VoteText->GetText().ToString() + TEXT(" ") + VoteCount->GetText().ToString(); }

void SHouseAlerts::UpdateVote(const AHouseGameState& Game, const double ServerNow)
{
    using namespace HouseHud;
    const FHouseKickVote& Vote = Game.KickVote;
    const AHouseController* Player = OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->GetOwningPlayerController()) : nullptr;
    bVote = Player && Player->PlayerState && Vote.IsShown(ServerNow);
    bCanAnswer = bVote && Player->CanAnswerVote();
    if (!bVote)
    {
        return;
    }
    const bool bMe = Player->PlayerState->GetPlayerId() == Vote.TargetId;
    const FString Name = FHouseSocialSettings::Get().HidesLobbyNames() && !bMe ? FString(TEXT("this player")) : Shorten(Vote.TargetName);
    FString Words;
    switch (Vote.Outcome)
    {
    case EHouseVoteOutcome::Passed: Words = Name + TEXT(" was voted out"); break;
    case EHouseVoteOutcome::Failed: Words = Name + TEXT(" stays"); break;
    default: Words = bMe ? FString(TEXT("Voting on you:")) : FString::Printf(TEXT("Vote Kick %s:"), *Name);
    }
    VoteText->SetText(FText::FromString(Words));
    VoteCount->SetText(FText::FromString(Vote.IsOpen()
        ? FString::Printf(TEXT("(%d/%d)  %ds"), Vote.Yes, Vote.Needed, FMath::Max(0, FMath::CeilToInt32(Vote.EndsAt - ServerNow))) : FString()));
}

void SHouseAlerts::UpdateBanner(const EBanner Next, const int32 SecondsLeft)
{
    using namespace HouseHud;
    if (Next == Banner && SecondsLeft == BannerSeconds)
    {
        return;
    }
    if (Next == EBanner::WakeUp) { OwnerHUD->PlayWakeUp(Banner != EBanner::WakeUp); }
    Banner = Next;
    BannerSeconds = SecondsLeft;
    if (Banner == EBanner::None)
    {
        return;
    }
    const bool bWake = Banner == EBanner::WakeUp;
    BannerText->SetFont(bWake ? TitleFont(28) : BodyFont(16));
    BannerText->SetText(FText::FromString(bWake
        ? FString::Printf(TEXT("WAKE UP MOM! AI TAKEOVER IN %ds — MOVE TO CANCEL"), SecondsLeft)
        : FString(TEXT("AI AUTO-PILOT ACTIVE — PRESS ANY KEY TO RECLAIM MOM!"))));
}

void SHouseAlerts::Tick(const FGeometry& Geometry, const double Time, const float Delta)
{
    using namespace HouseHud;
    SCompoundWidget::Tick(Geometry, Time, Delta);
    Clock += Delta;
    const AHouseHUD* HUD = OwnerHUD.Get();
    const APlayerController* Player = HUD ? HUD->GetOwningPlayerController() : nullptr;
    const AHouseGameState* Game = Player && Player->GetWorld() ? Player->GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const AHousePlayerState* Me = Game ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!Me)
    {
        bVote = false;
        Banner = EBanner::None;
        return;
    }
    const double ServerNow = Game->GetServerWorldTimeSeconds();
    UpdateVote(*Game, ServerNow);
    const bool bHunting = Game->Round.Phase == EHousePhase::Hunt;
    const bool bWake = bHunting && Me->AutoPilotAt > 0.0 && !Me->bAutoPilot;
    UpdateBanner(bHunting && Me->bAutoPilot ? EBanner::AutoPilot : bWake ? EBanner::WakeUp : EBanner::None,
        bWake ? FMath::Max(0, FMath::CeilToInt32(Me->AutoPilotAt - ServerNow)) : 0);
    if (Banner != EBanner::None)
    {
        const float Beat = Pulse(Clock, bWake ? 1.6f : 0.4f);
        BannerBox->SetBorderBackgroundColor(bWake ? FMath::Lerp(Coral * 0.55f, Coral, Beat).CopyWithNewOpacity(0.94f) : Ink.CopyWithNewOpacity(0.70f + 0.12f * Beat));
        BannerBox->SetRenderTransform(FSlateRenderTransform(FScale2f(bWake ? 1.f + 0.035f * Beat : 1.f)));
    }
}
