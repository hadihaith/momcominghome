#include "HouseKeysPage.h"
#include "Framework/Application/SlateApplication.h"
#include "HouseControlSettings.h"
#include "HouseInputDevice.h"
#include "HouseKeycapWidget.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr float RowHeight = 34.f;
    constexpr float SlotWidth = 96.f;

    TSharedRef<SWidget> Header(const TCHAR* Title, const FLinearColor& Color)
    {
        return HouseMenu::Label(HouseMenu::Text(Title), FHouseUIStyle::SmallestText, Color, true);
    }

    /** Everybody's actions, then each role's, then the ones that never change. */
    TSharedRef<SWidget> Groups(const TFunctionRef<TSharedRef<SWidget>(EHouseAction)> BuildRow, const TArray<TSharedRef<SWidget>>& Fixed)
    {
        const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
        const auto Add = [&BuildRow, &List](const TCHAR* Title, const FLinearColor& Color, const EHouseActionGroup Group)
        {
            List->AddSlot().AutoHeight().Padding(0, List->NumSlots() ? 14 : 0, 0, 4)[Header(Title, Color)];
            for (int32 Index = 0; Index < FHouseBindings::RemappableCount; ++Index)
            {
                const EHouseAction Action = static_cast<EHouseAction>(Index);
                if (FHouseBindings::GetInfo(Action).Group == Group) { List->AddSlot().AutoHeight()[BuildRow(Action)]; }
            }
        };
        Add(TEXT("EVERYBODY"), HouseMenu::Cream, EHouseActionGroup::Shared);
        Add(TEXT("KID"), HouseMenu::Mint, EHouseActionGroup::Kid);
        Add(TEXT("MOM"), HouseMenu::Gold, EHouseActionGroup::Mom);
        Add(TEXT("PLAYPEN"), HouseMenu::Mint, EHouseActionGroup::Playpen);
        List->AddSlot().AutoHeight().Padding(0, 14, 0, 4)[Header(TEXT("FIXED"), HouseMenu::Muted)];
        for (const TSharedRef<SWidget>& Line : Fixed) { List->AddSlot().AutoHeight()[Line]; }
        return List;
    }

    TSharedRef<SWidget> Name(const TCHAR* Title) { return HouseMenu::Label(HouseMenu::Text(Title)); }

    /** Actions the player cannot change, with their keys or their buttons. */
    TSharedRef<SWidget> CueLine(const TCHAR* Title, const std::initializer_list<EHouseAction> Actions, const bool bPad)
    {
        const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(4, 0, 8, 0)[Name(Title)];
        for (const EHouseAction Action : Actions)
        {
            Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
            [SNew(SKeycapBadge).Compact(true).Key_Lambda([Action, bPad] { return bPad ? FHouseBindings::GetInfo(Action).Pad : FHouseBindings::Get().GetKey(Action); })];
        }
        return SNew(SBox).HeightOverride(RowHeight)[Line];
    }
}

void SHouseKeysPage::Construct(const FArguments& Args)
{
    Kit = Args._Kit;
    const HouseMenu::FStyles& Styles = HouseMenu::FStyles::Get();
    const auto Side = [this, &Styles](const TCHAR* Caption, const bool bPad)
    {
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [Kit.Button(HouseMenu::Text(Caption), [this, bPad] { ShowController(bPad); }, true, true, &Styles.TabInactiveButtonStyle)]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBox).HeightOverride(2)
                [SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .ColorAndOpacity_Lambda([this, bPad] { return bController == bPad ? HouseMenu::Mint : HouseMenu::Line; })]
            ];
    };
    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 11)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)[Side(TEXT("Keyboard & mouse"), false)]
            + SHorizontalBox::Slot().FillWidth(1.f)[Side(TEXT("Controller"), true)]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(Pages, SWidgetSwitcher)
            + SWidgetSwitcher::Slot()[BuildKeys()]
            + SWidgetSwitcher::Slot()[BuildController()]
        ]
    ];
}

