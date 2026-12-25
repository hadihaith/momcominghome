#pragma once

#include "HouseCutsceneDirector.h"
#include "HouseIntroCutsceneDirector.generated.h"

class AHouseIntroStage;

/**
 * The cutscene that opens a round: the kids' party, Mom at the front door, and everybody running for it. It hands every
 * player back to their own body at HouseIntro::HandOff. Mom, who has none until the hunt, keeps the porch to wait on.
 */
UCLASS()
class UHouseIntroCutsceneDirector : public UHouseCutsceneDirector
{
    GENERATED_BODY()

public:
    UHouseIntroCutsceneDirector();

    static UHouseIntroCutsceneDirector* Get(const UWorld* World);
    /** What this player should look through, or null once it is time for their own eyes. */
    AActor* GetCamera() const;
    /** This player is Mom, out on the porch until the hunt. */
    bool IsOnPorch() const;
    AHouseIntroStage* GetStage() const;

    virtual bool IsPlaying() const override;
    virtual int32 GetVotesNeeded(int32 Players) const override;

protected:
    virtual bool IsDue(const AHouseGameState& State) const override;
    virtual TSubclassOf<AHouseCutsceneStage> GetStageClass() const override;
    virtual USoundBase* GetScore(const AHouseGameState& State) const override { return Score; }
    virtual double GetEarliest(const AHouseGameState& State) const override;

private:
    UPROPERTY()
    TObjectPtr<USoundBase> Score;
};
