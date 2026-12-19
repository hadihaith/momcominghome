#include "HouseRoundEndWidget.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HouseController.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseKeycapWidget.h"
#include "HousePlayerState.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElementTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor VicCream(.96f, .90f, .78f);
    const FLinearColor VicGold(.95f, .67f, .28f);
    const FLinearColor VicRose(1.0f, .38f, .44f);
    const FLinearColor VicMint(.46f, .84f, .70f);
    const FLinearColor VicMuted(.64f, .64f, .60f);
    const FLinearColor VicInk(.017f, .022f, .028f);
    const FLinearColor VicLine(.48f, .38f, .24f, .52f);

    FSlateFontInfo VicFont(int32 Size, bool bStrong = false, bool bDisplay = false, int32 Tracking = 0)
    {
        static const TSharedRef<FCompositeFont> Family = []
        {
            const TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
            const FString Folder = FPaths::ProjectContentDir() / TEXT("Slate/Fonts");
            Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Regular")), Folder / TEXT("Barlow-Regular.ttf"),
                EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Semibold")), Folder / TEXT("Barlow-SemiBold.ttf"),
                EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            Composite->DefaultTypeface.Fonts.Emplace(FName(TEXT("Display")), Folder / TEXT("BarlowCondensed-ExtraBold.ttf"),
                EFontHinting::Auto, EFontLoadingPolicy::LazyLoad);
            return Composite;
        }();
        FSlateFontInfo Result(Family, Size, bDisplay ? FName(TEXT("Display"))
            : bStrong ? FName(TEXT("Semibold")) : FName(TEXT("Regular")));
        Result.LetterSpacing = Tracking;
        return Result;
    }

    FSlateRoundedBoxBrush VicBox(FLinearColor Fill, FLinearColor Outline = FLinearColor::Transparent, float Radius = 3.f)
    {
        return FSlateRoundedBoxBrush(Fill, Radius, Outline, 1.f);
    }

    class SCinematicVictoryScrim : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SCinematicVictoryScrim) {} SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
        {
            const FVector2f Size = Geometry.GetLocalSize();
            TArray<FSlateGradientStop> Across;
            Across.Emplace(FVector2f(0, 0), VicInk.CopyWithNewOpacity(.95f));
            Across.Emplace(FVector2f(Size.X * .22f, 0), VicInk.CopyWithNewOpacity(.86f));
            Across.Emplace(FVector2f(Size.X * .40f, 0), VicInk.CopyWithNewOpacity(.52f));
            Across.Emplace(FVector2f(Size.X * .56f, 0), VicInk.CopyWithNewOpacity(0.f));
            Across.Emplace(FVector2f(Size.X, 0), VicInk.CopyWithNewOpacity(0.f));
            FSlateDrawElement::MakeGradient(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Across), Orient_Vertical);

            TArray<FSlateGradientStop> Edges;
            Edges.Emplace(FVector2f(0, 0), FLinearColor(0, 0, 0, .36f));
            Edges.Emplace(FVector2f(0, Size.Y * .11f), FLinearColor::Transparent);
            Edges.Emplace(FVector2f(0, Size.Y * .86f), FLinearColor::Transparent);
            Edges.Emplace(FVector2f(0, Size.Y), FLinearColor(0, 0, 0, .68f));
            FSlateDrawElement::MakeGradient(Elements, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Edges), Orient_Horizontal);
            return Layer + 1;
        }
    };

    class SStaggerRevealBox : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SStaggerRevealBox)
            : _Delay(0.f)
            , _SlideX(-22.f)
            , _SlideY(8.f)
        {}
            SLATE_ATTRIBUTE(float, Elapsed)
            SLATE_ARGUMENT(float, Delay)
            SLATE_ARGUMENT(float, SlideX)
            SLATE_ARGUMENT(float, SlideY)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            ElapsedAttr = Args._Elapsed;
            Delay = Args._Delay;
            SlideX = Args._SlideX;
            SlideY = Args._SlideY;
            ChildSlot[Args._Content.Widget];
        }

        virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override
        {
            SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
            const float Raw = FMath::Clamp((ElapsedAttr.Get(0.f) - Delay) / 0.34f, 0.f, 1.f);
            const float Ease = 1.f - FMath::Pow(1.f - Raw, 3.f);
            SetRenderOpacity(Ease);
            SetRenderTransform(FSlateRenderTransform(FVector2f(SlideX * (1.f - Ease), SlideY * (1.f - Ease))));
        }

    private:
        TAttribute<float> ElapsedAttr;
        float Delay = 0.f;
        float SlideX = -22.f;
        float SlideY = 8.f;
    };
}

