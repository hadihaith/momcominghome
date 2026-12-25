#include "HouseMomBrain.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseBed.h"
#include "HouseCage.h"
#include "HouseCookieHeist.h"
#include "HouseDisguise.h"
#include "HouseFootprints.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseLatchDoor.h"
#include "HouseMidnightSnack.h"
#include "HouseMischief.h"
#include "HouseNannyCam.h"
#include "HouseRulesConfig.h"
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
    constexpr double SightRange = 2700.0;
    /** From here she can tell a blanket that heaves from one that does not. */
    constexpr double BedSight = 1500.0;
    /** Cosine of half her field of view. */
    constexpr double SightCone = 0.45;
    constexpr double FeelsNearby = 170.0;
    constexpr double ForgetPreySeconds = 4.0;
    constexpr double SuspicionSeconds = 25.0;
    /** As wide as the slipper forgives; a throw meant to miss has to be further off. */
    constexpr float MagnetDegrees = 3.5f;

    float GetWeight(const EHouseNoise Noise)
    {
        switch (Noise)
        {
        case EHouseNoise::LockAlarm: return 1.f;
        case EHouseNoise::LockChime: case EHouseNoise::Sneeze: return 0.9f;
        case EHouseNoise::Crunch: case EHouseNoise::Rumble: return 0.85f;
        case EHouseNoise::Larder: return 0.72f;
        case EHouseNoise::CamPing: return 0.8f;
        case EHouseNoise::Phone: return 0.75f;
        case EHouseNoise::Fart: case EHouseNoise::Cry: return 0.7f;
        case EHouseNoise::Squeak: return 0.62f;
        case EHouseNoise::Tracks: return 0.6f;
        case EHouseNoise::Appliance: return 0.58f;
        case EHouseNoise::ToySqueak: return 0.4f;
        default: return 0.5f;
        }
    }
}

FHouseMomBrain::FHouseMomBrain(AHouseAIController& InBot) : FHouseBotBrain(InBot), Rooms(HouseRooms::GetAll())
{
    VisitedAt.Init(-100.0, Rooms.Num());
}

AHouseSeeker& FHouseMomBrain::Mom() const { return *CastChecked<AHouseSeeker>(Bot.GetPawn()); }

const TCHAR* FHouseMomBrain::GetPlanName() const
{
    static const TCHAR* const Names[] = {TEXT("NOTHING"), TEXT("PATROL"), TEXT("INVESTIGATE"), TEXT("SCAN"), TEXT("CHECK"), TEXT("CHASE"), TEXT("COLLECT"),
        TEXT("CARRY"), TEXT("DAZED"), TEXT("CHORE")};
    return Names[static_cast<int32>(Plan)];
}

int32 FHouseMomBrain::GetRoomsVisited() const
{
    return VisitedAt.FilterByPredicate([](const double At) { return At > 0.0; }).Num();
}

bool FHouseMomBrain::CanSee(const FVector& Point, const AActor& What, const double Range) const
{
    const FVector Eye = Mom().GetActorLocation() + FVector(0, 0, Mom().BaseEyeHeight);
    const FVector Way = Point - Eye;
    const double Away = Way.Size();
    return Away < Range && (Away < FeelsNearby + 90.0 || FVector::DotProduct(Way.GetSafeNormal2D(), Mom().GetControlRotation().Vector().GetSafeNormal2D()) > SightCone) &&
        Bot.HasClearView(Point, &What, Mom().Slipper);
}

void FHouseMomBrain::Look(const double Now)
{
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(Bot.GetWorld());
    const bool bBlackout = Chaos && Chaos->IsBlackout();
    const AHouseGameState* Game = Bot.GetWorld()->GetGameState<AHouseGameState>();
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(Bot.GetWorld()))
    {
        FSighting* Known = Sightings.FindByPredicate([Kid](const FSighting& Each) { return Each.Kid == Kid; });
        const bool bCaught = Kid->Detention == EHouseDetention::Carried || Kid->Detention == EHouseDetention::Caged;
        if (Kid->HideSpot)
        {
            // Whoever climbs in before her very eyes might as well have waved.
            if (Known && Now - Known->SeenAt < 0.45) { Suspect(*Kid->HideSpot, 1.f, Now); }
            if (Known) { Known->bVisible = false; }
            continue;
        }
        const double Range = SightRange * (bBlackout ? 0.4 : Game->IsRoomLit(HouseRooms::FindIndex(Kid->GetActorLocation())) ? 1.0 : 0.55);
        const bool bLamp = Kid->GetDisguise()->IsDisguised();
        // A lamp is a lamp until it walks.
        const double Reach = bLamp ? (Kid->GetVelocity().SizeSquared2D() > FMath::Square(60.0) ? Range * 0.5 : 0.0) : Range;
        const FVector Where = Kid->GetActorLocation();
        const bool bVisible = !bCaught && !Kid->IsRidingChute() && Reach > 0.0 && (CanSee(Where + FVector(0, 0, 30), *Kid, Reach) || CanSee(Where, *Kid, Reach * 0.6));
        if (!bVisible)
        {
            if (Known) { Known->bVisible = false; }
            continue;
        }
        if (!Known)
        {
            Known = &Sightings.AddDefaulted_GetRef();
            Known->Kid = Kid;
        }
        if (!Known->bVisible && Now - Known->SeenAt > 0.8) { Known->SeenSince = Now; }
        Known->bVisible = true;
        Known->SeenAt = Now;
        Known->Where = Where;
        Known->Velocity = Kid->GetVelocity();
        Known->bAtLock = AHouseCage::FindActiveFor(*Kid) != nullptr;
    }
    Sightings.RemoveAllSwap([Now](const FSighting& Each) { return !Each.Kid.IsValid() || Now - Each.SeenAt > 30.0; });
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(Bot.GetWorld()))
    {
        // Something with a face is sitting in there, very, very still.
        if (Spot->GetDecoy() && CanSee(Spot->GetExitLocation() + FVector(0, 0, 45), *Spot, 1000.0)) { Suspect(*Spot, 0.8f, Now); }
    }
    LookAtBeds(Now);
}

