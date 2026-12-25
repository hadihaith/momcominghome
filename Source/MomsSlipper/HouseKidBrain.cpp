#include "HouseKidBrain.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseBed.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseContraptions.h"
#include "HouseCookieHeist.h"
#include "HouseDisguise.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseMidnightSnack.h"
#include "HouseMischief.h"
#include "HousePlaypenToy.h"
#include "HouseProp.h"
#include "HouseRoomLights.h"
#include "HouseSeeker.h"
#include "HouseSlapstick.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseTummy.h"
#include "HouseWorldRegistry.h"

namespace
{
    constexpr double MomSight = 2600.0;
    constexpr double MomEarshot = 1500.0;
    constexpr double DangerInSight = 1500.0;
    constexpr double DangerByEar = 650.0;
    /** At the lock, this close is too close. */
    constexpr double AbandonLock = 450.0;
    constexpr double CampingDistance = 1200.0;
    constexpr double RememberSeconds = 2.5;
    constexpr double LongAgo = -100.0;
}

FHouseKidBrain::FHouseKidBrain(AHouseAIController& InBot) : FHouseBotBrain(InBot), WeavePhase(FMath::FRandRange(0.f, UE_TWO_PI))
{
    for (TActorIterator<APlayerStart> It(Bot.GetWorld()); It; ++It)
    {
        if (It->PlayerStartTag == TEXT("Mom")) { MomsStart = It->GetActorLocation(); }
    }
    const double Now = Bot.GetNow();
    NextBaitAt = Now + FMath::FRandRange(15.f, 40.f);
    NextYeetAt = Now + FMath::FRandRange(4.f, 20.f);
    NextSwitchAt = Now + FMath::FRandRange(20.f, 60.f);
}

AHouseHider& FHouseKidBrain::Kid() const { return *CastChecked<AHouseHider>(Bot.GetPawn()); }

const TCHAR* FHouseKidBrain::GetPlanName() const
{
    static const TCHAR* const Names[] = {TEXT("NOTHING"), TEXT("SCATTER"), TEXT("HIDE"), TEXT("FLEE"), TEXT("RESCUE"), TEXT("LOCK"), TEXT("STEAL"),
        TEXT("BAIT"), TEXT("DECOY"), TEXT("GRAB"), TEXT("DISGUISE"), TEXT("WANDER"), TEXT("DETAINED")};
    return Names[static_cast<int32>(Plan)];
}

double FHouseKidBrain::GetThreatDistance() const { return HouseBots::GetEarshot(Kid().GetActorLocation(), ThreatWhere); }

void FHouseKidBrain::Sense(const double Now)
{
    const AHouseHider& Self = Kid();
    const FVector Here = Self.GetActorLocation();
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(Bot.GetWorld());
    const double Sight = Chaos && Chaos->IsBlackout() ? MomSight * 0.4 : MomSight;
    double Nearest = UE_DOUBLE_BIG_NUMBER;
    for (AHouseSeeker* Seeker : UHouseWorldRegistry::Get<AHouseSeeker>(Bot.GetWorld()))
    {
        const FVector There = Seeker->GetActorLocation();
        const FVector ToHer = There - Here;
        const double Away = ToHer.Size();
        // A player sees some of what is behind them, too.
        const bool bInView = Away < 700.0 || FVector::DotProduct(Self.GetActorForwardVector(), ToHer.GetSafeNormal2D()) > -0.1;
        const bool bSees = Away < Sight && (bInView || Self.HideSpot) && Bot.HasClearView(There + FVector(0, 0, 50), Seeker, Self.HideSpot);
        const bool bHears = !Seeker->bIsCrouched && Seeker->GetVelocity().SizeSquared2D() > FMath::Square(250.0) && HouseBots::GetEarshot(Here, There) < MomEarshot;
        if ((!bSees && !bHears) || Away > Nearest)
        {
            continue;
        }
        Nearest = Away;
        Threat = Seeker;
        ThreatWhere = There;
        (bSees ? ThreatSeenAt : ThreatHeardAt) = Now;
        if (bSees && FVector::DotProduct(Seeker->GetControlRotation().Vector().GetSafeNormal2D(), -ToHer.GetSafeNormal2D()) > 0.5) { WatchedAt = Now; }
    }
}

bool FHouseKidBrain::IsInDanger(const double Now) const
{
    if (!Threat.IsValid())
    {
        return false;
    }
    const double Reach = (Plan == EPlan::Flee ? 1.3 : 1.0) * (Now < Threat->StunnedUntil || Threat->CarriedKid ? 0.4 : 1.0);
    const double Away = GetThreatDistance();
    return (Now - ThreatSeenAt < RememberSeconds && Away < DangerInSight * Reach) || (Now - ThreatHeardAt < 1.0 && Away < DangerByEar * Reach);
}

