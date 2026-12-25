#include "HouseControlsHudWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseCookieHeist.h"
#include "HouseDisguise.h"
#include "HouseFixture.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseHudOverlay.h"
#include "HouseKeycapWidget.h"
#include "HouseMischief.h"
#include "HouseNannyMonitor.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseTummy.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr float StripBottom = 18.f;
    /** The middle of a prompt that belongs to nothing in the house, from the bottom of the safe frame. */
    constexpr float PromptBottom = 96.f;
    constexpr float LookEvery = 0.08f;

    TAttribute<FText> Fixed(const TCHAR* Words) { return FText::FromString(Words); }
}

void SHouseControlsHudWidget::Construct(const FArguments& InArgs)
{
    using namespace HouseHud;
    OwnerHUD = InArgs._OwnerHUD;
    SetVisibility(EVisibility::HitTestInvisible);
    StripBrush.OutlineSettings.Color = FSlateColor(HouseHud::Line);
    StripBrush.OutlineSettings.Width = 1.f;
    const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
        [
            SAssignNew(CapturedPill, SHouseCapturedPill)
            .Visibility_Lambda([this] { return bCarried ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        ];
    const auto Add = [this, &Row](const EAbility Which, const EHouseAction Action, const TAttribute<FText>& Words)
    {
        Abilities[static_cast<int32>(Which)].Action = Action;
        Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[BuildTile(Which, Words)];
    };
    Add(EAbility::Cry, EHouseAction::Cry, TAttribute<FText>::CreateLambda([this] { return CryWord; }));
    Add(EAbility::Slipper, EHouseAction::Throw, Fixed(TEXT("Slipper")));
    Add(EAbility::Interact, EHouseAction::Interact, TAttribute<FText>::CreateLambda([this] { return InteractWord; }));
    Add(EAbility::Cam, EHouseAction::NannyCam, TAttribute<FText>::CreateLambda([this] { return CamWord; }));
    Add(EAbility::Monitor, EHouseAction::Monitor, Fixed(TEXT("Monitor")));
    Add(EAbility::Jump, EHouseAction::Jump, Fixed(TEXT("Jump")));
    Add(EAbility::Crouch, EHouseAction::Crouch, Fixed(TEXT("Crouch")));
    Add(EAbility::Roll, EHouseAction::Roll, Fixed(TEXT("Roll")));
    Add(EAbility::Faint, EHouseAction::Faint, TAttribute<FText>::CreateLambda([this] { return FaintWord; }));
    Add(EAbility::Yeet, EHouseAction::Yeet, Fixed(TEXT("Yeet")));
    Add(EAbility::Lego, EHouseAction::Lego, Fixed(TEXT("Lego")));
    Add(EAbility::Fart, EHouseAction::Fart, Fixed(TEXT("Fart")));
    Add(EAbility::Voice, EHouseAction::Talk, Fixed(TEXT("Voice")));
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)[BuildPrompt()]
        + SOverlay::Slot()
        [
            SNew(SHouseSafeZoneContainer)
            [
                SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, StripBottom))
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()
                    [SAssignNew(Strip, SBorder).BorderImage(&StripBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(PanelOpacity))]
                    + SOverlay::Slot().Padding(FMargin(14.f, 5.f, 2.f, 5.f))[Row]
                ]
            ]
        ]
    ];
    PromptBox->SetVisibility(EVisibility::Collapsed);
    Strip->SetVisibility(EVisibility::Collapsed);
}

TSharedRef<SWidget> SHouseControlsHudWidget::BuildPrompt()
{
    using namespace HouseHud;
    PillBrush.OutlineSettings.Color = FSlateColor(HouseHud::Line);
    PillBrush.OutlineSettings.Width = 1.f;
    return SAssignNew(PromptBox, SBorder).BorderImage(&PillBrush).BorderBackgroundColor(Ink.CopyWithNewOpacity(0.78f)).Padding(FMargin(7.f, 4.f, 11.f, 4.f))
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
            [
                SNew(SKeycapBadge).Compact(true)
                .Action_Lambda([this] { return Shown.Action; })
                .Style_Lambda([this] { return Shown.bUrgent ? EHouseKeycapStyle::Danger : EHouseKeycapStyle::Highlight; })
                .bPressed_Lambda([this] { return bPromptDown; })
                .bUnavailable_Lambda([this] { return !Shown.bUsable; })
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(STextBlock).Font(BodyFont(16)).Text_Lambda([this] { return PromptText; })
                .ColorAndOpacity_Lambda([this] { return FSlateColor(Shown.bUrgent ? Coral : Shown.bUsable ? Cream : Muted); })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 1)
        [
            SNew(SBox).HeightOverride(4.f)
            .Visibility_Lambda([this] { return Shown.Ratio >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([this] { return FMath::Max(0.001f, Shown.Ratio); }))
                [SNew(SBorder).BorderImage(GetRoundBrush(4)).BorderBackgroundColor(Coral)]
                + SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([this] { return FMath::Max(0.001f, 1.f - Shown.Ratio); }))
                [SNew(SSpacer)]
            ]
        ]
    ];
}

