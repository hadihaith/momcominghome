#include "HouseMenuKit.h"
#include "Brushes/SlateColorBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "HouseHUD.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FName StepperTag(TEXT("HouseStepper"));
}

FText HouseMenu::Text(const TCHAR* Value)
{
    return FText::FromString(Value);
}

TSharedRef<STextBlock> HouseMenu::Label(TAttribute<FText> Value, const int32 Size, const FLinearColor Color, const bool bStrong)
{
    return SNew(STextBlock).Text(MoveTemp(Value)).Font(Font(Size, bStrong)).ColorAndOpacity(Color)
        .OverflowPolicy(ETextOverflowPolicy::Ellipsis).Clipping(EWidgetClipping::ClipToBounds);
}

FSlateRoundedBoxBrush HouseMenu::Box(const FLinearColor Fill, const FLinearColor Outline)
{
    return FSlateRoundedBoxBrush(Fill, FHouseUIStyle::ButtonRadius, Outline, 1.f);
}

int32 HouseMenu::WrapIndex(const int32 Index, const int32 Delta, const int32 Count)
{
    return (FMath::Max(0, Index) + Delta + Count) % Count;
}

const HouseMenu::FStyles& HouseMenu::FStyles::Get()
{
    static const FStyles Styles;
    return Styles;
}

HouseMenu::FStyles::FStyles()
{
    RowBrush = FSlateRoundedBoxBrush(FLinearColor(.15f, .065f, .17f, .55f), FHouseUIStyle::ButtonRadius);
    RuleBrush = FSlateColorBrush(Line);
    ActionStyle = FButtonStyle()
        .SetNormal(Box(FLinearColor(.15f, .065f, .17f, .80f), Line))
        .SetHovered(Box(Coral.CopyWithNewOpacity(.42f), Gold))
        .SetPressed(Box(Gold.CopyWithNewOpacity(.50f), Gold))
        .SetDisabled(Box(Ink.CopyWithNewOpacity(.64f)))
        .SetNormalPadding(FMargin(13, 8)).SetPressedPadding(FMargin(13, 8));
    RailStyle = FButtonStyle()
        .SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
        .SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(16, 9)).SetPressedPadding(FMargin(16, 9));
    TabInactiveButtonStyle = RailStyle;
    TabInactiveButtonStyle.SetNormalPadding(FMargin(3, 8)).SetPressedPadding(FMargin(3, 8));
    TabActiveButtonStyle = TabInactiveButtonStyle;
    TabActiveButtonStyle.SetNormal(Box(Gold.CopyWithNewOpacity(.12f)));
    KeyStyle = RailStyle;
    KeyStyle.SetNormalPadding(FMargin(3, 2)).SetPressedPadding(FMargin(3, 2));
    // The one button everybody is waiting for.
    StartStyle = ActionStyle;
    StartStyle.SetNormal(Box(Coral.CopyWithNewOpacity(.80f), Gold)).SetHovered(Box(FLinearColor(1.f, .36f, .10f, .95f), Cream));
    SmallStyle = ActionStyle;
    SmallStyle.SetNormalPadding(FMargin(7, 5)).SetPressedPadding(FMargin(7, 5));
    RecordStyle = SmallStyle;
    RecordStyle.SetNormal(Box(Coral.CopyWithNewOpacity(.62f), Coral)).SetHovered(Box(FLinearColor(1.f, .36f, .10f, .95f), Cream));
    BadgeBrush = FSlateRoundedBoxBrush(FLinearColor::White, 5.f);
    TitleStyle = RailStyle;
    TitleStyle.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    TagBrush = FSlateRoundedBoxBrush(Coral, 6.f);
    NudgeBrush = FSlateRoundedBoxBrush(Gold.CopyWithNewOpacity(.16f), 9.f, Gold.CopyWithNewOpacity(.75f), 1.5f);
    DotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 7.f);
    RowSelectedStyle = ActionStyle;
    RowSelectedStyle.SetNormal(Box(Gold.CopyWithNewOpacity(.14f), Gold.CopyWithNewOpacity(.7f)));
    CodeStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
    CodeStyle.SetBackgroundImageNormal(Box(FLinearColor(.020f, .009f, .030f), Line))
        .SetBackgroundImageHovered(Box(Ink, Muted)).SetBackgroundImageFocused(Box(Ink, Gold))
        .SetBackgroundImageReadOnly(Box(Ink, Line)).SetForegroundColor(Cream).SetFocusedForegroundColor(Cream)
        .SetTextStyle(FTextBlockStyle().SetFont(Font(17, true)).SetColorAndOpacity(Cream))
        .SetPadding(FMargin(12, 9));
    VolumeStyle = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
    VolumeStyle.SetNormalBarImage(Box(Muted.CopyWithNewOpacity(.5f)))
        .SetHoveredBarImage(Box(Gold.CopyWithNewOpacity(.5f)))
        .SetNormalThumbImage(FSlateRoundedBoxBrush(Gold, 6.f, FVector2f(14.f, 18.f)))
        .SetHoveredThumbImage(FSlateRoundedBoxBrush(Cream, 6.f, FVector2f(14.f, 18.f)));
    ScrollStyle = FScrollBarStyle().SetVerticalBackgroundImage(FSlateNoResource()).SetHorizontalBackgroundImage(FSlateNoResource())
        .SetNormalThumbImage(FSlateRoundedBoxBrush(Gold.CopyWithNewOpacity(.45f), 2.f)).SetHoveredThumbImage(FSlateRoundedBoxBrush(Gold, 2.f))
        .SetDraggedThumbImage(FSlateRoundedBoxBrush(Cream, 2.f));
}