TSharedRef<SWidget> SHouseKeysPage::BuildSlot(const EHouseAction Action, const int32 Slot)
{
    const TSharedRef<SButton> Button = Kit.Button(FText::GetEmpty(), [this, Action, Slot] { Capture(Action, Slot); }, true, true,
        &HouseMenu::FStyles::Get().KeyStyle);
    Button->SetContent(SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
    [
        SNew(SKeycapBadge).Compact(true)
        .Key_Lambda([Action, Slot] { return FHouseBindings::Get().GetKey(Action, Slot); })
        .Style_Lambda([this, Action, Slot]
        {
            return Flash[static_cast<int32>(Action)] > 0.f ? EHouseKeycapStyle::Highlight
                : FHouseBindings::Get().GetKey(Action, Slot).IsValid() ? EHouseKeycapStyle::Neutral : EHouseKeycapStyle::Muted;
        })
    ]);
    Button->SetContentPadding(FMargin(0.f));
    Button->SetToolTipText(HouseMenu::Text(Slot == 0 ? TEXT("Change this key") : TEXT("A second key for the same thing")));
    return SNew(SBox).WidthOverride(SlotWidth).HeightOverride(RowHeight)[Button];
}

TSharedRef<SWidget> SHouseKeysPage::BuildRow(const EHouseAction Action)
{
    const int32 Index = static_cast<int32>(Action);
    return SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .ColorAndOpacity_Lambda([this, Index] { return HouseMenu::Gold.CopyWithNewOpacity(.34f * FMath::Clamp(Flash[Index] / FlashSeconds, 0.f, 1.f)); })
        ]
        + SOverlay::Slot()
        [
            // Only see-through while it waits, so the focus stays where it is.
            SNew(SBorder).BorderImage(FStyleDefaults::GetNoBrush()).Padding(0)
            .ColorAndOpacity_Lambda([this, Action] { return FLinearColor(1.f, 1.f, 1.f, Capturing == Action ? 0.f : 1.f); })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(4, 0, 4, 0)[Name(FHouseBindings::GetInfo(Action).Title)]
                + SHorizontalBox::Slot().AutoWidth()[BuildSlot(Action, 0)]
                + SHorizontalBox::Slot().AutoWidth()[BuildSlot(Action, 1)]
            ]
        ]
        + SOverlay::Slot()
        [
            SNew(SBorder).BorderImage(&HouseMenu::FStyles::Get().NudgeBrush).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(4, 0))
            .Visibility_Lambda([this, Action] { return Capturing == Action ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
                [
                    SNew(STextBlock).Text(HouseMenu::Text(TEXT("PRESS ANY KEY..."))).Font(FHouseUIStyle::Action(FHouseUIStyle::SmallestText))
                    .ColorAndOpacity_Lambda([this] { return FSlateColor(HouseMenu::Gold.CopyWithNewOpacity(.78f + .22f * FMath::Cos(CaptureAge * 7.f))); })
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [SKeycapBadge::MakeHint({EHouseAction::Back}, HouseMenu::Text(TEXT("Cancel")), FHouseUIStyle::Meta(), HouseMenu::Cream, 5.f)]
            ]
        ];
}

TSharedRef<SWidget> SHouseKeysPage::BuildKeys()
{
    return Groups([this](const EHouseAction Action) { return BuildRow(Action); }, {
        CueLine(TEXT("Hold a sneeze"), {EHouseAction::Sneeze1, EHouseAction::Sneeze2, EHouseAction::Sneeze3}, false),
        CueLine(TEXT("Lullaby Lock"), {EHouseAction::Note1, EHouseAction::Note2, EHouseAction::Note3}, false)});
}

