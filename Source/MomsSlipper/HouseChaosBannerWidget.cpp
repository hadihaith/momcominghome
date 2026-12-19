#include "HouseChaosBannerWidget.h"
#include "GameFramework/PlayerController.h"
#include "HouseHUD.h"
#include "HouseKeycapWidget.h"
#include "HousePlayerState.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr float EnterSeconds = 0.28f;
    constexpr float LeaveSeconds = 0.30f;
}

float SHouseChaosBannerWidget::GetEntrance() const
{
    const float Alpha = FMath::Clamp(Banner.Age / EnterSeconds, 0.f, 1.f);
    // Overshoots slightly, then settles.
    const float Back = Alpha - 1.f;
    return 1.f + 2.4f * Back * Back * Back + 1.4f * Back * Back;
}

float SHouseChaosBannerWidget::GetOpacity() const
{
    return bShowing ? FMath::Clamp(Banner.Age / 0.12f, 0.f, 1.f) * FMath::Clamp((Banner.Length - Banner.Age) / LeaveSeconds, 0.f, 1.f) : 0.f;
}

void SHouseChaosBannerWidget::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);

    const auto Accent = [this](const float Strength)
    {
        return TAttribute<FSlateColor>::CreateLambda([this, Strength] { return FSlateColor(Banner.Accent.CopyWithNewOpacity(Strength * GetOpacity())); });
    };

    ChildSlot
    [
        SNew(SOverlay)
        .Visibility_Lambda([this] { return bShowing ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0, 104, 0, 0))
        [
            SNew(SBox)
            .RenderTransformPivot(FVector2D(0.5f, 0.5f))
            .RenderTransform_Lambda([this]
            {
                const float In = GetEntrance();
                const float Out = FMath::Clamp((Banner.Age - Banner.Length + LeaveSeconds) / LeaveSeconds, 0.f, 1.f);
                return FSlateRenderTransform(FScale2f(0.82f + 0.18f * In), FVector2f(0.f, (In - 1.f) * 70.f - Out * 26.f));
            })
            [
                SNew(SBorder).BorderImage(&PanelBrush).BorderBackgroundColor(Accent(0.95f)).Padding(FMargin(2.f))
                [
                    SNew(SBorder).BorderImage(&PanelBrush).Padding(FMargin(26, 12, 26, 13))
                    .BorderBackgroundColor_Lambda([this] { return FSlateColor(FLinearColor(0.025f, 0.022f, 0.05f, 0.94f * GetOpacity())); })
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                        [
                            SNew(STextBlock).Text_Lambda([this] { return GetTitle(); })
                            .Font(SKeycapBadge::UiFont(27, true, 60))
                            .ColorAndOpacity(Accent(1.f))
                            .ShadowOffset(FVector2D(0, 2))
                            .ShadowColorAndOpacity_Lambda([this] { return FLinearColor(0, 0, 0, 0.6f * GetOpacity()); })
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 7)
                        [
                            // Sweeps open from the middle as the panel lands, then drains away with the time it stays up.
                            SNew(SBox).HeightOverride(3.f)
                            .WidthOverride_Lambda([this]
                            {
                                const float Open = FMath::SmoothStep(0.10f, 0.45f, Banner.Age);
                                const float Drain = 1.f - FMath::Clamp((Banner.Age - 0.45f) / FMath::Max(0.1f, Banner.Length - 0.45f), 0.f, 1.f);
                                return FOptionalSize(360.f * Open * Drain + 4.f);
                            })
                            [SNew(SBorder).BorderImage(&BarBrush).BorderBackgroundColor(Accent(0.9f))]
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                        [
                            SNew(STextBlock).Text_Lambda([this] { return FText::FromString(Banner.Subtitle); })
                            .Font(SKeycapBadge::UiFont(15, false, 20))
                            .ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(0.97f, 0.94f, 0.86f, GetOpacity())); })
                        ]
                    ]
                ]
            ]
        ]
    ];
}

void SHouseChaosBannerWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    const AHouseHUD* HUD = OwnerHUD.Get();
    const APlayerController* Player = HUD ? HUD->GetOwningPlayerController() : nullptr;
    const UHouseChaosEventComponent* Chaos = Player ? UHouseChaosEventComponent::Get(Player->GetWorld()) : nullptr;
    const AHousePlayerState* State = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    bShowing = Chaos && State && Chaos->GetBanner(Banner, State->HouseRole == EHouseRole::Seeker);
}
