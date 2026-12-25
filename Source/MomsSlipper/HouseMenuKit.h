#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "HouseUIStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AHouseHUD;
class SScrollBox;
class STextBlock;

/** What every menu is built from (home screen, lobby, pause menu, round end), in FHouseUIStyle's look. */
namespace HouseMenu
{
    inline constexpr FLinearColor Cream = FHouseUIStyle::Cream;
    inline constexpr FLinearColor Gold = FHouseUIStyle::Gold;
    inline constexpr FLinearColor Coral = FHouseUIStyle::Coral;
    inline constexpr FLinearColor Muted = FHouseUIStyle::Muted;
    inline constexpr FLinearColor Mint = FHouseUIStyle::Mint;
    inline constexpr FLinearColor Ink = FHouseUIStyle::Ink;
    inline constexpr FLinearColor Dusk = FHouseUIStyle::Dusk;
    inline constexpr FLinearColor Line = FHouseUIStyle::Line;

    FText Text(const TCHAR* Value);
    inline FSlateFontInfo Font(const int32 Size, const bool bStrong = false) { return bStrong ? FHouseUIStyle::Action(Size) : FHouseUIStyle::Meta(Size); }
    /** One line that ends in dots where its column does, however long the name in it. */
    TSharedRef<STextBlock> Label(TAttribute<FText> Value, int32 Size = FHouseUIStyle::LabelSize, FLinearColor Color = Cream, bool bStrong = false);
    FSlateRoundedBoxBrush Box(FLinearColor Fill, FLinearColor Outline = FLinearColor::Transparent);
    int32 WrapIndex(int32 Index, int32 Delta, int32 Count);

    /** Brushes and button styles, made once. */
    struct FStyles
    {
        static const FStyles& Get();

        FSlateBrush RowBrush;
        FSlateBrush RuleBrush;
        FSlateBrush TagBrush;
        FSlateBrush NudgeBrush;
        FSlateBrush DotBrush;
        FSlateBrush BadgeBrush;
        FButtonStyle ActionStyle;
        FButtonStyle RailStyle;
        FButtonStyle StartStyle;
        FButtonStyle SmallStyle;
        FButtonStyle RecordStyle;
        FButtonStyle TitleStyle;
        FButtonStyle TabInactiveButtonStyle;
        FButtonStyle TabActiveButtonStyle;
        /** Around a key on the Controls page. */
        FButtonStyle KeyStyle;
        FButtonStyle RowSelectedStyle;
        FEditableTextBoxStyle CodeStyle;
        FSliderStyle VolumeStyle;
        FScrollBarStyle ScrollStyle;

    private:
        FStyles();
    };

    /** How far a button's highlight has come in, and how far it is pushed in. */
    struct FHighlight
    {
        void Update(const SButton& Button, float Delta);
        float GetLit() const { return FHouseUIStyle::EaseOut(Lit); }
        float GetPressed() const { return FHouseUIStyle::EaseOut(Pressed); }

    private:
        float Lit = 0.f;
        float Pressed = 0.f;
    };

    /** A button that swells a little under the pointer and gives when pressed. Nothing around it moves. */
    class SToyButton : public SButton
    {
    public:
        virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;
        virtual const FSlateBrush* GetFocusBrush() const override { return FHouseUIStyle::GetFocusBrush(); }

    private:
        FHighlight Highlight;
    };

    class SRailButton : public SButton
    {
    public:
        virtual const FSlateBrush* GetFocusBrush() const override { return FHouseUIStyle::GetFocusBrush(); }
    };

