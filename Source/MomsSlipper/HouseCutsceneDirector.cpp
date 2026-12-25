#include "HouseCutsceneDirector.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HouseCutsceneStage.h"
#include "HouseGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
    /** Further out than this, the shots jump to where the server is. */
    constexpr double MaxDriftSeconds = 0.1;
    constexpr double DriftPullRate = 6.0;
}

UHouseCutsceneDirector* UHouseCutsceneDirector::FindPlaying(const UWorld* World)
{
    if (World)
    {
        for (UHouseCutsceneDirector* Each : World->GetSubsystemArrayCopy<UHouseCutsceneDirector>())
        {
            if (Each->IsPlaying()) { return Each; }
        }
    }
    return nullptr;
}

void UHouseCutsceneDirector::DismissAll(const UWorld* World)
{
    if (World)
    {
        for (UHouseCutsceneDirector* Each : World->GetSubsystemArrayCopy<UHouseCutsceneDirector>())
        {
            Each->bDismissed = true;
            Each->Close();
        }
    }
}

bool UHouseCutsceneDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UHouseCutsceneDirector::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UHouseCutsceneDirector, STATGROUP_Tickables);
}

void UHouseCutsceneDirector::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    if (bDismissed || !State || State->Round.CutsceneStartedAt <= 0.0 || !IsDue(*State))
    {
        Close();
        return;
    }
    if (bRunning && RunningRound != State->Round.RoundNumber)
    {
        Close();
    }
    const bool bJoining = !bRunning;
    const bool bMoved = bJoining || RunningSince != State->Round.CutsceneStartedAt;
    if (bMoved)
    {
        RunningSince = State->Round.CutsceneStartedAt;
        RunningRound = State->Round.RoundNumber;
        bSkipped = State->Round.bCutsceneSkipped;
    }
    const double Now = GetWorld()->GetRealTimeSeconds();
    const double Next = Time + Now - LastFrameAt;
    LastFrameAt = Now;
    const double Earliest = GetEarliest(*State);
    const double Elapsed = State->Round.bStageHeld ? 0.0 : State->GetServerWorldTimeSeconds() - RunningSince;
    const double Behind = Elapsed - Next;
    const bool bJumped = bMoved || FMath::Abs(Behind) > MaxDriftSeconds;
    if (bJumped || Elapsed <= Earliest)
    {
        Time = FMath::Max(Elapsed, Earliest);
    }
    else
    {
        // The server's clock is only ever nudged, and never shows through as a stutter or a shot that cuts back.
        Time = FMath::Max3(Time, Next + Behind * FMath::Min(1.0, (Next - Time) * DriftPullRate), Earliest);
    }
    if (bJoining)
    {
        Begin(*State);
    }
    else if (bJumped && Music)
    {
        // The last chord lands along with the last shot.
        Music->Play(static_cast<float>(Time));
    }
    else if (bMoved)
    {
        PlayMusic(*State);
    }
    if (Stage)
    {
        Stage->Advance(Time, DeltaSeconds);
    }
}

void UHouseCutsceneDirector::Begin(const AHouseGameState& State)
{
    bRunning = true;
    if (GetWorld()->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    Stage = AHouseCutsceneStage::Open(GetStageClass(), *GetWorld(), State.Round, State.MatchMode);
    if (APlayerController* Local = Stage ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr)
    {
        // Now, not when the player's controller next looks: what it was looking from may just have gone.
        Local->SetViewTarget(Stage);
    }
    if (!State.Round.bStageHeld) { PlayMusic(State); }
}

void UHouseCutsceneDirector::PlayMusic(const AHouseGameState& State)
{
    // Nobody to play for, or too late in the piece to start it.
    USoundBase* Score = Stage && IsPlaying() ? GetScore(State) : nullptr;
    Music = Score ? UGameplayStatics::CreateSound2D(this, Score, 0.75f, 1.f, static_cast<float>(Time), nullptr, false, false) : nullptr;
    if (Music)
    {
        Music->bIsUISound = true;
        Music->Play(static_cast<float>(Time));
    }
}

void UHouseCutsceneDirector::Close()
{
    if (!bRunning)
    {
        return;
    }
    bRunning = bSkipped = bSkipAsked = false;
    if (IsValid(Stage))
    {
        Stage->Destroy();
    }
    Stage = nullptr;
    if (Music)
    {
        Music->bAutoDestroy = true;
        Music->FadeOut(0.45f, 0.f);
        Music = nullptr;
    }
}

void UHouseCutsceneDirector::Deinitialize()
{
    Close();
    Super::Deinitialize();
}
