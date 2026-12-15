#pragma once

#include "GameFramework/Actor.h"
#include "HouseTypes.h"
#include "HouseCage.generated.h"

class AHouseHider;
class AHouseSeeker;
class UMaterialInstanceDynamic;
class USceneComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

struct FHouseLockVisual
{
    EPlaypenLockState State = EPlaypenLockState::Idle;
    uint8 ActiveNote = 0;
    float Pulse = 0.f;
    bool bWrong = false;
    bool bShowingCue = false;
    uint8 Progress = 0;
    uint8 SequenceLength = 3;
    int8 CurrentHighlightIndex = INDEX_NONE;
    float TimeRemaining = 0.f;
    float TimeRatio = 0.f;
    float ShakeOffset = 0.f;
    bool bAlertActive = false;
};

USTRUCT()
struct FHousePlaypenLockData
{
    GENERATED_BODY()

    UPROPERTY()
    EPlaypenLockState State = EPlaypenLockState::Idle;

    UPROPERTY()
    TObjectPtr<AHouseHider> ActiveRescuer;

    UPROPERTY()
    TArray<uint8> Sequence;

    UPROPERTY()
    int32 SequenceGenerationId = 0;

    UPROPERTY()
    uint8 CurrentStepIndex = 0;

    UPROPERTY()
    int8 CurrentHighlightIndex = INDEX_NONE;

    UPROPERTY()
    double PhaseStartedAt = -1.0;

    UPROPERTY()
    double LockoutEndTime = 0.0;

    UPROPERTY()
    uint8 LastPressedNote = 0;

    UPROPERTY()
    uint8 LastPressResult = 0;

    UPROPERTY()
    int32 PressEventId = 0;

    UPROPERTY()
    int32 UnlockEventId = 0;

    UPROPERTY()
    int32 AlertEventId = 0;
};

UCLASS()
class AHouseCage : public AActor
{
    GENERATED_BODY()

public:
    AHouseCage();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    static AHouseCage* FindReachable(const AActor& Player);
    static AHouseCage* FindActiveFor(const AHouseHider& Kid);
    static AHouseCage* FindAny(const UWorld* World);

    bool HasPrisoner() const;
    int32 GetPrisonerCount() const;
    bool IsSolver(const AHouseHider& Kid) const;
    const FHousePlaypenLockData& GetLockData() const { return LockData; }
    bool Deposit(AHouseSeeker& Mom);
    bool StartPuzzle(AHouseHider& Kid);
    bool SubmitNote(AHouseHider& Kid, uint8 Note);
    void CancelPuzzle(AHouseHider* ExpectedSolver = nullptr);
    void ResetForNewRound();
    void ForceSequenceForTest(const TArray<uint8>& CustomSequence);
    bool HasActiveMomAlert(double LocalTime) const;
    FVector GetLockWorldLocation() const;
    FString PuzzlePrompt(const AHouseHider& Kid, double Now) const;
    FHouseLockVisual LockVisual(double LocalTime) const;
    static const FLinearColor& NoteColor(int32 Index);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;

private:
    UFUNCTION()
    void OnRep_LockData();

    void OnLockDataUpdated();
    void UpdateTickState();
    void FlushCageNet();
    void StartNewSequence(double ServerTime);
    void ReleasePrisoners(AHouseHider* Rescuer);
    void ResetPuzzle();
    double ServerNow() const;
    double ClientLocalNow() const;
    bool CanReach(const AActor& Player, bool bMaintaining = false) const;
    void PlaySpatialChime(uint8 Note, bool bLocalSolver, bool bWrong) const;

    UPROPERTY()
    TObjectPtr<USceneComponent> GateVisual;

    UPROPERTY()
    TObjectPtr<USoundBase> NoteSound;

    UPROPERTY()
    TObjectPtr<USoundBase> WrongSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UnlockSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CelebrationSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> LockAttenuation;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> AlarmAttenuation;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> NoteButtons;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> NoteMaterials;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> ProgressPips;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> PipMaterials;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> BurstParticles;

    UPROPERTY(ReplicatedUsing = OnRep_LockData)
    FHousePlaypenLockData LockData;

    UPROPERTY(Replicated)
    double GateOpenedAt = 0.0;

    EPlaypenLockState SeenState = EPlaypenLockState::Idle;
    int32 SeenGenerationId = 0;
    int8 SeenHighlightIndex = INDEX_NONE;
    int32 SeenPressEventId = 0;
    int32 SeenUnlockEventId = 0;
    int32 SeenAlertEventId = 0;

    double LocalPhaseAt = -100.0;
    double LocalCueAt = -100.0;
    uint8 LocalCueNote = 0;
    double LocalPressAt = -100.0;
    uint8 LocalPressNote = 0;
    bool bLocalPressWrong = false;
    double LocalUnlockAt = -100.0;
    double LocalAlertAt = -100.0;
};