void HouseMenu::FHighlight::Update(const SButton& Button, const float Delta)
{
    const bool bOn = Button.IsEnabled();
    const float Speed = 1.f / FHouseUIStyle::HoverSeconds;
    Lit = FMath::FInterpConstantTo(Lit, bOn && (Button.IsHovered() || Button.HasAnyUserFocus().IsSet()) ? 1.f : 0.f, Delta, Speed);
    Pressed = FMath::FInterpConstantTo(Pressed, bOn && Button.IsPressed() ? 1.f : 0.f, Delta, Speed);
}

void HouseMenu::SToyButton::Tick(const FGeometry& Geometry, const double Time, const float Delta)
{
    SButton::Tick(Geometry, Time, Delta);
    Highlight.Update(*this, Delta);
    // A fixed few pixels, so wide buttons do not lurch.
    const FVector2f Size = Geometry.GetLocalSize();
    const float Grow = 3.f * Highlight.GetLit() - 6.f * Highlight.GetPressed();
    SetRenderTransformPivot(FVector2D(.5, .5));
    SetRenderTransform(FSlateRenderTransform(FScale2f(1.f + Grow / FMath::Max(60.f, Size.X), 1.f + .6f * Grow / FMath::Max(24.f, Size.Y))));
}

int32 HouseMenu::SRailHighlight::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, const int32 Layer, const FWidgetStyle&, bool) const
{
    if (Amount <= .001f)
    {
        return Layer;
    }
    const FVector2f Size = Geometry.GetLocalSize();
    TArray<FSlateGradientStop> Stops;
    const float Glow = FMath::Min(Amount, 1.f);
    Stops.Emplace(FVector2f(0, 0), Coral.CopyWithNewOpacity(.42f * Glow));
    Stops.Emplace(FVector2f(Size.X * (.34f + Amount * .30f), 0), Gold.CopyWithNewOpacity(.12f * Glow));
    Stops.Emplace(FVector2f(Size.X, 0), Gold.CopyWithNewOpacity(0.f));
    FSlateDrawElement::MakeGradient(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Stops), Orient_Vertical, ESlateDrawEffect::None, FVector4f(7.f, 7.f, 7.f, 7.f));
    const float Height = (Size.Y - 14.f) * Amount;
    static const FSlateRoundedBoxBrush Pill(FLinearColor::White, 2.5f);
    FSlateDrawElement::MakeBox(Elements, Layer + 1,
        Geometry.ToPaintGeometry(FVector2f(5.f, Height), FSlateLayoutTransform(FVector2f(0, (Size.Y - Height) * .5f))),
        &Pill, ESlateDrawEffect::None, Gold.CopyWithNewOpacity(Glow));
    return Layer + 1;
}

