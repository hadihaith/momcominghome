#pragma once

#include "GameFramework/Actor.h"
#include "HouseCage.generated.h"

class AHouseHider;
class AHouseSeeker;
class UMaterialInstanceDynamic;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

struct FHouseLockVisual
{
    uint8 Note = 0;
    uint8 Progress = 0;
    float Pulse = 0.f;
    bool bWrong = false;
};

USTRUCT()
struct FHouseLockPress
{
    GENERATED_BODY()

    UPROPERTY()
    double At = 0.0;

    UPROPERTY()
    uint8 Note = 0;

    UPROPERTY()
    bool bCorrect = true;
};

USTRUCT()
struct FHouseCagePuzzle
{
    GENERATED_BODY()

    UPROPERTY()
    TObjectPtr<AHouseHider> Solver;

    UPROPERTY()
    double StartedAt = 0.0;

    UPROPERTY()
    int32 MelodySeed = 0;

    UPROPERTY()
    uint8 Progress = 0;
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
    bool HasPrisoner() const;
    bool Deposit(AHouseSeeker& Mom);
    bool StartPuzzle(AHouseHider& Kid);
    bool SubmitNote(AHouseHider& Kid, uint8 Note);
    FString PuzzlePrompt(const AHouseHider& Kid, double Now) const;
    FHouseLockVisual LockVisual(double ServerTime) const;
    static const FLinearColor& NoteColor(int32 Index);

protected:
    virtual void BeginPlay() override;

private:
    double Now() const;
    bool CanReach(const AActor& Player) const;
    void ReleasePrisoners();
    void ResetPuzzle();
    uint8 GetNote(int32 Index) const;

    UPROPERTY()
    TObjectPtr<USceneComponent> GateVisual;

    UPROPERTY()
    TObjectPtr<USoundBase> NoteSound;

    UPROPERTY()
    TObjectPtr<USoundBase> UnlockSound;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> NoteButtons;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> NoteMaterials;

    UPROPERTY(Replicated)
    FHouseCagePuzzle Puzzle;

    UPROPERTY(Replicated)
    FHouseLockPress LockPress;

    UPROPERTY(Replicated)
    double GateOpenedAt = 0.0;

    double LastCueStart = 0.0;
    int32 LastCueIndex = INDEX_NONE;
    double LastHeardPress = 0.0;
    double LastHeardUnlock = 0.0;
};