void FHouseKidBrain::SetPlan(const EPlan NewPlan, AActor* NewTarget, const double Now, const double Seconds)
{
    Plan = NewPlan;
    Target = NewTarget;
    Bot.Claim = NewTarget;
    PlanUntil = Now + Seconds;
}

void FHouseKidBrain::DropPlan()
{
    SetPlan(EPlan::None, nullptr, Bot.GetNow(), 0.0);
    Bot.Halt();
}

void FHouseKidBrain::Think(const double Now)
{
    AHouseHider& Self = Kid();
    if (Self.Detention != EHouseDetention::Free)
    {
        ThinkDetained(Now);
        return;
    }
    if (Plan == EPlan::Detained) { DropPlan(); }
    Sense(Now);
    if (Self.HideSpot)
    {
        if (Self.HideSpot->IsBed()) { ThinkInBed(Now); }
        else { ThinkHidden(Now); }
        return;
    }
    if (!Self.CanMoveNow())
    {
        // A hard landing leaves a kid flat on the floor until they get up by themselves.
        Self.GetUp();
        return;
    }
    if (AHouseCage* Cage = AHouseCage::FindActiveFor(Self))
    {
        ThinkLock(*Cage, Now);
        return;
    }
    if (Plan == EPlan::Lock) { DropPlan(); }

    const bool bDanger = IsInDanger(Now);
    if (IsBedtime())
    {
        ThinkBedtime(Now, bDanger);
        return;
    }
    if (Self.GetDisguise()->IsDisguised())
    {
        // A lamp does not run, unless Mom is about to pick it up.
        const bool bFoundOut = bDanger && Now - WatchedAt < 0.3 && GetThreatDistance() < 260.0;
        if (!bFoundOut && (Now < DisguisedUntil || bDanger))
        {
            return;
        }
        Self.GetDisguise()->Drop();
    }
    if (AHouseCookieJar* Jar = AHouseCookieJar::FindRobbedBy(Self))
    {
        if (!bDanger || (GetThreatDistance() > 700.0 && Jar->GetProgress() > 0.5f))
        {
            return;
        }
        AHouseHeldPickup::LetGo(Self);
    }
    if (bDanger)
    {
        Flee(Now);
        return;
    }
    if (Plan == EPlan::Flee)
    {
        if (Bot.IsGoing() && Now - AlarmedAt < 3.0)
        {
            return;
        }
        // Out of sight. Now to stay there.
        DropPlan();
        if (TryHide(Now, 1600.f)) { return; }
    }
    PickUpInPassing(Now);
    if (Plan == EPlan::None || Now > PlanUntil)
    {
        DropPlan();
        Choose(Now);
    }
    Pursue(Now);
}

void FHouseKidBrain::ThinkDetained(const double Now)
{
    AHouseHider& Self = Kid();
    if (Plan != EPlan::Detained)
    {
        DropPlan();
        SetPlan(EPlan::Detained, nullptr, Now, 0.0);
        NextCryAt = Now + FMath::FRandRange(0.8f, 2.5f);
        NextFartAt = Now + FMath::FRandRange(1.f, 3.f);
        bSlipperComing = false;
    }
    if (Self.Detention == EHouseDetention::Caged && Now >= NextToyAt && Self.CanTossToy())
    {
        for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(Self.GetWorld()))
        {
            const FVector Chest = Mom->GetActorLocation() + FVector(0, 0, 30);
            if (HouseBots::GetEarshot(Self.GetActorLocation(), Chest) < 1000.0 && Bot.HasClearView(Chest, Mom, AHouseCage::FindAny(Self.GetWorld())))
            {
                NextToyAt = Now + FMath::FRandRange(9.f, 14.f);
                Self.TossToyAuthority(AHousePlaypenToyProjectile::FindAim(Self, Chest));
                break;
            }
        }
    }
    if (Self.Detention != EHouseDetention::Carried)
    {
        return;
    }
    if (Now >= NextCryAt)
    {
        NextCryAt = Now + FMath::FRandRange(1.8f, 4.5f);
        Self.TriggerCryAuthority();
    }
    if (Now >= NextFartAt)
    {
        NextFartAt = Now + 2.0;
        if (Self.CanFartNow() && FMath::FRand() < Bot.GetSkill().PanicFart * 0.5f) { Self.TriggerFartAuthority(); }
    }
}

