#pragma once

#include "Components/ActorComponent.h"
#include "GameFramework/Controller.h"
#include "HouseGameMode.h"
#include "HouseMischief.h"
#include "HouseTutorial.generated.h"

class AHouseCharacter;
class AHouseController;
class AHouseProp;
class UInputComponent;
enum class EHouseAction : uint8;
enum class EHouseIcon : uint8;

/** House Boot Camp, in order. Kid lessons first, then Mom's. */
enum class EHouseTutorialStep : uint8
{
    Waiting, Scramble, Dodge, Hide, Pranks, Jailbreak, Snipe, Flush, Deposit, Done
};

/** One line of the objective card. */
struct FHouseTutorialTask
{
    TArray<EHouseAction, TInlineAllocator<4>> Keys;
    const TCHAR* Text = TEXT("");
    bool bDone = false;
};

/** A title that covers the screen while the next lesson is set up behind it. */
struct FHouseTutorialSplash
{
    static constexpr float CoverSeconds = 0.4f;
    static constexpr float LeaveAt = 1.65f;
    static constexpr float TotalSeconds = 2.1f;

    const TCHAR* Title = nullptr;
    const TCHAR* Subtitle = TEXT("");
    EHouseIcon Icon = static_cast<EHouseIcon>(0);
    bool bMom = false;
    float Age = 0.f;

    bool IsOn() const { return Title != nullptr; }
};

/** Gives a practice dummy a name, a role and an outfit, so the house treats it like any player. It never acts on its own. */
UCLASS()
class AHouseTutorialPuppet : public AController
{
    GENERATED_BODY()
};

/** "Go here": a glowing ring on the floor under a bobbing diamond. */
UCLASS()
class AHouseTutorialBeacon : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseTutorialBeacon();
    virtual void Tick(float DeltaSeconds) override;
    /** Top is how high the marked thing reaches. */
    void Point(const FVector& Floor, float Top);

protected:
    virtual void BuildLook() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Halo;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Diamond;

    float Height = 120.f;
};

/** Runs House Boot Camp: sets up each lesson, watches for it to be done and moves on. Lives on AHouseTutorialMode only. */
UCLASS()
class UHouseTutorialDirector : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseTutorialDirector();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;

    /** Null everywhere but in the tutorial. */
    static UHouseTutorialDirector* Get(const UWorld* World);

    EHouseTutorialStep GetStep() const { return Step; }
    static bool IsMomStep(const EHouseTutorialStep Which) { return Which >= EHouseTutorialStep::Snipe; }
    static const TCHAR* GetTitle(EHouseTutorialStep Which);
    /** Changes whenever the card has new lines on it. */
    int32 GetRevision() const { return Revision; }
    const TArray<FHouseTutorialTask>& GetTasks() const { return Tasks; }
    const FString& GetHint() const { return Hint; }
    /** The slipper is a moment away: roll now. */
    bool IsSlipperComing() const { return bRollNow; }
    const FHouseTutorialSplash& GetSplash() const { return Splash; }

    bool HasMarker() const { return bMarker; }
    const FVector& GetMarkerPlace() const { return MarkerPlace; }
    const FString& GetMarkerLabel() const { return MarkerLabel; }
    EHouseIcon GetMarkerIcon() const { return MarkerIcon; }

    /** TAB. */
    void SkipStep();
    /** From the top, with nothing left over from the last run. */
    void Restart();
    /** EXIT TUTORIAL in the menu, or Enter at the end: clears the dummies away and goes back to the home screen. */
    void Exit();
    /** Practice dummies, their player states and the beacon. */
    int32 CountLeftovers() const;

