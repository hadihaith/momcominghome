#pragma once

#include "GameFramework/Actor.h"
#include "HouseTypes.h"
#include "HouseSpot.generated.h"

class AHouseDecoy;
class AHouseHider;
class AHouseSeeker;
class UBoxComponent;
class UHouseSpotAnimatorComponent;
class UMaterialInterface;
class UStaticMeshComponent;
class UTextRenderComponent;

USTRUCT(BlueprintType)
struct FHouseSpotRepState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    EHidingSpotState State = EHidingSpotState::Empty;

    UPROPERTY(BlueprintReadOnly)
    EHidingSpotEvent LastEvent = EHidingSpotEvent::None;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<AHouseHider> Occupant;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<AHouseSeeker> CheckingSeeker;

    /** A pillow tucked in where a kid would be. Only ever in an otherwise empty spot. */
    UPROPERTY()
    TObjectPtr<AHouseDecoy> Decoy;

    UPROPERTY(BlueprintReadOnly)
    int32 EventId = 0;

    UPROPERTY(BlueprintReadOnly)
    double StateStartedAt = 0.0;

    UPROPERTY(BlueprintReadOnly)
    double StateEndsAt = 0.0;

    UPROPERTY(BlueprintReadOnly)
    bool bOccupantTalking = false;
};

UCLASS()
class AHouseSpot : public AActor
{
    GENERATED_BODY()

public:
    AHouseSpot();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
    TObjectPtr<UBoxComponent> HitBox;

    UPROPERTY(VisibleAnywhere, Category = "Hiding")
    TObjectPtr<UTextRenderComponent> Label;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
    TObjectPtr<UHouseSpotAnimatorComponent> SpotAnimator;

    UPROPERTY(VisibleAnywhere, Category = "Hiding")
    TArray<TObjectPtr<UStaticMeshComponent>> RustlePuffs;

    UPROPERTY(EditDefaultsOnly, Category = "Hiding")
    TObjectPtr<UMaterialInterface> PuffMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    FString SpotName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    EHidingSpotArchetype Archetype = EHidingSpotArchetype::Auto;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    bool bDusty = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    EHouseVoice Voice = EHouseVoice::Muffled;

    UPROPERTY(EditAnywhere, Category = "Hiding", meta = (MakeEditWidget = true))
    FVector ExitOffset = FVector(-130, 0, 55);

    AHouseHider* GetOccupant() const { return RepState.Occupant.Get(); }
    EHidingSpotState GetSpotState() const { return RepState.State; }
    const FHouseSpotRepState& GetRepState() const { return RepState; }
    EHidingSpotArchetype GetResolvedArchetype() const;

    void SetOccupant(AHouseHider* Hider);
    AHouseDecoy* GetDecoy() const { return RepState.Decoy.Get(); }
    /** Server: tucks a decoy in, or takes it out with null. */
    void SetDecoy(AHouseDecoy* Decoy);
    /** Server: the spot shuffles as if someone were in it. */
    void RustleDecoy();
    bool CanEnter(const AHouseHider& Hider) const;
    bool CanManualCheck(const AHouseSeeker& Seeker) const;
    bool BeginEnter(AHouseHider& Hider);
    bool BeginExit(AHouseHider& Hider);
    bool BeginManualCheck(AHouseSeeker& Seeker);
    void FinishEnter(AHouseHider* Expected = nullptr);
    void FinishExit(AHouseHider* Expected = nullptr);
    bool HandleSlipperImpact(const FVector& ImpactPoint, AHouseSeeker* Thrower = nullptr);
    void NotifySneeze(bool bSuppressed);
    void NotifyRestlessTell();
    void NotifyFart();
    void SetOccupantTalking(bool bTalking);
    void ClearOccupantImmediate(AHouseHider* Expected = nullptr);
    void ClearCheckingSeeker(AHouseSeeker* Expected = nullptr);
    void ResetForNewRound();

    FVector GetExitLocation() const;
    FVector GetOutwardDirection() const;
    FVector GetHiddenPoseLocation() const;
    FRotator GetHiddenPoseRotation() const;
    FTransform GetPeekCameraTransform() const;
    bool IsDoorVisuallyOpen() const;
    bool HasActiveSneezeAlert(double LocalNow) const;
    bool HasActiveBustedBanner(double LocalNow) const;

    void TriggerShake(float Intensity = 1.f, float Duration = 0.55f);
    void ResolveManualCheck();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void OnConstruction(const FTransform& Transform) override;

private:
    UFUNCTION()
    void OnRep_SpotState();

    void FinishFlushedOpen();
    void FinishCheckedEmpty();
    void FlushSpotNet();
    double ServerNow() const;

    UPROPERTY(ReplicatedUsing = OnRep_SpotState)
    FHouseSpotRepState RepState;

    FVector BaseLabelLocation = FVector(-24, 0, 72);
    int32 LastProcessedEventId = 0;
    double SneezeAlertUntil = 0.0;
    double BustedBannerUntil = 0.0;
    FTimerHandle StateTimer;
    FTimerHandle CheckTimer;
};