TSharedRef<SWidget> SHouseKeysPage::BuildFooter()
{
    const auto Shown = [this](const bool bAsking)
    {
        return TAttribute<EVisibility>::CreateLambda([this, bAsking] { return bAskReset == bAsking ? EVisibility::Visible : EVisibility::Collapsed; });
    };
    const auto Ask = [this](const bool bAsk)
    {
        bAskReset = bAsk;
        Notice = FText::GetEmpty();
        if (const TSharedPtr<SWidget>& Next = bAsk ? KeepButton : ResetButton; Next && FSlateApplication::IsInitialized())
        {
            FSlateApplication::Get().SetKeyboardFocus(Next, EFocusCause::SetDirectly);
        }
    };
    const TSharedRef<SButton> Reset = Kit.Button(HouseMenu::Text(TEXT("Reset to defaults")), [Ask] { Ask(true); },
        TAttribute<bool>::CreateLambda([] { return !FHouseBindings::Get().IsDefault(); }), true);
    const TSharedRef<SButton> Keep = Kit.Button(HouseMenu::Text(TEXT("Keep mine")), [Ask] { Ask(false); }, true, true);
    ResetButton = Reset;
    KeepButton = Keep;
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(4, 0, 10, 0)
        [
            SNew(STextBlock).Font(FHouseUIStyle::Meta()).AutoWrapText(true)
            .Text_Lambda([this]
            {
                return bAskReset ? HouseMenu::Text(TEXT("Reset every key?")) : !Notice.IsEmpty() ? Notice
                    : HouseMenu::Text(IsCapturing() ? TEXT("Backspace clears it.") : TEXT("Pick a key."));
            })
            .ColorAndOpacity_Lambda([this] { return FSlateColor(bAskReset || (bNoticeWarns && !Notice.IsEmpty()) ? HouseMenu::Gold : HouseMenu::Muted); })
        ]
        + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).Visibility(Shown(false))[Reset]]
        + SHorizontalBox::Slot().AutoWidth()
        [
            SNew(SHorizontalBox).Visibility(Shown(true))
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Keep]
            + SHorizontalBox::Slot().AutoWidth()
            [
                Kit.Button(HouseMenu::Text(TEXT("Reset")), [this, Ask]
                {
                    FHouseBindings::Get().ResetToDefaults();
                    Ask(false);
                    Say(TEXT("Defaults restored."), false);
                })
            ]
        ];
}

TSharedRef<SWidget> SHouseKeysPage::BuildController()
{
    const auto Slider = [this](const TCHAR* Title, float FHouseControlSettings::*Value, const float Min, const float Max, const float Step, const TCHAR* Unit)
    {
        return Kit.Slider(Title, TAttribute<FText>::CreateLambda([Value, Unit] { return FText::FromString(FString::Printf(TEXT("%.2f%s"), FHouseControlSettings::Get().*Value, Unit)); }),
            TAttribute<float>::CreateLambda([Value] { return FHouseControlSettings::Get().*Value; }),
            [Value](const float Next) { FHouseControlSettings::Get().*Value = Next; }, [] { FHouseControlSettings::Get().Save(); }, Min, Max, Step);
    };
    const auto Row = [](const EHouseAction Action) -> TSharedRef<SWidget>
    {
        const bool bWalk = Action <= EHouseAction::MoveRight;
        if (bWalk && Action != EHouseAction::MoveForward) { return SNew(SBox); }
        return SNew(SBox).HeightOverride(RowHeight)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(4, 0, 8, 0)
            [
                Name(bWalk ? TEXT("Move") : Action == EHouseAction::Roll ? TEXT("Roll / hold to crouch") : FHouseBindings::GetInfo(Action).Title)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SKeycapBadge).Compact(true).Key(FHouseBindings::GetInfo(Action).Pad)]
        ];
    };
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 11)
        [Slider(TEXT("Look speed, sideways"), &FHouseControlSettings::StickSensitivityX, FHouseControlSettings::MinSensitivity, FHouseControlSettings::MaxSensitivity, .05f, TEXT("x"))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 11)
        [Slider(TEXT("Look speed, up and down"), &FHouseControlSettings::StickSensitivityY, FHouseControlSettings::MinSensitivity, FHouseControlSettings::MaxSensitivity, .05f, TEXT("x"))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 11)
        [Slider(TEXT("Stick deadzone"), &FHouseControlSettings::StickDeadzone, FHouseControlSettings::MinDeadzone, FHouseControlSettings::MaxDeadzone, .01f, TEXT(""))]
        + SVerticalBox::Slot().AutoHeight()
        [
            Groups(Row, {
                CueLine(TEXT("Look"), {EHouseAction::Look}, true),
                CueLine(TEXT("Pause menu"), {EHouseAction::Menu}, true),
                CueLine(TEXT("Hold a sneeze"), {EHouseAction::Sneeze1, EHouseAction::Sneeze2, EHouseAction::Sneeze3}, true),
                CueLine(TEXT("Lullaby Lock"), {EHouseAction::Note1, EHouseAction::Note2, EHouseAction::Note3}, true)})
        ];
}

