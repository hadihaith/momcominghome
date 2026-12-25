#include "HouseToast.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

class SHouseCornerToast final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseCornerToast) {} SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        using namespace HouseHud;
        SetVisibility(EVisibility::HitTestInvisible);
        ChildSlot
        [
            SNew(SHouseSafeZoneContainer)
            [SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FHouseUIStyle::EdgeY)
            [SAssignNew(Card, SBorder).BorderImage(GetRoundBrush(14)).Padding(FMargin(12, 10, 20, 11))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
                [
                    SNew(SBox).WidthOverride(46).HeightOverride(46)
                    [
                        SAssignNew(Badge, SBorder).BorderImage(GetRoundBrush(16)).Padding(9)
                        [SAssignNew(Icon, SImage)]
                    ]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [SAssignNew(Heading, STextBlock).Font(BodyFont(FHouseUIStyle::SmallestText))]
                    + SVerticalBox::Slot().AutoHeight()
                    [SAssignNew(Title, STextBlock).Font(TitleFont(22)).ColorAndOpacity(Cream).WrapTextAt(360.f)]
                    + SVerticalBox::Slot().AutoHeight()
                    [SAssignNew(Line, STextBlock).Font(BodyFont(FHouseUIStyle::SmallestText, false)).ColorAndOpacity(Muted).WrapTextAt(360.f)]
                ]
            ]]]
        ];
        Card->SetRenderOpacity(0.f);
    }

    void Push(const FHouseToast& Toast) { Queue.Add(Toast); }

    virtual void Tick(const FGeometry& Geometry, const double Time, const float Delta) override
    {
        SCompoundWidget::Tick(Geometry, Time, Delta);
        if (!bShowing && !Queue.IsEmpty())
        {
            Shown = Queue[0];
            Queue.RemoveAt(0);
            bShowing = true;
            Age = 0.f;
            Heading->SetText(FText::FromString(Shown.Heading));
            Heading->SetColorAndOpacity(Shown.Color);
            Title->SetText(FText::FromString(Shown.Title));
            Line->SetText(FText::FromString(Shown.Line));
            Line->SetVisibility(Shown.Line.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
            Icon->SetImage(HouseHud::GetIcon(Shown.Icon));
            Icon->SetColorAndOpacity(Shown.Color);
            Badge->SetBorderBackgroundColor(Shown.Color.CopyWithNewOpacity(0.22f));
        }
        if (!bShowing)
        {
            return;
        }
        Age += FMath::Min(Delta, 0.1f);
        constexpr float In = 0.35f, Stay = 3.8f, Out = 0.35f;
        const float Shown01 = Age < In ? HouseHud::EaseOut(Age / In) : Age < In + Stay ? 1.f : 1.f - FMath::Clamp((Age - In - Stay) / Out, 0.f, 1.f);
        Card->SetRenderOpacity(Shown01);
        Card->SetRenderTransform(FSlateRenderTransform(FVector2f(60.f * (1.f - Shown01), 0.f)));
        // A flash of its colour on arrival, settling into the usual plum panel.
        Card->SetBorderBackgroundColor(FMath::Lerp(Shown.Color, HouseHud::Ink.CopyWithNewOpacity(HouseHud::PanelOpacity), FMath::Clamp(Age / 0.6f, 0.f, 1.f)));
        bShowing = Age < In + Stay + Out;
    }

private:
    TSharedPtr<SBorder> Card;
    TSharedPtr<SBorder> Badge;
    TSharedPtr<SImage> Icon;
    TSharedPtr<STextBlock> Heading;
    TSharedPtr<STextBlock> Title;
    TSharedPtr<STextBlock> Line;
    TArray<FHouseToast> Queue;
    FHouseToast Shown;
    bool bShowing = false;
    float Age = 0.f;
};

UHouseToastSubsystem* UHouseToastSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    const UGameInstance* Instance = World ? World->GetGameInstance() : Cast<UGameInstance>(WorldContext);
    return Instance ? Instance->GetSubsystem<UHouseToastSubsystem>() : nullptr;
}

UHouseToastSubsystem::UHouseToastSubsystem()
{
    static ConstructorHelpers::FObjectFinder<USoundBase> NoticeAsset(TEXT("/Game/House/Audio/Interface/SC_UiPop"));
    NoticeSound = NoticeAsset.Object;
}

void UHouseToastSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::Reattach);
}

void UHouseToastSubsystem::Reattach(UWorld*)
{
    UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
    if (Widget && Viewport)
    {
        Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
        Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 60);
    }
}

void UHouseToastSubsystem::Deinitialize()
{
    FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
    if (Widget)
    {
        if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
        {
            Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
        }
        Widget.Reset();
    }
    Super::Deinitialize();
}

void UHouseToastSubsystem::Show(const FHouseToast& Toast)
{
#if WITH_DEV_AUTOMATION_TESTS
    History.Add(Toast);
#endif
    UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
    if (!Viewport || !FSlateApplication::IsInitialized())
    {
        return;
    }
    if (!Widget)
    {
        SAssignNew(Widget, SHouseCornerToast);
    }
    // Loading a map empties the viewport, so the card goes back on top every time.
    Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
    Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 60);
    Widget->Push(Toast);
}

void UHouseToastSubsystem::ShowNotice(const FString& Title, const FString& Line)
{
    Show({TEXT("HEADS UP"), Title, Line, EHouseIcon::Alert, HouseHud::Coral});
    if (UWorld* World = GetGameInstance()->GetWorld(); World && NoticeSound && World->GetNetMode() != NM_DedicatedServer)
    {
        UGameplayStatics::PlaySound2D(World, NoticeSound, 0.45f, 1.08f, 0.f, nullptr, nullptr, true);
    }
}
