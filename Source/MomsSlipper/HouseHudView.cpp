#include "HouseHudView.h"
#include "HouseBindings.h"
#include "Engine/NetConnection.h"
#include "GameFramework/PlayerController.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseController.h"
#include "HouseCookieHeist.h"
#include "HouseDisguise.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseMatchRules.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSpectatorCam.h"
#include "HouseSpot.h"
#include "HouseTummy.h"
#include "HouseTutorial.h"
#include "HouseWorldRegistry.h"
#include "InputCoreTypes.h"

namespace
{
    constexpr float CriticalSeconds = 10.f;
    /** Mom this close to a kid on the floor makes their countdown flash. */
    constexpr double MomNearDistance = 800.0;

    EHouseKidStatus ReadStatus(const AHousePlayerState& Player)
    {
        const AHouseHider* Kid = Cast<AHouseHider>(Player.GetPawn());
        if (Player.bCaught || (Kid && Kid->Detention == EHouseDetention::Caged)) { return EHouseKidStatus::Caged; }
        if (Kid && Kid->Detention == EHouseDetention::Carried) { return EHouseKidStatus::Carried; }
        return Kid && Kid->Detention == EHouseDetention::Downed ? EHouseKidStatus::Down : EHouseKidStatus::Free;
    }
}

const FHouseKidPip* FHouseHudView::FindKid(const int32 PlayerId) const
{
    return Kids.FindByPredicate([PlayerId](const FHouseKidPip& Pip) { return Pip.PlayerId == PlayerId; });
}

void FHouseHudView::Set(const EHouseEffect Effect, const float Seconds, const float Total, const bool bUrgent, const bool bVariant)
{
    if (Seconds > 0.f)
    {
        At(Effect) = {true, bUrgent, bVariant, Seconds, FMath::Clamp(Seconds / FMath::Max(0.01f, Total), 0.f, 1.f)};
    }
}

bool FHouseHudView::IsPeeking(const APlayerController& Player)
{
    return HouseKeys::IsDown(Player, EHouseAction::Peek) && !UHouseTutorialDirector::Get(Player.GetWorld());
}

void FHouseHudView::Update(const APlayerController& Player)
{
    *this = FHouseHudView();
    const UWorld* World = Player.GetWorld();
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    const AHousePlayerState* Me = Player.GetPlayerState<AHousePlayerState>();
    if (!State || !Me || !HouseMatch::IsUnderWay(State->Round.Phase) || State->Round.Phase == EHousePhase::IntroCutscene)
    {
        return;
    }
    bVisible = true;
    if (const UNetConnection* Connection = World->GetNetMode() == NM_Client ? Player.GetNetConnection() : nullptr)
    {
        HostSilenceSeconds = FMath::Max(0.f, static_cast<float>(FPlatformTime::Seconds() - Connection->LastReceiveRealtime));
    }
    bPractice = UHouseTutorialDirector::Get(World) != nullptr;
    bPeek = IsPeeking(Player);
    Phase = State->Round.Phase;
    Mode = State->MatchMode;
    bMom = Me->IsMom();
    bMomSide = Me->HouseRole == EHouseRole::Seeker;
    bWaiting = Me->HouseRole == EHouseRole::Waiting;
    const UHouseIntroCutsceneDirector* Intro = UHouseIntroCutsceneDirector::Get(World);
    const bool bPorch = Phase == EHousePhase::Chaos && Intro && Intro->IsOnPorch();
    bBlackout = (Phase == EHousePhase::Chaos && bMomSide && !bPorch) || (Phase == EHousePhase::Glance && !bMomSide);
    CookiesStolen = State->Round.CookiesStolen;
    SnacksEaten = State->Round.StolenSnacks;
    SnacksWanted = State->Round.TargetSnacks;

    const double ServerNow = State->GetServerWorldTimeSeconds();
    SecondsLeft = FMath::Max(0.f, static_cast<float>(State->Round.PhaseEndServerTime - ServerNow));
    const UHouseChaosEventComponent* Chaos = State->GetChaos();
    bOverdrive = Chaos->IsOverdrive();
    if (Phase != EHousePhase::Glance && SecondsLeft <= CriticalSeconds) { Mood = EHouseClockMood::Critical; }
    else if (bOverdrive || (Phase == EHousePhase::Hunt && SecondsLeft <= HouseChaosTuning::OverdriveSeconds)) { Mood = EHouseClockMood::Warning; }
    Event = Chaos->GetActiveEvent();
    if (Event != EHouseChaosEvent::None)
    {
        EventSeconds = Chaos->GetEventSecondsLeft();
    }

    ReadPlayers(Player);
    const AHouseController* Person = Cast<AHouseController>(&Player);
    const APawn* Body = Person ? Person->GetBody() : nullptr;
    if (const AHouseHider* Kid = Cast<AHouseHider>(Body)) { ReadKidEffects(*Kid, ServerNow); }
    else if (const AHouseSeeker* Mom = Cast<AHouseSeeker>(Body)) { ReadMomEffects(*Mom, ServerNow); }
    if (Person) { Spectated = Person->GetSpectatorCam().GetTarget(); }
    if (UHouseSpectatorCamComponent::GetKind(Me) == EHouseSpectator::Detained)
    {
        const AHouseCage* Cage = AHouseCage::FindAny(World);
        bCaged = true;
        bCanWatchTeam = !UHouseSpectatorCamComponent::GetValidSpectateTargetsForPlayer(Me).IsEmpty();
        bRescueInProgress = Cage && Cage->GetLockData().ActiveRescuerPlayerState != nullptr;
    }
}