void FHouseMomBrain::LookAtBeds(const double Now)
{
    const AHouseGameState* Game = Bot.GetWorld()->GetGameState<AHouseGameState>();
    const bool bLate = UHouseMidnightSnackRules::IsQuotaMet(Bot.GetWorld());
    const FVector Eyes = Mom().GetActorLocation();
    const int32 Here = HouseRooms::FindIndex(Eyes);
    TArray<AHouseBed*, TInlineAllocator<8>> Quiet;
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(Bot.GetWorld()))
    {
        AHouseBed* Bed = Cast<AHouseBed>(Spot);
        // A look from the door does not count.
        if (Bed && Bed->IsOpen() && HouseRooms::FindIndex(Bed->GetActorLocation()) == Here && FVector::Dist2D(Bed->GetActorLocation(), Eyes) < 800.0)
        {
            NextBedRoundAt = Now + (bLate ? FMath::FRandRange(6.f, 12.f) : FMath::FRandRange(20.f, 32.f));
        }
        const AHouseHider* Sleeper = Bed && Bed->IsOpen() && Bed->GetRestRemaining() <= 0.f ? Bed->GetOccupant() : nullptr;
        if (!Sleeper)
        {
            continue;
        }
        const double Range = BedSight * (Game->IsRoomLit(HouseRooms::FindIndex(Bed->GetActorLocation())) ? 1.0 : 0.4);
        const FVector Pillow = Bed->GetPromptLocation();
        const bool bLooksRound = Now < LookRoundUntil && FVector::DistSquared(Pillow, Eyes) < FMath::Square(Range);
        const auto Sees = [&](const AActor& What) { return CanSee(Pillow, What, Range) || (bLooksRound && Bot.HasClearView(Pillow, &What, Mom().Slipper)); };
        if (!Sees(*Sleeper) && !Sees(*Bed))
        {
            continue;
        }
        // Only what shows: she has to have heard a rumble to know of it.
        const UHouseTummyComponent& Tummy = *Sleeper->GetTummy();
        if (Tummy.IsPanting() || Tummy.IsSockOut() || Tummy.IsSmudged() || Tummy.GetSnack() != EHouseSnack::None) { Suspect(*Bed, 0.95f, Now); }
        else { Quiet.Add(Bed); }
    }
    if (!Quiet.IsEmpty() && Now >= NextHunchAt)
    {
        // Every so often, and more often once the refrigerator is empty.
        NextHunchAt = Now + (bLate ? FMath::FRandRange(5.f, 9.f) : FMath::FRandRange(11.f, 20.f));
        Suspect(*Quiet[FMath::RandHelper(Quiet.Num())], 0.5f, Now);
    }
}

void FHouseMomBrain::Listen(const double Now)
{
    if (Now < NextListenAt)
    {
        return;
    }
    NextListenAt = Now + 0.5;
    UWorld* World = Bot.GetWorld();
    const FVector Here = Mom().GetActorLocation();
    const auto HearIf = [&](const bool bSounds, AActor& Source, const FVector& Where, const EHouseNoise Noise)
    {
        if (bSounds && HouseBots::GetEarshot(Here, Where) < HouseBots::GetReach(Noise)) { Hear({Noise, Where, &Source}, Now); }
    };
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(World))
    {
        HearIf(Kid->Detention == EHouseDetention::Free && !Kid->HideSpot && !Kid->bIsCrouched && Kid->GetCharacterMovement()->IsMovingOnGround() &&
            Kid->GetVelocity().SizeSquared2D() > FMath::Square(330.0), *Kid, Kid->GetActorLocation(), EHouseNoise::Footsteps);
    }
    const UHouseFootprints* Prints = UHouseFootprints::Get(World);
    const FHouseFootprint* Track = Prints ? Prints->FindFreshest(LastTrackAt, [this](const FVector& Place)
        { return CanSee(Place + FVector(0, 0, 12), Mom(), HouseFootprintTuning::TrackRange); }) : nullptr;
    if (Track)
    {
        LastTrackAt = Track->At;
        Hear({EHouseNoise::Tracks, Track->Place + Track->Forward * 200.0, nullptr}, Now);
    }
    for (AHouseAppliance* Appliance : UHouseWorldRegistry::Get<AHouseAppliance>(World))
    {
        HearIf(Appliance->IsRunning(), *Appliance, Appliance->GetInteractPoint(), EHouseNoise::Appliance);
    }
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(World))
    {
        if (const AHouseCookieJar* Jar = Cast<AHouseCookieJar>(Pickup)) { HearIf(Jar->GetHolder() != nullptr, *Pickup, Pickup->GetInteractPoint(), EHouseNoise::Crunch); }
        if (const AHouseNannyCam* Cam = Cast<AHouseNannyCam>(Pickup); Cam && Cam->IsStickered() && Now >= NextChoreAt && !Chore.IsValid()) { Chore = Cast<AHouseFixture>(Pickup); }
        if (Pickup->IsA<AHouseEventPhone>()) { HearIf(Pickup->IsAvailable(), *Pickup, Pickup->GetInteractPoint(), EHouseNoise::Phone); }
    }
}

bool FHouseMomBrain::NeedsDoing(const AHouseFixture& Fixture, const double Now) const
{
    if (!Fixture.GetMomPrompt(Mom()))
    {
        return false;
    }
    if (const AHouseNannyCam* Cam = Cast<AHouseNannyCam>(&Fixture))
    {
        return Cam->IsStickered();
    }
    if (const AHouseLightSwitch* Switch = Cast<AHouseLightSwitch>(&Fixture))
    {
        return !Switch->IsOn() && Switch->GetRoom() == HouseRooms::FindIndex(Mom().GetActorLocation());
    }
    const AHouseLatchDoor* Door = Cast<AHouseLatchDoor>(&Fixture);
    double Distance = 0.0;
    return Door && !Door->IsLatched() && Now >= NextLatchAt && Door->IsInReach(Mom(), 0.f, Distance) &&
        AHouseLatchDoor::GetAll(Bot.GetWorld()).FilterByPredicate([](const AHouseLatchDoor* Each) { return Each->IsLatched(); }).Num() < HouseLatchTuning::MaxLatched;
}