    /** The glow and the gold marker behind a hovered or focused rail entry. */
    class SRailHighlight : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SRailHighlight) {} SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        float Amount = 0.f;
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
        virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    };

    /** Slides its content in, and lets a rail entry step forward while it is highlighted. */
    class SMenuMotion : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SMenuMotion) : _Delay(0.f) {}
            SLATE_ATTRIBUTE(float, Elapsed)
            SLATE_ARGUMENT(float, Delay)
            SLATE_ARGUMENT(TSharedPtr<SButton>, Button)
            SLATE_ARGUMENT(TSharedPtr<SRailHighlight>, Highlight)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args);
        virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;

    private:
        TAttribute<float> Elapsed;
        float Delay = 0.f;
        FHighlight Motion;
        TSharedPtr<SButton> Button;
        TSharedPtr<SRailHighlight> Highlight;
    };

    /** Darkens the screen behind the rail, wherever a wide screen puts it, and the top and bottom edges. */
    class SCinematicScrim : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SCinematicScrim) {} SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
        virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
    };

    /** A loudspeaker with its waves, or struck through: one player's custom clips. */
    class SClipMuteIcon : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SClipMuteIcon) {}
            SLATE_ATTRIBUTE(bool, Muted)
            SLATE_ATTRIBUTE(bool, HasClips)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args);
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(22.0, 18.0); }
        virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

    private:
        TAttribute<bool> Muted;
        TAttribute<bool> HasClips;
    };

    /** The widgets under Root that take keyboard focus, in order. A switcher only offers the page it shows. */
    void CollectFocusable(const TSharedPtr<SWidget>& Root, TArray<TSharedPtr<SWidget>>& Out, const TSharedPtr<SWidget>& Skip = nullptr);
    /** Which way an arrow key, the D-pad or the left stick points: right and down are positive. Zero for any other key. */
    FIntPoint ReadDirection(const FKey& Key);
    /** Moves the focus to the nearest widget under Root in that direction. Up and down go round and round. */
    bool NavigateFocus(const TSharedPtr<SWidget>& Root, const FIntPoint& Direction, uint32 UserIndex);
    /** The same for a rail with a pane beside it: up and down stay in the column that has the focus, left and right cross over. RailEntry is where to come back to. */
    bool NavigateColumns(const TSharedPtr<SWidget>& Rail, const TSharedPtr<SWidget>& Pane, const TSharedPtr<SWidget>& RailEntry, const FIntPoint& Direction, uint32 UserIndex);

    /** Whether left and right change the value of whatever has the focus, rather than moving on from it. */
    bool IsOnStepper(uint32 UserIndex);

    /** A slider that left and right step straight away, without a press to take hold of it first. */
    class SStepSlider : public SSlider
    {
    public:
        /** Runs after every step. */
        TFunction<void()> OnStepped;
        void Construct(const FArguments& Args);
        virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    };

    /** A named value that is one stop for the focus: left and right step it, and so does a press. */
    class SStepRow : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SStepRow) {}
            SLATE_ARGUMENT(TFunction<void(int32)>, OnStep)
            SLATE_EVENT(FSimpleDelegate, OnFocused)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args);
        virtual bool SupportsKeyboardFocus() const override { return true; }
        virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
        virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
        virtual const FSlateBrush* GetFocusBrush() const override { return nullptr; }

    private:
        TFunction<void(int32)> OnStep;
        FSimpleDelegate OnFocused;
    };

    /** Makes buttons, rows and drawers that click, hover and take focus with the menu sounds. */
    struct FKit
    {
        TWeakObjectPtr<AHouseHUD> HUD;
        /** Seconds since the menu came in, for the rail's entrance. */
        TAttribute<float> Elapsed;

        TSharedRef<SButton> Button(TAttribute<FText> Caption, TFunction<void()> Action,
            TAttribute<bool> Enabled = true, bool bTabSound = false, const FButtonStyle* Style = nullptr) const;
        /** A button with two captions. It is always wide enough for the longer one, so neither is cut and nothing moves. */
        TSharedRef<SButton> Toggle(const FString& Off, const FString& On, TFunction<bool()> IsOn, TFunction<void()> Action,
            TAttribute<bool> Enabled = true, bool bTabSound = false, const FButtonStyle* Style = nullptr) const;
        /** A big entry on the left rail. Order staggers the entrance. */
        TSharedRef<SWidget> RailAction(TAttribute<FText> Caption, TFunction<void()> Action, int32 Order,
            TAttribute<bool> Enabled = true) const;
        TSharedRef<SWidget> Heading(TAttribute<FText> Caption) const;
        /** Dark frosted glass. */
        TSharedRef<SWidget> Glass(TSharedRef<SWidget> Content, FMargin Padding = FMargin(FHouseUIStyle::PanelPadding)) const;
        /** As tall as its content, or as the room there is: then it scrolls, and follows the focus. */
        TSharedRef<SScrollBox> Scroll(TSharedRef<SWidget> Content) const;
        /** A sheet of glass whose header and footer stay put while the body between them scrolls. */
        TSharedRef<SWidget> Page(TSharedRef<SWidget> Header, TSharedRef<SWidget> Body, TSharedRef<SWidget> Footer, TSharedPtr<SScrollBox>* OutScroll = nullptr) const;
        /** A name with a few words under it, and a value stepped with arrows either side. */
        TSharedRef<SWidget> Setting(const TCHAR* Name, TAttribute<FText> Value, TFunction<void(int32)> Change, const TCHAR* Hint = nullptr,
            TAttribute<bool> Enabled = true, TAttribute<FSlateColor> ValueColor = FSlateColor(Gold)) const;
        /** A name and its reading over a slider. Commit runs once a drag ends. */
        TSharedRef<SWidget> Slider(const TCHAR* Name, TAttribute<FText> Reading, TAttribute<float> Value, TFunction<void(float)> Change,
            TFunction<void()> Commit, float Min, float Max, float Step) const;
        /**
         * A question over a dimmed menu, with Cancel and a button that answers yes. Collapsed unless Shown.
         * OutCancel gets the Cancel button, which should take the focus.
         */
        TSharedRef<SWidget> Modal(TAttribute<FText> Question, TAttribute<FText> Confirm, TAttribute<bool> Shown, TFunction<void()> OnCancel,
            TFunction<void()> OnConfirm, TSharedPtr<SButton>& OutCancel) const;
        void Click(bool bTabSound) const;
        void Hover() const;
    };
}