void FHouseKidBrain::ThinkHidden(const double Now)
{
    AHouseHider& Self = Kid();
    if (!Self.IsHiding())
    {
        // On the way out.
        return;
    }
    if (Self.SneezeKey != AnsweredKey)
    {
        AnsweredKey = Self.SneezeKey;
        AnswerSneezeAt = Now + FMath::FRandRange(0.35f, 1.1f);
    }
    else if (AnsweredKey && AnswerSneezeAt > 0.0 && Now >= AnswerSneezeAt)
    {
        AnswerSneezeAt = 0.0;
        const bool bHeldIn = FMath::FRand() < Bot.GetSkill().HoldSneeze;
        Self.AnswerSneezeAuthority(bHeldIn ? AnsweredKey : AnsweredKey % 3 + 1);
        if (!bHeldIn) { HideUntil = Now + 0.6; }
        return;
    }
    if (Plan != EPlan::Hide)
    {
        SetPlan(EPlan::Hide, Self.HideSpot, Now, 60.0);
        HideUntil = Now + FMath::FRandRange(9.f, 19.f);
    }
    // The longer it takes, the closer Mom may be when nerves or cramp win.
    const double TooClose = FMath::GetMappedRangeValueClamped(FVector2D(0, 25), FVector2D(1300, 380), Now - HideUntil);
    const bool bNear = Now - FMath::Max(ThreatSeenAt, ThreatHeardAt) < 3.5 && GetThreatDistance() < TooClose;
    const bool bCouldHelp = !bNear && Now > HideUntil - 11.0 && [this]
    {
        const AHouseCage* Cage = AHouseCage::FindAny(Bot.GetWorld());
        return Cage && Cage->HasPrisoner() && !Cage->GetActiveRescuer() && !Bot.IsClaimedByAnother(*Cage);
    }();
    if (bNear || (Now < HideUntil && !bCouldHelp))
    {
        return;
    }
    // Not straight back into the same one.
    const FVector Spot = Self.HideSpot->GetActorLocation();
    if (Self.HandleInteractRequest(nullptr, 0.0))
    {
        Bot.GiveUpOn(Spot, 40.f);
        bJustOut = true;
        DropPlan();
    }
}

bool FHouseKidBrain::IsBedtime() const { return HouseMatch::IsMode(Bot.GetWorld(), EHouseMatchMode::MidnightSnack); }

void FHouseKidBrain::ThinkInBed(const double Now)
{
    AHouseHider& Self = Kid();
    if (!Self.IsHiding())
    {
        return;
    }
    if (Plan != EPlan::Hide)
    {
        SetPlan(EPlan::Hide, Self.HideSpot, Now, 60.0);
        HideUntil = Now + FMath::FRandRange(2.f, 9.f);
    }
    // Once everybody is full there is no better place to be.
    const bool bMomNear = GetSecondsSinceMom(Now) < 3.0 && GetThreatDistance() < 1500.0;
    const bool bStarving = Self.GetTummy()->GetHungerRemaining() < 1.f;
    if (bMomNear || UHouseMidnightSnackRules::IsQuotaMet(Bot.GetWorld()) || (Now < HideUntil && !bStarving))
    {
        return;
    }
    if (Self.HandleInteractRequest(nullptr, 0.0))
    {
        bSleepy = false;
        DropPlan();
    }
}

bool FHouseKidBrain::TrySnack(const double Now)
{
    TArray<AHouseMidnightSnack*> Snacks;
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(Bot.GetWorld()))
    {
        if (AHouseMidnightSnack* Snack = Cast<AHouseMidnightSnack>(Pickup); Snack && Snack->IsAvailable()) { Snacks.Add(Snack); }
    }
    const FVector Here = Bot.GetFeet();
    Snacks.Sort([&](const AHouseMidnightSnack& A, const AHouseMidnightSnack& B) { return HouseBots::GetEarshot(Here, A.GetActorLocation()) < HouseBots::GetEarshot(Here, B.GetActorLocation()); });
    for (AHouseMidnightSnack* Snack : Snacks)
    {
        if (TryPlan(EPlan::Steal, *Snack, Snack->GetInteractPoint(), HouseChaosTuning::PickupRange - 20.f, Now)) { return true; }
    }
    return false;
}

void FHouseKidBrain::ThinkBedtime(const double Now, const bool bDanger)
{
    AHouseHider& Self = Kid();
    UHouseTummyComponent& Tummy = *Self.GetTummy();
    const bool bHasSnack = Tummy.GetSnack() != EHouseSnack::None;
    if (bHasSnack != bHadSnack)
    {
        bHadSnack = bHasSnack;
        if (bHasSnack)
        {
            bWolfsItDown = FMath::FRand() < 0.65f;
            bCareful = FMath::FRand() < Bot.GetSkill().HoldSneeze;
        }
        else { bSleepy = FMath::FRand() < 0.4f; }
    }
    if (bDanger)
    {
        Tummy.SetEating(false);
        // Into the nearest bed before she comes round the corner. No use once she has seen who it is.
        const bool bWatched = Now - WatchedAt < 0.7;
        if (!bWatched && Plan == EPlan::Hide && Target.IsValid()) { Pursue(Now); }
        else if (bWatched || !TryHide(Now, 3500.f, true)) { Flee(Now); }
        return;
    }
    if (Plan == EPlan::Flee)
    {
        if (Bot.IsGoing() && Now - AlarmedAt < 2.0)
        {
            return;
        }
        DropPlan();
    }
    if (Tummy.IsEating())
    {
        return;
    }
    if (bCareful && Tummy.CanWipe()) { Tummy.StartWiping(); }
    const bool bUpstairs = Self.GetActorLocation().Z > 600.0;
    if (bHasSnack && (bWolfsItDown || bUpstairs) && GetSecondsSinceMom(Now) > 2.5)
    {
        // Now, before anybody comes.
        DropPlan();
        Tummy.SetEating(true);
        return;
    }
    PickUpInPassing(Now);
    const bool bToBed = bHasSnack || bSleepy || UHouseMidnightSnackRules::IsQuotaMet(Bot.GetWorld());
    if (bToBed && Plan == EPlan::Steal) { DropPlan(); }
    if (Plan == EPlan::None || Now > PlanUntil)
    {
        DropPlan();
        const bool bGoing = bToBed ? TryHide(Now, 20000.f, true) : TryRescue(Now) || TrySnack(Now) || TryHide(Now, 20000.f, true);
        if (!bGoing) { Choose(Now); }
    }
    Pursue(Now);
}