void HouseMenu::SMenuMotion::Construct(const FArguments& Args)
{
    Elapsed = Args._Elapsed;
    Delay = Args._Delay;
    Button = Args._Button;
    Highlight = Args._Highlight;
    SetRenderTransformPivot(FVector2D(0.0, .5));
    ChildSlot[Args._Content.Widget];
}

void HouseMenu::SMenuMotion::Tick(const FGeometry& Geometry, const double Time, const float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    const float Progress = FHouseUIStyle::EaseOut((Elapsed.Get(1.f) - Delay) / .16f);
    if (Button) { Motion.Update(*Button, Delta); }
    if (Highlight && Highlight->Amount != Motion.GetLit())
    {
        Highlight->Amount = Motion.GetLit();
        Highlight->Invalidate(EInvalidateWidgetReason::Paint);
    }
    SetRenderOpacity(Progress);
    SetRenderTransform(FSlateRenderTransform(FScale2f(1.f - .02f * Motion.GetPressed()), FVector2f(-18.f * (1.f - Progress) + 8.f * Motion.GetLit(), 0.f)));
}

int32 HouseMenu::SCinematicScrim::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, const int32 Layer, const FWidgetStyle&, bool) const
{
    const FVector2f Size = Geometry.GetLocalSize();
    const FSlateRect Rail = FHouseUiFrame::Fit(Size).Rail;
    TArray<FSlateGradientStop> Across;
    Across.Emplace(FVector2f(0, 0), Dusk.CopyWithNewOpacity(.94f));
    Across.Emplace(FVector2f(Rail.Left + .6f * (Rail.Right - Rail.Left), 0), Ink.CopyWithNewOpacity(.80f));
    Across.Emplace(FVector2f(Rail.Right, 0), Ink.CopyWithNewOpacity(.46f));
    Across.Emplace(FVector2f(FMath::Min(Size.X, Rail.Right + 380.f), 0), Ink.CopyWithNewOpacity(0.f));
    Across.Emplace(FVector2f(Size.X, 0), Ink.CopyWithNewOpacity(0.f));
    FSlateDrawElement::MakeGradient(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Across), Orient_Vertical);
    TArray<FSlateGradientStop> Edges;
    Edges.Emplace(FVector2f(0, 0), Dusk.CopyWithNewOpacity(.26f));
    Edges.Emplace(FVector2f(0, Size.Y * .1f), Dusk.CopyWithNewOpacity(0.f));
    Edges.Emplace(FVector2f(0, Size.Y * .88f), Ink.CopyWithNewOpacity(0.f));
    Edges.Emplace(FVector2f(0, Size.Y), Ink.CopyWithNewOpacity(.82f));
    FSlateDrawElement::MakeGradient(Elements, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Edges), Orient_Horizontal);
    return Layer + 1;
}

void HouseMenu::SClipMuteIcon::Construct(const FArguments& Args)
{
    Muted = Args._Muted;
    HasClips = Args._HasClips;
}