void SHouseRoundEndWidget::InitStyles()
{
    DrawerBrush = VicBox(VicInk.CopyWithNewOpacity(.84f), VicLine, 3.f);
    ColorDotBrush = VicBox(FLinearColor::White, FLinearColor::Transparent, 6.f);
    CardBrush = VicBox(FLinearColor(.05f, .06f, .085f, .88f), VicLine, 3.f);
    RuleBrush = FSlateColorBrush(VicLine);

    PrimaryStyle = FButtonStyle()
        .SetNormal(VicBox(VicGold.CopyWithNewOpacity(.22f), VicGold, 3.f))
        .SetHovered(VicBox(VicGold.CopyWithNewOpacity(.34f), VicCream, 3.f))
        .SetPressed(VicBox(VicGold.CopyWithNewOpacity(.46f), VicCream, 3.f))
        .SetDisabled(VicBox(VicInk.CopyWithNewOpacity(.55f), VicMuted.CopyWithNewOpacity(.25f), 3.f))
        .SetNormalPadding(FMargin(14, 9)).SetPressedPadding(FMargin(14, 10));

    SecondaryStyle = FButtonStyle()
        .SetNormal(VicBox(FLinearColor(.08f, .09f, .11f, .76f), VicLine, 3.f))
        .SetHovered(VicBox(VicGold.CopyWithNewOpacity(.16f), VicGold, 3.f))
        .SetPressed(VicBox(VicGold.CopyWithNewOpacity(.26f), VicGold, 3.f))
        .SetDisabled(VicBox(VicInk.CopyWithNewOpacity(.55f), VicMuted.CopyWithNewOpacity(.20f), 3.f))
        .SetNormalPadding(FMargin(13, 9)).SetPressedPadding(FMargin(13, 10));

    PillStyle = FButtonStyle()
        .SetNormal(VicBox(FLinearColor(.06f, .07f, .09f, .78f), VicLine, 3.f))
        .SetHovered(VicBox(VicGold.CopyWithNewOpacity(.16f), VicGold, 3.f))
        .SetPressed(VicBox(VicGold.CopyWithNewOpacity(.25f), VicGold, 3.f))
        .SetDisabled(VicBox(VicInk.CopyWithNewOpacity(.45f), VicMuted.CopyWithNewOpacity(.18f), 3.f))
        .SetNormalPadding(FMargin(10, 5)).SetPressedPadding(FMargin(10, 6));
}