TSharedRef<SWidget> SHouseControlsHudWidget::BuildTile(const EAbility Which, TAttribute<FText> Words)
{
    using namespace HouseHud;
    FAbility& Mine = Abilities[static_cast<int32>(Which)];
    Mine.Tile = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
        [
            SNew(SKeycapBadge).Action(Mine.Action).Compact(true)
            .Style_Lambda([&Mine] { return Mine.Now.bLit || Mine.HintLeft > 0.f ? EHouseKeycapStyle::Highlight : EHouseKeycapStyle::Neutral; })
            .bPressed_Lambda([&Mine] { return Mine.bDown; })
            .bUnavailable_Lambda([&Mine] { return !Mine.Now.bUsable; })
            .CooldownRatio_Lambda([&Mine] { return Mine.Now.Ratio; })
            .CooldownSeconds_Lambda([&Mine] { return Mine.Now.Seconds; })
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
        [
            SNew(STextBlock).Text(MoveTemp(Words)).Font(BodyFont(14)).ShadowOffset(FVector2D(0.f, 1.f)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f))
            .ColorAndOpacity_Lambda([&Mine] { return FSlateColor(Mine.Now.bUsable ? Cream : Muted); })
        ];
    Mine.Tile->SetVisibility(EVisibility::Collapsed);
    return Mine.Tile.ToSharedRef();
}

float SHouseControlsHudWidget::GetBottomUsed() const
{
    if (PromptShow > 0.f && !Shown.Place.IsSet())
    {
        return PromptBottom + 20.f;
    }
    return bCarried ? 66.f : CountKeys() > 0 ? 54.f : 0.f;
}

int32 SHouseControlsHudWidget::CountKeys() const
{
    int32 Count = 0;
    for (const FAbility& Each : Abilities) { Count += Each.Show > 0.f ? 1 : 0; }
    return Count;
}

FString SHouseControlsHudWidget::GetPrompt() const
{
    return Prompt.Words ? FString::Printf(TEXT("%s %s"), *HouseKeys::Name(Prompt.Action), *PromptText.ToString()) : FString();
}

void SHouseControlsHudWidget::SetCooldown(const EAbility Which, const float Seconds, const float Total)
{
    FAbilityState& State = Ability(Which);
    State.Seconds = FMath::Max(0.f, Seconds);
    State.Ratio = FMath::Clamp(Seconds / FMath::Max(0.01f, Total), 0.f, 1.f);
    State.bUsable &= Seconds <= 0.f;
}

bool SHouseControlsHudWidget::IsFirstInView(const APlayerController& Player, const FVector& First, const FVector& Second) const
{
    FVector Eye;
    FRotator Look;
    Player.GetPlayerViewPoint(Eye, Look);
    const FVector Ahead = Look.Vector();
    return FVector::DotProduct((First - Eye).GetSafeNormal(), Ahead) >= FVector::DotProduct((Second - Eye).GetSafeNormal(), Ahead);
}