void FHouseHudView::ReadPlayers(const APlayerController& Player)
{
    const UWorld* World = Player.GetWorld();
    const APlayerState* Me = Player.GetPlayerState<APlayerState>();
    for (const APlayerState* Base : World->GetGameState()->PlayerArray)
    {
        const AHousePlayerState* Member = Cast<AHousePlayerState>(Base);
        if (!Member)
        {
            continue;
        }
        Tattletales += Member->bTattletale ? 1 : 0;
        if (Member->HouseRole == EHouseRole::Hider)
        {
            Kids.Add({Member->GetPlayerId(), Member->ColorIndex, ReadStatus(*Member), Member == Me});
        }
        // A friend's voice shows over their head: see SHouseTeamIndicators. Somebody waiting has no friends to look for.
        const bool bMe = Member == Me;
        const AHouseCharacter* Body = bMe || bWaiting ? Cast<AHouseCharacter>(Member->GetPawn()) : nullptr;
        if (!Body)
        {
            continue;
        }
        const float Level = Body->GetVoiceLevel();
        if (Level > HouseVoiceTuning::AudibleLevel || (bMe && HouseKeys::IsDown(Player, EHouseAction::Talk)))
        {
            FHouseVoiceChip& Chip = Voices.AddDefaulted_GetRef();
            Chip.PlayerId = Member->GetPlayerId();
            Chip.ColorIndex = Member->ColorIndex;
            Chip.bMom = Member->IsMom();
            Chip.bMe = bMe;
            Chip.Level = Level;
            Chip.Player = Member;
        }
    }
    Kids.Sort([](const FHouseKidPip& A, const FHouseKidPip& B) { return A.PlayerId < B.PlayerId; });
}