void SHouseRoundEndWidget::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    InitStyles();
    SetVisibility(EVisibility::Collapsed);

    auto HeroTitleFont = []
    {
        FSlateFontInfo Face = VicFont(66, true, true, 18);
        Face.OutlineSettings.OutlineSize = 1;
        Face.OutlineSettings.OutlineColor = VicGold.CopyWithNewOpacity(.55f);
        return Face;
    };

    ChildSlot
    [
        SNew(SOverlay)

        + SOverlay::Slot()
        [
            SNew(SBorder)
            .Visibility_Lambda([this]
            {
                const double Elapsed = GetElapsedReal();
                return Elapsed >= 0.0 && Elapsed < 0.60 ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor_Lambda([this]
            {
                const float Alpha = FMath::Clamp(1.f - static_cast<float>(GetElapsedReal() / 0.55), 0.f, 1.f);
                const AHouseGameState* Game = State();
                const FLinearColor Flash = (Game && Game->Round.bMomWon)
                    ? FLinearColor(.95f, .32f, .24f)
                    : FLinearColor(.98f, .76f, .28f);
                return Flash.CopyWithNewOpacity(Alpha * 0.42f);
            })
        ]

        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SAssignNew(ClimaxBannerBox, SBox)
            .Visibility_Lambda([this]
            {
                const double Elapsed = GetElapsedReal();
                return Elapsed >= 0.0 && Elapsed < HouseRoundEndTiming::ClimaxTotalSeconds + 0.25
                    ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })
            .RenderTransform_Lambda([this]
            {
                const float T = FMath::Clamp(static_cast<float>(GetElapsedReal() / 0.35), 0.f, 1.f);
                const float Scale = FMath::Lerp(0.84f, 1.04f, 1.f - FMath::Pow(1.f - T, 3.f));
                return FSlateRenderTransform(Scale);
            })
            .RenderTransformPivot(FVector2D(0.5, 0.5))
            [
                SNew(SBorder)
                .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(VicInk.CopyWithNewOpacity(.82f))
                .Padding(FMargin(44, 18))
                [
                    SNew(STextBlock)
                    .Font(HeroTitleFont())
                    .ColorAndOpacity_Lambda([this]
                    {
                        const AHouseGameState* Game = State();
                        return Game && Game->Round.bMomWon ? FSlateColor(VicRose) : FSlateColor(VicGold);
                    })
                    .ShadowOffset(FVector2D(0, 3))
                    .ShadowColorAndOpacity(FLinearColor::Black)
                    .Text_Lambda([this]
                    {
                        const AHouseGameState* Game = State();
                        if (Game && !Game->Round.ClimaxBanner.IsEmpty())
                        {
                            return FText::FromString(Game->Round.ClimaxBanner);
                        }
                        return FText::FromString(Game && Game->Round.bMomWon ? TEXT("ALL CAUGHT!") : TEXT("TIME'S UP!"));
                    })
                ]
            ]
        ]

        + SOverlay::Slot()
        [
            SAssignNew(BeatTwoRoot, SOverlay)
            .Visibility_Lambda([this] { return IsBeatTwoReady() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })

            + SOverlay::Slot()[SNew(SCinematicVictoryScrim).Visibility(EVisibility::HitTestInvisible)]

            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(FMargin(52, 24, 0, 56))
            [
                SNew(SScaleBox)
                .Stretch(EStretch::ScaleToFit)
                .HAlign(HAlign_Left)
                .VAlign(VAlign_Center)
                [
                    SNew(SBox).WidthOverride(576.f)
                    [
                        SNew(SVerticalBox)

                        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
                        [
                            SNew(STextBlock)
                            .Font(VicFont(14, true, false, 160))
                            .ColorAndOpacity(VicGold)
                            .Text_Lambda([this]
                            {
                                const AHouseGameState* Game = State();
                                const int32 RoundNum = Game ? FMath::Max(1, Game->Round.RoundNumber) : 1;
                                const int32 Duration = Game ? Game->Round.RoundDurationSeconds : 0;
                                return FText::FromString(FString::Printf(
                                    TEXT("ROUND COMPLETE   •   ROUND %d   •   TIME %d:%02d"),
                                    RoundNum, Duration / 60, Duration % 60));
                            })
                        ]

                        + SVerticalBox::Slot().AutoHeight()
                        [
                            SNew(STextBlock)
                            .Font(HeroTitleFont())
                            .ShadowOffset(FVector2D(1, 4))
                            .ShadowColorAndOpacity(VicInk)
                            .ColorAndOpacity_Lambda([this]
                            {
                                const AHouseGameState* Game = State();
                                return (Game && Game->Round.bMomWon) ? FSlateColor(VicRose) : FSlateColor(VicCream);
                            })
                            .Text_Lambda([this]
                            {
                                const AHouseGameState* Game = State();
                                return FText::FromString(Game && Game->Round.bMomWon ? TEXT("MOM WINS!") : TEXT("KIDS WIN!"));
                            })
                        ]

                        + SVerticalBox::Slot().AutoHeight().Padding(1, 2, 0, 8)
                        [
                            SNew(STextBlock)
                            .Font(VicFont(16))
                            .ColorAndOpacity(VicMuted)
                            .Text_Lambda([this]
                            {
                                const AHouseGameState* Game = State();
                                return FText::FromString(Game && Game->Round.bMomWon
                                    ? TEXT("Bedtime enforced. Every kid in the pen.")
                                    : TEXT("Pure chaos. Mom couldn't catch 'em all."));
                            })
                        ]

                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 10)
                        [
                            SNew(SBox).WidthOverride(420.f).HeightOverride(1.f)
                            [SNew(SImage).Image(&RuleBrush)]
                        ]

                        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
                        [
                            SNew(SBorder)
                            .BorderImage(&DrawerBrush)
                            .Padding(FMargin(14, 8))
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Font(VicFont(21, true, true, 120))
                                    .RenderTransformPivot(FVector2D(0.25, 0.5))
                                    .RenderTransform_Lambda([this]
                                    {
                                        const AHouseGameState* Game = State();
                                        if (!Game || !Game->Round.bMomWon || BeatTwoStartedAt < 0.0)
                                        {
                                            return FSlateRenderTransform();
                                        }
                                        const float T = FMath::Clamp(static_cast<float>((GetElapsedReal() - BeatTwoStartedAt - 0.12) / 0.35), 0.f, 1.f);
                                        return FSlateRenderTransform(FMath::Lerp(1.36f, 1.0f, 1.f - FMath::Pow(1.f - T, 3.f)));
                                    })
                                    .ColorAndOpacity_Lambda([this]
                                    {
                                        const AHouseGameState* Game = State();
                                        return (Game && Game->Round.bMomWon) ? FSlateColor(VicGold) : FSlateColor(VicCream);
                                    })
                                    .Text_Lambda([this]
                                    {
                                        const AHouseGameState* Game = State();
                                        return FText::FromString(FString::Printf(TEXT("MOM  %02d"), Game ? Game->Round.MomWins : 0));
                                    })
                                ]
                                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0)
                                [
                                    SNew(STextBlock)
                                    .Text(FText::FromString(TEXT("—")))
                                    .Font(VicFont(18, true))
                                    .ColorAndOpacity(VicMuted)
                                ]
                                + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Font(VicFont(21, true, true, 120))
                                    .RenderTransformPivot(FVector2D(0.75, 0.5))
                                    .RenderTransform_Lambda([this]
                                    {
                                        const AHouseGameState* Game = State();
                                        if (!Game || Game->Round.bMomWon || BeatTwoStartedAt < 0.0)
                                        {
                                            return FSlateRenderTransform();
                                        }
                                        const float T = FMath::Clamp(static_cast<float>((GetElapsedReal() - BeatTwoStartedAt - 0.12) / 0.35), 0.f, 1.f);
                                        return FSlateRenderTransform(FMath::Lerp(1.36f, 1.0f, 1.f - FMath::Pow(1.f - T, 3.f)));
                                    })
                                    .ColorAndOpacity_Lambda([this]
                                    {
                                        const AHouseGameState* Game = State();
                                        return (Game && !Game->Round.bMomWon) ? FSlateColor(VicGold) : FSlateColor(VicCream);
                                    })
                                    .Text_Lambda([this]
                                    {
                                        const AHouseGameState* Game = State();
                                        return FText::FromString(FString::Printf(TEXT("%02d  KIDS"), Game ? Game->Round.KidsWins : 0));
                                    })
                                ]
                            ]
                        ]

                        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
                        [BuildAwardsPanel()]

                        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
                        [BuildRosterPanel()]

                        + SVerticalBox::Slot().AutoHeight()
                        [BuildFlowBar()]
                    ]
                ]
            ]

            + SOverlay::Slot().VAlign(VAlign_Bottom).Padding(FMargin(52, 0, 36, 16))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&RuleBrush)]]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .Font(VicFont(13, true, false, 90))
                        .ColorAndOpacity(VicMuted)
                        .Text_Lambda([this]
                        {
                            const AHouseGameState* Game = State();
                            if (!Game)
                            {
                                return FText::GetEmpty();
                            }
                            if (Game->Round.bAutoReturnPaused)
                            {
                                return FText::FromString(TEXT("AUTO-RETURN PAUSED BY HOST"));
                            }
                            return FText::FromString(FString::Printf(TEXT("RETURNING TO LOBBY IN %ds"), Game->GetSecondsLeft()));
                        })
                    ]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .Font(VicFont(13, true))
                        .ColorAndOpacity(VicCream)
                        .Text_Lambda([this]
                        {
                            return IsHost()
                                ? FText::FromString(TEXT("[Enter] Play Again   [Esc] Return to Lobby   [Up/Down] Navigate"))
                                : FText::FromString(TEXT("[Esc] Leave to Title"));
                        })
                    ]
                ]
            ]
        ]
    ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildAwardsPanel()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("HOUSE AWARDS")))
            .Font(VicFont(13, true, false, 140))
            .ColorAndOpacity(VicGold)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(AwardsBox, SVerticalBox)
        ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildRosterPanel()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 5)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("MATCH ROSTER")))
            .Font(VicFont(13, true, false, 140))
            .ColorAndOpacity(VicMuted)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).MaxDesiredHeight(156.f)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot()[SAssignNew(RosterBox, SVerticalBox)]
            ]
        ];
}