void SHouseControlsHudWidget::ReadKid(AHouseHUD& HUD, AHouseHider& Kid, const bool bLook, const float DeltaSeconds)
{
    static const FText Cry = FText::FromString(TEXT("Cry")), Eat = FText::FromString(TEXT("Eat")), Wipe = FText::FromString(TEXT("Wipe face"));
    static const FText Faint = FText::FromString(TEXT("Faint")), LockWord = FText::FromString(TEXT("Lock")), Unlock = FText::FromString(TEXT("Unlock"));
    const double ServerNow = Kid.GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    bCarried = Kid.Detention == EHouseDetention::Carried;
    const bool bFree = Kid.Detention == EHouseDetention::Free;
    if (!bFree && !bCarried)
    {
        Reminder = nullptr;
        return;
    }
    Ability(EAbility::Fart) = {true, bCarried, Kid.CanFartNow(), false};
    SetCooldown(EAbility::Fart, Kid.GetFartCooldownRemaining(), Kid.GetFartCooldown());
    Ability(EAbility::Voice).bListed = true;
    CryWord = bCarried ? Cry : Eat;
    if (bCarried)
    {
        Ability(EAbility::Cry) = {true, true, Kid.CanCryNow(), false};
        SetCooldown(EAbility::Cry, Kid.GetCryCooldownRemaining(), Kid.GetCryCooldown());
        CapturedPill->Update(FMath::Max(0.f, static_cast<float>(Kid.KnockdownEndsAt - ServerNow)), Kid.GetWorld()->GetTimeSeconds());
        Reminder = nullptr;
        return;
    }

    const UHouseDisguiseComponent& Disguise = *Kid.GetDisguise();
    const bool bHiding = Kid.HideSpot != nullptr;
    const bool bOnFoot = !Kid.bRagdoll && !bHiding;
    const bool bCanYeet = Kid.GetWorld()->GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Chaos && !Kid.bUsedSabotage && !bHiding;
    if (bLook)
    {
        NearbySpot = bOnFoot ? Kid.FindNearbySpot() : nullptr;
        NearbyMischief = bOnFoot ? Kid.FindNearbyMischief() : nullptr;
        NearbyDisguise = bOnFoot ? Disguise.FindPropInView() : nullptr;
        NearbyProp = bOnFoot && bCanYeet ? Kid.FindNearbyProp() : nullptr;
    }
    const AHouseProp* Prop = bCanYeet ? NearbyProp.Get() : nullptr;
    const UHouseTummyComponent& Tummy = *Kid.GetTummy();
    const bool bMessy = Tummy.CanWipe() || Tummy.IsWiping();
    FaintWord = bMessy ? Wipe : !Disguise.IsDisguised() ? Faint : Disguise.IsLocked() ? Unlock : LockWord;
    Ability(EAbility::Jump) = {true, false, !bHiding};
    Ability(EAbility::Crouch) = {true, false, !bHiding, Kid.bIsCrouched != 0};
    Ability(EAbility::Roll) = {true, false, !bHiding};
    SetCooldown(EAbility::Roll, Kid.GetDodgeRollCooldownRemaining(), Kid.GetDodgeRollCooldown());
    Ability(EAbility::Faint) = {true, bMessy || Disguise.IsDisguised(), !bHiding, bMessy || Kid.bRagdoll || Disguise.IsLocked()};
    if (Tummy.GetSnack() != EHouseSnack::None) { Ability(EAbility::Cry) = {true, true, Tummy.CanEat() || Tummy.IsEating(), Tummy.IsEating()}; }
    Ability(EAbility::Yeet) = {true, false, bCanYeet, Prop != nullptr};
    Ability(EAbility::Lego) = {Kid.bHasLegos, Kid.bHasLegos, Kid.CanDropLegos()};

    // Said once each time, not for as long as they last.
    const TCHAR* Wanted = bHiding ? (Kid.HideSpot->IsBed() ? TEXT("Get up") : TEXT("Leave")) : Disguise.IsDisguised() ? TEXT("Drop") : Kid.CanPlaceDecoy() ? TEXT("Plant") : nullptr;
    ReminderAge = Wanted == Reminder ? ReminderAge + DeltaSeconds : 0.f;
    Reminder = Wanted;
    if (Wanted)
    {
        InteractWord = FText::FromString(Wanted);
        Ability(EAbility::Interact) = {true};
    }

    const AHouseHUD::FPlaypenPrompt& Playpen = HUD.GetPlaypenPrompt(Kid);
    const AHouseCage* Cage = Playpen.Cage.Get();
    if (Cage && Playpen.bSolving)
    {
        return;
    }
    if (Cage && Playpen.PrisonerCount > 0)
    {
        const FHouseLockVisual Visual = Cage->LockVisual(Kid.GetWorld()->GetTimeSeconds());
        const FVector Place = Cage->GetLockWorldLocation() + FVector(0, 0, 30);
        if (Visual.State == EPlaypenLockState::Idle) { Prompt = {EHouseAction::Interact, TEXT("Unlock"), 0, Place}; }
        else if (Visual.State == EPlaypenLockState::CooldownPenalty) { Prompt = {EHouseAction::Interact, TEXT("Jammed"), FMath::CeilToInt(Visual.TimeRemaining), Place, false}; }
        return;
    }
    if (bHiding && Kid.SneezeKey != 0)
    {
        static constexpr EHouseAction Keys[] = {EHouseAction::Sneeze1, EHouseAction::Sneeze2, EHouseAction::Sneeze3};
        Prompt = {Keys[FMath::Clamp<int32>(Kid.SneezeKey, 1, 3) - 1], TEXT("Hold"), 0, {}, true, true,
            FMath::Clamp(static_cast<float>((Kid.SneezeDeadline - ServerNow) / 1.8), 0.f, 1.f)};
        return;
    }
    if (Kid.bRagdoll)
    {
        Prompt = {EHouseAction::Faint, TEXT("Stand")};
        return;
    }

    if (Tummy.IsEating() || Tummy.IsWiping())
    {
        const bool bEating = Tummy.IsEating();
        Prompt = {bEating ? EHouseAction::Cry : EHouseAction::Faint, bEating ? TEXT("Munch") : TEXT("Wipe"), 0, {}, true, false, bEating ? Tummy.GetEatingProgress() : Tummy.GetWipingProgress()};
        return;
    }

    // In the order the key itself goes by.
    const AHouseSpot* Spot = NearbySpot.Get();
    const AHouseProp* Costume = NearbyDisguise.Get();
    const float CostumeWait = Disguise.GetCooldownRemaining();
    const FVector Above(0, 0, 25);
    const AHouseHeldPickup* Held = AHouseHeldPickup::FindHeldBy(Kid);
    if (Held && !Held->IsA<AHouseCookieJar>())
    {
        Prompt = {EHouseAction::Interact, Held->GetKidPrompt(), 0, Held->GetInteractPoint() + Above, true, false, Held->GetProgress()};
    }
    else if (bHiding || Held)
    {
        // Nothing else within reach. A robbery has a pill of its own.
    }
    else if (Costume && CostumeWait <= 0.f)
    {
        Prompt = {EHouseAction::Interact, TEXT("Disguise"), 0, Costume->GetActorLocation() + Above};
    }
    else if (Disguise.IsDisguised())
    {
        // Only the reminder.
    }
    else if (const AActor* Mischief = NearbyMischief.Get())
    {
        const AHouseAppliance* Appliance = Cast<AHouseAppliance>(Mischief);
        const AHouseEventPickup* Pickup = Cast<AHouseEventPickup>(Mischief);
        Prompt = {EHouseAction::Interact, Appliance ? TEXT("Use") : Pickup ? Pickup->GetKidPrompt() : TEXT("Grab"), 0,
            (Appliance ? Appliance->GetInteractPoint() : Pickup ? Pickup->GetInteractPoint() : Mischief->GetActorLocation()) + Above};
    }
    else if (Spot && Kid.CanPlaceDecoy() && !Spot->IsBed())
    {
        Prompt = {EHouseAction::Interact, TEXT("Plant"), 0, Spot->GetPromptLocation()};
    }
    else if (Spot && (!Prop || IsFirstInView(*HUD.GetOwningPlayerController(), Spot->GetActorLocation(), Prop->GetActorLocation())))
    {
        Prompt = {EHouseAction::Interact, Spot->IsBed() ? TEXT("Sleep") : TEXT("Hide"), 0, Spot->GetPromptLocation()};
    }
    else if (Prop)
    {
        Prompt = {EHouseAction::Yeet, TEXT("Yeet"), 0, Prop->GetActorLocation() + Above};
    }
    else if (Costume)
    {
        Prompt = {EHouseAction::Interact, TEXT("Wait"), FMath::CeilToInt(CostumeWait), Costume->GetActorLocation() + Above, false};
    }
    if (!Prompt.Words && Reminder && ReminderAge < HintSeconds)
    {
        Prompt = {EHouseAction::Interact, Reminder};
    }
}

