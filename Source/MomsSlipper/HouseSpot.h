#pragma once

#include "GameFramework/Actor.h"
#include "HouseTypes.h"
#include "HouseSpot.generated.h"

class AHouseDecoy;
class AHouseHider;
class AHouseSeeker;
enum class EHouseHighlight : uint8;
class UBoxComponent;
class UHouseSpotAnimatorComponent;
class UMaterialInterface;
class UStaticMeshComponent;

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

    /** Server time of LastEvent, so late joiners do not replay it. */
    UPROPERTY(BlueprintReadOnly)
    double EventAt = 0.0;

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

    /** A bush: it has no door to open, rustles like leaves, and shakes when the kid inside shuffles about. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    bool bLeafy = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hiding")
    EHouseVoice Voice = EHouseVoice::Muffled;

    UPROPERTY(EditAnywhere, Category = "Hiding", meta = (MakeEditWidget = true))
    FVector ExitOffset = FVector(-130, 0, 55);

    AHouseHider* GetOccupant() const { return RepState.Occupant.Get(); }
    EHidingSpotState GetSpotState() const { return RepState.State; }
    const FHouseSpotRepState& GetRepState() const { return RepState; }
    EHidingSpotArchetype GetResolvedArchetype() const;

    AHouseDecoy* GetDecoy() const { return RepState.Decoy.Get(); }
    /** Server: tucks a decoy in, or takes it out with null. */
    void SetDecoy(AHouseDecoy* Decoy);
    /** Server: the spot shuffles as if someone were in it. */
    void RustleDecoy();
    /** One of the beds of Midnight Snack Run: whoever is in it stays in plain sight. */
    virtual bool IsBed() const { return false; }
    /** Whether this mode has any use for it. */
    virtual bool IsOpen() const { return true; }
    bool CanEnter(const AHouseHider& Hider) const;
    virtual bool CanManualCheck(const AHouseSeeker& Seeker) const;
    /** EnteredAt is the server's time on the kid's own screen, 0 for now. */
    bool BeginEnter(AHouseHider& Hider, double EnteredAt = 0.0);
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
    virtual void ResetForNewRound();

    FVector GetExitLocation() const;
    /** What a hand has to reach to get in, or to look inside. */
    virtual FVector GetReachPoint() const { return GetActorLocation(); }
    /** What a Mom standing there takes hold of. */
    virtual FVector GetHoldPoint(const FVector& From) const { return GetActorLocation(); }
    FVector GetOutwardDirection() const;
    /** Where the HUD's key prompt goes: over the edge of the entrance that the kid comes out of. */
    virtual FVector GetPromptLocation() const;
    /** Dust, or leaves. */
    FLinearColor GetPuffColor() const;
    virtual FVector GetHiddenPoseLocation() const;
    virtual FRotator GetHiddenPoseRotation() const;
    virtual FTransform GetPeekCameraTransform() const;
    /** What a photo of somebody being caught in here is called. */
    virtual EHouseHighlight GetBustHighlight() const;
    bool IsDoorVisuallyOpen() const;
    bool HasActiveSneezeAlert(double LocalNow) const;

    virtual void ResolveManualCheck();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void ApplySpotState();
    /** Something has only just happened here, on this machine. */
    virtual void OnSpotEvent(EHidingSpotEvent Event) {}
    void RaiseEvent(EHidingSpotEvent Event);
    void FlushSpotNet();

    UPROPERTY(ReplicatedUsing = OnRep_SpotState)
    FHouseSpotRepState RepState;

private:
    UFUNCTION()
    void OnRep_SpotState();

    void FinishFlushedOpen();
    void FinishCheckedEmpty();
    double ServerNow() const;

    int32 LastProcessedEventId = 0;
    double SneezeAlertUntil = 0.0;
    FTimerHandle StateTimer;
    FTimerHandle CheckTimer;
};
