#pragma once

#include "Components/ActorComponent.h"
#include "HouseMomGuard.generated.h"

class AController;
class AHouseAIController;
class AHouseController;
class AHousePlayerState;

namespace HouseMomGuardTuning
{
    /** Without a key, a click or a look round, Mom's player is warned after this long. */
    inline constexpr double WarnSeconds = 25.0;
    /** And after this long, AI plays Mom until they are back. */
    inline constexpr double TakeoverSeconds = 35.0;
    /** A nudged desk is not a player. */
    inline constexpr double LookNoiseDegrees = 1.5;
}

/**
 * Server: a hunt does not stand still because Mom's player has gone to answer the door. They stay in the round as its Mom
 * while a bot's brain plays her body, and have her back the moment they touch anything.
 */
UCLASS()
class UHouseMomGuard : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseMomGuard();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /** This player did something. Anybody but Mom's own player is ignored. */
    static void NoteInput(const AController* Player);
    /** Hands Mom back, if AI has her, and forgets how long it has been. */
    void Stop();
    /** Mom's player is on their way out: her body goes with them. */
    void NotifyLeaving(const AController* Player);

    /** The bot at the keys, or null. */
    AHouseAIController* GetCoPilot() const { return CoPilot; }

#if WITH_DEV_AUTOMATION_TESTS
    /** Tests leave Mom standing about for minutes. */
    static bool bAllowed;
    /** As if this much more time had gone by without a key. */
    void Skip(const double Seconds) { LastMeaningfulInputServerTime -= Seconds; }
#endif

private:
    /** The person who is Mom in a running hunt, or null. */
    AHouseController* FindMom() const;
    void Watch(AHouseController* Player);
    void SetWarning(double TakeoverAt);
    void TakeOver();
    void HandBack();
    void DismissCoPilot();
    AHousePlayerState* GetMember() const;

    TWeakObjectPtr<AHouseController> Mom;

    UPROPERTY(Transient)
    TObjectPtr<AHouseAIController> CoPilot;

    double LastMeaningfulInputServerTime = 0.0;
    FRotator LastLook = FRotator::ZeroRotator;
};