void SHouseControlsHudWidget::ReadMom(const AHouseSeeker& Mom, const bool bLook)
{
    const double ServerNow = Mom.GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    const bool bBusy = Mom.StunnedUntil > ServerNow || Mom.CheckBusyUntil > ServerNow;
    const bool bHandsFree = !bBusy && !Mom.CarriedKid;
    if (bLook)
    {
        bNearbyPlaypen = Mom.CarriedKid && AHouseCage::FindReachable(Mom);
        bNearbyDownedKid = bHandsFree && Mom.FindDownedKid();
        NearbyPhone = bHandsFree ? Mom.FindRingingPhone() : nullptr;
        NearbyNoise = bHandsFree ? Mom.FindNoisyAppliance() : nullptr;
        NearbyFixture = bHandsFree ? Mom.FindFixture() : nullptr;
        NearbySpot = bHandsFree ? Mom.FindNearbySpot() : nullptr;
        FVector Mount;
        bNearbyMount = bHandsFree && Mom.FindCamPoint(Mount);
    }
    const FVector Above(0, 0, 25);
    if (Mom.CarriedKid)
    {
        if (const AHouseCage* Cage = bNearbyPlaypen && !bBusy ? AHouseCage::FindAny(Mom.GetWorld()) : nullptr)
        {
            Prompt = {EHouseAction::Interact, TEXT("Lock"), 0, Cage->GetLockWorldLocation() + FVector(0, 0, 30)};
        }
    }
    else if (bHandsFree)
    {
        const AHouseEventPhone* Phone = NearbyPhone.Get();
        const AHouseAppliance* Noise = NearbyNoise.Get();
        const AHouseFixture* Fixture = NearbyFixture.Get();
        const TCHAR* FixtureWord = Fixture ? Fixture->GetMomPrompt(Mom) : nullptr;
        const AHouseSpot* Spot = NearbySpot.Get();
        // Low in the middle and never over the kid: nothing on Mom's screen points at one.
        if (bNearbyDownedKid) { Prompt = {EHouseAction::Interact, TEXT("Grab")}; }
        else if (Phone && Phone->IsAvailable()) { Prompt = {EHouseAction::Interact, TEXT("Answer"), 0, Phone->GetInteractPoint() + Above}; }
        else if (Noise && Noise->IsRunning()) { Prompt = {EHouseAction::Interact, TEXT("Stop"), 0, Noise->GetInteractPoint() + Above}; }
        else if (FixtureWord) { Prompt = {EHouseAction::Interact, FixtureWord, 0, Fixture->GetInteractPoint() + Above}; }
        else if (Spot) { Prompt = {EHouseAction::Interact, Spot->IsBed() ? TEXT("Check bed") : TEXT("Check"), 0, Spot->GetPromptLocation()}; }
    }
    Ability(EAbility::Slipper) = {true, false, Mom.IsSlipperReady(ServerNow), Mom.GetChargeAlpha() > 0.02f};
    SetCooldown(EAbility::Slipper, Mom.GetSlipperCooldownRemaining(ServerNow), 1.f);
    Ability(EAbility::Slipper).Ratio = Mom.GetSlipperCooldownRatio(ServerNow);
    static const FText Grab = FText::FromString(TEXT("Grab")), Cam = FText::FromString(TEXT("Cam")), NextCam = FText::FromString(TEXT("Next cam"));
    const bool bPeeking = Mom.GetMonitor().IsOpen();
    CamWord = bPeeking ? NextCam : Cam;
    Ability(EAbility::Cam) = {true, false, bPeeking || bHandsFree, !bPeeking && bNearbyMount};
    Ability(EAbility::Monitor) = {true, false, Mom.CanPeek(), bPeeking};
    InteractWord = Grab;
    Ability(EAbility::Interact) = {true, false, Prompt.Words != nullptr, Prompt.Words != nullptr};
    Ability(EAbility::Jump) = {true, false, !bBusy};
    Ability(EAbility::Crouch) = {true, false, bHandsFree, Mom.bIsCrouched != 0};
    Ability(EAbility::Voice).bListed = true;
}

