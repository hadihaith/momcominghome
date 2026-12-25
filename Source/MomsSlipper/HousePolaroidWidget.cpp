#include "HousePolaroidWidget.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HouseHUD.h"
#include "HouseHighlightCapture.h"
#include "HouseInputDevice.h"
#include "HouseKeycapWidget.h"
#include "HouseTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace HousePolaroidLook
{
    constexpr FLinearColor Paper{.89f, .84f, .74f};
    constexpr FLinearColor Shade{.02f, .008f, .03f, .5f};
    constexpr FLinearColor FeltTip{.028f, .024f, .11f};
    constexpr FLinearColor NameInk{.17f, .11f, .13f};
    constexpr float Tilts[] = {-3.f, 1.5f, -2.f};
    /** In a file the photo has every one of its pixels. */
    constexpr float FileScale = HouseHighlightTuning::PhotoWidth / (SHousePolaroidPrint::Width - 2.f * SHousePolaroidPrint::Border);

    const FSlateBrush* GetPaper()
    {
        static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 3.f);
        return &Brush;
    }

    const FButtonStyle& GetCardStyle()
    {
        static const FButtonStyle Style = []
        {
            FButtonStyle Bare = HouseMenu::FStyles::Get().ActionStyle;
            const FSlateNoResource None;
            Bare.SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None).SetNormalPadding(FMargin()).SetPressedPadding(FMargin());
            return Bare;
        }();
        return Style;
    }

    UObject* GetPicture(const FHousePolaroid& Polaroid)
    {
        if (Polaroid.Print) { return Polaroid.Print.Get(); }
        return Polaroid.Photo.Get();
    }

    /** The button round one print. */
    class SCard final : public SButton
    {
    public:
        void Hang(const float InTilt, const FVector2D Pivot)
        {
            Tilt = InTilt;
            SetRenderTransformPivot(Pivot);
            Pose();
        }
        bool IsUp() const { return IsHovered() || HasAnyUserFocus().IsSet(); }
        float GetLift() const { return Lift; }
        virtual const FSlateBrush* GetFocusBrush() const override { return nullptr; }
        virtual void Tick(const FGeometry& Geometry, const double Time, const float Delta) override
        {
            SButton::Tick(Geometry, Time, Delta);
            const float Wanted = IsUp() ? 1.f : 0.f;
            if (Lift != Wanted)
            {
                Lift = FMath::FInterpConstantTo(Lift, Wanted, FMath::Min(Delta, .05f), 1.f / .16f);
                Pose();
            }
        }

    private:
        void Pose()
        {
            const float Up = FHouseUIStyle::EaseOut(Lift);
            SetRenderTransform(FSlateRenderTransform(Concatenate(FScale2f(FMath::Lerp(1.f, SHousePolaroidWall::Zoom, Up)), FQuat2D(FMath::DegreesToRadians(Tilt * (1.f - Up))))));
        }

        float Tilt = 0.f;
        float Lift = 0.f;
    };
}

void SHousePolaroidPrint::Construct(const FArguments& Args)
{
    using namespace HousePolaroidLook;
    constexpr float PhotoWidth = Width - 2.f * Border;
    constexpr float PhotoHeight = PhotoWidth * HouseHighlightTuning::PhotoHeight / HouseHighlightTuning::PhotoWidth;
    Photo.SetResourceObject(Args._Photo);
    Photo.ImageSize = FVector2f(PhotoWidth, PhotoHeight);
    if (!Args._Photo) { Photo.TintColor = FHouseUIStyle::Ink; }
    // A long name or caption gets smaller rather than cut off: there is nothing to scroll on paper.
    const auto Line = [](const FText& Words, const FSlateFontInfo& Font, const FLinearColor& Color) -> TSharedRef<SWidget>
    {
        return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(STextBlock).Text(Words).Font(Font).ColorAndOpacity(Color)];
    };
    ChildSlot
    [
        SNew(SBox).WidthOverride(Width).HeightOverride(Height)
        [
            SNew(SBorder).BorderImage(GetPaper()).BorderBackgroundColor(Paper).Padding(FMargin(Border, Border, Border, 7.f))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[SNew(SBox).WidthOverride(PhotoWidth).HeightOverride(PhotoHeight)[SNew(SImage).Image(&Photo)]]
                + SVerticalBox::Slot().FillHeight(1.6f).Padding(0, 6, 0, 0)[Line(Args._Caption, FHouseUIStyle::Marker(17), FeltTip)]
                + SVerticalBox::Slot().FillHeight(1.f)[Line(Args._Name, FHouseUIStyle::Action(14), NameInk)]
            ]
        ]
    ];
}