TSharedRef<SWidget> SHouseRoundEndWidget::BuildFlowBar()
{
    FocusButtons.Reset();

    PrimaryActionButton = ActionButton(
        TAttribute<FText>::CreateLambda([] { return FText::FromString(TEXT("PLAY AGAIN")); }),
        TEXT("ENTER"),
        true,
        [this]
        {
            if (AHouseController* Player = Controller())
            {
                Player->ResultsPlayAgain();
            }
        },
        TAttribute<bool>::CreateLambda([this]
        {
            const AHouseGameState* Game = State();
            return IsHost() && Game && Game->PlayerArray.Num() >= 2;
        }));

    SecondaryActionButton = ActionButton(
        TAttribute<FText>::CreateLambda([this]
        {
            return FText::FromString(IsHost() ? TEXT("RETURN TO LOBBY") : TEXT("LEAVE TO TITLE"));
        }),
        TEXT("ESC"),
        false,
        [this]
        {
            if (AHouseController* Player = Controller())
            {
                if (IsHost())
                {
                    Player->ResultsReturnToLobby();
                }
                else
                {
                    Player->LobbyLeave();
                }
            }
        },
        TAttribute<bool>::CreateLambda([this] { return IsHost() || !IsInPie(); }));

    TSharedRef<SButton> RotateButton = TogglePill(
        TAttribute<FText>::CreateLambda([this]
        {
            const AHouseGameState* Game = State();
            return FText::FromString(Game && Game->Round.bAutoRotateMom ? TEXT("ROTATE MOM: ON") : TEXT("ROTATE MOM: OFF"));
        }),
        [this]
        {
            if (AHouseController* Player = Controller())
            {
                Player->ResultsToggleAutoRotateMom();
            }
        },
        TAttribute<bool>::CreateLambda([this]
        {
            const AHouseGameState* Game = State();
            return Game && Game->Round.bAutoRotateMom;
        }),
        TAttribute<bool>::CreateLambda([this] { return IsHost(); }));

    TSharedRef<SButton> AutoReturnButton = TogglePill(
        TAttribute<FText>::CreateLambda([this]
        {
            const AHouseGameState* Game = State();
            if (!Game)
            {
                return FText::FromString(TEXT("AUTO-LOBBY"));
            }
            return Game->Round.bAutoReturnPaused
                ? FText::FromString(TEXT("AUTO-LOBBY: PAUSED"))
                : FText::FromString(FString::Printf(TEXT("AUTO-LOBBY: %ds (PAUSE)"), Game->GetSecondsLeft()));
        }),
        [this]
        {
            if (AHouseController* Player = Controller())
            {
                Player->ResultsToggleAutoReturn();
            }
        },
        TAttribute<bool>::CreateLambda([this]
        {
            const AHouseGameState* Game = State();
            return Game && Game->Round.bAutoReturnPaused;
        }),
        TAttribute<bool>::CreateLambda([this] { return IsHost(); }));

    FocusButtons.Add(PrimaryActionButton);
    FocusButtons.Add(SecondaryActionButton);
    FocusButtons.Add(RotateButton);
    FocusButtons.Add(AutoReturnButton);

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)
            [
                SNew(SBox)
                .Visibility_Lambda([this] { return IsHost() ? EVisibility::Visible : EVisibility::Collapsed; })
                [PrimaryActionButton.ToSharedRef()]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)
            [
                SNew(SBox)
                .Visibility_Lambda([this] { return IsHost() ? EVisibility::Collapsed : EVisibility::Visible; })
                .VAlign(VAlign_Center)
                [
                    SNew(SBorder)
                    .BorderImage(&DrawerBrush)
                    .Padding(FMargin(13, 10))
                    [
                        SNew(STextBlock)
                        .Font(VicFont(15, true))
                        .ColorAndOpacity(VicGold)
                        .Text(FText::FromString(TEXT("Waiting for Host...")))
                    ]
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f)
            [SecondaryActionButton.ToSharedRef()]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
        [
            SNew(SHorizontalBox)
            .Visibility_Lambda([this] { return IsHost() ? EVisibility::Visible : EVisibility::Collapsed; })
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [RotateButton]
            + SHorizontalBox::Slot().AutoWidth()
            [AutoReturnButton]
        ];
}

