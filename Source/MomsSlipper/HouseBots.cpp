#include "HouseBots.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HouseAIController.h"
#include "HousePlayerState.h"

namespace
{
    const TCHAR* const BotNames[] = {
        TEXT("[BOT] Lil' Timmy"), TEXT("[BOT] Gremlin Gus"), TEXT("[BOT] Princess Chaos"),
        TEXT("[BOT] Anklebiter"), TEXT("[BOT] Sugar Bean"), HouseBots::MomName
    };

    uint64 FrameCycles = 0;
    uint64 CountedFrame = 0;
    double AverageMilliseconds = 0.0;
    int32 CostDepth = 0;
}

const FHouseBotSkill& HouseBots::GetSkill(const EHouseBotSkill Skill)
{
    static const FHouseBotSkill Chill{
        .HoldSneeze = 0.70f, .DodgeChance = 0.25f, .RollReaction = 0.30f, .LockStepSeconds = 0.85f, .LockMistake = 0.09f, .PanicFart = 0.35f,
        .BaitChance = 0.25f, .RescueNerveSeconds = 9.f,
        .ThrowReaction = 0.85f, .AimErrorDegrees = 4.2f, .WildThrowChance = 0.38f, .LeadShare = 0.6f, .ThrowRange = 1100.f, .RicochetChance = 0.f,
        .ScanSeconds = 2.4f, .HearingBlur = 260.f};
    static const FHouseBotSkill Rowdy{
        .HoldSneeze = 0.85f, .DodgeChance = 0.55f, .RollReaction = 0.21f, .LockStepSeconds = 0.65f, .LockMistake = 0.04f, .PanicFart = 0.55f,
        .BaitChance = 0.45f, .RescueNerveSeconds = 6.f,
        .ThrowReaction = 0.5f, .AimErrorDegrees = 2.3f, .WildThrowChance = 0.14f, .LeadShare = 0.88f, .ThrowRange = 1550.f, .RicochetChance = 0.12f,
        .ScanSeconds = 1.7f, .HearingBlur = 150.f};
    static const FHouseBotSkill Menace{
        .HoldSneeze = 0.95f, .DodgeChance = 0.85f, .RollReaction = 0.13f, .LockStepSeconds = 0.48f, .LockMistake = 0.01f, .PanicFart = 0.8f,
        .BaitChance = 0.7f, .RescueNerveSeconds = 3.5f,
        .ThrowReaction = 0.26f, .AimErrorDegrees = 0.9f, .WildThrowChance = 0.03f, .LeadShare = 1.f, .ThrowRange = 2100.f, .RicochetChance = 0.45f,
        .ScanSeconds = 1.1f, .HearingBlur = 70.f};
    return Skill == EHouseBotSkill::Chill ? Chill : Skill == EHouseBotSkill::Menace ? Menace : Rowdy;
}

const TCHAR* HouseBots::GetSkillName(const EHouseBotSkill Skill)
{
    return Skill == EHouseBotSkill::Chill ? TEXT("CHILL") : Skill == EHouseBotSkill::Menace ? TEXT("MENACE") : TEXT("ROWDY");
}

const TCHAR* HouseBots::GetRolesName(const EHouseRolePreference Roles)
{
    switch (Roles)
    {
    case EHouseRolePreference::Random: return TEXT("RANDOM");
    case EHouseRolePreference::HumansAsKids: return TEXT("BOT");
    case EHouseRolePreference::HandPicked: return TEXT("PICKED");
    default: return TEXT("HOST");
    }
}

FString HouseBots::PickName(const UWorld& World)
{
    TSet<FString> Taken;
    for (const APlayerState* Each : World.GetGameState()->PlayerArray)
    {
        if (Each) { Taken.Add(Each->GetPlayerName()); }
    }
    for (const TCHAR* Name : BotNames)
    {
        if (!Taken.Contains(Name)) { return Name; }
    }
    return TEXT("[BOT] Cousin");
}

bool HouseBots::IsBot(const AController* Player) { return Player && Player->IsA<AHouseAIController>(); }