void SHousePolaroidWall::Construct(const FArguments& Args)
{
    OwnerHUD = Args._OwnerHUD;
    Kit.HUD = OwnerHUD;
    Elapsed = Args._Elapsed;
    NameOf = Args._NameOf;
    constexpr float Slots = HouseHighlightTuning::Slots;
    ChildSlot
    [
        // On a small or narrow screen all three get smaller together. It fills the wall to know how much room there is.
        SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Right).VAlign(VAlign_Bottom)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBox).WidthOverride(Slots * SHousePolaroidPrint::Width + (Slots - 1.f) * CardGap).HeightOverride(SHousePolaroidPrint::Height)
                [SAssignNew(Wall, SConstraintCanvas)]
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBox).HeightOverride(HintHeight).HAlign(HAlign_Left).VAlign(VAlign_Bottom)
                // Right under the photo it is about.
                .Padding_Lambda([this] { const FCard* Card = GetCurrent(); return FMargin(Card ? Card->Left : 0.f, 0.f, 0.f, 0.f); })
                [SNew(SBox).WidthOverride(SHousePolaroidPrint::Width).HAlign(HAlign_Center)[BuildHint()]]
            ]
        ]
    ];
}

UHouseHighlightCaptureSubsystem* SHousePolaroidWall::GetFridge() const
{
    return OwnerHUD.IsValid() ? UHouseHighlightCaptureSubsystem::Get(OwnerHUD->GetWorld()) : nullptr;
}

void SHousePolaroidWall::Refresh()
{
    using namespace HousePolaroidLook;
    const UHouseHighlightCaptureSubsystem* Fridge = GetFridge();
    const TArray<int32> Taken = Fridge ? Fridge->GetTaken() : TArray<int32>();
    FString Now;
    TArray<FString> Names;
    for (const int32 Slot : Taken)
    {
        const FHousePolaroid& Polaroid = Fridge->GetPolaroid(Slot);
        Names.Add(Polaroid.Star.PlayerName.IsEmpty() ? FString() : NameOf(Polaroid.Star));
        Now += FString::Printf(TEXT("|%d:%f:%s"), Slot, Polaroid.Moment.At, *Names.Last());
    }
    if (Now == Hung)
    {
        return;
    }
    Hung = MoveTemp(Now);
    Cards.Reset();
    Wall->ClearChildren();
    // Fewer than three hang on the right, away from the menu.
    const int32 First = HouseHighlightTuning::Slots - Taken.Num();
    for (int32 Index = 0; Index < Taken.Num(); ++Index)
    {
        const FHousePolaroid& Polaroid = Fridge->GetPolaroid(Taken[Index]);
        FCard& Card = Cards.AddDefaulted_GetRef();
        Card.Slot = Taken[Index];
        Card.Caption = FText::FromString(HouseHighlights::GetInfo(Polaroid.Moment.Kind).Caption);
        Card.Name = FText::FromString(Names[Index]);
        const TSharedRef<SCard> Button = SNew(SCard).ButtonStyle(&GetCardStyle()).ContentPadding(0.f)
            .OnHovered_Lambda([Kit = Kit] { Kit.Hover(); })
            .OnClicked_Lambda([this, Index] { Save(Cards[Index]); return FReply::Handled(); })
            [
                SNew(SOverlay)
                + SOverlay::Slot().Padding(FMargin(5.f, 7.f, -5.f, -7.f))[SNew(SImage).Image(GetPaper()).ColorAndOpacity(Shade)]
                + SOverlay::Slot()[SNew(SHousePolaroidPrint).Photo(GetPicture(Polaroid)).Caption(Card.Caption).Name(Card.Name)]
            ];
        // Closer means larger, upwards and away from the edge of the screen.
        const int32 Place = First + Index;
        Card.Left = Place * (SHousePolaroidPrint::Width + CardGap);
        Button->Hang(Tilts[Place], FVector2D(Place + 1 == HouseHighlightTuning::Slots ? 1.0 : .5, 1.0));
        Card.Button = Button;
        // With its size given, a card is right from the first frame on, before anything has measured it.
        Wall->AddSlot().Expose(Card.Hook).Anchors(FAnchors(0.f, 0.f)).Alignment(FVector2D::ZeroVector)
            .Offset(FMargin(Card.Left, 0.f, SHousePolaroidPrint::Width, SHousePolaroidPrint::Height))
            [SNew(HouseMenu::SMenuMotion).Elapsed(Elapsed).Delay(.5f + .16f * Index)[Button]];
    }
}

