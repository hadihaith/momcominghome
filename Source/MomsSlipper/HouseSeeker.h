#pragma once

#include "HouseCharacter.h"
#include "HouseSeeker.generated.h"

class AHouseSlipper;
class AHouseHider;
class AHouseSpot;
class UAnimMontage;
class UAnimSequence;
class USoundBase;

USTRUCT()
struct FHouseCarryGesture
{
    GENERATED_BODY()

    UPROPERTY()
    double StartedAt = -1.0;

    UPROPERTY()
    float FacingYaw = 0.f;

    UPROPERTY()
    bool bSetDown = false;
};

UCLASS(Blueprintable)
class AHouseSeeker : public AHouseCharacter
{
    GENERATED_BODY()

public:
    AHouseSeeker();

    UPROPERTY(EditDefaultsOnly, Category = "Slipper")
    TSubclassOf<AHouseSlipper> SlipperClass;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Slipper")
    TObjectPtr<AHouseSlipper> Slipper;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Slipper")
    double StunnedUntil = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Hiding")
    double CheckBusyUntil = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_PassedOut, BlueprintReadOnly, Category = "Slipper")
    bool bPassedOut = false;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> ThrowAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> StunRageAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> GetUpAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Animation")
    TObjectPtr<UAnimSequence> SpotCheckAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundBase> PassOutSound;

    UFUNCTION(BlueprintCallable, Category = "Slipper")
    void RequestThrow();

    void Stun();
    AHouseHider* FindDownedKid() const;
    AHouseSpot* FindNearbySpot() const;
    bool DetentionCheckAllowed() const;
    void ClearCarriedKid(const AHouseHider& Kid);
    void HandleCarryInteraction();
    void HandleCheckSpotRequest(AHouseSpot* Spot);
    void BeginSpotCheck(const AHouseSpot& Spot, float WindupSeconds);
    void BeginSpotCheckRecovery(float RecoverySeconds);
    void AnimateSetDown(const FVector& Seat);

    UPROPERTY(Replicated)
    TObjectPtr<AHouseHider> CarriedKid;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual bool AllowsMovementInput() const override;
    virtual bool AllowsProceduralMeshPhysics() const override { return !bPassedOut; }
    virtual void RefreshSkin() override;

private:
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    friend class FHouseBugFixRegressionTest;
#endif
    FVector ResolveThrow() const;
    void BeginGetUpFromPassOut();
    void EndStun();
    void SetCarryGesture(bool bSetDown, const FVector& Target);
    void UpdateCarryAnimation();

    UPROPERTY(Replicated)
    FHouseCarryGesture CarryGesture;

    UPROPERTY()
    TObjectPtr<UAnimSequence> LiftAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CarryHoldAnim;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> CarryHoldMontage;

    double PlayedCarryGestureAt = -1.0;
    void InteractWithKid();

    UFUNCTION(Server, Reliable)
    void ServerInteractWithKid();

    UFUNCTION()
    void OnRep_PassedOut();

    UFUNCTION(Server, Reliable)
    void ServerThrow();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayThrowAnim();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayStunAnim();

    UFUNCTION(NetMulticast, Reliable)
    void MulticastPlayGetUpAnim();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastEndStun();

    UFUNCTION(NetMulticast, Unreliable)
    void MulticastPlayCheckAnim(float FacingYaw);

    UPROPERTY(Replicated)
    FVector_NetQuantize PassOutAnchor;

    UPROPERTY(Replicated)
    FVector_NetQuantize10 PassOutImpulse;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> ActiveStunMontage;

    FVector PassOutOrigin = FVector::ZeroVector;
    bool bApplyPassOut = false;
    FTimerHandle GetUpTimer;
    FTimerHandle StunTimer;
};