int32 HouseBots::CountHumans(const UWorld* World, const APlayerState* Leaving)
{
    int32 Count = 0;
    if (const AGameStateBase* Game = World ? World->GetGameState() : nullptr)
    {
        for (const APlayerState* Each : Game->PlayerArray) { Count += Each && Each != Leaving && !Each->IsABot() ? 1 : 0; }
    }
    return Count;
}

TArray<AController*, TInlineAllocator<16>> HouseBots::GetPlayers(const UWorld& World, const AController* Leaving)
{
    TArray<AController*, TInlineAllocator<16>> Players;
    for (FConstControllerIterator It = World.GetControllerIterator(); It; ++It)
    {
        AController* Each = It->Get();
        // The AI that stands in for a sleeping Mom borrows her player state, but is nobody itself.
        const AHousePlayerState* Member = Each && Each != Leaving && !Each->IsActorBeingDestroyed() ? Each->GetPlayerState<AHousePlayerState>() : nullptr;
        if (Member && (!Member->GetOwner() || Member->GetOwner() == Each)) { Players.Add(Each); }
    }
    return Players;
}

float HouseBots::GetReach(const EHouseNoise Noise)
{
    switch (Noise)
    {
    case EHouseNoise::Footsteps: return 950.f;
    case EHouseNoise::Rustle: return 800.f;
    case EHouseNoise::Sneeze: return 2100.f;
    case EHouseNoise::Fart: return 1300.f;
    case EHouseNoise::Cry: return 2400.f;
    case EHouseNoise::Squeak: return 1500.f;
    case EHouseNoise::ToySqueak: return HousePlaypenToyTuning::NoiseReach;
    case EHouseNoise::LockChime: return 1100.f;
    case EHouseNoise::LockAlarm: return 6000.f;
    case EHouseNoise::Crunch: return 1900.f;
    case EHouseNoise::Appliance: return 2600.f;
    case EHouseNoise::CamPing: return 100000.f;
    case EHouseNoise::Latch: return 900.f;
    case EHouseNoise::Rumble: return HouseBedtimeTuning::RumbleRange;
    case EHouseNoise::Larder: return 1700.f;
    default: return 3200.f;
    }
}

double HouseBots::GetEarshot(const FVector& From, const FVector& To)
{
    // Half a storey up is as good as another room away.
    const double Up = FMath::Abs(To.Z - From.Z);
    return FVector::Dist2D(From, To) + (Up > 250.0 ? Up * 1.6 : 0.0);
}

void HouseBots::MakeNoise(const AActor& Source, const FVector& Where, const EHouseNoise Noise)
{
    const UWorld* World = Source.GetWorld();
    if (!World || !Source.HasAuthority())
    {
        return;
    }
    const FHouseNoise Heard{Noise, Where, const_cast<AActor*>(&Source)};
    for (FConstControllerIterator It = World->GetControllerIterator(); It; ++It)
    {
        AHouseAIController* Bot = Cast<AHouseAIController>(It->Get());
        if (Bot && Bot->GetPawn() && Bot->GetPawn() != &Source && GetEarshot(Bot->GetPawn()->GetActorLocation(), Where) < GetReach(Noise))
        {
            Bot->Hear(Heard);
        }
    }
}

float HouseBots::GetMilliseconds() { return static_cast<float>(AverageMilliseconds); }

HouseBots::FCost::FCost() : StartedAt(FPlatformTime::Cycles64())
{
    ++CostDepth;
    if (CountedFrame != GFrameCounter)
    {
        AverageMilliseconds = FMath::Lerp(AverageMilliseconds, FPlatformTime::ToMilliseconds64(FrameCycles), 0.02);
        FrameCycles = 0;
        CountedFrame = GFrameCounter;
    }
}

HouseBots::FCost::~FCost()
{
    // One bot can start another's work, and it only counts once.
    if (--CostDepth == 0) { FrameCycles += FPlatformTime::Cycles64() - StartedAt; }
}