int32 HouseMenu::SClipMuteIcon::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, const int32 Layer, const FWidgetStyle&, bool) const
{
    const bool bMuted = Muted.Get();
    const FLinearColor Color = bMuted ? Coral : HasClips.Get() ? Gold : HouseMenu::Muted;
    const FVector2f Middle = Geometry.GetLocalSize() * .5f;
    const FPaintGeometry Paint = Geometry.ToPaintGeometry();
    auto Stroke = [&](TArray<FVector2f> Points, const float Thickness)
    {
        for (FVector2f& Point : Points) { Point += Middle; }
        FSlateDrawElement::MakeLines(Elements, Layer, Paint, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
    };
    Stroke({{-9.f, -2.5f}, {-6.f, -2.5f}, {-1.5f, -6.5f}, {-1.5f, 6.5f}, {-6.f, 2.5f}, {-9.f, 2.5f}, {-9.f, -2.5f}}, 1.8f);
    if (bMuted)
    {
        Stroke({{3.f, -4.f}, {10.f, 4.f}}, 2.f);
        Stroke({{10.f, -4.f}, {3.f, 4.f}}, 2.f);
        return Layer;
    }
    for (const float Radius : {4.5f, 8.5f})
    {
        TArray<FVector2f> Wave;
        for (int32 Index = -4; Index <= 4; ++Index)
        {
            const float Angle = .85f * Index / 4.f;
            Wave.Emplace(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius);
        }
        Stroke(MoveTemp(Wave), 1.8f);
    }
    return Layer;
}

void HouseMenu::CollectFocusable(const TSharedPtr<SWidget>& Root, TArray<TSharedPtr<SWidget>>& Out, const TSharedPtr<SWidget>& Skip)
{
    if (!Root || Root == Skip || !Root->GetVisibility().IsVisible() || !Root->IsEnabled())
    {
        return;
    }
    if (Root->SupportsKeyboardFocus())
    {
        Out.Add(Root);
        return;
    }
    // A switcher still owns its hidden pages.
    if (Root->GetType() == TEXT("SWidgetSwitcher"))
    {
        CollectFocusable(StaticCastSharedPtr<SWidgetSwitcher>(Root)->GetActiveWidget(), Out, Skip);
        return;
    }
    FChildren* Children = Root->GetChildren();
    for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
    {
        CollectFocusable(Children->GetChildAt(Index), Out, Skip);
    }
}

FIntPoint HouseMenu::ReadDirection(const FKey& Key)
{
    if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up) { return FIntPoint(0, -1); }
    if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down) { return FIntPoint(0, 1); }
    if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left) { return FIntPoint(-1, 0); }
    if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right) { return FIntPoint(1, 0); }
    return FIntPoint::ZeroValue;
}