bool FHouseMomBrain::ThinkChore(const double Now)
{
    AHouseSeeker& Self = Mom();
    const auto Stop = [&]
    {
        Chore.Reset();
        if (Plan == EPlan::Chore) { Plan = EPlan::None; }
        return false;
    };
    if (Now < NextChoreAt || !Self.HasHandsFree())
    {
        return Stop();
    }
    if (Chore.IsValid() && (!NeedsDoing(*Chore, Now) || Bot.HasGivenUpOn(Chore->GetInteractPoint()))) { Stop(); }
    if (!Chore.IsValid())
    {
        for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(Bot.GetWorld()))
        {
            AHouseFixture* Fixture = Cast<AHouseFixture>(Pickup);
            if (Fixture && NeedsDoing(*Fixture, Now) && !Bot.HasGivenUpOn(Fixture->GetInteractPoint()) &&
                HouseBots::GetEarshot(Self.GetActorLocation(), Fixture->GetInteractPoint()) < 1100.0)
            {
                Chore = Fixture;
                break;
            }
        }
    }
    if (!Chore.IsValid())
    {
        return Stop();
    }
    AHouseFixture* Fixture = Chore.Get();
    const FVector Point = Fixture->GetInteractPoint();
    double Distance = 0.0;
    if (Fixture->IsInReach(Self, 0.f, Distance))
    {
        Bot.Halt();
        Bot.LookAt(Point, 420.f);
        if (Bot.GetLookError() < 25.f)
        {
            if (Fixture->IsA<AHouseLatchDoor>()) { NextLatchAt = Now + FMath::FRandRange(30.f, 60.f); }
            if (!Self.UseFixture(Fixture)) { Bot.GiveUpOn(Point, 20.f); }
            // She came for the room, not for its switch.
            if (Fixture->IsA<AHouseLightSwitch>())
            {
                Room = INDEX_NONE;
                LookRoundUntil = Now + 1.0;
            }
            NextChoreAt = Now + 4.0;
            Bot.LookAhead();
            return Stop();
        }
        Plan = EPlan::Chore;
        return true;
    }
    if (Plan != EPlan::Chore || !Bot.IsGoing())
    {
        FVector Floor;
        if (!Bot.FindStand(Point, *Fixture, HouseFixtureTuning::MomRange - 25.f, Floor) || Bot.IsNear(Floor, 40.f) || !Bot.Go(Floor, 30.f))
        {
            Bot.GiveUpOn(Point, 30.f);
            return Stop();
        }
        Plan = EPlan::Chore;
        Bot.LookAhead();
    }
    return true;
}

bool FHouseMomBrain::FindCamPoint(const FVector& Prize)
{
    const AHouseSeeker& Self = Mom();
    const FVector Eye = Self.GetPawnViewLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBotCam), false, &Self);
    if (Self.Slipper) { Query.AddIgnoredActor(Self.Slipper); }
    double BestScore = 0.55;
    for (double Yaw = 0.0; Yaw < 360.0; Yaw += 30.0)
    {
        for (const double Pitch : {-14.0, 4.0, 18.0})
        {
            const FVector Way = FRotator(Pitch, Yaw, 0).Vector();
            FHitResult Hit;
            FHouseCamMount Mount;
            if (!Bot.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Way * HouseNannyCamTuning::PlaceRange, ECC_Visibility, Query) ||
                !AHouseNannyCam::FindMount(Self, Hit.ImpactPoint, Way, 0.f, Mount))
            {
                continue;
            }
            // The best view is of what the kids are after, from high up and not too far away.
            const FVector ToPrize = Prize - Mount.Place;
            const double Score = FVector::DotProduct(Mount.Facing.Vector().GetSafeNormal2D(), ToPrize.GetSafeNormal2D()) + (Mount.Place.Z - Self.GetActorLocation().Z) / 900.0;
            if (Score > BestScore && ToPrize.SizeSquared2D() < FMath::Square(HouseNannyCamTuning::SightRange))
            {
                BestScore = Score;
                CamPoint = Hit.ImpactPoint;
                CamAim = Way;
            }
        }
    }
    return BestScore > 0.55;
}

bool FHouseMomBrain::ThinkCam(const double Now)
{
    using namespace HouseNannyCamTuning;
    AHouseSeeker& Self = Mom();
    if (CamDueAt > 0.0)
    {
        if (Now < CamDueAt)
        {
            return true;
        }
        CamDueAt = 0.0;
        FHouseCamMount Mount;
        if (AHouseNannyCam::FindMount(Self, CamPoint, CamAim, HouseMischiefTuning::ServerRangeSlack, Mount)) { AHouseNannyCam::Place(Self, Mount); }
        Bot.LookAhead();
        Plan = EPlan::None;
        return false;
    }
    if (Now < NextCamAt || !Self.HasHandsFree())
    {
        return false;
    }
    NextCamAt = Now + 0.5;
    const auto Cams = AHouseNannyCam::GetActive(Bot.GetWorld());
    if (Cams.Num() >= MaxActiveCams)
    {
        return false;
    }
    TArray<FVector, TInlineAllocator<2>> Prizes;
    if (const AHouseCage* Cage = AHouseCage::FindAny(Bot.GetWorld())) { Prizes.Add(Cage->GetActorLocation()); }
    if (const HouseRooms::FRoom* Kitchen = Rooms.FindByPredicate([](const HouseRooms::FRoom& Each) { return FCString::Strcmp(Each.Name, TEXT("KITCHEN")) == 0; }))
    {
        Prizes.Add(Kitchen->Center);
    }
    for (const FVector& Prize : Prizes)
    {
        const bool bWatched = Cams.ContainsByPredicate([&Prize](const AHouseNannyCam* Cam) { return FVector::DistSquared2D(Cam->GetActorLocation(), Prize) < FMath::Square(HouseNannyCamTuning::SightRange); });
        if (!bWatched && HouseBots::GetEarshot(Self.GetActorLocation(), Prize) < HouseNannyCamTuning::SightRange && FindCamPoint(Prize))
        {
            Plan = EPlan::Chore;
            CamDueAt = Now + 0.7;
            Bot.Halt();
            Bot.LookAt(CamPoint, 420.f);
            return true;
        }
    }
    return false;
}

