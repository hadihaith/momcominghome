#include "HouseVictoryCutsceneDirector.h"
#include "Engine/World.h"
#include "HouseGameState.h"
#include "HouseVictoryStage.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UHouseVictoryCutsceneDirector::UHouseVictoryCutsceneDirector()
{
    static ConstructorHelpers::FObjectFinder<USoundBase> MomAsset(TEXT("/Game/House/Audio/Cutscene/MomWins_Cin_Music"));
    static ConstructorHelpers::FObjectFinder<USoundBase> KidsAsset(TEXT("/Game/House/Audio/Cutscene/KidsWin_Cin_Music"));
    MomWinsMusic = MomAsset.Object;
    KidsWinMusic = KidsAsset.Object;
}

UHouseVictoryCutsceneDirector* UHouseVictoryCutsceneDirector::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UHouseVictoryCutsceneDirector>() : nullptr;
}

AActor* UHouseVictoryCutsceneDirector::GetCamera(const UWorld* World)
{
    const UHouseVictoryCutsceneDirector* Director = Get(World);
    return Director ? Director->Stage.Get() : nullptr;
}

AHouseVictoryStage* UHouseVictoryCutsceneDirector::GetStage() const
{
    return Cast<AHouseVictoryStage>(Stage);
}

bool UHouseVictoryCutsceneDirector::IsSettled() const
{
    return bRunning && (bSkipped || Time >= HouseVictory::Settle);
}

int32 UHouseVictoryCutsceneDirector::GetVotesNeeded(const int32 Players) const
{
    return HouseVictory::GetVotesNeeded(Players);
}

bool UHouseVictoryCutsceneDirector::IsDue(const AHouseGameState& State) const
{
    return State.Round.Phase == EHousePhase::Results;
}

TSubclassOf<AHouseCutsceneStage> UHouseVictoryCutsceneDirector::GetStageClass() const
{
    return AHouseVictoryStage::StaticClass();
}

USoundBase* UHouseVictoryCutsceneDirector::GetScore(const AHouseGameState& State) const
{
    return State.Round.bMomWon ? MomWinsMusic : KidsWinMusic;
}