TSharedRef<SButton> SHouseRoundEndWidget::ActionButton(TAttribute<FText> Caption, const TCHAR* KeyLabel, bool bPrimary,
    TFunction<void()> Action, TAttribute<bool> Enabled)
{
    const FString KeyStr(KeyLabel);
    TSharedRef<SButton> Button = SNew(SButton)
        .ButtonStyle(bPrimary ? &PrimaryStyle : &SecondaryStyle)
        .IsEnabled(MoveTemp(Enabled))
        .HAlign(HAlign_Center)
        .OnHovered_Lambda([this] { if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } })
        .OnClicked_Lambda([this, Action = MoveTemp(Action)]
        {
            if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
            Action();
            return FReply::Handled();
        })
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
            [
                SNew(SKeycapBadge)
                .KeyLabel(FText::FromString(KeyStr))
                .Compact(true)
                .Style(bPrimary ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Neutral)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(MoveTemp(Caption))
                .Font(VicFont(15, true, false, 40))
                .ColorAndOpacity(bPrimary ? VicCream : VicCream.CopyWithNewOpacity(.90f))
            ]
        ];
    Button->SetOnFocusReceived(FSimpleDelegate::CreateLambda([this] { if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } }));
    return Button;
}

TSharedRef<SButton> SHouseRoundEndWidget::TogglePill(TAttribute<FText> Caption, TFunction<void()> Action,
    TAttribute<bool> Active, TAttribute<bool> Enabled)
{
    TSharedRef<SButton> Button = SNew(SButton)
        .ButtonStyle(&PillStyle)
        .IsEnabled(MoveTemp(Enabled))
        .OnHovered_Lambda([this] { if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } })
        .OnClicked_Lambda([this, Action = MoveTemp(Action)]
        {
            if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
            Action();
            return FReply::Handled();
        })
        [
            SNew(STextBlock)
            .Text(MoveTemp(Caption))
            .Font(VicFont(12, true, false, 70))
            .ColorAndOpacity_Lambda([Active = MoveTemp(Active)]
            {
                return Active.Get(false) ? FSlateColor(VicGold) : FSlateColor(VicMuted);
            })
        ];
    Button->SetOnFocusReceived(FSimpleDelegate::CreateLambda([this] { if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiHover(); } }));
    return Button;
}