private:
    enum class EThrow : uint8 { Ready, Windup, Flying, Recover };

    AHouseTutorialMode& GetMode() const;
    AHouseController* GetPlayer() const;
    AHouseHider* GetKid() const;
    AHouseSeeker* GetMom() const;

    void BindKeys(AHouseController& Player);
    void BindActions();
    void ConfirmExit();
    void ConfirmRestart();
    void CleanUp();
    void BeginSplash(const TCHAR* Title, const TCHAR* Subtitle, EHouseIcon Icon, bool bMom, EHouseTutorialStep Next);
    void BeginStep(EHouseTutorialStep Next);
    void Advance();
    void RunStep();
    /** Ticks off a line of the card, and starts the cheer after the last one. */
    void Finish(int32 Task);
    bool IsFinished(const int32 Task) const { return Tasks.IsValidIndex(Task) && Tasks[Task].bDone; }
    void SetHint(const TCHAR* Text);

    void RunScramble(const AHouseHider& Kid);
    void RunDodge(AHouseHider& Kid);
    void RunHide(AHouseHider& Kid);
    void RunPranks(AHouseHider& Kid);
    void RunJailbreak(const AHouseHider& Kid);
    void RunFlush();
    void RunDeposit(const AHouseSeeker& Player);
    /** Whatever the dummies do by themselves, also while a lesson's cheer is playing. */
    void MoveDummies(float DeltaSeconds);
    void UpdateMarker();
    void Mark(const FVector& Place, EHouseIcon Icon, const TCHAR* Label, float Top);

    /** Swaps the player's body. Feet are on the living-room floor. */
    void PlayAs(EHouseRole PlayerRole, const FVector& Feet, float Yaw);
    /** Keeps the kid the player already has when it is up and about. */
    void EnsureKid(const FVector& Feet, float Yaw);
    AHouseCharacter* SpawnDummy(UClass* Class, EHouseRole DummyRole, const TCHAR* Name, const FVector& Feet, float Yaw) const;
    void SpawnMom(const FVector& Feet, float Yaw);
    void SpawnTimmy(const FVector& Feet, float Yaw);
    void DismissMom();
    void DismissTimmy();
    bool CanMomSee(const AHouseHider& Kid) const;

    UPROPERTY(Transient)
    TObjectPtr<AHouseSeeker> MomDummy;

    UPROPERTY(Transient)
    TObjectPtr<AHouseHider> Timmy;

    UPROPERTY(Transient)
    TObjectPtr<AHouseTutorialBeacon> Beacon;

    UPROPERTY(Transient)
    TObjectPtr<UInputComponent> Keys;

    UPROPERTY()
    TObjectPtr<USoundBase> TaskSound;

    UPROPERTY()
    TObjectPtr<USoundBase> StepSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SplashSound;

    UPROPERTY()
    TObjectPtr<USoundBase> FinishSound;

    EHouseTutorialStep Step = EHouseTutorialStep::Waiting;
    EHouseTutorialStep AfterSplash = EHouseTutorialStep::Waiting;
    TArray<FHouseTutorialTask> Tasks;
    FHouseTutorialSplash Splash;
    FString Hint;
    FString MarkerLabel;
    FVector MarkerPlace = FVector::ZeroVector;
    EHouseIcon MarkerIcon = static_cast<EHouseIcon>(0);
    int32 Revision = 0;
    /** Seconds of cheering left before the next lesson. */
    float CheerLeft = 0.f;
    /** Seconds since the lesson last changed in any way. */
    float ActAge = 0.f;
    /** Until Timmy's next cry or sneeze. */
    float NoiseIn = 0.f;
    FRotator LookedFrom = FRotator::ZeroRotator;
    EThrow Throw = EThrow::Ready;
    int32 SneezesHeld = 0;
    bool bMarker = false;
    bool bRolled = false;
    bool bRollNow = false;
    bool bSneezeSent = false;
    bool bRunBack = false;
    bool bLeaving = false;
};

/**
 * House Boot Camp. A standalone game of its own, opened over the home screen and thrown away with its world, so nothing
 * in it can reach a real round: no timer, no chaos events, no score and no ending.
 */
UCLASS()
class AHouseTutorialMode : public AHouseGameMode
{
    GENERATED_BODY()

public:
    AHouseTutorialMode();

    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void InitGameState() override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual void UpdateCageScore() override {}
    virtual void NotifyKidCaged(AHouseHider& Kid) override {}

    void SetPracticePhase(EHousePhase Phase);
    UHouseTutorialDirector* GetDirector() const { return Director; }

private:
    UPROPERTY(VisibleAnywhere, Category = "Tutorial")
    TObjectPtr<UHouseTutorialDirector> Director;
};