bool HouseMenu::NavigateFocus(const TSharedPtr<SWidget>& Root, const FIntPoint& Direction, const uint32 UserIndex)
{
    TArray<TSharedPtr<SWidget>> Items;
    CollectFocusable(Root, Items);
    if (Items.IsEmpty())
    {
        return false;
    }
    FSlateApplication& Slate = FSlateApplication::Get();
    const auto Focus = [&Slate, UserIndex](const TSharedPtr<SWidget>& Item) { return Slate.SetUserFocus(UserIndex, Item, EFocusCause::Navigation); };
    const int32 Current = Items.IndexOfByKey(Slate.GetUserFocusedWidget(UserIndex));
    if (Current == INDEX_NONE)
    {
        return Focus(Items[0]);
    }
    // Laid out afresh: rows scrolled out of sight were never painted, and only those that were know where they are.
    const auto Measure = [&Slate](const TSharedPtr<SWidget>& Item)
    {
        FWidgetPath Path;
        return Slate.GeneratePathToWidgetUnchecked(Item.ToSharedRef(), Path) && Path.IsValid() ? Path.Widgets.Last().Geometry.GetLayoutBoundingRect()
            : Item->GetCachedGeometry().GetLayoutBoundingRect();
    };
    const FSlateRect From = Measure(Items[Current]);
    const bool bAcross = Direction.X != 0;
    if (From.GetSize().IsNearlyZero())
    {
        // Nothing has been laid out yet, so go by the order they come in.
        return Focus(Items[WrapIndex(Current, Direction.X + Direction.Y, Items.Num())]);
    }
    // Ahead along the way we go, then as little to the side as possible.
    int32 Best = INDEX_NONE, Farthest = INDEX_NONE;
    float BestCost = TNumericLimits<float>::Max(), FarthestCost = TNumericLimits<float>::Max();
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        const FSlateRect To = Measure(Items[Index]);
        if (Index == Current || To.GetSize().IsNearlyZero())
        {
            continue;
        }
        const float Ahead = bAcross ? (Direction.X > 0 ? To.Left - From.Right : From.Left - To.Right) : (Direction.Y > 0 ? To.Top - From.Bottom : From.Top - To.Bottom);
        const float Behind = bAcross ? (Direction.X > 0 ? From.Left - To.Right : To.Left - From.Right) : (Direction.Y > 0 ? From.Top - To.Bottom : To.Top - From.Bottom);
        const float Gap = bAcross ? FMath::Max3(0.f, To.Top - From.Bottom, From.Top - To.Bottom) : FMath::Max3(0.f, To.Left - From.Right, From.Left - To.Right);
        const float Offset = FMath::Abs(bAcross ? To.Top - From.Top : To.Left - From.Left);
        constexpr float Slack = 3.f;
        if (Ahead > -Slack && (!bAcross || Gap <= 0.f))
        {
            if (const float Cost = Ahead + 2.f * Gap + 0.05f * Offset; Cost < BestCost)
            {
                BestCost = Cost;
                Best = Index;
            }
        }
        else if (!bAcross && Behind > -Slack)
        {
            if (const float Cost = -Behind + 0.05f * Offset; Cost < FarthestCost)
            {
                FarthestCost = Cost;
                Farthest = Index;
            }
        }
    }
    const int32 Next = Best != INDEX_NONE ? Best : Farthest;
    return Next != INDEX_NONE && Focus(Items[Next]);
}

bool HouseMenu::NavigateColumns(const TSharedPtr<SWidget>& Rail, const TSharedPtr<SWidget>& Pane, const TSharedPtr<SWidget>& RailEntry,
    const FIntPoint& Direction, const uint32 UserIndex)
{
    const bool bInPane = Pane && !Rail->HasUserFocusedDescendants(UserIndex);
    if (NavigateFocus(bInPane ? Pane : Rail, Direction, UserIndex))
    {
        return true;
    }
    if (!Pane || Direction.X != (bInPane ? -1 : 1))
    {
        return false;
    }
    TArray<TSharedPtr<SWidget>> Items;
    if (bInPane && RailEntry && RailEntry->IsEnabled()) { Items.Add(RailEntry); }
    else { CollectFocusable(bInPane ? Rail : Pane, Items); }
    return !Items.IsEmpty() && FSlateApplication::Get().SetUserFocus(UserIndex, Items[0], EFocusCause::Navigation);
}

bool HouseMenu::IsOnStepper(const uint32 UserIndex)
{
    const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(UserIndex);
    return Focused && Focused->GetTag() == StepperTag;
}

void HouseMenu::SStepSlider::Construct(const FArguments& Args)
{
    SSlider::Construct(Args);
    SetTag(StepperTag);
}

FReply HouseMenu::SStepSlider::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const int32 Step = ReadDirection(Event.GetKey()).X;
    if (Step == 0)
    {
        return SSlider::OnKeyDown(Geometry, Event);
    }
    const float Size = GetStepSize();
    // Onto the next whole step, wherever a mouse left the handle.
    const float Steps = (GetValue() - GetMinValue()) / Size;
    const float Next = Step > 0 ? FMath::FloorToFloat(Steps + 0.01f) + 1.f : FMath::CeilToFloat(Steps - 0.01f) - 1.f;
    CommitValue(FMath::Clamp(GetMinValue() + Next * Size, GetMinValue(), GetMaxValue()));
    if (OnStepped) { OnStepped(); }
    return FReply::Handled();
}

