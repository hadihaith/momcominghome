#include "HouseGuideWidget.h"
#include "HouseHUD.h"
#include "HouseMenuKit.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "HouseHudPaint.h"
#include "HouseBindings.h"
#include "HouseKeycapWidget.h"
#include "HouseMatchRules.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace HouseGuide
{
    using namespace HouseHud;

    const FLinearColor GuideViolet(0.55f, 0.48f, 1.f);
    const FLinearColor GuideRow(0.16f, 0.085f, 0.21f, 0.72f);

    TSharedRef<SWidget> Glyph(const EHouseIcon Icon, const FLinearColor& Color, const float Size)
    {
        return SNew(SImage).Image(GetIcon(Icon)).DesiredSizeOverride(FVector2D(Size, Size)).ColorAndOpacity(Color);
    }

    /** An icon in a tinted disc. */
    TSharedRef<SWidget> Badge(const EHouseIcon Icon, const FLinearColor& Color, const float Size)
    {
        return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
            [
                SNew(SBorder).BorderImage(GetRoundBrush(12)).BorderBackgroundColor(Color.CopyWithNewOpacity(0.20f)).Padding(0.2f * Size)
                [Glyph(Icon, Color, 0.6f * Size)]
            ];
    }

    TSharedRef<SWidget> Words(const FString& Text, const int32 Size)
    {
        return SNew(STextBlock).Text(FText::FromString(Text)).Font(BodyFont(Size, false)).ColorAndOpacity(Cream).AutoWrapText(true);
    }

    TSharedRef<SWidget> Title(const FString& Text, const int32 Size, const FLinearColor& Color)
    {
        return SNew(STextBlock).Text(FText::FromString(Text)).Font(TitleFont(Size)).ColorAndOpacity(Color);
    }

    TSharedRef<SWidget> Plate(const TSharedRef<SWidget>& Content, const FMargin& Padding = FMargin(13.f, 10.f))
    {
        return SNew(SBorder).BorderImage(GetRoundBrush(12)).BorderBackgroundColor(GuideRow).Padding(Padding).VAlign(VAlign_Center)[Content];
    }

    /** Icon, then a headline with its keys, then a handful of words. */
    TSharedRef<SWidget> Point(const EHouseIcon Icon, const FLinearColor& Color, const TConstArrayView<EHouseAction> Keys, const FString& Headline, const FString& Text)
    {
        const TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox);
        if (!Keys.IsEmpty())
        {
            Head->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[SKeycapBadge::MakeRow(Keys, true)];
        }
        Head->AddSlot().AutoWidth().VAlign(VAlign_Center)[Title(Headline, 18, Color)];
        return Plate(SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 13, 0)[Badge(Icon, Color, 44.f)]
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)[Head]
                + SVerticalBox::Slot().AutoHeight()[Words(Text, 16)]
            ]);
    }

    TSharedRef<SWidget> Card(const int32 Index, const TCHAR* Name, const TSharedRef<SWidget>& Content)
    {
        const FLinearColor& Color = SHouseGuideCards::GetColor(Index);
        return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 13, 0)[Badge(SHouseGuideCards::GetIcon(Index), Color, 52.f)]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Title(Name, 29, Color)]
            ]
            + SVerticalBox::Slot().AutoHeight()[Content];
    }

    TSharedRef<SWidget> Stack(const TArray<TSharedRef<SWidget>>& Rows)
    {
        const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
        for (const TSharedRef<SWidget>& Row : Rows) { Box->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Row]; }
        return Box;
    }

    TSharedRef<SWidget> BuildKidKeys()
    {
        struct FMove
        {
            TArray<EHouseAction> Keys;
            const TCHAR* Name;
        };
        const FMove Moves[] = {{{EHouseAction::Jump}, TEXT("Mantle")}, {{EHouseAction::Crouch}, TEXT("Sneak")}, {{EHouseAction::Roll}, TEXT("Dodge roll")},
            {{EHouseAction::Interact}, TEXT("Hide / rescue")},
            {{EHouseAction::Sneeze1, EHouseAction::Sneeze2, EHouseAction::Sneeze3}, TEXT("Hold sneeze")},
            {{EHouseAction::Fart}, TEXT("Stink fart")}, {{EHouseAction::Yeet}, TEXT("Yeet")}, {{EHouseAction::Cry}, TEXT("Cry if carried")}};
        const TSharedRef<SVerticalBox> Columns[] = {SNew(SVerticalBox), SNew(SVerticalBox)};
        const auto Add = [&Columns](const int32 Index, const TSharedRef<SWidget>& Mark, const TCHAR* Name)
        {
            Columns[Index % 2]->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
            [
                SNew(SBox).MinDesiredHeight(50.f)
                [
                    Plate(SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[Mark]
                        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Name, 16)], FMargin(12.f, 4.f))
                ]
            ];
        };
        int32 Index = 0;
        for (const FMove& Move : Moves) { Add(Index++, SKeycapBadge::MakeRow(Move.Keys, false, EHouseKeycapStyle::Mint), Move.Name); }
        Add(Index++, Glyph(EHouseIcon::Brick, Coral, 26.f), TEXT("Legos trip Mom"));
        Add(Index++, Glyph(EHouseIcon::Candy, Gold, 26.f), TEXT("Candy = speed"));
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 8, 0)[Columns[0]]
            + SHorizontalBox::Slot().FillWidth(1.f)[Columns[1]];
    }

    TSharedRef<SWidget> BuildModes()
    {
        constexpr EHouseIcon Icons[] = {EHouseIcon::House, EHouseIcon::Cookie, EHouseIcon::Megaphone, EHouseIcon::Mask, EHouseIcon::Moon};
        const FLinearColor Colors[] = {Gold, Amber, Coral, Mint, FLinearColor(0.62f, 0.70f, 1.f)};
        static_assert(UE_ARRAY_COUNT(Icons) == HouseMatch::ModeCount);
        TArray<TSharedRef<SWidget>> Rows;
        for (int32 Index = 0; Index < HouseMatch::ModeCount; ++Index)
        {
            const FHouseModeInfo& Info = HouseMatch::GetInfo(static_cast<EHouseMatchMode>(Index));
            Rows.Add(Plate(SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)[Badge(Icons[Index], Colors[Index], 44.f)]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Title(Info.Title, 18, Colors[Index])]
                    + SVerticalBox::Slot().AutoHeight()[Words(Info.Objective, 16)]
                ]));
        }
        return Stack(Rows);
    }
}