void SHouseRoundEndWidget::RebuildAwards()
{
    if (!AwardsBox)
    {
        return;
    }
    const AHouseGameState* Game = State();
    if (!Game)
    {
        return;
    }

    FString Key;
    for (const FHouseAward& Award : Game->Round.Awards)
    {
        Key += FString::Printf(TEXT("|%d:%s:%s:%s"), static_cast<int32>(Award.Id), *Award.Title, *Award.WinnerName, *Award.StatLine);
    }
    if (Key == CachedAwardsKey)
    {
        return;
    }
    CachedAwardsKey = Key;
    AwardsBox->ClearChildren();

    for (int32 Index = 0; Index < Game->Round.Awards.Num(); ++Index)
    {
        const FHouseAward& Award = Game->Round.Awards[Index];
        const float Delay = HouseRoundEndTiming::AwardBaseDelaySeconds + Index * HouseRoundEndTiming::AwardStaggerSeconds;
        const FLinearColor Accent = Award.bMomAward ? VicRose : VicGold;

        AwardsBox->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
        [
            SNew(SStaggerRevealBox)
            .Elapsed_Lambda([this]
            {
                return BeatTwoStartedAt >= 0.0 ? static_cast<float>(GetElapsedReal() - BeatTwoStartedAt) : 0.f;
            })
            .Delay(Delay)
            [
                SNew(SBorder)
                .BorderImage(&CardBrush)
                .Padding(FMargin(0))
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()
                    [
                        SNew(SBox).WidthOverride(3.5f)
                        [SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Accent)]
                    ]
                    + SHorizontalBox::Slot().FillWidth(1.f).Padding(12, 7)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(Award.Title))
                                .Font(VicFont(14, true, false, 80))
                                .ColorAndOpacity(Accent)
                            ]
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(Award.WinnerName))
                                .Font(VicFont(15, true))
                                .ColorAndOpacity(VicCream)
                            ]
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [
                            SNew(SBorder)
                            .BorderImage(&DrawerBrush)
                            .Padding(FMargin(9, 4))
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(Award.StatLine))
                                .Font(VicFont(13, true))
                                .ColorAndOpacity(VicCream.CopyWithNewOpacity(.92f))
                            ]
                        ]
                    ]
                ]
            ]
        ];
    }
}

void SHouseRoundEndWidget::RebuildRoster()
{
    if (!RosterBox)
    {
        return;
    }
    const AHouseGameState* Game = State();
    if (!Game)
    {
        return;
    }

    FString Key;
    for (const FHousePlayerSummary& Row : Game->Round.RosterSummary)
    {
        Key += FString::Printf(TEXT("|%d:%s:%d:%d:%d:%d:%d:%d:%d:%d"),
            Row.PlayerId, *Row.PlayerName, Row.ColorIndex, static_cast<int32>(Row.Role), Row.bDetained ? 1 : 0,
            Row.SlipperBonks, Row.KidsRescued, Row.PropsYeeted, Row.SneezesSuppressed, Row.SecondsSurvived);
    }
    if (Key == CachedRosterKey)
    {
        return;
    }
    CachedRosterKey = Key;
    RosterBox->ClearChildren();

    for (const FHousePlayerSummary& Row : Game->Round.RosterSummary)
    {
        const bool bMom = Row.Role == EHouseRole::Seeker;
        const bool bKid = Row.Role == EHouseRole::Hider;
        const FLinearColor RoleColor = bMom ? VicRose : (bKid ? VicGold : VicMuted);
        const FString RoleTag = bMom ? TEXT("MOM") : (bKid ? TEXT("KID") : TEXT("WAIT"));
        const FString StatusText = bMom ? TEXT("SEEKER") : (bKid ? (Row.bDetained ? TEXT("DETAINED") : TEXT("ESCAPED")) : TEXT("SPECTATED"));
        const FLinearColor StatusColor = bMom ? VicRose : (Row.bDetained ? VicMuted : VicMint);

        FString StatPill;
        if (bMom)
        {
            StatPill = FString::Printf(TEXT("%d %s"), Row.SlipperBonks, Row.SlipperBonks == 1 ? TEXT("Bonk") : TEXT("Bonks"));
        }
        else if (bKid)
        {
            TArray<FString> Parts;
            if (Row.KidsRescued > 0)
            {
                Parts.Add(FString::Printf(TEXT("%d %s"), Row.KidsRescued, Row.KidsRescued == 1 ? TEXT("Rescue") : TEXT("Rescues")));
            }
            if (Row.SecondsHidden > 0)
            {
                Parts.Add(FString::Printf(TEXT("Hidden %ds"), Row.SecondsHidden));
            }
            if (Parts.Num() < 2 && Row.PropsYeeted > 0)
            {
                Parts.Add(FString::Printf(TEXT("%d Yeet"), Row.PropsYeeted));
            }
            if (Parts.IsEmpty())
            {
                Parts.Add(FString::Printf(TEXT("%d:%02d"), Row.SecondsSurvived / 60, Row.SecondsSurvived % 60));
            }
            StatPill = FString::Join(Parts, TEXT(" · "));
        }

        RosterBox->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
        [
            SNew(SBorder)
            .BorderImage(&DrawerBrush)
            .Padding(FMargin(10, 5))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
                [
                    SNew(SBox).WidthOverride(42.f)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(RoleTag))
                        .Font(VicFont(12, true, false, 90))
                        .ColorAndOpacity(RoleColor)
                    ]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
                [
                    // The kid's outfit colour, as in the lobby roster.
                    SNew(SBox).WidthOverride(12.f).HeightOverride(12.f).Visibility(bKid ? EVisibility::HitTestInvisible : EVisibility::Hidden)
                    [SNew(SImage).Image(&ColorDotBrush).ColorAndOpacity(HouseKidColors::Get(Row.ColorIndex))]
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(Row.PlayerName))
                    .Font(VicFont(14, true))
                    .ColorAndOpacity(VicCream)
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(StatusText))
                    .Font(VicFont(11, true, false, 70))
                    .ColorAndOpacity(StatusColor)
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(StatPill))
                    .Font(VicFont(12))
                    .ColorAndOpacity(VicMuted)
                ]
            ]
        ];
    }
}