void HouseMenu::SStepRow::Construct(const FArguments& Args)
{
    OnStep = Args._OnStep;
    OnFocused = Args._OnFocused;
    SetTag(StepperTag);
    ChildSlot
    [
        SNew(SBorder).Padding(FMargin(8, 0, 0, 0))
        .BorderImage_Lambda([this] { return HasAnyUserFocus().IsSet() ? &FStyles::Get().NudgeBrush : FCoreStyle::Get().GetBrush("NoBorder"); })
        [Args._Content.Widget]
    ];
}

FReply HouseMenu::SStepRow::OnFocusReceived(const FGeometry&, const FFocusEvent&)
{
    OnFocused.ExecuteIfBound();
    return FReply::Handled();
}

FReply HouseMenu::SStepRow::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    int32 Step = ReadDirection(Event.GetKey()).X;
    if (Step == 0 && !Event.IsRepeat() && FSlateApplication::Get().GetNavigationActionFromKey(Event) == EUINavigationAction::Accept) { Step = 1; }
    if (Step == 0)
    {
        return SCompoundWidget::OnKeyDown(Geometry, Event);
    }
    OnStep(Step);
    return FReply::Handled();
}

void HouseMenu::FKit::Click(const bool bTabSound) const
{
    if (AHouseHUD* Owner = HUD.Get())
    {
        if (bTabSound) { Owner->PlayUiTab(); }
        else { Owner->PlayUiClick(); }
    }
}

void HouseMenu::FKit::Hover() const
{
    if (AHouseHUD* Owner = HUD.Get()) { Owner->PlayUiHover(); }
}

TSharedRef<SButton> HouseMenu::FKit::Button(TAttribute<FText> Caption, TFunction<void()> Action,
    TAttribute<bool> Enabled, const bool bTabSound, const FButtonStyle* Style) const
{
    TSharedRef<SButton> Result = SNew(SToyButton)
        .ButtonStyle(Style ? Style : &FStyles::Get().ActionStyle)
        .IsEnabled(MoveTemp(Enabled))
        .HAlign(HAlign_Center)
        .OnHovered_Lambda([Kit = *this] { Kit.Hover(); })
        .OnClicked_Lambda([Kit = *this, Action = MoveTemp(Action), bTabSound]
        {
            Kit.Click(bTabSound);
            Action();
            return FReply::Handled();
        })
        [Label(MoveTemp(Caption), FHouseUIStyle::ButtonSize, Cream, true)];
    Result->SetOnFocusReceived(FSimpleDelegate::CreateLambda([Kit = *this] { Kit.Hover(); }));
    return Result;
}

TSharedRef<SButton> HouseMenu::FKit::Toggle(const FString& Off, const FString& On, TFunction<bool()> IsOn, TFunction<void()> Action,
    TAttribute<bool> Enabled, const bool bTabSound, const FButtonStyle* Style) const
{
    const auto Face = [&IsOn](const FString& Caption, const bool bOn)
    {
        const TSharedRef<STextBlock> Words = Label(FText::FromString(Caption), FHouseUIStyle::ButtonSize, Cream, true);
        Words->SetVisibility(TAttribute<EVisibility>::CreateLambda([IsOn, bOn] { return IsOn() == bOn ? EVisibility::HitTestInvisible : EVisibility::Hidden; }));
        return Words;
    };
    const TSharedRef<SButton> Result = Button(FText::GetEmpty(), MoveTemp(Action), MoveTemp(Enabled), bTabSound, Style);
    Result->SetContent(SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Center)[Face(Off, false)]
        + SOverlay::Slot().HAlign(HAlign_Center)[Face(On, true)]);
    return Result;
}