void FHouseMomBrain::Suspect(AHouseSpot& Spot, const float Weight, const double Now)
{
    FSuspicion* Known = Suspicions.FindByPredicate([&Spot](const FSuspicion& Each) { return Each.Spot == &Spot; });
    if (!Known)
    {
        Known = &Suspicions.AddDefaulted_GetRef();
        Known->Spot = &Spot;
    }
    Known->Weight = FMath::Max(Known->Weight, Weight);
    Known->Until = Now + SuspicionSeconds;
}

void FHouseMomBrain::Hear(const FHouseNoise& Noise, const double Now)
{
    const AHouseHider* Kid = Cast<AHouseHider>(Noise.Source.Get());
    if (Kid && (Kid == Mom().CarriedKid || Kid->Detention == EHouseDetention::Caged || Kid->Detention == EHouseDetention::Downed))
    {
        return;
    }
    if (Noise.Kind == EHouseNoise::ToySqueak && Now < NextToyAt)
    {
        return;
    }
    const double Away = HouseBots::GetEarshot(Mom().GetActorLocation(), Noise.Where);
    // Close by, she can tell which wardrobe it was. From further off she knows the room.
    if (AHouseSpot* Spot = Cast<AHouseSpot>(Noise.Source.Get()); Spot && Away < 750.0) { Suspect(*Spot, GetWeight(Noise.Kind), Now); }
    const float Weight = GetWeight(Noise.Kind) * static_cast<float>(1.0 - 0.35 * FMath::Min(1.0, Away / HouseBots::GetReach(Noise.Kind)));
    if (bHasLead && Lead.Source == Noise.Source && Lead.Kind == Noise.Kind)
    {
        LeadAt = Now;
        if (Noise.Kind != EHouseNoise::Footsteps && Noise.Kind != EHouseNoise::Tracks && Noise.Kind != EHouseNoise::CamPing) { return; }
    }
    else if (bHasLead && Weight <= LeadWeight * (Now - LeadAt > 6.0 ? 0.6f : 1.f))
    {
        return;
    }
    Lead = Noise;
    LeadWeight = Weight;
    LeadAt = Now;
    bHasLead = true;
    if (Noise.Kind == EHouseNoise::ToySqueak) { NextToyAt = Now + HousePlaypenToyTuning::CuriositySeconds; }
    const bool bPlain = Noise.Kind == EHouseNoise::Appliance || Noise.Kind == EHouseNoise::Phone || Noise.Kind == EHouseNoise::LockAlarm ||
        Noise.Kind == EHouseNoise::LockChime || Noise.Kind == EHouseNoise::Crunch || Noise.Kind == EHouseNoise::CamPing || Noise.Kind == EHouseNoise::Tracks;
    if (!bPlain)
    {
        const double Blur = Bot.GetSkill().HearingBlur * FMath::Clamp(Away / 900.0, 0.3, 1.5);
        Lead.Where += FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(0.0, Blur);
    }
}

FHouseMomBrain::FSighting* FHouseMomBrain::PickPrey(const double Now)
{
    FSighting* Best = nullptr;
    double BestScore = UE_DOUBLE_BIG_NUMBER;
    const FVector Here = Mom().GetActorLocation();
    for (FSighting& Each : Sightings)
    {
        const AHouseHider* Kid = Each.Kid.Get();
        if (!Kid || Kid->Detention != EHouseDetention::Free || Kid->HideSpot || Now - Each.SeenAt > ForgetPreySeconds)
        {
            continue;
        }
        const double Score = HouseBots::GetEarshot(Here, Each.Where) + (Now - Each.SeenAt) * 500.0 - (Each.bAtLock ? 2000.0 : 0.0) + (Kid->HasJailbreakGrace() ? 900.0 : 0.0);
        if (Score < BestScore)
        {
            Best = &Each;
            BestScore = Score;
        }
    }
    return Best;
}

AHouseHider* FHouseMomBrain::FindKnownDowned() const
{
    AHouseHider* Best = nullptr;
    double Nearest = UE_DOUBLE_BIG_NUMBER;
    for (const FSighting& Each : Sightings)
    {
        AHouseHider* Kid = Each.Kid.Get();
        const double Away = Kid ? HouseBots::GetEarshot(Mom().GetActorLocation(), Kid->GetActorLocation()) : 0.0;
        if (Kid && Kid->Detention == EHouseDetention::Downed && Away < Nearest && !Bot.HasGivenUpOn(Kid->GetActorLocation()))
        {
            Best = Kid;
            Nearest = Away;
        }
    }
    return Best;
}

