#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "HouseCutsceneDirector.generated.h"

class AHouseCutsceneStage;
class AHouseGameState;
class UAudioComponent;
class USoundBase;

/**
 * Plays one kind of cutscene on this machine. It runs on the server's clock (FHouseRound::CutsceneStartedAt), so everybody
 * sees the same frame, a late arrival joins in the middle, and a skip is just the server moving that time back. The set,
 * the cast and the camera are one AHouseCutsceneStage, which goes when the cutscene is no longer due, however that happens.
 * HouseCutscene.h has the timing.
 */
UCLASS(Abstract)
class UHouseCutsceneDirector : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** The one whose shots are running, if any. */
    static UHouseCutsceneDirector* FindPlaying(const UWorld* World);
    /** Ends them all here and now, for good: the player is on the way out of this house. */
    static void DismissAll(const UWorld* World);

    /** The shots are still running, and Space still skips them. */
    virtual bool IsPlaying() const PURE_VIRTUAL(UHouseCutsceneDirector::IsPlaying, return false;);
    /** How many of this many players it takes to skip it. */
    virtual int32 GetVotesNeeded(int32 Players) const PURE_VIRTUAL(UHouseCutsceneDirector::GetVotesNeeded, return Players;);
    /** Seconds into the cutscene, or -1 when there is none. */
    double GetTime() const { return bRunning ? Time : -1.0; }
    /** This player has pressed Space, and may be waiting for the others. */
    void NoteSkipAsked() { bSkipAsked = true; }
    bool HasAskedToSkip() const { return bSkipAsked; }

    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;
    virtual void Deinitialize() override;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
    virtual bool IsDue(const AHouseGameState& State) const PURE_VIRTUAL(UHouseCutsceneDirector::IsDue, return false;);
    virtual TSubclassOf<AHouseCutsceneStage> GetStageClass() const PURE_VIRTUAL(UHouseCutsceneDirector::GetStageClass, return nullptr;);
    virtual USoundBase* GetScore(const AHouseGameState& State) const PURE_VIRTUAL(UHouseCutsceneDirector::GetScore, return nullptr;);
    /** The clock never shows less than this, whatever this machine makes of the server's time. */
    virtual double GetEarliest(const AHouseGameState& State) const { return 0.0; }

    UPROPERTY(Transient)
    TObjectPtr<AHouseCutsceneStage> Stage;

    double Time = 0.0;
    bool bRunning = false;
    bool bSkipped = false;

private:
    void Begin(const AHouseGameState& State);
    void Close();
    void PlayMusic(const AHouseGameState& State);

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Music;

    /** FHouseRound::CutsceneStartedAt and RoundNumber of the one that is running. */
    double RunningSince = 0.0;
    int32 RunningRound = 0;
    /** This machine's real time on the last frame. */
    double LastFrameAt = 0.0;
    bool bSkipAsked = false;
    bool bDismissed = false;
};