TSharedRef<SWidget> HouseMenu::FKit::RailAction(TAttribute<FText> Caption, TFunction<void()> Action,
    const int32 Order, TAttribute<bool> Enabled) const
{
    TSharedRef<STextBlock> Title = SNew(STextBlock).Text(MoveTemp(Caption))
        .Font(FHouseUIStyle::Action(FHouseUIStyle::RailSize)).ShadowOffset(FVector2D(0, 2)).ShadowColorAndOpacity(Ink);
    TSharedRef<SButton> Link = SNew(SRailButton)
        .ButtonStyle(&FStyles::Get().RailStyle).HAlign(HAlign_Left).IsEnabled(MoveTemp(Enabled))
        .OnHovered_Lambda([Kit = *this] { Kit.Hover(); })
        .OnClicked_Lambda([Kit = *this, Action = MoveTemp(Action)]
        {
            Kit.Click(false);
            Action();
            return FReply::Handled();
        })
        [Title];
    Link->SetOnFocusReceived(FSimpleDelegate::CreateLambda([Kit = *this] { Kit.Hover(); }));
    Title->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([Weak = Link.ToWeakPtr(), Order]
    {
        if (const TSharedPtr<SButton> Entry = Weak.Pin())
        {
            if (Entry->IsHovered() || Entry->HasAnyUserFocus().IsSet()) { return FSlateColor(Gold); }
        }
        return FSlateColor(Order == 0 ? Cream : Cream.CopyWithNewOpacity(.85f));
    }));
    TSharedRef<SRailHighlight> Highlight = SNew(SRailHighlight).Visibility(EVisibility::HitTestInvisible);
    return SNew(SMenuMotion)
        .Elapsed(Elapsed)
        .Delay(.02f * Order).Button(Link).Highlight(Highlight)
        [
            SNew(SOverlay)
            + SOverlay::Slot()[Highlight]
            + SOverlay::Slot()[Link]
        ];
}

TSharedRef<SWidget> HouseMenu::FKit::Heading(TAttribute<FText> Caption) const
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Text(MoveTemp(Caption)).Font(FHouseUIStyle::Display()).ColorAndOpacity(Gold)
            .OverflowPolicy(ETextOverflowPolicy::Ellipsis).Clipping(EWidgetClipping::ClipToBounds)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 14)
        [SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(&FStyles::Get().RuleBrush)]];
}

TSharedRef<SWidget> HouseMenu::FKit::Glass(TSharedRef<SWidget> Content, const FMargin Padding) const
{
    return SNew(SBackgroundBlur).BlurStrength(FHouseUIStyle::BlurStrength).CornerRadius(FVector4(FHouseUIStyle::PanelRadius))
        [SNew(SBorder).BorderImage(FHouseUIStyle::GetGlass()).Padding(Padding)[Content]];
}

TSharedRef<SScrollBox> HouseMenu::FKit::Scroll(TSharedRef<SWidget> Content) const
{
    return SNew(SScrollBox).ScrollBarStyle(&FStyles::Get().ScrollStyle).ScrollBarThickness(FVector2D(4.0, 4.0)).ScrollBarPadding(FMargin(8, 0, 0, 0))
        .ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll).NavigationDestination(EDescendantScrollDestination::IntoView).NavigationScrollPadding(24.f)
        // Room for a highlighted button to swell in without losing its edge.
        + SScrollBox::Slot().Padding(FMargin(3, 3))[Content];
}

TSharedRef<SWidget> HouseMenu::FKit::Page(TSharedRef<SWidget> Header, TSharedRef<SWidget> Body, TSharedRef<SWidget> Footer, TSharedPtr<SScrollBox>* OutScroll) const
{
    const TSharedRef<SScrollBox> Scroller = Scroll(Body);
    if (OutScroll) { *OutScroll = Scroller; }
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().FillHeight(1.f).VAlign(VAlign_Top)
        [
            Glass(SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[Header]
                + SVerticalBox::Slot().FillHeight(1.f)[Scroller]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[Footer])
        ];
}