void SHouseRoundEndWidget::Show()
{
    bVisible = true;
    SetVisibility(EVisibility::Visible);
    FallbackShownAt = FPlatformTime::Seconds();
    BeatTwoStartedAt = -1.0;
    ChimesPlayedCount = 0;
    CachedAwardsKey.Reset();
    CachedRosterKey.Reset();
    if (AwardsBox) { AwardsBox->ClearChildren(); }
    if (RosterBox) { RosterBox->ClearChildren(); }
    bNeedsFocus = true;
}

void SHouseRoundEndWidget::Hide()
{
    bVisible = false;
    SetVisibility(EVisibility::Collapsed);
    bNeedsFocus = false;
}

void SHouseRoundEndWidget::RestoreFocus()
{
    bNeedsFocus = true;
}

void SHouseRoundEndWidget::Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime)
{
    SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
    if (!bVisible)
    {
        return;
    }

    const double Elapsed = GetElapsedReal();
    if (BeatTwoStartedAt < 0.0 && Elapsed >= (HouseRoundEndTiming::ClimaxTotalSeconds - 0.15))
    {
        BeatTwoStartedAt = Elapsed;
    }

    if (ClimaxBannerBox)
    {
        const float FadeIn = FMath::Clamp(static_cast<float>(Elapsed / 0.14), 0.f, 1.f);
        const float FadeOut = 1.f - FMath::Clamp(
            static_cast<float>((Elapsed - (HouseRoundEndTiming::ClimaxTotalSeconds - 0.15)) / 0.35), 0.f, 1.f);
        ClimaxBannerBox->SetRenderOpacity(FadeIn * FadeOut);
    }
    if (BeatTwoRoot)
    {
        const float BeatOpacity = BeatTwoStartedAt >= 0.0
            ? FMath::Clamp(static_cast<float>((Elapsed - BeatTwoStartedAt) / 0.32), 0.f, 1.f)
            : 0.f;
        BeatTwoRoot->SetRenderOpacity(BeatOpacity);
    }

    RebuildAwards();
    RebuildRoster();

    if (BeatTwoStartedAt >= 0.0 && OwnerHUD.IsValid())
    {
        const AHouseGameState* Game = State();
        const int32 AwardCount = Game ? Game->Round.Awards.Num() : 0;
        const float BeatElapsed = static_cast<float>(Elapsed - BeatTwoStartedAt);
        while (ChimesPlayedCount < AwardCount)
        {
            const float Threshold = HouseRoundEndTiming::AwardBaseDelaySeconds + ChimesPlayedCount * HouseRoundEndTiming::AwardStaggerSeconds;
            if (BeatElapsed < Threshold)
            {
                break;
            }
            OwnerHUD->PlayAwardRevealChime(ChimesPlayedCount);
            ++ChimesPlayedCount;
        }
    }

    if (bNeedsFocus && IsBeatTwoReady() && FSlateApplication::IsInitialized())
    {
        const APlayerController* Player = Controller();
        const ULocalPlayer* Local = Player ? Player->GetLocalPlayer() : nullptr;
        const TSharedPtr<SButton>& Preferred = IsHost() ? PrimaryActionButton : SecondaryActionButton;
        TSharedPtr<SWidget> FocusTarget;
        if (Preferred && Preferred->IsEnabled())
        {
            FocusTarget = Preferred;
        }
        else if (SecondaryActionButton && SecondaryActionButton->IsEnabled())
        {
            FocusTarget = SecondaryActionButton;
        }
        else
        {
            FocusTarget = SharedThis(this);
        }
        if (Local && FSlateApplication::Get().SetUserFocus(Local->GetControllerId(), FocusTarget, EFocusCause::SetDirectly))
        {
            bNeedsFocus = false;
        }
    }
}