void FHouseMomBrain::Think(const double Now)
{
    AHouseSeeker& Self = Mom();
    if (Self.bPassedOut || !Self.CanMoveNow())
    {
        StopAiming();
        if (Self.bPassedOut) { Plan = EPlan::Dazed; }
        return;
    }
    if (Plan == EPlan::Dazed) { Plan = EPlan::None; }
    Look(Now);
    Listen(Now);
    Suspicions.RemoveAllSwap([Now](const FSuspicion& Each) { return !Each.Spot.IsValid() || Now > Each.Until; });
    if (bHasLead && Now - LeadAt > 14.0) { bHasLead = false; }
    const FName Inside = HouseRooms::Find(Self.GetActorLocation()).Name;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        if (Inside == Rooms[Index].Name) { VisitedAt[Index] = Now; }
    }

    if (ThinkCarry(Now))
    {
        return;
    }
    FSighting* Prey = PickPrey(Now);
    // A kid on the floor will keep. One at the lock will not.
    const bool bJailbreak = Prey && Prey->bAtLock && Prey->bVisible;
    if (!bJailbreak && ThinkCollect(Now))
    {
        return;
    }
    if (Prey)
    {
        CamDueAt = 0.0;
        Chase(*Prey, Now);
        return;
    }
    if (Plan == EPlan::Chase)
    {
        // Lost. Somewhere around here, though.
        Plan = EPlan::None;
        Bot.Halt();
        BeginScan(Now, Bot.GetSkill().ScanSeconds);
    }
    if (AActor* Pillow = bAiming ? nullptr : FindDummy(Now); Pillow && Now >= NextThrowAt && Self.IsSlipperReady(Now))
    {
        Bot.Halt();
        StartAiming(*Pillow, Now);
    }
    if (bAiming)
    {
        return;
    }
    if (ThinkDummy(Now) || ThinkCheck(Now) || ThinkInvestigate(Now) || ThinkCam(Now) || ThinkChore(Now))
    {
        return;
    }
    if (Plan == EPlan::Scan)
    {
        ThinkScan(Now);
        return;
    }
    Patrol(Now);
}

bool FHouseMomBrain::ThinkCarry(const double Now)
{
    AHouseSeeker& Self = Mom();
    AHouseCage* Cage = AHouseCage::FindAny(Bot.GetWorld());
    if (!Self.CarriedKid || !Cage)
    {
        return false;
    }
    if (Plan != EPlan::Carry)
    {
        Plan = EPlan::Carry;
        StopAiming();
        Bot.LookAhead();
        Stand = Cage->GetActorTransform().TransformPosition(FVector(300, 0, 0));
        Bot.FindFloor(Stand, FVector(120, 120, 250), Stand);
    }
    if (AHouseCage::FindReachable(Self))
    {
        Bot.Halt();
        Self.HandleCarryInteraction();
        return true;
    }
    Bot.Go(Stand, 40.f);
    return true;
}

bool FHouseMomBrain::ThinkCollect(const double Now)
{
    AHouseSeeker& Self = Mom();
    AHouseHider* Downed = Self.CanCarry() ? FindKnownDowned() : nullptr;
    if (!Downed)
    {
        if (Plan == EPlan::Collect) { Plan = EPlan::None; }
        return false;
    }
    Plan = EPlan::Collect;
    StopAiming();
    Bot.LookAt(Downed->GetActorLocation());
    if (Self.FindDownedKid())
    {
        Bot.Halt();
        Self.HandleCarryInteraction();
        return true;
    }
    FVector Floor;
    if (!Bot.FindFloor(Downed->GetActorLocation(), FVector(160, 160, 260), Floor) || !Bot.Go(Floor, 60.f))
    {
        Bot.GiveUpOn(Downed->GetActorLocation(), 6.f);
        return false;
    }
    return true;
}

void FHouseMomBrain::Chase(FSighting& Prey, const double Now)
{
    AHouseSeeker& Self = Mom();
    const FHouseBotSkill& Skill = Bot.GetSkill();
    Plan = EPlan::Chase;
    const double Away = FVector::Distance(Self.GetActorLocation(), Prey.Where);
    const AHouseHider* Kid = Prey.Kid.Get();
    if (Prey.bVisible)
    {
        if (!bAiming && Now >= NextThrowAt && Now - Prey.SeenSince >= Skill.ThrowReaction && Away < Skill.ThrowRange && !Kid->HasJailbreakGrace() && Self.IsSlipperReady(Now))
        {
            StartAiming(*Prey.Kid, Now);
        }
        if (!bAiming) { Bot.LookAt(Prey.Where); }
    }
    else if (!bAiming)
    {
        Bot.LookAhead();
    }
    // As close as she likes to be, once she can see them.
    if (Prey.bVisible && Away < 330.0)
    {
        Bot.Halt();
        return;
    }
    const FVector Ahead = Prey.Where + Prey.Velocity.GetClampedToMaxSize2D(520.0) * (Prey.bVisible ? 0.25 : 0.9);
    FVector Floor;
    if (!Bot.IsGoing() || FVector::DistSquared(Ahead, Stand) > FMath::Square(140.0))
    {
        Stand = Ahead;
        if (!Bot.FindFloor(Ahead, FVector(170, 170, 260), Floor) || !Bot.Go(Floor, 90.f))
        {
            // Up a tree, or on top of the fridge.
            if (!Prey.bVisible) { Prey.SeenAt = Now - ForgetPreySeconds - 1.0; }
        }
    }
    if (!Prey.bVisible && !Bot.IsGoing()) { Prey.SeenAt = Now - ForgetPreySeconds - 1.0; }
}

AActor* FHouseMomBrain::FindDummy(const double Now) const
{
    const TArray<AHouseSpot*> Spots(UHouseWorldRegistry::Get<AHouseSpot>(Bot.GetWorld()));
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(Bot.GetWorld()))
    {
        const AHouseDecoy* Decoy = Cast<AHouseDecoy>(Pickup);
        if (Decoy && Decoy->IsPlaced() && !Decoy->IsPopped() && !Spots.ContainsByPredicate([Decoy](const AHouseSpot* Spot) { return Spot->GetDecoy() == Decoy; }) &&
            CanSee(Decoy->GetActorLocation() + FVector(0, 0, 45), *Decoy, FMath::Min(1400.f, Bot.GetSkill().ThrowRange)))
        {
            return Pickup;
        }
    }
    return nullptr;
}

AActor* FHouseMomBrain::GuessProp(const FVector& Around) const
{
    AActor* Best = nullptr;
    double Nearest = FMath::Square(420.0);
    const auto Consider = [&](AActor& Actor, const FVector& Where)
    {
        const double Away = FVector::DistSquared(Where, Around);
        if (Away < Nearest && CanSee(Where, Actor, 1500.0))
        {
            Nearest = Away;
            Best = &Actor;
        }
    };
    for (AHouseProp* Prop : UHouseWorldRegistry::Get<AHouseProp>(Bot.GetWorld()))
    {
        if (Prop->Mesh && Prop->Mesh->Bounds.BoxExtent.GetMax() <= HouseDisguiseTuning::MaxHalfSize) { Consider(*Prop, Prop->Mesh->Bounds.Origin); }
    }
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(Bot.GetWorld()))
    {
        if (Kid->GetDisguise()->IsDisguised()) { Consider(*Kid, Kid->GetActorLocation()); }
    }
    return Best;
}

