#include "HouseControlsHudWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseKeycapWidget.h"
#include "HouseMischief.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor HudGlassInk(0.03f, 0.035f, 0.055f, 0.88f);
    const FLinearColor HudGlassBorder(0.48f, 0.42f, 0.30f, 0.55f);
    const FLinearColor HudCream(0.97f, 0.94f, 0.86f);
    const FLinearColor HudGold(1.0f, 0.80f, 0.28f);
    const FLinearColor HudRose(1.0f, 0.34f, 0.40f);
    const FLinearColor HudMint(0.42f, 0.86f, 0.72f);
    const FLinearColor HudMuted(0.65f, 0.67f, 0.72f);
}

void SHouseControlsHudWidget::Construct(const FArguments& InArgs)
{
    OwnerHUD = InArgs._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);

    ChildSlot
    [
        SNew(SOverlay)
        .Visibility_Lambda([this] { return Snap.bVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })

        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, 128.f))
        [BuildPromptZone()]

        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, 18.f))
        [BuildDockZone()]
    ];
}

TSharedRef<SWidget> SHouseControlsHudWidget::BuildPromptZone()
{
    const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

    auto PromptLabel = [](TAttribute<FText> TextAttr, TAttribute<FSlateColor> ColorAttr)
    {
        return SNew(STextBlock)
            .Text(MoveTemp(TextAttr))
            .Font(SKeycapBadge::UiFont(14, true, 55))
            .ColorAndOpacity(MoveTemp(ColorAttr));
    };

    return SNew(SBox)
        .Visibility_Lambda([this] { return PromptAlpha > 0.02f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        .RenderTransform_Lambda([this]
        {
            return FSlateRenderTransform(FVector2f(0.f, (1.f - PromptAlpha) * 8.f));
        })
        [
            SNew(SBorder)
            .BorderImage(&PillBrush)
            .Padding(FMargin(1.5f))
            .BorderBackgroundColor_Lambda([this]
            {
                const bool bUrgent = Snap.Prompt == EPromptType::SneezeSuppress || Snap.Prompt == EPromptType::DepositBaby;
                const FLinearColor Base = bUrgent ? HudRose : HudGold;
                return Base.CopyWithNewOpacity(0.82f * PromptAlpha);
            })
            [
                SNew(SBorder)
                .BorderImage(&PillBrush)
                .BorderBackgroundColor_Lambda([this] { return HudGlassInk.CopyWithNewOpacity(0.92f * PromptAlpha); })
                .Padding(FMargin(14.f, 8.f))
                [
                    SNew(SVerticalBox)

                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                    [
                        SNew(SOverlay)

                        + SOverlay::Slot()
                        [
                            SNew(SHorizontalBox)
                            .Visibility_Lambda([this]
                            {
                                return Snap.Prompt == EPromptType::SneezeSuppress ? EVisibility::Visible : EVisibility::Collapsed;
                            })
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(TEXT("F")))
                                .Style_Lambda([this] { return Snap.SneezeKey == 1 ? EHouseKeycapStyle::Danger : EHouseKeycapStyle::Muted; })
                                .bPressed_Lambda([this] { return Snap.bKeyFDown; })
                                .bUnavailable_Lambda([this] { return Snap.SneezeKey != 1; })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(TEXT("G")))
                                .Style_Lambda([this] { return Snap.SneezeKey == 2 ? EHouseKeycapStyle::Danger : EHouseKeycapStyle::Muted; })
                                .bPressed_Lambda([this] { return Snap.bKeyGDown; })
                                .bUnavailable_Lambda([this] { return Snap.SneezeKey != 2; })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(TEXT("H")))
                                .Style_Lambda([this] { return Snap.SneezeKey == 3 ? EHouseKeycapStyle::Danger : EHouseKeycapStyle::Muted; })
                                .bPressed_Lambda([this] { return Snap.bKeyHDown; })
                                .bUnavailable_Lambda([this] { return Snap.SneezeKey != 3; })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                PromptLabel(FText::FromString(TEXT("HOLD SNEEZE!")),
                                    TAttribute<FSlateColor>::CreateLambda([this]
                                    {
                                        return FSlateColor(FMath::Lerp(HudGold, HudRose, UrgencyPulse));
                                    }))
                            ]
                        ]

                        + SOverlay::Slot()
                        [
                            SNew(SHorizontalBox)
                            .Visibility_Lambda([this]
                            {
                                return (Snap.Prompt == EPromptType::HideSpot || Snap.Prompt == EPromptType::ExitSpot ||
                                        Snap.Prompt == EPromptType::HideOrYeet || Snap.Prompt == EPromptType::CarryBaby ||
                                        Snap.Prompt == EPromptType::DepositBaby || Snap.Prompt == EPromptType::CheckSpot ||
                                        Snap.Prompt == EPromptType::TakeLegos || Snap.Prompt == EPromptType::TurnOn ||
                                        Snap.Prompt == EPromptType::TurnOff || Snap.Prompt == EPromptType::UsePickup ||
                                        Snap.Prompt == EPromptType::AnswerPhone)
                                    ? EVisibility::Visible : EVisibility::Collapsed;
                            })
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(TEXT("E")))
                                .Style(EHouseKeycapStyle::Highlight)
                                .bPressed_Lambda([this] { return Snap.bKeyEDown; })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                PromptLabel(
                                    TAttribute<FText>::CreateLambda([this]
                                    {
                                        switch (Snap.Prompt)
                                        {
                                        case EPromptType::ExitSpot:
                                            return Snap.SpotName.IsEmpty()
                                                ? FText::FromString(TEXT("EXIT  •  MOUSE TO PEEK"))
                                                : FText::FromString(FString::Printf(TEXT("EXIT  •  %s  •  PEEK"), *Snap.SpotName.ToUpper()));
                                        case EPromptType::CarryBaby:
                                            return FText::FromString(TEXT("CARRY BABY"));
                                        case EPromptType::DepositBaby:
                                            return FText::FromString(FString::Printf(TEXT("PUT IN PLAYPEN  (%ds)"), Snap.CarrySecondsLeft));
                                        case EPromptType::TakeLegos:
                                            return FText::FromString(TEXT("GRAB LEGO BUCKET"));
                                        case EPromptType::TurnOn:
                                            return FText::FromString(FString::Printf(TEXT("TURN ON  •  %s"), *Snap.ApplianceName.ToUpper()));
                                        case EPromptType::TurnOff:
                                            return FText::FromString(FString::Printf(TEXT("TURN OFF  •  %s"), *Snap.ApplianceName.ToUpper()));
                                        case EPromptType::UsePickup:
                                            return FText::FromString(Snap.ApplianceName);
                                        case EPromptType::AnswerPhone:
                                            return FText::FromString(TEXT("ANSWER THE PHONE"));
                                        case EPromptType::CheckSpot:
                                            return Snap.SpotName.IsEmpty()
                                                ? FText::FromString(TEXT("CHECK"))
                                                : FText::FromString(FString::Printf(TEXT("CHECK  •  %s"), *Snap.SpotName.ToUpper()));
                                        default:
                                            return Snap.SpotName.IsEmpty()
                                                ? FText::FromString(TEXT("HIDE"))
                                                : FText::FromString(FString::Printf(TEXT("HIDE  •  %s"), *Snap.SpotName.ToUpper()));
                                        }
                                    }),
                                    TAttribute<FSlateColor>::CreateLambda([] { return FSlateColor(HudCream); }))
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 9, 0)
                            [
                                SNew(SBox)
                                .Visibility_Lambda([this] { return Snap.Prompt == EPromptType::HideOrYeet ? EVisibility::Visible : EVisibility::Collapsed; })
                                [
                                    SNew(SKeycapBadge)
                                    .KeyLabel(FText::FromString(TEXT("Q")))
                                    .Style(EHouseKeycapStyle::Highlight)
                                    .bPressed_Lambda([this] { return Snap.bKeyQDown; })
                                ]
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                SNew(STextBlock)
                                .Visibility_Lambda([this] { return Snap.Prompt == EPromptType::HideOrYeet ? EVisibility::Visible : EVisibility::Collapsed; })
                                .Text_Lambda([this] { return FText::FromString(FString::Printf(TEXT("YEET %s"), *Snap.PropName.ToUpper())); })
                                .Font(SKeycapBadge::UiFont(14, true, 55))
                                .ColorAndOpacity(HudGold)
                            ]
                        ]

                        + SOverlay::Slot()
                        [
                            SNew(SHorizontalBox)
                            .Visibility_Lambda([this]
                            {
                                return Snap.Prompt == EPromptType::YeetProp ? EVisibility::Visible : EVisibility::Collapsed;
                            })
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(TEXT("Q")))
                                .Style(EHouseKeycapStyle::Highlight)
                                .bPressed_Lambda([this] { return Snap.bKeyQDown; })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                PromptLabel(
                                    TAttribute<FText>::CreateLambda([this]
                                    {
                                        return Snap.PropName.IsEmpty()
                                            ? FText::FromString(TEXT("YEET PROP"))
                                            : FText::FromString(FString::Printf(TEXT("YEET  •  %s"), *Snap.PropName.ToUpper()));
                                    }),
                                    TAttribute<FSlateColor>::CreateLambda([] { return FSlateColor(HudGold); }))
                            ]
                        ]

                        + SOverlay::Slot()
                        [
                            SNew(SHorizontalBox)
                            .Visibility_Lambda([this]
                            {
                                return Snap.Prompt == EPromptType::GetUp ? EVisibility::Visible : EVisibility::Collapsed;
                            })
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 9, 0)
                            [
                                SNew(SKeycapBadge)
                                .KeyLabel(FText::FromString(TEXT("R")))
                                .Style(EHouseKeycapStyle::Mint)
                                .bPressed_Lambda([this] { return Snap.bKeyRDown; })
                            ]
                            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [
                                PromptLabel(FText::FromString(TEXT("GET UP")),
                                    TAttribute<FSlateColor>::CreateLambda([] { return FSlateColor(HudCream); }))
                            ]
                        ]

                        + SOverlay::Slot()
                        [
                            SNew(SBox)
                            .Visibility_Lambda([this]
                            {
                                return Snap.Prompt == EPromptType::MoveToPlaypen ? EVisibility::Visible : EVisibility::Collapsed;
                            })
                            [
                                PromptLabel(
                                    TAttribute<FText>::CreateLambda([this]
                                    {
                                        return FText::FromString(FString::Printf(TEXT("CARRY TO PLAYPEN  •  %ds"), Snap.CarrySecondsLeft));
                                    }),
                                    TAttribute<FSlateColor>::CreateLambda([] { return FSlateColor(HudGold); }))
                            ]
                        ]
                    ]

                    + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
                    [
                        SNew(SBox)
                        .HeightOverride(4.f)
                        .Visibility_Lambda([this]
                        {
                            return (Snap.Prompt == EPromptType::ExitSpot || Snap.Prompt == EPromptType::SneezeSuppress) && Snap.bDustySpot
                                ? EVisibility::Visible : EVisibility::Collapsed;
                        })
                        [
                            SNew(SOverlay)
                            + SOverlay::Slot()
                            [
                                SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.14f, 0.16f, 0.22f, 0.9f))
                            ]
                            + SOverlay::Slot()
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot()
                                .FillWidth(TAttribute<float>::CreateLambda([this]
                                {
                                    const float Ratio = Snap.Prompt == EPromptType::SneezeSuppress
                                        ? Snap.SneezeTimeRatio
                                        : (Snap.DustPercent / 100.f);
                                    return FMath::Max(0.0001f, Ratio);
                                }))
                                [
                                    SNew(SBorder)
                                    .BorderImage(White)
                                    .BorderBackgroundColor_Lambda([this]
                                    {
                                        return Snap.Prompt == EPromptType::SneezeSuppress
                                            ? FMath::Lerp(HudGold, HudRose, UrgencyPulse)
                                            : HudRose;
                                    })
                                ]
                                + SHorizontalBox::Slot()
                                .FillWidth(TAttribute<float>::CreateLambda([this]
                                {
                                    const float Ratio = Snap.Prompt == EPromptType::SneezeSuppress
                                        ? Snap.SneezeTimeRatio
                                        : (Snap.DustPercent / 100.f);
                                    return FMath::Max(0.0001f, 1.f - Ratio);
                                }))
                                [SNew(SSpacer)]
                            ]
                        ]
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SHouseControlsHudWidget::BuildDockZone()
{
    auto DockTile = [this](const TCHAR* KeyText, EHouseMouseButton MouseBtn, TAttribute<FText> ActionText,
        TAttribute<EHouseKeycapStyle> StyleAttr, TAttribute<bool> PressedAttr, TAttribute<bool> UnavailAttr,
        TAttribute<float> CdRatioAttr, TAttribute<float> CdSecAttr)
    {
        // A carried kid can only cry (LMB) or fart, so every other kid tile folds away; the cry tile exists only
        // while carried and vanishes the moment the kid is deposited, dropped or freed.
        const bool bFartTile = FCString::Strcmp(KeyText, TEXT("X")) == 0;
        const bool bCryTile = MouseBtn == EHouseMouseButton::Left;
        const bool bLegoTile = FCString::Strcmp(KeyText, TEXT("G")) == 0;
        return SNew(SHorizontalBox)
            .Visibility_Lambda([this, bFartTile, bCryTile, bLegoTile]
            {
                if (Snap.bMom)
                {
                    return EVisibility::Visible;
                }
                if (bCryTile)
                {
                    return Snap.bCarried ? EVisibility::Visible : EVisibility::Collapsed;
                }
                if (bLegoTile && !Snap.bHasLegos)
                {
                    return EVisibility::Collapsed;
                }
                return (Snap.bCarried && !bFartTile) ? EVisibility::Collapsed : EVisibility::Visible;
            })
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
            [
                SNew(SKeycapBadge)
                .KeyLabel(FText::FromString(KeyText))
                .MouseButton(MouseBtn)
                .Style(MoveTemp(StyleAttr))
                .bPressed(MoveTemp(PressedAttr))
                .bUnavailable(UnavailAttr)
                .CooldownRatio(MoveTemp(CdRatioAttr))
                .CooldownSeconds(MoveTemp(CdSecAttr))
                .Compact(true)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
            [
                SNew(STextBlock)
                .Text(MoveTemp(ActionText))
                .Font(SKeycapBadge::UiFont(11, true, 45))
                .ColorAndOpacity_Lambda([UnavailAttr]
                {
                    return UnavailAttr.Get(false) ? HudMuted.CopyWithNewOpacity(0.45f) : HudCream;
                })
            ];
    };

    const TAttribute<float> ZeroFloat = 0.f;
    const TAttribute<bool> AlwaysAvail = false;

    return SNew(SBox)
        .Visibility_Lambda([this] { return Snap.bHasDock ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        [
            SNew(SBorder)
            .BorderImage(&DockBrush)
            .BorderBackgroundColor(HudGlassBorder)
            .Padding(FMargin(1.f))
            [
                SNew(SBorder)
                .BorderImage(&DockBrush)
                .BorderBackgroundColor(HudGlassInk)
                .Padding(FMargin(14.f, 6.f, 4.f, 6.f))
                [
                    SNew(SOverlay)

                    + SOverlay::Slot()
                    [
                        SNew(SHorizontalBox)
                        .Visibility_Lambda([this] { return !Snap.bMom ? EVisibility::Visible : EVisibility::Collapsed; })
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("LMB"), EHouseMouseButton::Left,
                                FText::FromString(TEXT("CRY!")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.CryCooldownRemaining > 0.f ? EHouseKeycapStyle::Muted : EHouseKeycapStyle::Highlight;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bMouseLeftDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bCanCry; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.CryCooldownRatio; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.CryCooldownRemaining; }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("SPACE"), EHouseMouseButton::None,
                                TAttribute<FText>::CreateLambda([this]
                                {
                                    return FText::FromString(Snap.bCanMantle ? TEXT("MANTLE") : TEXT("JUMP"));
                                }),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bCanMantle ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeySpaceDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bCanJump && !Snap.bCanMantle; }),
                                ZeroFloat, ZeroFloat)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("CTRL"), EHouseMouseButton::None,
                                FText::FromString(TEXT("CROUCH")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bIsCrouched ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyCtrlDown; }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bIsHiding; }),
                                ZeroFloat, ZeroFloat)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("C"), EHouseMouseButton::None,
                                FText::FromString(TEXT("ROLL")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return (Snap.bIsHiding || Snap.RollCooldownRemaining > 0.f) ? EHouseKeycapStyle::Muted : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyCDown; }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bIsHiding || Snap.RollCooldownRemaining > 0.f; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.RollCooldownRatio; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.RollCooldownRemaining; }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("R"), EHouseMouseButton::None,
                                FText::FromString(TEXT("FAINT")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    if (Snap.bIsHiding) { return EHouseKeycapStyle::Muted; }
                                    return Snap.bIsRagdoll ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyRDown; }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bIsHiding || Snap.RagdollCooldownRemaining > 0.f; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.RagdollCooldownRatio; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.RagdollCooldownRemaining; }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("Q"), EHouseMouseButton::None,
                                FText::FromString(TEXT("YEET")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bCanYeetNow ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyQDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bYeetAvailablePhase; }),
                                ZeroFloat, ZeroFloat)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("G"), EHouseMouseButton::None,
                                FText::FromString(TEXT("SPILL LEGO")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bCanDropLegos ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Muted;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyGDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bCanDropLegos; }),
                                ZeroFloat, ZeroFloat)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("X"), EHouseMouseButton::None,
                                FText::FromString(TEXT("FART")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    if (Snap.FartCooldownRemaining > 0.f) { return EHouseKeycapStyle::Muted; }
                                    return Snap.bCarried ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Mint;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyXDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bCanFart; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.FartCooldownRatio; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.FartCooldownRemaining; }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("V"), EHouseMouseButton::None,
                                FText::FromString(TEXT("VOICE")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bKeyVDown ? EHouseKeycapStyle::Mint : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyVDown; }),
                                AlwaysAvail, ZeroFloat, ZeroFloat)
                        ]
                    ]

                    + SOverlay::Slot()
                    [
                        SNew(SHorizontalBox)
                        .Visibility_Lambda([this] { return Snap.bMom ? EVisibility::Visible : EVisibility::Collapsed; })
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("LMB"), EHouseMouseButton::Left,
                                TAttribute<FText>::CreateLambda([this]
                                {
                                    if (Snap.bMomSlipperInFlight)
                                    {
                                        return FText::FromString(TEXT("ORBITING"));
                                    }
                                    if (Snap.bMomCharging)
                                    {
                                        return FText::FromString(TEXT("CHARGED"));
                                    }
                                    if (Snap.MomSlipperCooldownRemaining > 0.f)
                                    {
                                        return FText::FromString(TEXT("COOLING"));
                                    }
                                    return FText::FromString(TEXT("SLIPPER"));
                                }),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return (Snap.bMomSlipperReady || Snap.bMomCharging) ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Muted;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bMouseLeftDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bMomSlipperReady; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.MomSlipperCooldownRatio; }),
                                TAttribute<float>::CreateLambda([this] { return Snap.MomSlipperCooldownRemaining; }))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("E"), EHouseMouseButton::None,
                                TAttribute<FText>::CreateLambda([this]
                                {
                                    if (Snap.bMomCarrying)
                                    {
                                        return FText::FromString(TEXT("DEPOSIT"));
                                    }
                                    if (Snap.Prompt == EPromptType::TurnOff)
                                    {
                                        return FText::FromString(TEXT("TURN OFF"));
                                    }
                                    if (Snap.Prompt == EPromptType::AnswerPhone)
                                    {
                                        return FText::FromString(TEXT("ANSWER"));
                                    }
                                    return FText::FromString(Snap.bMomCanCheckSpot ? TEXT("CHECK") : TEXT("CARRY"));
                                }),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bMomCanInteract ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Muted;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyEDown; }),
                                TAttribute<bool>::CreateLambda([this] { return !Snap.bMomCanInteract; }),
                                ZeroFloat, ZeroFloat)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("SPACE"), EHouseMouseButton::None,
                                FText::FromString(TEXT("JUMP")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return (Snap.bMomStunned || Snap.bMomCheckingSpot) ? EHouseKeycapStyle::Muted : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeySpaceDown; }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bMomStunned || Snap.bMomCheckingSpot; }),
                                ZeroFloat, ZeroFloat)
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            DockTile(TEXT("V"), EHouseMouseButton::None,
                                FText::FromString(TEXT("VOICE")),
                                TAttribute<EHouseKeycapStyle>::CreateLambda([this]
                                {
                                    return Snap.bKeyVDown ? EHouseKeycapStyle::Mint : EHouseKeycapStyle::Neutral;
                                }),
                                TAttribute<bool>::CreateLambda([this] { return Snap.bKeyVDown; }),
                                AlwaysAvail, ZeroFloat, ZeroFloat)
                        ]
                    ]
                ]
            ]
        ];
}

void SHouseControlsHudWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Snap = FHudSnapshot();

    AHouseHUD* HUD = OwnerHUD.Get();
    const APlayerController* PC = HUD ? HUD->GetOwningPlayerController() : nullptr;
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const AHouseGameState* GameState = World ? World->GetGameState<AHouseGameState>() : nullptr;
    if (!PC || !World || !GameState)
    {
        PromptAlpha = 0.f;
        return;
    }

    const EHousePhase Phase = GameState->Round.Phase;
    if (Phase != EHousePhase::Chaos && Phase != EHousePhase::Hunt)
    {
        NearbyActionsPawn.Reset();
        PromptAlpha = 0.f;
        return;
    }

    APawn* Pawn = PC->GetPawn();
    if (!IsValid(Pawn))
    {
        NearbyActionsPawn.Reset();
        PromptAlpha = 0.f;
        return;
    }

    const bool bRefreshNearby = NearbyActionsPawn.Get() != Pawn || NearbyActionsPhase != Phase ||
        InCurrentTime >= NextNearbyActionUpdate;
    if (bRefreshNearby)
    {
        NearbyActionsPawn = Pawn;
        NearbyActionsPhase = Phase;
        NextNearbyActionUpdate = InCurrentTime + .08;
        NearbyProp.Reset();
        NearbySpot.Reset();
        NearbyMomSpot.Reset();
        NearbyMischief.Reset();
        NearbyNoise.Reset();
        NearbyPhone.Reset();
        bNearbyMantle = false;
        bNearbyPlaypen = false;
        bNearbyDownedKid = false;
    }

    Snap.Phase = Phase;
    Snap.bKeySpaceDown = PC->IsInputKeyDown(EKeys::SpaceBar);
    Snap.bKeyCtrlDown = PC->IsInputKeyDown(EKeys::LeftControl);
    Snap.bKeyCDown = PC->IsInputKeyDown(EKeys::C);
    Snap.bKeyRDown = PC->IsInputKeyDown(EKeys::R);
    Snap.bKeyQDown = PC->IsInputKeyDown(EKeys::Q);
    Snap.bKeyEDown = PC->IsInputKeyDown(EKeys::E);
    Snap.bKeyVDown = PC->IsInputKeyDown(EKeys::V);
    Snap.bKeyFDown = PC->IsInputKeyDown(EKeys::F);
    Snap.bKeyGDown = PC->IsInputKeyDown(EKeys::G);
    Snap.bKeyHDown = PC->IsInputKeyDown(EKeys::H);
    Snap.bKeyXDown = PC->IsInputKeyDown(EKeys::X);
    Snap.bMouseLeftDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);

    const float LocalNow = World->GetTimeSeconds();
    UrgencyPulse = 0.5f + 0.5f * FMath::Sin(LocalNow * 12.f);

    if (AHouseHider* Hider = Cast<AHouseHider>(Pawn))
    {
        Snap.bVisible = true;
        Snap.bMom = false;
        Snap.bCarried = Hider->Detention == EHouseDetention::Carried;
        Snap.FartCooldownRemaining = Hider->GetFartCooldownRemaining();
        Snap.FartCooldownRatio = FMath::Clamp(Snap.FartCooldownRemaining / HouseFartTuning::CooldownSeconds, 0.f, 1.f);
        Snap.bCanFart = Hider->CanFartNow();
        Snap.bCanCry = Hider->CanCryNow();
        Snap.CryCooldownRemaining = Snap.bCarried ? Hider->GetCryCooldownRemaining() : 0.f;
        Snap.CryCooldownRatio = FMath::Clamp(Snap.CryCooldownRemaining / HouseCryTuning::BurstCooldownSeconds, 0.f, 1.f);
        if (Hider->Detention != EHouseDetention::Free)
        {
            // Mom is carrying the kid: keep only the cry and fart tiles.
            Snap.bHasDock = Snap.bCarried;
            Snap.Prompt = EPromptType::None;
            PromptAlpha = FMath::FInterpTo(PromptAlpha, 0.f, InDeltaTime, 14.f);
            return;
        }

        Snap.bHasDock = true;
        Snap.bIsHiding = (Hider->HideSpot != nullptr);
        Snap.bCanJump = !Snap.bIsHiding && Hider->CanJump();
        Snap.bIsCrouched = Hider->bIsCrouched;
        Snap.bIsRagdoll = Hider->bRagdoll;
        Snap.bHasLegos = Hider->bHasLegos;
        Snap.bCanDropLegos = Hider->CanDropLegos();
        Snap.RollCooldownRemaining = Hider->GetDodgeRollCooldownRemaining();
        Snap.RollCooldownRatio = FMath::Clamp(Snap.RollCooldownRemaining / HouseMovementTuning::DodgeRollCooldown, 0.f, 1.f);
        Snap.RagdollCooldownRemaining = Hider->GetRagdollCooldownRemaining();
        Snap.RagdollCooldownRatio = FMath::Clamp(Snap.RagdollCooldownRemaining / 0.45f, 0.f, 1.f);

        const bool bCanProbe = !Hider->bRagdoll && !Hider->HideSpot;
        Snap.bYeetAvailablePhase = Phase == EHousePhase::Chaos && !Hider->bUsedSabotage && !Snap.bIsHiding;
        if (bRefreshNearby && bCanProbe)
        {
            bNearbyMantle = Hider->CanMantleNow();
            NearbySpot = Hider->FindNearbySpot();
            NearbyMischief = Hider->FindNearbyMischief();
            if (Snap.bYeetAvailablePhase)
            {
                NearbyProp = Hider->FindNearbyProp();
            }
        }
        const AHouseProp* Prop = bCanProbe && Snap.bYeetAvailablePhase ? NearbyProp.Get() : nullptr;
        Snap.bCanMantle = bCanProbe && !Snap.bIsCrouched && bNearbyMantle;
        Snap.bCanYeetNow = (Prop != nullptr);

        const AHouseHUD::FPlaypenPrompt& Playpen = HUD->GetPlaypenPrompt(*Hider);
        const bool bLockOverlayActive = Playpen.Cage.IsValid() && (Playpen.bSolving || Playpen.PrisonerCount > 0);

        if (bLockOverlayActive)
        {
            Snap.Prompt = EPromptType::None;
        }
        else if (Hider->HideSpot)
        {
            Snap.SpotName = Hider->HideSpot->SpotName;
            Snap.bDustySpot = Hider->HideSpot->bDusty;
            Snap.DustPercent = Hider->DustPercent;
            Snap.SneezeKey = Hider->SneezeKey;
            const double ServerNow = GameState->GetServerWorldTimeSeconds();
            Snap.SneezeTimeRatio = Snap.SneezeKey != 0
                ? FMath::Clamp(static_cast<float>((Hider->SneezeDeadline - ServerNow) / 1.8), 0.f, 1.f)
                : 0.f;
            Snap.Prompt = (Hider->HideSpot->bDusty && Hider->SneezeKey != 0)
                ? EPromptType::SneezeSuppress : EPromptType::ExitSpot;
        }
        else if (Hider->bRagdoll)
        {
            Snap.Prompt = EPromptType::GetUp;
        }
        else
        {
            const AHouseSpot* Spot = NearbySpot.Get();
            if (const AActor* Mischief = NearbyMischief.Get())
            {
                // Already the closest thing E can reach.
                const AHouseAppliance* Appliance = Cast<AHouseAppliance>(Mischief);
                const AHouseEventPickup* Pickup = Cast<AHouseEventPickup>(Mischief);
                Snap.ApplianceName = Appliance ? Appliance->ApplianceName : Pickup ? FString(Pickup->GetKidPrompt()) : FString();
                Snap.Prompt = Appliance ? EPromptType::TurnOn : Pickup ? EPromptType::UsePickup : EPromptType::TakeLegos;
            }
            else if (Hider->CanPlaceDecoy())
            {
                Snap.ApplianceName = Spot ? TEXT("PLACE DECOY  •  ") + Spot->SpotName.ToUpper() : FString(TEXT("PLACE DECOY"));
                Snap.Prompt = EPromptType::UsePickup;
            }
            else if (Spot && Prop)
            {
                Snap.SpotName = Spot->SpotName;
                Snap.PropName = Prop->PropName;
                Snap.Prompt = EPromptType::HideOrYeet;
            }
            else if (Spot)
            {
                Snap.SpotName = Spot->SpotName;
                Snap.Prompt = EPromptType::HideSpot;
            }
            else if (Prop)
            {
                Snap.PropName = Prop->PropName;
                Snap.Prompt = EPromptType::YeetProp;
            }
        }
        PromptAlpha = FMath::FInterpTo(PromptAlpha, Snap.Prompt != EPromptType::None ? 1.f : 0.f, InDeltaTime, 14.f);
        return;
    }

    if (const AHouseSeeker* Seeker = Cast<AHouseSeeker>(Pawn))
    {
        if (Phase != EHousePhase::Hunt)
        {
            return;
        }
        const double ServerNow = GameState->GetServerWorldTimeSeconds();
        Snap.bVisible = true;
        Snap.bMom = true;
        Snap.bHasDock = true;
        Snap.bMomStunned = (Seeker->StunnedUntil > ServerNow);
        Snap.bMomCheckingSpot = (Seeker->CheckBusyUntil > ServerNow);
        Snap.bMomSlipperInFlight = (Seeker->Slipper && Seeker->Slipper->bInFlight);
        Snap.bMomCarrying = (Seeker->CarriedKid != nullptr);
        Snap.bMomCharging = Seeker->GetChargeAlpha() > 0.02f;
        Snap.MomSlipperCooldownRemaining = Seeker->GetSlipperCooldownRemaining(ServerNow);
        Snap.MomSlipperCooldownRatio = Seeker->GetSlipperCooldownRatio(ServerNow);
        Snap.bMomSlipperReady = Seeker->IsSlipperReady(ServerNow);

        if (bRefreshNearby || Snap.bMomCarrying != bWasCarrying)
        {
            bNearbyPlaypen = Snap.bMomCarrying && AHouseCage::FindReachable(*Seeker);
            bNearbyDownedKid = !Snap.bMomCarrying && !Snap.bMomStunned && !Snap.bMomCheckingSpot && Seeker->FindDownedKid();
            NearbyMomSpot = (!Snap.bMomCarrying && !Snap.bMomStunned && !Snap.bMomCheckingSpot && !bNearbyDownedKid)
                ? Seeker->FindNearbySpot() : nullptr;
            NearbyNoise = (!Snap.bMomCarrying && !Snap.bMomStunned && !Snap.bMomCheckingSpot && !bNearbyDownedKid)
                ? Seeker->FindNoisyAppliance() : nullptr;
            NearbyPhone = (!Snap.bMomCarrying && !Snap.bMomStunned && !Snap.bMomCheckingSpot && !bNearbyDownedKid)
                ? Seeker->FindRingingPhone() : nullptr;
            bWasCarrying = Snap.bMomCarrying;
        }
        if (Seeker->CarriedKid)
        {
            Snap.bMomCanInteract = bNearbyPlaypen && !Snap.bMomStunned && !Snap.bMomCheckingSpot;
            Snap.CarrySecondsLeft = FMath::Max(0, FMath::CeilToInt(Seeker->CarriedKid->KnockdownEndsAt - ServerNow));
            Snap.Prompt = bNearbyPlaypen ? EPromptType::DepositBaby : EPromptType::MoveToPlaypen;
        }
        else if (!Snap.bMomStunned && !Snap.bMomCheckingSpot && bNearbyDownedKid)
        {
            Snap.bMomCanInteract = true;
            Snap.Prompt = EPromptType::CarryBaby;
        }
        else if (const AHouseEventPhone* Phone = NearbyPhone.Get(); !Snap.bMomStunned && !Snap.bMomCheckingSpot && Phone && Phone->IsAvailable())
        {
            Snap.bMomCanInteract = true;
            Snap.Prompt = EPromptType::AnswerPhone;
        }
        else if (const AHouseAppliance* Noise = NearbyNoise.Get(); !Snap.bMomStunned && !Snap.bMomCheckingSpot && Noise && Noise->IsRunning())
        {
            Snap.bMomCanInteract = true;
            Snap.ApplianceName = Noise->ApplianceName;
            Snap.Prompt = EPromptType::TurnOff;
        }
        else if (const AHouseSpot* Spot = NearbyMomSpot.Get(); !Snap.bMomStunned && !Snap.bMomCheckingSpot && Spot)
        {
            Snap.bMomCanInteract = true;
            Snap.bMomCanCheckSpot = true;
            Snap.SpotName = Spot->SpotName;
            Snap.Prompt = EPromptType::CheckSpot;
        }
        PromptAlpha = FMath::FInterpTo(PromptAlpha, Snap.Prompt != EPromptType::None ? 1.f : 0.f, InDeltaTime, 14.f);
    }
}