TSharedRef<SWidget> HouseMenu::FKit::Modal(TAttribute<FText> Question, TAttribute<FText> Confirm, TAttribute<bool> Shown,
    TFunction<void()> OnCancel, TFunction<void()> OnConfirm, TSharedPtr<SButton>& OutCancel) const
{
    OutCancel = Button(Text(TEXT("Cancel")), MoveTemp(OnCancel), true, true);
    return SNew(SBorder)
        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0, 0, 0, .55f)).Padding(0)
        .Visibility_Lambda([Shown = MoveTemp(Shown)] { return Shown.Get() ? EVisibility::Visible : EVisibility::Collapsed; })
        [
            SNew(SHouseSafeZoneContainer)
            [
                SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBox).WidthOverride(440.f)
                    [
                        Glass(SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()
                            [
                                SNew(STextBlock).Text(MoveTemp(Question)).Font(FHouseUIStyle::Action(22)).ColorAndOpacity(Cream)
                                .AutoWrapText(true).Justification(ETextJustify::Center)
                            ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0, 20, 0, 0)
                            [
                                SNew(SHorizontalBox)
                                + SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, FHouseUIStyle::Gap, 0)[OutCancel.ToSharedRef()]
                                + SHorizontalBox::Slot().FillWidth(1.f)[Button(MoveTemp(Confirm), MoveTemp(OnConfirm), true, false, &FStyles::Get().StartStyle)]
                            ])
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> HouseMenu::FKit::Setting(const TCHAR* Name, TAttribute<FText> Value, TFunction<void(int32)> Change, const TCHAR* Hint,
    TAttribute<bool> Enabled, TAttribute<FSlateColor> ValueColor) const
{
    // For the mouse only. The row itself is what the focus stops at.
    const auto Arrow = [this, &Change, Name](const TCHAR* Caption, const TCHAR* Tip, const int32 Step)
    {
        return SNew(SButton).ButtonStyle(&FStyles::Get().ActionStyle).HAlign(HAlign_Center).IsFocusable(false)
            .ToolTipText(FText::FromString(FString(Tip) + Name))
            .OnHovered_Lambda([Kit = *this] { Kit.Hover(); })
            .OnClicked_Lambda([Kit = *this, Change, Step] { Kit.Click(true); Change(Step); return FReply::Handled(); })
            [Label(Text(Caption), FHouseUIStyle::ButtonSize, Cream, true)];
    };
    const TSharedRef<SVerticalBox> Words = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Label(Text(Name))];
    if (Hint)
    {
        Words->AddSlot().AutoHeight()[Label(Text(Hint), FHouseUIStyle::SmallestText, Muted)];
    }
    const TSharedRef<STextBlock> Reading = Label(MoveTemp(Value), FHouseUIStyle::LabelSize, Gold, true);
    Reading->SetColorAndOpacity(MoveTemp(ValueColor));
    return SNew(SStepRow).IsEnabled(MoveTemp(Enabled))
        .OnStep([Kit = *this, Change](const int32 Step) { Kit.Click(true); Change(Step); })
        .OnFocused_Lambda([Kit = *this] { Kit.Hover(); })
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(.5f).VAlign(VAlign_Center)[Words]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("‹"), TEXT("Previous "), -1)]
            + SHorizontalBox::Slot().FillWidth(.5f).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [Reading]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("›"), TEXT("Next "), 1)]
        ];
}

TSharedRef<SWidget> HouseMenu::FKit::Slider(const TCHAR* Name, TAttribute<FText> Reading, TAttribute<float> Value, TFunction<void(float)> Change,
    TFunction<void()> Commit, const float Min, const float Max, const float Step) const
{
    const TSharedRef<SStepSlider> Bar = SNew(SStepSlider).Style(&FStyles::Get().VolumeStyle).MinValue(Min).MaxValue(Max).StepSize(Step)
        .RequiresControllerLock(false)
        .Value(MoveTemp(Value))
        .OnValueChanged_Lambda([Change = MoveTemp(Change)](const float Next) { Change(Next); })
        .OnMouseCaptureEnd_Lambda([Commit] { Commit(); });
    Bar->OnStepped = [Kit = *this, Commit] { Kit.Hover(); Commit(); };
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(Text(Name))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(MoveTemp(Reading), FHouseUIStyle::LabelSize, Gold, true)]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [Bar];
}