void SHouseControlsHudWidget::Reveal(SWidget& Part, const float Show)
{
    // Slate lays it out in the next frame, and until then its words have neither a place nor a colour.
    const bool bNew = Part.GetVisibility() == EVisibility::Collapsed;
    Part.SetVisibility(Show > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    Part.SetRenderOpacity(bNew ? 0.f : Show);
}

void SHouseControlsHudWidget::Refresh(const float DeltaSeconds)
{
    using namespace HouseHud;
    AHouseHUD* HUD = OwnerHUD.Get();
    const APlayerController* Player = HUD ? HUD->GetOwningPlayerController() : nullptr;
    const AHouseGameState* State = Player && Player->GetWorld() ? Player->GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    for (FAbility& Each : Abilities) { Each.Now = FAbilityState(); }
    Prompt = FPrompt();
    bCarried = false;
    const EHousePhase Phase = State ? State->Round.Phase : EHousePhase::Lobby;
    APawn* Pawn = Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt ? Player->GetPawn() : nullptr;
    AHouseHider* Kid = Cast<AHouseHider>(Pawn);
    const AHouseSeeker* Mom = Phase == EHousePhase::Hunt ? Cast<AHouseSeeker>(Pawn) : nullptr;
    if (!Kid && !Mom)
    {
        // Gone at once: the cutscenes and the menus have the screen to themselves.
        LookedFor.Reset();
        PromptShow = StripShow = 0.f;
        for (FAbility& Each : Abilities) { Each.Show = Each.HintLeft = 0.f; Each.bWasNews = false; }
        Reminder = nullptr;
    }
    else
    {
        NextLook -= DeltaSeconds;
        const bool bLook = LookedFor.Get() != Pawn || NextLook <= 0.f;
        if (bLook)
        {
            LookedFor = Pawn;
            NextLook = LookEvery;
        }
        if (Kid) { ReadKid(*HUD, *Kid, bLook, DeltaSeconds); }
        else { ReadMom(*Mom, bLook); }

        // Everybody who can do anything at all can talk.
        StripShow = Fade(StripShow, Ability(EAbility::Voice).bListed, DeltaSeconds);
        for (int32 Index = 0; Index < AbilityCount; ++Index)
        {
            FAbility& Each = Abilities[Index];
            Each.bDown = HouseKeys::IsDown(*Player, Each.Action);
            Each.HintLeft = !Each.Now.bNews ? 0.f : Each.bWasNews ? FMath::Max(0.f, Each.HintLeft - DeltaSeconds) : HintSeconds;
            Each.bWasNews = Each.Now.bNews;
            Each.Show = Fade(Each.Show, Each.Now.bListed, DeltaSeconds);
        }
        WritePrompt();
        bPromptDown = Prompt.Words && HouseKeys::IsDown(*Player, Prompt.Action);
        // Out of reach is out of reach: a prompt does not linger.
        PromptShow = Fade(PromptShow, Prompt.Words != nullptr, DeltaSeconds, FadeInSeconds, FadeInSeconds);
    }
    for (const FAbility& Each : Abilities)
    {
        Reveal(*Each.Tile, Each.Show);
    }
    Reveal(*Strip, StripShow);
    Reveal(*PromptBox, PromptShow);
}

void SHouseControlsHudWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Refresh(InDeltaTime);
    if (PromptShow > 0.f) { PlacePrompt(FVector2f(AllottedGeometry.GetLocalSize()), InDeltaTime); }
}