bool FHouseMomBrain::ThinkCheck(const double Now)
{
    AHouseSeeker& Self = Mom();
    FSuspicion* Best = nullptr;
    double BestScore = 0.0;
    for (FSuspicion& Each : Suspicions)
    {
        const AHouseBed* Bed = Cast<AHouseBed>(Each.Spot.Get());
        if (!Each.Spot->IsOpen() || (Bed && Bed->GetRestRemaining() > 0.f)) { continue; }
        const double Away = HouseBots::GetEarshot(Self.GetActorLocation(), Each.Spot->GetActorLocation());
        const double Score = Each.Weight / (1.0 + Away / 900.0);
        if (Score > BestScore && !Bot.HasGivenUpOn(Each.Spot->GetActorLocation()))
        {
            Best = &Each;
            BestScore = Score;
        }
    }
    if (!Best)
    {
        if (Plan == EPlan::Check) { Plan = EPlan::None; }
        return false;
    }
    AHouseSpot* Spot = Best->Spot.Get();
    if (const int32 Inside = HouseRooms::FindIndex(Self.GetActorLocation()); Spot->IsBed() && Inside == HouseRooms::FindIndex(Spot->GetActorLocation()) &&
        !Bot.GetWorld()->GetGameState<AHouseGameState>()->IsRoomLit(Inside) && ThinkChore(Now))
    {
        // Lights on first. Then let us see that face.
        return true;
    }
    Plan = EPlan::Check;
    const FVector Door = Spot->GetExitLocation();
    double Distance = 0.0;
    if (Self.CanReachSpot(*Spot, 0.f, Distance))
    {
        Bot.Halt();
        Bot.LookAt(Spot->GetActorLocation(), 540.f);
        if (Self.HandleCheckSpotRequest(Spot))
        {
            Suspicions.RemoveAllSwap([Spot](const FSuspicion& Each) { return Each.Spot == Spot; });
            if (bHasLead && FVector::DistSquared(Lead.Where, Door) < FMath::Square(700.0)) { bHasLead = false; }
        }
        return true;
    }
    Bot.LookAhead();
    if (Bot.IsGoing() && FVector::DistSquared(Stand, Door) < 1.0)
    {
        return true;
    }
    Stand = Door;
    FVector Floor;
    if (!Bot.FindStand(Spot->IsBed() ? Spot->GetHoldPoint(Self.GetActorLocation()) : Door + FVector(0, 0, 45), *Spot, Spot->IsBed() ? 250.f : 230.f, Floor) || Bot.IsNear(Floor, 45.f) || !Bot.Go(Floor, 35.f))
    {
        Bot.GiveUpOn(Spot->GetActorLocation(), 20.f);
        Plan = EPlan::None;
        return false;
    }
    return true;
}

bool FHouseMomBrain::ThinkDummy(const double Now)
{
    if (Dummy.IsExplicitlyNull())
    {
        return false;
    }
    FVector Floor;
    if (!Dummy.IsValid() || !Dummy->IsPlaced() || Dummy->IsPopped() || Now > DummyUntil ||
        !Bot.FindFloor(Dummy->GetActorLocation(), FVector(220, 220, 260), Floor) || !Bot.Go(Floor, 260.f))
    {
        Dummy.Reset();
        Bot.LookAhead();
        return false;
    }
    Plan = EPlan::Investigate;
    Stand = Floor;
    Bot.LookAt(Dummy->GetActorLocation() + FVector(0, 0, 45), 420.f);
    return true;
}

bool FHouseMomBrain::ThinkInvestigate(const double Now)
{
    AHouseSeeker& Self = Mom();
    if (!bHasLead)
    {
        if (Plan == EPlan::Investigate) { Plan = EPlan::None; }
        return false;
    }
    if (Plan != EPlan::Investigate || FVector::DistSquared(Stand, Lead.Where) > FMath::Square(60.0))
    {
        Plan = EPlan::Investigate;
        Stand = Lead.Where;
        PlanUntil = Now + 16.0;
        FVector Floor;
        const AActor* Source = Lead.Source.Get();
        const bool bDevice = Lead.Kind == EHouseNoise::Appliance || (Lead.Kind == EHouseNoise::Phone && Source);
        const bool bFound = bDevice && Source ? Bot.FindStand(Lead.Where, *Source, HouseMischiefTuning::ApplianceRange, Floor) : Bot.FindFloor(Lead.Where, FVector(220, 220, 260), Floor);
        if (!bFound || !Bot.Go(Floor, bDevice ? 40.f : 110.f))
        {
            bHasLead = false;
            Plan = EPlan::None;
            return false;
        }
        Bot.LookAhead();
    }
    AHouseAppliance* Noisy = Cast<AHouseAppliance>(Lead.Source.Get());
    AHouseEventPhone* Phone = Cast<AHouseEventPhone>(Lead.Source.Get());
    const bool bDealtWith = (Noisy && Self.SilenceAppliance(Noisy)) || (Phone && Self.AnswerPhone(Phone));
    // Somebody picked up, or it ran down by itself.
    const bool bOver = (Noisy && !Noisy->IsRunning()) || (Phone && !Phone->IsAvailable());
    if (Bot.IsGoing() && !bDealtWith && !bOver && Now < PlanUntil)
    {
        return true;
    }
    Bot.Halt();
    const FHouseNoise Heard = Lead;
    // Answering the phone gives her somewhere new to be.
    if (!bDealtWith || !Phone || !bHasLead || Lead.Source.IsValid()) { bHasLead = false; }
    const bool bFromSpot = Cast<AHouseSpot>(Heard.Source.Get()) != nullptr;
    if (bFromSpot || Heard.Kind == EHouseNoise::Footsteps || Heard.Kind == EHouseNoise::Squeak)
    {
        const AHouseGameState* Game = Bot.GetWorld()->GetGameState<AHouseGameState>();
        if (Game->MatchMode == EHouseMatchMode::ToyPropHunt && Heard.Kind == EHouseNoise::Squeak && Now >= NextThrowAt && Self.IsSlipperReady(Now))
        {
            if (AActor* Prop = GuessProp(Heard.Where))
            {
                StartAiming(*Prop, Now);
                Plan = EPlan::None;
                return true;
            }
        }
        // It came from hereabouts, so whatever is hereabouts gets looked into.
        TArray<AHouseSpot*> Spots(UHouseWorldRegistry::Get<AHouseSpot>(Bot.GetWorld()));
        Spots.RemoveAllSwap([&](const AHouseSpot* Spot) { return HouseBots::GetEarshot(Spot->GetActorLocation(), Heard.Where) > 600.0; });
        Spots.Sort([&](const AHouseSpot& A, const AHouseSpot& B) { return FVector::DistSquared(A.GetActorLocation(), Heard.Where) < FVector::DistSquared(B.GetActorLocation(), Heard.Where); });
        const int32 Worth = bFromSpot ? 2 : FMath::FRand() < 0.35f ? 1 : 0;
        for (int32 Index = 0; Index < FMath::Min(Worth, Spots.Num()); ++Index) { Suspect(*Spots[Index], 0.6f - 0.1f * Index, Now); }
    }
    BeginScan(Now, Bot.GetSkill().ScanSeconds);
    return true;
}

