#include "HouseIntroCutsceneDirector.h"
#include "Engine/World.h"
#include "HouseGameState.h"
#include "HouseIntroStage.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UHouseIntroCutsceneDirector::UHouseIntroCutsceneDirector()
{
    static ConstructorHelpers::FObjectFinder<USoundBase> ScoreAsset(TEXT("/Game/House/Audio/Cutscene/Intro_Cin_Music"));
    Score = ScoreAsset.Object;
}

UHouseIntroCutsceneDirector* UHouseIntroCutsceneDirector::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UHouseIntroCutsceneDirector>() : nullptr;
}

AHouseIntroStage* UHouseIntroCutsceneDirector::GetStage() const
{
    return Cast<AHouseIntroStage>(Stage);
}

bool UHouseIntroCutsceneDirector::IsPlaying() const
{
    return bRunning && Time < HouseIntro::HandOff;
}

bool UHouseIntroCutsceneDirector::IsOnPorch() const
{
    return bRunning && Stage && GetStage()->IsOnPorch();
}

AActor* UHouseIntroCutsceneDirector::GetCamera() const
{
    return IsPlaying() || IsOnPorch() ? Stage.Get() : nullptr;
}

int32 UHouseIntroCutsceneDirector::GetVotesNeeded(const int32 Players) const
{
    return HouseIntro::GetVotesNeeded(Players);
}

bool UHouseIntroCutsceneDirector::IsDue(const AHouseGameState& State) const
{
    if (State.Round.Phase == EHousePhase::IntroCutscene)
    {
        // Nothing left to see for somebody who joins as the cameras glide home.
        return bRunning || State.GetServerWorldTimeSeconds() - State.Round.CutsceneStartedAt < HouseIntro::HandOff;
    }
    // The last camera is still gliding home, Mom waits on the porch, or her line has not quite ended.
    return State.Round.Phase == EHousePhase::Chaos && bRunning &&
        (Time < HouseIntro::End || (Stage && (GetStage()->IsOnPorch() || (!bSkipped && GetStage()->IsMomSpeaking()))));
}

double UHouseIntroCutsceneDirector::GetEarliest(const AHouseGameState& State) const
{
    // The kids are loose, so the shots are over.
    return State.Round.Phase == EHousePhase::Chaos ? HouseIntro::HandOff : HouseIntro::GetStart(State.Intro);
}

TSubclassOf<AHouseCutsceneStage> UHouseIntroCutsceneDirector::GetStageClass() const
{
    return AHouseIntroStage::StaticClass();
}