void SHouseControlsHudWidget::WritePrompt()
{
    if (!Prompt.Words)
    {
        return;
    }
    if (Prompt.Words != Shown.Words || Prompt.Seconds != Shown.Seconds || PromptText.IsEmpty())
    {
        // A new pill appears in its place. The same one follows whatever it belongs to.
        bPromptMoved |= Prompt.Words != Shown.Words;
        PromptText = FText::FromString(Prompt.Seconds > 0 ? FString::Printf(TEXT("%s %ds"), Prompt.Words, Prompt.Seconds) : FString(Prompt.Words));
    }
    bPromptMoved |= PromptShow <= 0.f || Prompt.Place.IsSet() != Shown.Place.IsSet();
    Shown = Prompt;
}

void SHouseControlsHudWidget::PlacePrompt(const FVector2f& Size, const float DeltaSeconds)
{
    const APlayerController* Player = OwnerHUD->GetOwningPlayerController();
    const FSlateRect Safe = FHouseUiFrame::Fit(Size).Safe;
    FVector2f Wanted(0.5f * Size.X, Safe.Bottom - PromptBottom);
    const FHouseHudLens Lens(Player, Size);
    if (FVector2f Point; Shown.Place.IsSet() && Lens.IsValid() && Lens.Find(Shown.Place.GetValue(), Point))
    {
        // Always whole, and clear of the clock and Mom's aim.
        Wanted.X = FMath::Clamp(Point.X, Safe.Left + 90.f, Safe.Right - 90.f);
        Wanted.Y = FMath::Clamp(Point.Y, Safe.Top + 120.f, Safe.Bottom - PromptBottom);
        const FVector2f Off = Wanted - 0.5f * Size;
        if (FMath::Abs(Off.X) < 90.f && FMath::Abs(Off.Y) < 56.f) { Wanted.Y = 0.5f * Size.Y + (Off.Y > 0.f ? 56.f : -56.f); }
    }
    PromptAt = bPromptMoved ? Wanted : FVector2f(FMath::Vector2DInterpTo(FVector2D(PromptAt), FVector2D(Wanted), DeltaSeconds, 18.f));
    bPromptMoved = false;
    PromptBox->SetRenderTransform(FSlateRenderTransform(PromptAt - 0.5f * FVector2f(PromptBox->GetDesiredSize())));
}
