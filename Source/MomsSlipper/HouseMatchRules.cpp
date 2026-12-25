#include "HouseMatchRules.h"
#include "HouseCookieHeist.h"
#include "HouseDisguise.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseMidnightSnack.h"
#include "HousePlayerState.h"
#include "HouseTattletale.h"

const FHouseModeInfo& HouseMatch::GetInfo(const EHouseMatchMode Mode)
{
    static const FHouseModeInfo Modes[] = {
        {TEXT("CLASSIC"), TEXT("Survive 3:00 & Crack the Playpen")},
        {TEXT("COOKIE HEIST"), TEXT("Steal 5 Cookie Jars to Escape!")},
        {TEXT("TATTLETALE"), TEXT("Caught Kids Join the Hunt!")},
        {TEXT("TOY PROP HUNT"), TEXT("Disguise as Furniture!")},
        {TEXT("MIDNIGHT SNACK RUN"), TEXT("Raid the Kitchen, Fake Being Asleep!")},
    };
    static_assert(UE_ARRAY_COUNT(Modes) == ModeCount);
    return Modes[FMath::Clamp(static_cast<int32>(Mode), 0, ModeCount - 1)];
}

EHouseMatchMode HouseMatch::GetMode(const UWorld* World)
{
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    return State ? State->MatchMode : EHouseMatchMode::Classic;
}

UHouseMatchRules* UHouseMatchRules::Create(AHouseGameMode& Mode, const EHouseMatchMode Match)
{
    switch (Match)
    {
    case EHouseMatchMode::CookieHeist: return NewObject<UHouseCookieHeistRules>(&Mode);
    case EHouseMatchMode::Tattletale: return NewObject<UHouseTattletaleRules>(&Mode);
    case EHouseMatchMode::ToyPropHunt: return NewObject<UHousePropHuntRules>(&Mode);
    case EHouseMatchMode::MidnightSnack: return NewObject<UHouseMidnightSnackRules>(&Mode);
    default: return NewObject<UHouseMatchRules>(&Mode);
    }
}

AHouseGameMode& UHouseMatchRules::GetMode() const { return *CastChecked<AHouseGameMode>(GetOuter()); }

FString UHouseMatchRules::NameOf(const AHousePlayerState& Player)
{
    return Player.GetPlayerName().IsEmpty() ? (Player.IsMom() ? TEXT("Mom") : TEXT("Kid")) : Player.GetPlayerName();
}

FHouseVerdict UHouseMatchRules::Judge(const EHouseEnding Ending) const
{
    if (Ending == EHouseEnding::AllCaught)
    {
        return {true, TEXT("MOM WINS! Every baby is in the time-out playpen."), TEXT("ALL CAUGHT!"), TEXT("Bedtime enforced. Every kid in the pen.")};
    }
    return {false, TEXT("KIDS WIN! Mom forgot why she walked into the room."), TEXT("FREEDOM!"), TEXT("Pure chaos. Mom couldn't catch 'em all.")};
}