EHouseIcon SHouseGuideCards::GetIcon(const int32 Card)
{
    constexpr EHouseIcon Icons[CardCount] = {EHouseIcon::Star, EHouseIcon::Kid, EHouseIcon::Slipper, EHouseIcon::Mask};
    return Icons[FMath::Clamp(Card, 0, CardCount - 1)];
}

const FLinearColor& SHouseGuideCards::GetColor(const int32 Card)
{
    static const FLinearColor Colors[CardCount] = {HouseHud::Gold, HouseHud::Mint, HouseHud::Coral, HouseGuide::GuideViolet};
    return Colors[FMath::Clamp(Card, 0, CardCount - 1)];
}

void SHouseGuideCards::Construct(const FArguments&)
{
    using namespace HouseGuide;
    SetVisibility(EVisibility::HitTestInvisible);
    ChildSlot
    [
        SAssignNew(Cards, SWidgetSwitcher)
        + SWidgetSwitcher::Slot()
        [Card(0, TEXT("THE GOLDEN RULE"), Stack({
            Point(EHouseIcon::Moon, HouseHud::Gold, {}, TEXT("3 MINUTES"), TEXT("Then bedtime. Kids win.")),
            Point(EHouseIcon::Slipper, HouseHud::Coral, {}, TEXT("MOM"), TEXT("Bonk, carry, lock up.")),
            Point(EHouseIcon::Kid, HouseHud::Mint, {}, TEXT("KIDS"), TEXT("Hide, survive, prank Mom.")),
            Point(EHouseIcon::Lock, GuideViolet, {EHouseAction::Note1, EHouseAction::Note2, EHouseAction::Note3}, TEXT("JAILBREAK"), TEXT("Repeat the tune, free friends."))}))]
        + SWidgetSwitcher::Slot()[Card(1, TEXT("KID SURVIVAL KIT"), BuildKidKeys())]
        + SWidgetSwitcher::Slot()
        [Card(2, TEXT("MOM'S ARSENAL"), Stack({
            Point(EHouseIcon::Slipper, HouseHud::Coral, {EHouseAction::Throw}, TEXT("SLIPPER"), TEXT("Spins. Bounces off walls.")),
            Point(EHouseIcon::Door, HouseHud::Gold, {EHouseAction::Interact}, TEXT("CHECK"), TEXT("Yank hiding spots open.")),
            Point(EHouseIcon::Bars, HouseHud::Mint, {EHouseAction::Interact}, TEXT("CARRY"), TEXT("Kids recover in 20 seconds.")),
            Point(EHouseIcon::Moon, HouseHud::Cream, {EHouseAction::Crouch}, TEXT("CREEP"), TEXT("Crouch, and they barely hear you.")),
            Point(EHouseIcon::Wave, GuideViolet, {}, TEXT("LISTEN"), TEXT("Footsteps, sneezes, decoy appliances."))}))]
        + SWidgetSwitcher::Slot()[Card(3, TEXT("PARTY MODES"), BuildModes())]
    ];
}

