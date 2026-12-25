#pragma once

#include "HouseCutsceneDirector.h"
#include "HouseVictoryCutsceneDirector.generated.h"

class AHouseVictoryStage;

/**
 * The victory cutscene, between the slow motion that ends a round and the results screen. Its hero shot stays up behind the
 * results, and somebody who joins late goes straight to it.
 */
UCLASS()
class UHouseVictoryCutsceneDirector : public UHouseCutsceneDirector
{
    GENERATED_BODY()

public:
    UHouseVictoryCutsceneDirector();

    static UHouseVictoryCutsceneDirector* Get(const UWorld* World);
    /** What a player should look through: null unless the cutscene, or the hero shot behind the results, is up. */
    static AActor* GetCamera(const UWorld* World);

    /** The hero shot has come to rest, or the cutscene was skipped: time for the results. */
    bool IsSettled() const;
    AHouseVictoryStage* GetStage() const;

    virtual bool IsPlaying() const override { return bRunning && !IsSettled(); }
    virtual int32 GetVotesNeeded(int32 Players) const override;

protected:
    virtual bool IsDue(const AHouseGameState& State) const override;
    virtual TSubclassOf<AHouseCutsceneStage> GetStageClass() const override;
    virtual USoundBase* GetScore(const AHouseGameState& State) const override;

private:
    UPROPERTY()
    TObjectPtr<USoundBase> MomWinsMusic;

    UPROPERTY()
    TObjectPtr<USoundBase> KidsWinMusic;
};