void FHouseHudView::ReadKidEffects(const AHouseHider& Kid, const double ServerNow)
{
    const float Down = static_cast<float>(Kid.KnockdownEndsAt - ServerNow);
    if (Kid.Detention == EHouseDetention::Carried)
    {
        bCarried = true;
        return;
    }
    if (Kid.Detention == EHouseDetention::Downed)
    {
        bool bMomNear = false;
        for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(Kid.GetWorld()))
        {
            bMomNear |= Mom->CanCarry() && FVector::DistSquared(Mom->GetActorLocation(), Kid.GetActorLocation()) < FMath::Square(MomNearDistance);
        }
        Set(EHouseEffect::Down, FMath::Max(0.05f, Down), HousePlaypenTiming::Knockdown, bMomNear);
        return;
    }
    if (Kid.Detention == EHouseDetention::Caged)
    {
        const AHousePlayerState* Me = Kid.GetPlayerState<AHousePlayerState>();
        if (Me && Me->SwitchesSidesAt > 0.0)
        {
            Set(EHouseEffect::Grounded, static_cast<float>(Me->SwitchesSidesAt - ServerNow), HouseTattletaleTuning::GroundedSeconds, true);
        }
        return;
    }

    Set(EHouseEffect::Grace, Kid.GetJailbreakGraceRemaining(), HousePlaypenTiming::JailbreakGrace);
    if (const float Hunger = Kid.GetTummy()->GetHungerRemaining(); Hunger < HouseBedtimeTuning::HungerWarningSeconds && Kid.GetTummy()->GetSnack() == EHouseSnack::None)
    {
        HungerSeconds = Hunger;
    }
    // Being full is its own reward, and says so by itself.
    const float Boost = Kid.SpeedBoost.Kind == EHouseBoost::FullTummy ? 0.f : Kid.GetSpeedBoostRemaining();
    Set(Kid.SpeedBoost.Kind == EHouseBoost::SugarRush ? EHouseEffect::Sugar : EHouseEffect::Prank, Boost, HouseChaosTuning::GetBoostSeconds(Kid.SpeedBoost.Kind));
    if (Boost <= 0.f)
    {
        Set(EHouseEffect::Crash, Kid.GetSugarCrashRemaining(), HouseSlapstickTuning::SugarCrashSeconds);
    }
    if (const AHouseCookieJar* Jar = AHouseCookieJar::FindRobbedBy(Kid))
    {
        const float Done = Jar->GetProgress();
        At(EHouseEffect::Robbing) = {true, false, false, HouseHeistTuning::HeistSeconds * (1.f - Done), Done};
    }
    if (Kid.HideSpot && Kid.HideSpot->bDusty && (Kid.DustPercent > 0 || Kid.SneezeKey != 0))
    {
        At(EHouseEffect::Nose) = {true, Kid.SneezeKey != 0 || Kid.DustPercent >= 80, false, 0.f, Kid.SneezeKey != 0 ? 1.f : Kid.DustPercent / 100.f};
    }
    if (Phase == EHousePhase::Hunt && Kid.GetDisguise()->IsDisguised())
    {
        const float Left = Kid.GetDisguise()->GetTauntRemaining();
        At(EHouseEffect::Giggle) = {true, Left < 3.f, Kid.GetDisguise()->IsLocked(), Left, FMath::Clamp(Left / HouseDisguiseTuning::TauntMaxSeconds, 0.f, 1.f)};
    }
}

void FHouseHudView::ReadMomEffects(const AHouseSeeker& Mom, const double ServerNow)
{
    if (Mom.CarriedKid)
    {
        // Until they wriggle free.
        const float Left = static_cast<float>(Mom.CarriedKid->KnockdownEndsAt - ServerNow);
        Set(EHouseEffect::Carrying, Left, HousePlaypenTiming::Knockdown, Left < 4.f);
    }
    Set(EHouseEffect::Stunned, static_cast<float>(Mom.StunnedUntil - ServerNow), Mom.GetStunSeconds(), true, !Mom.CanCarry());
    Set(EHouseEffect::Lego, static_cast<float>(Mom.LegoHopUntil - ServerNow), HouseMischiefTuning::LegoHopSeconds, true, Mom.IsLegoFumbling(ServerNow));
    Set(EHouseEffect::Stink, static_cast<float>(Mom.StinkSlowUntil - ServerNow), HouseFartTuning::MomSlowSeconds, true, Mom.IsStinkFumbling(ServerNow));
    Set(EHouseEffect::Tiptoe, static_cast<float>(Mom.TiptoeUntil - ServerNow), HouseBedtimeTuning::TiptoeSeconds);
}