void SHouseKeysPage::Tick(const FGeometry& Geometry, const double Time, const float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    CaptureAge += Delta;
    for (float& Each : Flash) { Each = FMath::Max(0.f, Each - Delta); }
}

void SHouseKeysPage::Open()
{
    Close();
    ShowController(FHouseInputDevice::Get().IsGamepad());
}

void SHouseKeysPage::Close()
{
    Capturing = EHouseAction::None;
    bAskReset = false;
    Notice = FText::GetEmpty();
    for (float& Each : Flash) { Each = 0.f; }
}

void SHouseKeysPage::ShowController(const bool bShow)
{
    Close();
    bController = bShow;
    Pages->SetActiveWidgetIndex(bController ? 1 : 0);
}

void SHouseKeysPage::Capture(const EHouseAction Action, const int32 Slot)
{
    Capturing = Action;
    CapturingSlot = Slot;
    CaptureAge = 0.f;
    bAskReset = false;
    Notice = FText::GetEmpty();
}

bool SHouseKeysPage::TakeKey(const FKey& Key, const bool bRepeat)
{
    const bool bCancel = Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right;
    if (!IsCapturing())
    {
        if (!bAskReset || !bCancel)
        {
            return false;
        }
        Kit.Click(true);
        bAskReset = false;
        FSlateApplication::Get().SetKeyboardFocus(ResetButton, EFocusCause::SetDirectly);
        return true;
    }
    if (bRepeat)
    {
        return true;
    }
    if (bCancel)
    {
        Kit.Click(true);
        Capturing = EHouseAction::None;
    }
    else if (Key == EKeys::BackSpace)
    {
        Kit.Click(true);
        FHouseBindings::Get().ClearSecondary(Capturing);
        Capturing = EHouseAction::None;
    }
    else if (!FHouseBindings::CanBind(Key))
    {
        Say(Key.IsGamepadKey() ? TEXT("Controller buttons are fixed.") : TEXT("Menus need that key."), true);
    }
    else
    {
        const EHouseAction Action = Capturing;
        Capturing = EHouseAction::None;
        Kit.Click(false);
        TArray<EHouseAction> Touched;
        const EHouseRebind Result = FHouseBindings::Get().Rebind(Action, CapturingSlot, Key, &Touched);
        Report(Result, Action, Key, Touched);
    }
    return true;
}

void SHouseKeysPage::Report(const EHouseRebind Result, const EHouseAction Action, const FKey& Key, const TArray<EHouseAction>& Touched)
{
    const FString Label = HouseKeys::Label(Key).ToString();
    const FHouseBindings& Bindings = FHouseBindings::Get();
    if (Result != EHouseRebind::Done)
    {
        for (const EHouseAction Each : Touched) { Flash[static_cast<int32>(Each)] = FlashSeconds; }
    }
    const EHouseAction* Other = Touched.FindByPredicate([Action](const EHouseAction Each) { return Each != Action; });
    const FString OtherTitle = FHouseBindings::GetInfo(Other ? *Other : Action).Title;
    if (Result == EHouseRebind::Refused)
    {
        Say(FString::Printf(TEXT("%s is the only key for %s."), *Label, *OtherTitle), true);
    }
    else if (Result == EHouseRebind::Swapped && Other)
    {
        Say(FString::Printf(TEXT("%s was taken. %s is on %s now."), *Label, *OtherTitle, *HouseKeys::Label(Bindings.GetKey(*Other)).ToString()), true);
    }
    else
    {
        Notice = FText::GetEmpty();
    }
}

void SHouseKeysPage::Say(const FString& Words, const bool bWarning)
{
    Notice = FText::FromString(Words);
    bNoticeWarns = bWarning;
}
