#pragma once

#include "AIController.h"
#include "HouseBots.h"
#include "HouseAIController.generated.h"

class AHouseCharacter;
class AHouseAIController;
class UNavArea;

/** What a bot makes of the house. One kind plays kids, another Mom and the tattletales. */
class FHouseBotBrain
{
public:
    explicit FHouseBotBrain(AHouseAIController& InBot) : Bot(InBot) {}
    virtual ~FHouseBotBrain() = default;

    /** Notices and decides, HouseBots::ThinkSeconds apart. */
    virtual void Think(double Now) = 0;
    /** Every frame, for what cannot wait: dodging, weaving and aiming. */
    virtual void Steer(double Now) = 0;
    virtual void Hear(const FHouseNoise& Noise, double Now) {}
    /** What it is up to, in a word. */
    virtual const TCHAR* GetPlanName() const = 0;

protected:
    AHouseAIController& Bot;
};

/**
 * A player the server plays itself. It walks the navmesh and otherwise only does what a person's keys can do, through
 * the same requests and with the same checks. It exists on the server alone; everybody else sees a player state and a body.
 */
UCLASS()
class AHouseAIController : public AAIController
{
    GENERATED_BODY()

public:
    AHouseAIController();

    virtual void Tick(float DeltaSeconds) override;
    virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;

    void Hear(const FHouseNoise& Noise);
    /** A kid was bonked, lifted, put away or set free: whatever it had in mind is off. */
    void NotifyDetention();

    AHouseCharacter* GetBody() const;
    const FHouseBotSkill& GetSkill() const;
    /** The server's clock. */
    double GetNow() const;
    FVector GetFeet() const;

    /** Walks there, and keeps at it until it arrives, is told otherwise or gives up. False if there is no way. */
    bool Go(const FVector& Where, float Radius = 55.f);
    void Halt();
    bool IsGoing() const { return bHasGoal; }
    bool IsNear(const FVector& Where, float Radius) const;
    /** A place that turned out not to work is left alone for a while. */
    void GiveUpOn(const FVector& Where, float Seconds = 12.f);
    bool HasGivenUpOn(const FVector& Where) const;
    /** Somewhere to stand within Range of a point with nothing in between. */
    bool FindStand(const FVector& Point, const AActor& Target, float Range, FVector& OutFloor) const;
    bool FindFloor(const FVector& Near, const FVector& Extent, FVector& OutFloor) const;
    bool FindRandomFloor(const FVector& Around, float Radius, FVector& OutFloor) const;

    void LookAt(const FVector& Point, float DegreesPerSecond = 360.f);
    void LookAhead() { bLooking = false; }
    /** Degrees between where it looks and where it means to. */
    float GetLookError() const;

    /** Nothing solid between a body's eyes and a point. */
    bool HasClearView(const FVector& Point, const AActor* Ignored = nullptr, const AActor* AlsoIgnored = nullptr) const;

    /** What this bot is after, so that no other goes for the same. */
    TWeakObjectPtr<const AActor> Claim;
    bool IsClaimedByAnother(const AActor& Target) const;

    const TCHAR* GetPlanName() const;
    FHouseBotBrain* GetBrain() const { return Brain.Get(); }
    /** How often it had to free itself, and how often that failed. */
    int32 GetRecoveries() const { return Recoveries; }
    int32 GetGoalsGivenUp() const { return GoalsGivenUp; }

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

private:
    void Think();
    bool RequestPath();
    /** Off a bed, a table or whatever else paths do not lead away from: straight to the nearest floor that the goal can be reached from. */
    bool StepOff();
    /** Climbs, slides or jumps when the path says so. */
    void FollowShortcut();
    /** A kid with a latched door ahead goes to the latch and picks it. False if there is none. */
    bool PickLatch();
    /** On its feet on the trampoline with a landing in mind, a bot is off to it. */
    bool BounceOff();
    const UClass* GetShortcut() const;
    void WatchProgress(float DeltaSeconds);
    void FreeYourself();
    /** To whichever side there is more room. */
    void SideStep(const FVector& Ahead, float Seconds);

    TUniquePtr<FHouseBotBrain> Brain;
    /** How the body turned before, for a player who gets it back. */
    FRotator UsualTurn = FRotator::ZeroRotator;
    bool bUsuallyFacesView = false;
    FTimerHandle ThinkTimer;

    FVector Goal = FVector::ZeroVector;
    float GoalRadius = 0.f;
    bool bHasGoal = false;
    double NextPathAt = 0.0;
    /** The feet are still on the way to the goal before this one. */
    bool bOnOldPath = false;
    int32 FailedPaths = 0;
    /** Goals in a row that there was no way to from here. */
    int32 Stranded = 0;

    FVector Progress = FVector::ZeroVector;
    float WatchedSeconds = 0.f;
    int32 TimesStuck = 0;
    double SideStepUntil = 0.0;
    FVector SideStepDirection = FVector::ZeroVector;
    int32 Recoveries = 0;
    int32 GoalsGivenUp = 0;
    struct FDeadEnd { FVector Where; double Until; };
    TArray<FDeadEnd> DeadEnds;

    bool bWasBusy = false;
    double NextClimbAt = 0.0;
    /** Where the trampoline is to take this bot. */
    TOptional<FVector> BounceTo;
    bool bLooking = false;
    FVector LookPoint = FVector::ZeroVector;
    float TurnRate = 360.f;
};