void FHouseMomBrain::BeginScan(const double Now, const float Seconds)
{
    Plan = EPlan::Scan;
    ScanStarted = Now;
    ScanUntil = Now + Seconds;
    ScanYaw = Mom().GetControlRotation().Yaw;
}

void FHouseMomBrain::ThinkScan(const double Now)
{
    if (Now >= ScanUntil)
    {
        Plan = EPlan::None;
        Bot.LookAhead();
        return;
    }
    const float Share = static_cast<float>((Now - ScanStarted) / FMath::Max(0.1, ScanUntil - ScanStarted));
    const FVector Way = FRotator(0, ScanYaw + 130.f * FMath::Sin(Share * UE_TWO_PI), 0).Vector();
    Bot.LookAt(Mom().GetActorLocation() + FVector(0, 0, 40) + Way * 600.0, 420.f);
}

void FHouseMomBrain::Patrol(const double Now)
{
    AHouseSeeker& Self = Mom();
    if (Plan == EPlan::Patrol && Bot.IsGoing() && Now < PlanUntil)
    {
        return;
    }
    if (Plan == EPlan::Patrol)
    {
        LastRoom = Room;
        Bot.Halt();
        BeginScan(Now, Bot.GetSkill().ScanSeconds);
        return;
    }
    UWorld* World = Bot.GetWorld();
    TArray<FVector> Prizes, Beds;
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(World))
    {
        const AHouseCookieJar* Jar = Cast<AHouseCookieJar>(Pickup);
        if (Jar && !Jar->IsStolen() && Jar->IsCool()) { Prizes.Add(Pickup->GetActorLocation()); }
    }
    if (const AHouseCage* Cage = AHouseCage::FindAny(World); Cage && Cage->HasPrisoner()) { Prizes.Add(Cage->GetActorLocation()); }
    if (HouseMatch::IsMode(World, EHouseMatchMode::MidnightSnack))
    {
        // The two places a kid can be on a night like this. Every so often it has to be upstairs, whatever goes on in the kitchen.
        for (const AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(World))
        {
            if (Spot->IsBed()) { (Now >= NextBedRoundAt ? Beds : Prizes).Add(Spot->GetActorLocation()); }
        }
        if (const HouseRooms::FRoom* Kitchen = Rooms.FindByPredicate([](const HouseRooms::FRoom& Each) { return FCString::Strcmp(Each.Name, TEXT("KITCHEN")) == 0; });
            Kitchen && !UHouseMidnightSnackRules::IsQuotaMet(World))
        {
            Prizes.Add(Kitchen->Center);
        }
    }

    TArray<TPair<double, int32>> Order;
    for (int32 Index = 0; Index < Rooms.Num(); ++Index)
    {
        if (Index == LastRoom || Index == Room)
        {
            continue;
        }
        const auto IsHere = [&](const FVector& Prize) { return Rooms[Index].Plan.IsInside(FVector2D(Prize)) && FMath::Abs(Prize.Z - Rooms[Index].Center.Z) < 400.0; };
        const double Worth = Beds.ContainsByPredicate(IsHere) ? 40.0 : Prizes.ContainsByPredicate(IsHere) ? 2.4 : 1.0;
        const double Idle = FMath::Min(Now - VisitedAt[Index], 90.0);
        const double Away = HouseBots::GetEarshot(Self.GetActorLocation(), Rooms[Index].Center);
        Order.Add({(15.0 + Idle) * Worth / (1.0 + Away / 2600.0) * FMath::FRandRange(0.65f, 1.35f), Index});
    }
    Order.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key > B.Key; });
    for (int32 Try = 0; Try < FMath::Min(4, Order.Num()); ++Try)
    {
        FVector Floor;
        if (Bot.FindRandomFloor(Rooms[Order[Try].Value].Center, 260.f, Floor) && Bot.Go(Floor, 110.f))
        {
            Room = Order[Try].Value;
            Plan = EPlan::Patrol;
            PlanUntil = Now + 20.0;
            Bot.LookAhead();
            return;
        }
    }
}