FVector FHouseKidBrain::GetLockStand(const AHouseCage& Cage) const
{
    // Two may wait their turn side by side.
    FVector Floor = Cage.GetActorTransform().TransformPosition(FVector(255, 0, 0));
    Bot.FindFloor(Floor, FVector(60, 60, 200), Floor);
    return Floor;
}

void FHouseKidBrain::ThinkLock(AHouseCage& Cage, const double Now)
{
    AHouseHider& Self = Kid();
    if (Plan != EPlan::Lock)
    {
        SetPlan(EPlan::Lock, &Cage, Now, 30.0);
        Bot.Halt();
    }
    // Eyes and ears open: the lock can wait, Mom will not.
    const bool bSensed = Now - FMath::Max(ThreatSeenAt, ThreatHeardAt) < 0.5;
    if (bSensed && GetThreatDistance() < AbandonLock)
    {
        Cage.CancelPuzzle(&Self);
        Flee(Now);
        return;
    }
    const FLullabyLockRepState& Lock = Cage.GetLockData();
    const double StepSeconds = Bot.GetSkill().LockStepSeconds;
    if (Lock.SequenceGenerationId != LockGeneration)
    {
        LockGeneration = Lock.SequenceGenerationId;
        NextNoteAt = Lock.PhaseStartedAt + (Lock.Sequence.Num() - 1) * HousePlaypenTiming::CueStepSeconds + HousePlaypenTiming::CueOnSeconds + StepSeconds;
    }
    if (Now < NextNoteAt || (Lock.State != EPlaypenLockState::ShowingCues && Lock.State != EPlaypenLockState::AwaitingInput) ||
        !Lock.Sequence.IsValidIndex(Lock.CurrentStepIndex))
    {
        return;
    }
    NextNoteAt = Now + StepSeconds;
    const uint8 Right = Lock.Sequence[Lock.CurrentStepIndex];
    Cage.SubmitNote(Self, FMath::FRand() < Bot.GetSkill().LockMistake ? Right % 3 + 1 : Right);
}

void FHouseKidBrain::Flee(const double Now)
{
    AHouseHider& Self = Kid();
    if (Plan != EPlan::Flee)
    {
        SetPlan(EPlan::Flee, nullptr, Now, 60.0);
        NextEscapeAt = 0.0;
    }
    AlarmedAt = Now;
    const double Away = GetThreatDistance();
    DropLegosIfUseful(Now);
    PickUpInPassing(Now);
    if (Now >= NextFartAt && Away < 300.0)
    {
        NextFartAt = Now + 3.0;
        if (Self.CanFartNow() && FMath::FRand() < Bot.GetSkill().PanicFart) { Self.TriggerFartAuthority(); }
    }
    // Around the corner and into the nearest wardrobe, as long as nobody saw.
    if (Now - WatchedAt > 0.7 && Away > 450.0 && Target == nullptr && TryHide(Now, 900.f))
    {
        return;
    }
    const FVector Here = Bot.GetFeet();
    const bool bHeadedOff = Bot.IsGoing() && FVector::DistSquared(ThreatWhere, Stand) < FVector::DistSquared(Here, Stand);
    if (Bot.IsGoing() && Now < NextEscapeAt && !bHeadedOff)
    {
        return;
    }
    if (Bot.IsGoing() && Now < NextEscapeAt - 2.2)
    {
        return;
    }
    NextEscapeAt = Now + 3.0;
    const FVector ToHer = (ThreatWhere - Here).GetSafeNormal2D();
    TArray<HouseRooms::FRoom> Rooms = HouseRooms::GetAll();
    TArray<TPair<double, FVector>> Ways;
    for (const HouseRooms::FRoom& Room : Rooms)
    {
        const FVector Way = Room.Center - Here;
        if (Way.SizeSquared2D() < FMath::Square(500.0))
        {
            continue;
        }
        const double Facing = FVector::DotProduct(Way.GetSafeNormal2D(), ToHer);
        const double Score = HouseBots::GetEarshot(ThreatWhere, Room.Center) - 0.55 * HouseBots::GetEarshot(Here, Room.Center) -
            FMath::Max(0.0, Facing - 0.2) * 2600.0 + FMath::FRandRange(0.f, 700.f);
        Ways.Add({Score, Room.Center});
    }
    Ways.Sort([](const TPair<double, FVector>& A, const TPair<double, FVector>& B) { return A.Key > B.Key; });
    for (int32 Index = 0; Index < FMath::Min(3, Ways.Num()); ++Index)
    {
        FVector Floor;
        if (Bot.FindRandomFloor(Ways[Index].Value, 350.f, Floor) && Bot.Go(Floor, 90.f))
        {
            Stand = Floor;
            return;
        }
    }
}