bool SHouseRoundEndWidget::NavigateFocus(int32 Step, uint32 UserIndex)
{
    TArray<TSharedPtr<SButton>> VisibleButtons;
    for (const TSharedPtr<SButton>& Button : FocusButtons)
    {
        if (Button && Button->IsEnabled() && Button->GetVisibility().IsVisible())
        {
            if (Button == PrimaryActionButton && !IsHost())
            {
                continue;
            }
            if ((Button != PrimaryActionButton && Button != SecondaryActionButton) && !IsHost())
            {
                continue;
            }
            VisibleButtons.Add(Button);
        }
    }
    if (VisibleButtons.IsEmpty())
    {
        return false;
    }
    int32 Current = INDEX_NONE;
    for (int32 i = 0; i < VisibleButtons.Num(); ++i)
    {
        if (VisibleButtons[i]->HasAnyUserFocus().IsSet())
        {
            Current = i;
            break;
        }
    }
    const int32 NextIdx = Current == INDEX_NONE ? 0 : (Current + Step + VisibleButtons.Num()) % VisibleButtons.Num();
    return FSlateApplication::Get().SetUserFocus(UserIndex, VisibleButtons[NextIdx], EFocusCause::Navigation);
}

FReply SHouseRoundEndWidget::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (!bVisible || !IsBeatTwoReady())
    {
        return FReply::Unhandled();
    }

    const FKey Key = Event.GetKey();
    if (const EHouseEmote Emote = AHouseController::EmoteForKey(Key); Emote != EHouseEmote::None)
    {
        if (AHouseController* Player = Controller(); Player && !Event.IsRepeat())
        {
            Player->RequestEmote(Emote);
        }
        return FReply::Handled();
    }
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        if (AHouseController* Player = Controller())
        {
            if (IsHost())
            {
                if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
                Player->ResultsReturnToLobby();
                return FReply::Handled();
            }
            if (!IsInPie())
            {
                if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
                Player->LobbyLeave();
                return FReply::Handled();
            }
        }
        return FReply::Handled();
    }

    if (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom)
    {
        if (IsHost() && PrimaryActionButton && PrimaryActionButton->IsEnabled() &&
            (!SecondaryActionButton || !SecondaryActionButton->HasAnyUserFocus().IsSet()))
        {
            if (AHouseController* Player = Controller())
            {
                if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiClick(); }
                Player->ResultsPlayAgain();
                return FReply::Handled();
            }
        }
    }

    if (Key == EKeys::Up || Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Left ||
        (Key == EKeys::Tab && Event.IsShiftDown()))
    {
        return NavigateFocus(-1, Event.GetUserIndex()) ? FReply::Handled() : FReply::Unhandled();
    }
    if (Key == EKeys::Down || Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_DPad_Right ||
        (Key == EKeys::Tab && !Event.IsShiftDown()))
    {
        return NavigateFocus(1, Event.GetUserIndex()) ? FReply::Handled() : FReply::Unhandled();
    }

    return FReply::Unhandled();
}

FReply SHouseRoundEndWidget::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    return FReply::Unhandled();
}

AHouseController* SHouseRoundEndWidget::Controller() const
{
    return OwnerHUD.IsValid() ? Cast<AHouseController>(OwnerHUD->GetOwningPlayerController()) : nullptr;
}

const AHouseGameState* SHouseRoundEndWidget::State() const
{
    const AHouseController* Player = Controller();
    const UWorld* World = Player ? Player->GetWorld() : nullptr;
    return World ? World->GetGameState<AHouseGameState>() : nullptr;
}

const AHousePlayerState* SHouseRoundEndWidget::LocalState() const
{
    const AHouseController* Player = Controller();
    return Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
}

bool SHouseRoundEndWidget::IsHost() const
{
    const UWorld* World = Controller() ? Controller()->GetWorld() : nullptr;
    return World && World->GetNetMode() != NM_Client;
}

bool SHouseRoundEndWidget::IsInPie() const
{
    const UWorld* World = Controller() ? Controller()->GetWorld() : nullptr;
    return World && World->IsPlayInEditor();
}

bool SHouseRoundEndWidget::IsBeatTwoReady() const
{
    return BeatTwoStartedAt >= 0.0 || GetElapsedReal() >= (HouseRoundEndTiming::ClimaxTotalSeconds - 0.15);
}

double SHouseRoundEndWidget::GetElapsedReal() const
{
    if (OwnerHUD.IsValid())
    {
        const double HudElapsed = OwnerHUD->GetResultsElapsedReal();
        if (HudElapsed >= 0.0)
        {
            return HudElapsed;
        }
    }
    return FPlatformTime::Seconds() - FallbackShownAt;
}