void SHouseGuideCards::Show(const int32 Card)
{
    Shown = (Card + CardCount) % CardCount;
    Cards->SetActiveWidgetIndex(Shown);
}

void SHouseGuideDrawer::Construct(const FArguments& Args)
{
    OwnerHUD = Args._OwnerHUD;
    HouseMenu::FKit Kit;
    Kit.HUD = OwnerHUD;
    const HouseMenu::FStyles& Styles = HouseMenu::FStyles::Get();
    SAssignNew(Cards, SHouseGuideCards);
    const TSharedRef<SHorizontalBox> Picks = SNew(SHorizontalBox);
    for (int32 Page = 0; Page < SHouseGuideCards::CardCount; ++Page)
    {
        const TSharedRef<SButton> Pick = Kit.Button(FText::GetEmpty(), [this, Page] { Show(Page); }, true, true, &Styles.TabInactiveButtonStyle);
        Pick->SetContent(SNew(SImage).Image(HouseHud::GetIcon(SHouseGuideCards::GetIcon(Page))).DesiredSizeOverride(FVector2D(26, 26))
            .ColorAndOpacity_Lambda([this, Page] { return GetShown() == Page ? SHouseGuideCards::GetColor(Page) : HouseMenu::Muted.CopyWithNewOpacity(.55f); }));
        Picks->AddSlot().FillWidth(1.f).Padding(3, 0)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Pick]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBox).HeightOverride(3)
                [SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .ColorAndOpacity_Lambda([this, Page] { return GetShown() == Page ? SHouseGuideCards::GetColor(Page) : HouseMenu::Line; })]
            ]
        ];
    }
    const auto Arrow = [this, &Kit](const TCHAR* Shape, const TCHAR* Tip, const int32 Step)
    {
        const TSharedRef<SButton> Result = Kit.Button(HouseMenu::Text(Shape), [this, Step] { Show(GetShown() + Step); }, true, true);
        Result->SetToolTipText(HouseMenu::Text(Tip));
        return Result;
    };
    ChildSlot
    [
        Kit.Page(SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Kit.Heading(HouseMenu::Text(TEXT("HOW TO PLAY")))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("‹"), TEXT("Previous card"), -1)]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(8, 0)[Picks]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("›"), TEXT("Next card"), 1)]
            ],
            Cards.ToSharedRef(),
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)
            [Kit.Button(HouseMenu::Text(TEXT("Back")), [OnBack = Args._OnBack] { OnBack.ExecuteIfBound(); }, true, true)]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SBox).Visibility_Lambda([Can = Args._CanStartTutorial] { return Can.Get(false) ? EVisibility::Visible : EVisibility::Collapsed; })
                [Kit.Button(HouseMenu::Text(TEXT("Play tutorial")), [OnTutorial = Args._OnTutorial] { OnTutorial.ExecuteIfBound(); }, true, false, &Styles.StartStyle)]
            ])
    ];
}

void SHouseGuideDrawer::Show(const int32 Card)
{
    Cards->Show(Card);
}

int32 SHouseGuideDrawer::GetShown() const
{
    return Cards->GetShown();
}

FReply SHouseGuideDrawer::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    const int32 Turn = Key == EKeys::Gamepad_RightShoulder ? 1 : Key == EKeys::Gamepad_LeftShoulder ? -1 : HouseMenu::ReadDirection(Key).X;
    if (Turn)
    {
        if (OwnerHUD.IsValid()) { OwnerHUD->PlayUiTab(); }
        Show(GetShown() + Turn);
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
}