bool FHouseKidBrain::TryPlan(const EPlan NewPlan, AActor& NewTarget, const FVector& Point, const float Range, const double Now)
{
    FVector Floor;
    if (Bot.IsClaimedByAnother(NewTarget) || Bot.HasGivenUpOn(NewTarget.GetActorLocation()))
    {
        return false;
    }
    if (!Bot.FindStand(Point, NewTarget, Range, Floor) || !Bot.Go(Floor, 40.f))
    {
        Bot.GiveUpOn(NewTarget.GetActorLocation(), 25.f);
        return false;
    }
    Stand = Floor;
    SetPlan(NewPlan, &NewTarget, Now, 22.0);
    return true;
}

bool FHouseKidBrain::TryScatter(const double Now)
{
    TArray<HouseRooms::FRoom> Rooms = HouseRooms::GetAll();
    TSet<FName> Taken;
    for (const AController* Player : HouseBots::GetPlayers(*Bot.GetWorld(), &Bot))
    {
        const AHouseAIController* Other = Cast<AHouseAIController>(Player);
        if (Other && Other->GetBrain() && Other->GetPawn() && Other->GetPawn()->IsA<AHouseHider>())
        {
            Taken.Add(static_cast<const FHouseKidBrain*>(Other->GetBrain())->ScatterRoom);
        }
    }
    // Everywhere but where Mom comes in, and nowhere twice.
    Rooms.RemoveAllSwap([&](const HouseRooms::FRoom& Room) { return Taken.Contains(Room.Name) || HouseBots::GetEarshot(MomsStart, Room.Center) < 1100.0; });
    for (int32 Try = 0; Try < 4 && !Rooms.IsEmpty(); ++Try)
    {
        const int32 Pick = FMath::RandHelper(Rooms.Num());
        const HouseRooms::FRoom Room = Rooms[Pick];
        Rooms.RemoveAtSwap(Pick);
        FVector Floor;
        if (Bot.FindRandomFloor(Room.Center, 300.f, Floor) && Bot.Go(Floor, 120.f))
        {
            ScatterRoom = Room.Name;
            SetPlan(EPlan::Scatter, nullptr, Now, 25.0);
            Stand = Floor;
            return true;
        }
    }
    return false;
}

bool FHouseKidBrain::TryHide(const double Now, const float Within, const bool bBedsOnly)
{
    const FVector Here = Bot.GetFeet();
    const bool bWary = Now - FMath::Max(ThreatSeenAt, ThreatHeardAt) < 6.0;
    TArray<TPair<double, AHouseSpot*>> Spots;
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(Bot.GetWorld()))
    {
        const FVector Where = Spot->GetActorLocation();
        const double Away = HouseBots::GetEarshot(Here, Where);
        // Never past Mom to get there.
        if (Away < Within && (!bBedsOnly || Spot->IsBed()) && Spot->CanEnter(Kid()) && !(bWary && HouseBots::GetEarshot(ThreatWhere, Where) < Away * 1.2))
        {
            Spots.Add({Away * FMath::FRandRange(0.6f, 1.4f), Spot});
        }
    }
    Spots.Sort([](const TPair<double, AHouseSpot*>& A, const TPair<double, AHouseSpot*>& B) { return A.Key < B.Key; });
    for (int32 Index = 0; Index < FMath::Min(3, Spots.Num()); ++Index)
    {
        AHouseSpot* Spot = Spots[Index].Value;
        if (TryPlan(EPlan::Hide, *Spot, Spot->GetExitLocation() + FVector(0, 0, 30), Spot->IsBed() ? 90.f : 150.f, Now)) { return true; }
    }
    return false;
}

