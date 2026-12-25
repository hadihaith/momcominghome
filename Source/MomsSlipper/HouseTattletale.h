#pragma once

#include "HouseMatchRules.h"
#include "HouseSeeker.h"
#include "HouseTattletale.generated.h"

/**
 * A grounded kid hunting for Mom: a baby in her headscarf with one of her slippers. Quicker on the draw than she is and
 * soon back up after a miss, but too small to carry anybody, so the playpen run is still Mom's.
 */
UCLASS()
class AHouseTattletale : public AHouseSeeker
{
    GENERATED_BODY()

public:
    AHouseTattletale();

    virtual bool CanCarry() const override { return false; }
    virtual float GetUsualStunSeconds() const override { return HouseTattletaleTuning::StunSeconds; }
    virtual float GetHitCooldownSeconds() const override { return HouseTattletaleTuning::HitCooldownSeconds; }
    virtual float GetThrowSpeedScale() const override { return HouseTattletaleTuning::ThrowSpeedScale; }

protected:
    virtual void BeginPlay() override;
    virtual void RefreshSkin() override;
    virtual bool WantsBabyVoice() const override;
    virtual bool GetStepProfile(float Speed2D, FHouseStepProfile& OutProfile) const override;
};

/** Every kid Mom puts in the playpen comes back on her side. One free kid at 0:00 is enough to win. */
UCLASS()
class UHouseTattletaleRules : public UHouseMatchRules
{
    GENERATED_BODY()

public:
    virtual void EndRound() override;
    virtual void OnKidCaged(AHouseHider& Kid) override;
    virtual FHouseVerdict Judge(EHouseEnding Ending) const override;
    virtual void AddAwards(TConstArrayView<const AHousePlayerState*> Players, bool bMomWon, TArray<FHouseAward>& Awards) const override;

private:
    void SwitchSides(TWeakObjectPtr<AController> Player);
    /** Kids nobody managed to ground, longest survivor first. */
    TArray<const AHousePlayerState*> FindFreeKids() const;
    const AHousePlayerState* FindMom() const;

    TArray<FTimerHandle> Grounded;
};