void SHousePolaroidWall::Tick(const FGeometry& Geometry, const double Time, const float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
    // Whatever comes closer comes in front.
    const FCard* Current = GetCurrent();
    for (const FCard& Card : Cards)
    {
        const float Order = &Card == Current ? 2.f : static_cast<const HousePolaroidLook::SCard&>(*Card.Button).GetLift();
        if (Card.Hook->GetZOrder() != Order) { Card.Hook->SetZOrder(Order); }
    }
}

const SHousePolaroidWall::FCard* SHousePolaroidWall::GetCurrent() const
{
    // The pointer says more than a focus left behind.
    const FCard* Hovered = Cards.FindByPredicate([](const FCard& Card) { return Card.Button->IsHovered(); });
    return Hovered ? Hovered : Cards.FindByPredicate([](const FCard& Card) { return Card.Button->HasAnyUserFocus().IsSet(); });
}

bool SHousePolaroidWall::SaveCurrent()
{
    const FCard* Card = GetCurrent();
    if (Card) { Save(*Card); }
    return Card != nullptr;
}

void SHousePolaroidWall::Save(const FCard& Card) const
{
    using namespace HousePolaroidLook;
    UHouseHighlightCaptureSubsystem* Fridge = GetFridge();
    if (!Fridge)
    {
        return;
    }
    // A picture has square corners: paper behind the round ones.
    const TSharedRef<SWidget> Print = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(Paper).Padding(0.f)
        [SNew(SHousePolaroidPrint).Photo(GetPicture(Fridge->GetPolaroid(Card.Slot))).Caption(Card.Caption).Name(Card.Name)];
    if (Fridge->Save(Card.Slot, Print, FVector2D(SHousePolaroidPrint::Width, SHousePolaroidPrint::Height), FileScale)) { Kit.Click(false); }
}

TSharedRef<SWidget> SHousePolaroidWall::BuildHint() const
{
    const auto GetState = [this]
    {
        const UHouseHighlightCaptureSubsystem* Fridge = GetFridge();
        const FCard* Card = GetCurrent();
        return Fridge && Card ? Fridge->GetPolaroid(Card->Slot).Saved : EHousePolaroidSave::None;
    };
    const auto IsOpen = [GetState] { const EHousePolaroidSave State = GetState(); return State == EHousePolaroidSave::None || State == EHousePolaroidSave::Failed; };
    return SNew(SBorder).BorderImage(FHouseUIStyle::GetGlass()).Padding(FMargin(12, 5))
        .Visibility_Lambda([this] { return GetCurrent() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, FHouseUIStyle::Gap, 0)
            [
                SNew(SKeycapBadge).Compact(true)
                .Key_Lambda([] { return FHouseInputDevice::Get().IsGamepad() ? EKeys::Gamepad_FaceButton_Top : EKeys::F; })
                .Visibility_Lambda([IsOpen] { return IsOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(STextBlock).Font(FHouseUIStyle::Action(FHouseUIStyle::SmallestText)).ColorAndOpacity(HouseMenu::Cream)
                .Text_Lambda([IsOpen] { return HouseMenu::Text(IsOpen() ? TEXT("SAVE POLAROID") : TEXT("SAVED")); })
            ]
        ];
}