bool FHouseKidBrain::TryRescue(const double Now)
{
    AHouseCage* Cage = AHouseCage::FindAny(Bot.GetWorld());
    const bool bGuarded = Cage && Now - FMath::Max(ThreatSeenAt, ThreatHeardAt) < Bot.GetSkill().RescueNerveSeconds &&
        HouseBots::GetEarshot(ThreatWhere, Cage->GetActorLocation()) < CampingDistance;
    if (!Cage || !Cage->HasPrisoner() || bGuarded || Cage->GetActiveRescuer() || !Kid().CanSolveCage() || Bot.IsClaimedByAnother(*Cage))
    {
        return false;
    }
    Stand = GetLockStand(*Cage);
    if (!Bot.Go(Stand, 45.f))
    {
        return false;
    }
    SetPlan(EPlan::Rescue, Cage, Now, 30.0);
    return true;
}

bool FHouseKidBrain::TryDisguise(const double Now)
{
    if (!Kid().GetDisguise()->CanDisguise() || Kid().GetDisguise()->GetCooldownRemaining() > 0.f)
    {
        return false;
    }
    TArray<AHouseProp*> Props;
    for (AHouseProp* Prop : UHouseWorldRegistry::Get<AHouseProp>(Bot.GetWorld()))
    {
        if (HouseBots::GetEarshot(Bot.GetFeet(), Prop->GetActorLocation()) < 1800.0 && Prop->Mesh && Prop->Mesh->Bounds.BoxExtent.GetMax() <= HouseDisguiseTuning::MaxHalfSize)
        {
            Props.Add(Prop);
        }
    }
    for (int32 Try = 0; Try < 3 && !Props.IsEmpty(); ++Try)
    {
        const int32 Pick = FMath::RandHelper(Props.Num());
        AHouseProp* Prop = Props[Pick];
        Props.RemoveAtSwap(Pick);
        if (TryPlan(EPlan::Disguise, *Prop, Prop->Mesh->Bounds.Origin, HouseDisguiseTuning::Reach - 20.f, Now)) { return true; }
    }
    return false;
}

void FHouseKidBrain::Choose(const double Now)
{
    AHouseHider& Self = Kid();
    UWorld* World = Bot.GetWorld();
    const AHouseGameState* Game = World->GetGameState<AHouseGameState>();
    const bool bHunt = Game->Round.Phase == EHousePhase::Hunt;
    const double Left = Game->Round.PhaseEndServerTime - Now;
    if (ScatterRoom.IsNone() && !IsBedtime() && TryScatter(Now))
    {
        return;
    }
    if (bHunt && TryRescue(Now))
    {
        return;
    }
    if (Game->MatchMode == EHouseMatchMode::CookieHeist && bHunt)
    {
        TArray<AHouseCookieJar*> Jars;
        for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(World))
        {
            if (AHouseCookieJar* Jar = Cast<AHouseCookieJar>(Pickup); Jar && Jar->IsAvailable()) { Jars.Add(Jar); }
        }
        const FVector Here = Bot.GetFeet();
        Jars.Sort([&](const AHouseCookieJar& A, const AHouseCookieJar& B) { return HouseBots::GetEarshot(Here, A.GetActorLocation()) < HouseBots::GetEarshot(Here, B.GetActorLocation()); });
        for (AHouseCookieJar* Jar : Jars)
        {
            if (TryPlan(EPlan::Steal, *Jar, Jar->GetInteractPoint(), HouseChaosTuning::PickupRange, Now)) { return; }
        }
    }
    if ((bHunt || Left < 25.0) && TryDisguise(Now))
    {
        return;
    }
    if (Self.bHasDecoy)
    {
        TArray<AHouseSpot*> Spots(UHouseWorldRegistry::Get<AHouseSpot>(World));
        Spots.RemoveAllSwap([&](const AHouseSpot* Spot) { return !Spot->CanEnter(Self) || HouseBots::GetEarshot(Bot.GetFeet(), Spot->GetActorLocation()) > 1500.0; });
        for (int32 Try = 0; Try < 2 && !Spots.IsEmpty(); ++Try)
        {
            AHouseSpot* Spot = Spots[FMath::RandHelper(Spots.Num())];
            if (TryPlan(EPlan::Decoy, *Spot, Spot->GetExitLocation() + FVector(0, 0, 30), 150.f, Now)) { return; }
        }
    }
    if (bHunt && Now >= NextBaitAt)
    {
        NextBaitAt = Now + FMath::FRandRange(20.f, 45.f);
        if (FMath::FRand() < Bot.GetSkill().BaitChance)
        {
            TArray<AHouseAppliance*> Appliances(UHouseWorldRegistry::Get<AHouseAppliance>(World));
            Appliances.RemoveAllSwap([&](const AHouseAppliance* Each) { return !Each->CanTurnOn() || HouseBots::GetEarshot(Bot.GetFeet(), Each->GetActorLocation()) > 2600.0; });
            for (int32 Try = 0; Try < 2 && !Appliances.IsEmpty(); ++Try)
            {
                AHouseAppliance* Appliance = Appliances[FMath::RandHelper(Appliances.Num())];
                if (TryPlan(EPlan::Bait, *Appliance, Appliance->GetInteractPoint(), HouseMischiefTuning::ApplianceRange, Now)) { return; }
            }
        }
    }
    if (!Self.bHasLegos && FMath::FRand() < 0.5f)
    {
        for (AHouseLegoBucket* Bucket : UHouseWorldRegistry::Get<AHouseLegoBucket>(World))
        {
            if (HouseBots::GetEarshot(Bot.GetFeet(), Bucket->GetActorLocation()) < 1700.0 &&
                TryPlan(EPlan::Grab, *Bucket, Bucket->GetInteractPoint(), HouseMischiefTuning::BucketRange, Now))
            {
                return;
            }
        }
    }
    // Before Mom is home there is time to look about; after that most of it is spent in a wardrobe.
    if ((bHunt ? !bJustOut && FMath::FRand() < 0.75f : Left < 14.0) && TryHide(Now, 2200.f))
    {
        return;
    }
    bJustOut = false;
    const TArray<HouseRooms::FRoom> Rooms = HouseRooms::GetAll();
    for (int32 Try = 0; Try < 4; ++Try)
    {
        FVector Floor;
        if (Bot.FindRandomFloor(Rooms[FMath::RandHelper(Rooms.Num())].Center, 350.f, Floor) && Bot.Go(Floor, 100.f))
        {
            Stand = Floor;
            SetPlan(EPlan::Wander, nullptr, Now, 12.0);
            return;
        }
    }
}