void FHouseMomBrain::StartAiming(AActor& At, const double Now)
{
    const FHouseBotSkill& Skill = Bot.GetSkill();
    AimAt = &At;
    bAiming = true;
    bRicochet = false;
    AimStarted = Now;
    AimSeenAt = Now;
    const double Away = FVector::Distance(Mom().GetActorLocation(), At.GetActorLocation());
    ChargeSeconds = FMath::GetMappedRangeValueClamped(FVector2D(350.0, 1500.0), FVector2D(0.18, HouseSlipperTuning::MaxChargeSeconds), Away);
    const float Side = FMath::RandBool() ? 1.f : -1.f;
    AimYawError = FMath::FRand() < Skill.WildThrowChance ? Side * FMath::FRandRange(MagnetDegrees + 2.f, MagnetDegrees + 6.f) : Side * Skill.AimErrorDegrees * FMath::FRand();
    AimPitchError = FMath::FRandRange(-0.3f, 0.3f) * Skill.AimErrorDegrees;
    Mom().BeginAimCharge();
}

void FHouseMomBrain::StopAiming()
{
    if (bAiming)
    {
        bAiming = false;
        Mom().EndAimCharge();
        Bot.LookAhead();
    }
}

FVector FHouseMomBrain::GetAimPoint(const double Now) const
{
    const FVector Chest = Mom().GetActorLocation() + FVector(0, 0, 62);
    FVector Where = RicochetPoint;
    if (!bRicochet)
    {
        const AHouseHider* Kid = Cast<AHouseHider>(AimAt.Get());
        const FSighting* Seen = Kid ? Sightings.FindByPredicate([Kid](const FSighting& Each) { return Each.Kid == Kid; }) : nullptr;
        const AHouseProp* Prop = Cast<AHouseProp>(AimAt.Get());
        Where = Seen ? Seen->Where : Prop && Prop->Mesh ? FVector(Prop->Mesh->Bounds.Origin) : AimAt->GetActorLocation() + FVector(0, 0, Kid ? 0 : 45);
        if (Seen)
        {
            const float Speed = FMath::Lerp(HouseSlipperTuning::BaseThrowSpeed, HouseSlipperTuning::ChargedThrowSpeed, Mom().GetChargeAlpha()) *
                Mom().GetThrowSpeedScale() * HouseRules::Get(Bot.GetWorld()).SlipperFlightSpeedScale;
            const double Flight = FVector::Distance(Chest, Where) / Speed;
            Where += Seen->Velocity * FVector(1, 1, 0) * (Now - Seen->SeenAt + Flight * Bot.GetSkill().LeadShare);
        }
    }
    const FRotator Aim = (Where - Chest).Rotation() + FRotator(AimPitchError, AimYawError, 0);
    return Chest + Aim.Vector() * FVector::Distance(Chest, Where);
}

bool FHouseMomBrain::FindRicochet(const FVector& Prey, FVector& OutPoint) const
{
    if (HouseRules::Get(Bot.GetWorld()).GetLethalRicochets() < 1)
    {
        return false;
    }
    const AHouseSeeker& Self = Mom();
    const FVector From = Self.GetActorLocation() + FVector(0, 0, 40);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBotRicochet), false, &Self);
    if (Self.Slipper) { Query.AddIgnoredActor(Self.Slipper); }
    const double Straight = (Prey - From).Rotation().Yaw;
    for (const double Turn : {12.0, -12.0, 24.0, -24.0, 36.0, -36.0, 48.0, -48.0})
    {
        const FVector Way = FRotator(0, Straight + Turn, 0).Vector();
        FHitResult Wall;
        if (!Bot.GetWorld()->LineTraceSingleByChannel(Wall, From, From + Way * 1500.0, ECC_Visibility, Query) || FMath::Abs(Wall.ImpactNormal.Z) > 0.3)
        {
            continue;
        }
        const FVector Off = Way.MirrorByVector(Wall.ImpactNormal).GetSafeNormal2D();
        const FVector ToPrey = Prey - Wall.ImpactPoint;
        const double Along = FVector::DotProduct(ToPrey, Off);
        if (Along > 100.0 && Along < 1100.0 && (ToPrey - Off * Along).SizeSquared2D() < FMath::Square(110.0) &&
            !Bot.GetWorld()->LineTraceTestByChannel(Wall.ImpactPoint + Wall.ImpactNormal * 20.0, Wall.ImpactPoint + Wall.ImpactNormal * 20.0 + Off * (Along - 60.0), ECC_Visibility, Query))
        {
            OutPoint = Wall.ImpactPoint;
            return true;
        }
    }
    return false;
}

void FHouseMomBrain::Steer(const double Now)
{
    AHouseSeeker& Self = Mom();
    if (!bAiming)
    {
        return;
    }
    const AHouseHider* Kid = Cast<AHouseHider>(AimAt.Get());
    const FSighting* Seen = Kid ? Sightings.FindByPredicate([Kid](const FSighting& Each) { return Each.Kid == Kid; }) : nullptr;
    const bool bStillThere = AimAt.IsValid() && Self.IsSlipperReady(Now) && Now - AimStarted < 2.5 && (!Kid || Kid->Detention == EHouseDetention::Free);
    if (!bStillThere)
    {
        StopAiming();
        return;
    }
    if (!Seen || Seen->bVisible) { AimSeenAt = Now; }
    if (Seen && !bRicochet && Now - AimSeenAt > 0.3)
    {
        // Round the corner. Mothers have their ways.
        bRicochet = FMath::FRand() < Bot.GetSkill().RicochetChance && FindRicochet(Seen->Where + Seen->Velocity * 0.4, RicochetPoint);
        if (!bRicochet)
        {
            StopAiming();
            NextThrowAt = Now + 0.4;
            return;
        }
        AimYawError = AimPitchError = 0.f;
    }
    Bot.LookAt(GetAimPoint(Now), 620.f);
    if (Now - AimStarted >= ChargeSeconds && Bot.GetLookError() < 1.5f)
    {
        Self.RequestThrow();
        ++Throws;
        bAiming = false;
        NextThrowAt = Now + 0.7;
        if (AHouseDecoy* Pillow = Cast<AHouseDecoy>(AimAt.Get()))
        {
            Dummy = Pillow;
            DummyUntil = Now + 14.0;
        }
        Bot.LookAhead();
    }
}
