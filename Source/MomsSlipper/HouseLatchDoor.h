#pragma once

#include "HouseFixture.h"
#include "HouseLatchDoor.generated.h"

class UBoxComponent;
class UMaterialInterface;

/**
 * A sliding door that lives in the wall beside its doorway until Mom flips the child-proof latch. A latched door keeps kids in or out
 * until one of them has picked it on tiptoe. Mom is tall enough to walk straight through: it slides aside for her.
 * Placed in the middle of the doorway, on the floor, with Y along the wall. The leaf comes from -Y and the latch is at +Y.
 */
UCLASS()
class AHouseLatchDoor final : public AHouseFixture
{
    GENERATED_BODY()

public:
    AHouseLatchDoor();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual FVector GetInteractPoint() const override;
    virtual bool IsUsableBy(const AHouseHider& Kid) const override { return bLatched && IsAvailable(); }
    virtual const TCHAR* GetKidPrompt() const override { return TEXT("Unlatch"); }
    virtual float GetHoldSeconds() const override { return HouseLatchTuning::UnlatchSeconds; }
    virtual const TCHAR* GetMomPrompt(const AHouseSeeker& Mom) const override;
    virtual void UseByMom(AHouseSeeker& Mom) override;

    /** Server. Not while somebody stands in the doorway. With one too many latched, the one latched first springs open. */
    bool SetLatched(bool bLatch);
    bool IsLatched() const { return bLatched; }
    /** On this machine, right now: latched, and with nobody it slides aside for. */
    bool IsShut() const { return bShut; }
    bool IsInDoorway(const FVector& Point, float Margin = 0.f) const;
    /** Whether a body here, close to the door, has to go through it to get there. */
    bool IsInTheWay(const FVector& Here, const FVector& There) const;

    static TArray<AHouseLatchDoor*, TInlineAllocator<4>> GetAll(const UWorld* World);
    /** Server: every latch open. */
    static void ResetAll(const UWorld& World);

    /** Of the doorway, in cm. */
    UPROPERTY(EditAnywhere, Category = "Latch")
    float Width = 400.f;

    UPROPERTY(EditAnywhere, Category = "Latch")
    float Height = 430.f;

    /** How far off the middle of the wall the leaf runs. */
    UPROPERTY(EditAnywhere, Category = "Latch")
    float Track = 0.f;

    /** A glazed door to the garden, instead of a panelled one. */
    UPROPERTY(EditAnywhere, Category = "Latch")
    TObjectPtr<UMaterialInterface> Glass;

    UPROPERTY(EditAnywhere, Category = "Latch")
    TObjectPtr<UMaterialInterface> Wood;

    /** The line around each panel, and the pull. */
    UPROPERTY(EditAnywhere, Category = "Latch")
    TObjectPtr<UMaterialInterface> Inlay;

protected:
    virtual void BeginPlay() override;
    virtual void BuildLook() override;
    virtual void FinishHold(AHouseHider& Kid) override;

private:
    bool ShouldBeShut() const;
    void SetShut(bool bNowShut);
    void AddSlab(const FVector& Location, const FVector& Size, UMaterialInterface* Material);

    UFUNCTION()
    void OnRep_Latched();
    void ApplyLatch();

    UPROPERTY(ReplicatedUsing = OnRep_Latched)
    bool bLatched = false;

    UPROPERTY(Replicated)
    double LatchedAt = -100.0;

    UPROPERTY(VisibleAnywhere, Category = "Latch")
    TObjectPtr<UBoxComponent> Solid;

    UPROPERTY(VisibleAnywhere, Category = "Latch")
    TObjectPtr<USceneComponent> Leaf;

    /** One on either face of the wall. */
    UPROPERTY(VisibleAnywhere, Category = "Latch")
    TObjectPtr<USceneComponent> Flips[2];

    UPROPERTY()
    TObjectPtr<USoundBase> LatchSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SlideSound;

    /** 0 inside the wall, 1 across the doorway. */
    float Closed = 0.f;
    float Flipped = 0.f;
    bool bShut = false;
};