void FHouseKidBrain::Pursue(const double Now)
{
    AHouseHider& Self = Kid();
    if (Plan == EPlan::None)
    {
        return;
    }
    if (Now >= NextYeetAt && !Self.bUsedSabotage)
    {
        NextYeetAt = Now + 5.0;
        if (AHouseProp* Prop = Self.FindNearbyProp()) { Self.SabotageAuthority(Prop); }
    }
    const bool bOnFoot = Plan == EPlan::Scatter || Plan == EPlan::Wander;
    if (!bOnFoot && !Target.IsValid())
    {
        DropPlan();
        return;
    }
    if (Plan == EPlan::Rescue)
    {
        const AHouseCage* Cage = CastChecked<AHouseCage>(Target.Get());
        if (!Cage->HasPrisoner() || (Cage->GetActiveRescuer() && Cage->GetActiveRescuer() != &Self))
        {
            DropPlan();
            return;
        }
        // It may have to wait for the alarm to die down.
        if (AHouseCage::FindReachable(Self) == Cage && Bot.IsNear(Stand, 90.f) && Self.HandleInteractRequest(Target.Get(), 0.0))
        {
            return;
        }
    }
    if (!Bot.IsNear(Stand, 60.f) && !(bOnFoot && !Bot.IsGoing()))
    {
        if (!Bot.Go(Stand, bOnFoot ? 100.f : 40.f)) { DropPlan(); }
        return;
    }
    if (Plan == EPlan::Rescue)
    {
        return;
    }
    if (bOnFoot)
    {
        DropPlan();
        return;
    }
    AActor* Goal = Target.Get();
    if (Goal->IsA<AHouseBed>() && bCareful && GetSecondsSinceMom(Now) > 2.0 && (Self.GetTummy()->IsBreathless() || Self.GetTummy()->IsSmudged()))
    {
        // Deep breaths. There is time.
        Bot.Halt();
        return;
    }
    const EPlan Done = Plan;
    bool bWorked = false;
    if (Done == EPlan::Disguise)
    {
        bWorked = Self.GetDisguise()->Become(CastChecked<AHouseProp>(Goal));
        if (bWorked)
        {
            Self.GetDisguise()->SetLocked(true);
            DisguisedUntil = Now + FMath::FRandRange(18.f, 40.f);
        }
    }
    else if (Done == EPlan::Decoy)
    {
        bWorked = Self.PlaceDecoyAuthority(CastChecked<AHouseSpot>(Goal));
    }
    else
    {
        bWorked = Self.HandleInteractRequest(Goal, 0.0);
        if (bWorked && Done == EPlan::Hide) { HideUntil = Now + FMath::FRandRange(9.f, 19.f); }
    }
    if (!bWorked) { Bot.GiveUpOn(Goal->GetActorLocation(), 20.f); }
    if (Done == EPlan::Hide && bWorked)
    {
        Bot.Halt();
        return;
    }
    DropPlan();
}

void FHouseKidBrain::PickUpInPassing(const double Now)
{
    if (Now < NextPassingAt)
    {
        return;
    }
    NextPassingAt = Now + 0.3;
    AHouseHider& Self = Kid();
    const FVector Here = Self.GetActorLocation();
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(Bot.GetWorld()))
    {
        const bool bWanted = (Pickup->IsA<AHouseSugarCandy>() && !Self.IsSugarRushing()) || (Pickup->IsA<AHouseDecoy>() && !Self.bHasDecoy) || Pickup->IsA<AHouseEventPhone>();
        if (bWanted && Pickup->IsAvailable() && FVector::DistSquared(Here, Pickup->GetInteractPoint()) < FMath::Square(static_cast<double>(HouseChaosTuning::PickupRange)) &&
            Self.HandleInteractRequest(Pickup, 0.0))
        {
            return;
        }
    }
    if (Now >= NextSwitchAt && !IsInDanger(Now))
    {
        // Kids are harder to find in the dark.
        for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(Bot.GetWorld()))
        {
            const AHouseLightSwitch* Switch = Cast<AHouseLightSwitch>(Pickup);
            if (Switch && Switch->IsOn() && Self.UseMischief(Pickup))
            {
                NextSwitchAt = Now + FMath::FRandRange(35.f, 80.f);
                return;
            }
        }
    }
    if (!Self.bHasLegos)
    {
        for (AHouseLegoBucket* Bucket : UHouseWorldRegistry::Get<AHouseLegoBucket>(Bot.GetWorld()))
        {
            if (FVector::DistSquared(Here, Bucket->GetInteractPoint()) < FMath::Square(static_cast<double>(HouseMischiefTuning::BucketRange))) { Self.HandleInteractRequest(Bucket, 0.0); }
        }
    }
}

bool FHouseKidBrain::IsInDoorway() const
{
    const AHouseHider& Self = Kid();
    const FVector Here = Self.GetActorLocation();
    const FVector Right = Self.GetActorRightVector() * 115.0;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBotDoorway), false, &Self);
    return Self.GetWorld()->LineTraceTestByChannel(Here, Here + Right, ECC_Visibility, Query) &&
        Self.GetWorld()->LineTraceTestByChannel(Here, Here - Right, ECC_Visibility, Query);
}

void FHouseKidBrain::DropLegosIfUseful(const double Now)
{
    AHouseHider& Self = Kid();
    const double Away = GetThreatDistance();
    if (Self.CanDropLegos() && Now - ThreatSeenAt < 1.0 && Away < 1000.0 && (Away < 420.0 || IsInDoorway())) { Self.DropLegosAuthority(); }
}

void FHouseKidBrain::Steer(const double Now)
{
    AHouseHider& Self = Kid();
    if (Self.Detention != EHouseDetention::Free || Self.HideSpot || !Self.CanMoveNow())
    {
        return;
    }
    WatchForSlippers(Now);
    if (Plan == EPlan::Flee && Now - WatchedAt < 0.4 && GetThreatDistance() < 2000.0 && Self.GetCharacterMovement()->IsMovingOnGround() && !IsInDoorway())
    {
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Self.GetVelocity().GetSafeNormal2D());
        Self.AddMovementInput(Right, 0.75f * FMath::Sin(static_cast<float>(Now) * 4.6f + WeavePhase));
    }
}

void FHouseKidBrain::WatchForSlippers(const double Now)
{
    AHouseHider& Self = Kid();
    bool bComing = false;
    float Arrives = 0.f;
    FVector Path = FVector::ZeroVector;
    FVector Miss = FVector::ZeroVector;
    for (const AHouseSeeker* Seeker : UHouseWorldRegistry::Get<AHouseSeeker>(Bot.GetWorld()))
    {
        const AHouseSlipper* Slipper = Seeker->Slipper;
        if (!Slipper || !Slipper->bInFlight)
        {
            continue;
        }
        const FVector Velocity = Slipper->Projectile->Velocity;
        const FVector Gap = Self.GetActorLocation() - Slipper->GetActorLocation();
        const double Seconds = FVector::DotProduct(Gap, Velocity) / FMath::Max(1.0, Velocity.SizeSquared());
        const FVector Off = Gap + Self.GetVelocity() * Seconds - Velocity * Seconds;
        if (Seconds > 0.0 && Seconds < 1.0 && Off.SizeSquared2D() < FMath::Square(150.0) && FMath::Abs(Off.Z) < 170.0)
        {
            bComing = true;
            Arrives = static_cast<float>(Seconds);
            Path = Velocity.GetSafeNormal2D();
            Miss = Off;
        }
    }
    if (bComing && !bSlipperComing)
    {
        bWillDodge = FMath::FRand() < Bot.GetSkill().DodgeChance;
        DodgeAt = Now + Bot.GetSkill().RollReaction;
    }
    bSlipperComing = bComing;
    if (bComing && bWillDodge && Now >= DodgeAt && Arrives < 0.3f)
    {
        const FVector Side = FVector::CrossProduct(FVector::UpVector, Path);
        bWillDodge = !Self.DodgeRollAuthority(FVector::DotProduct(Side, Miss) >= 0.0 ? Side : -Side);
    }
}
