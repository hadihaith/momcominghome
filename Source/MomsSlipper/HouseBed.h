#pragma once

#include "HouseSpot.h"
#include "HouseBed.generated.h"

class USoundBase;

/** What gives a kid away who only pretends to be asleep. Every one of them can be seen or heard, and none is ever spelled out before Mom looks. */
UENUM()
enum class EHouseBedTell : uint8
{
    None,
    /** Chocolate around the mouth. */
    Smudges,
    /** Still holding the snack. */
    Snack,
    /** Out of breath from the stairs. */
    Panting,
    /** One foot did not make it under the blanket. */
    Sock,
    Rumble
};

/** What Mom finds when she looks under the blanket. */
UENUM()
enum class EHouseBedCheck : uint8
{
    Empty, Asleep, Busted
};

/**
 * A bed, or a sleeping bag, for Midnight Snack Run; in the other modes it is furniture. The kid in it stays in plain sight with a
 * blanket up to the chin, and is safe for as long as Mom believes it.
 *
 * It stands on the mattress in the middle of the sleeper. The pillow is at -X, the feet are at +X.
 */
UCLASS()
class AHouseBed : public AHouseSpot
{
    GENERATED_BODY()

public:
    AHouseBed();

    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    virtual bool IsBed() const override { return true; }
    virtual bool IsOpen() const override;
    virtual bool CanManualCheck(const AHouseSeeker& Seeker) const override;
    virtual FVector GetReachPoint() const override;
    virtual FVector GetHoldPoint(const FVector& From) const override;
    virtual FVector GetHiddenPoseLocation() const override;
    virtual FRotator GetHiddenPoseRotation() const override { return GetActorRotation(); }
    virtual FTransform GetPeekCameraTransform() const override;
    virtual FVector GetPromptLocation() const override;
    virtual EHouseHighlight GetBustHighlight() const override;
    virtual void ResolveManualCheck() override;
    virtual void ResetForNewRound() override;

    /** What Mom would find right now. */
    EHouseBedCheck CheckBed() const;
    /** Until Mom may look into it again. The same for everybody, whoever is in there. */
    float GetRestRemaining() const;
    /** Server: the stomach of the kid in it goes off. */
    void NotifyRumble();
    /** The bed this kid is in, if they are in one. */
    static AHouseBed* FindUnder(const AHouseHider& Kid);

    /** The covers as they lie on an empty bed. Their origin is the foot end, where Mom throws them. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bed")
    TObjectPtr<UStaticMeshComponent> Cover;

    /** The shape of a kid under them. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bed")
    TObjectPtr<UStaticMeshComponent> Lump;

    /** The middle of the doorway that Mom would come through, for the kid to keep an eye on. */
    UPROPERTY(EditAnywhere, Category = "Bed", meta = (MakeEditWidget = true))
    FVector Door = FVector(400, 0, 100);

    /** Along and across: the covers were made for one kid, 142 by 120 cm. */
    UPROPERTY(EditAnywhere, Category = "Bed")
    FVector2D CoverSize = FVector2D(1, 1);

protected:
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void ApplySpotState() override;
    virtual void OnSpotEvent(EHidingSpotEvent Event) override;

private:
    void BuildSock();
    /** 0 up to the chin, 1 gone. */
    void SpreadCover(float Pull);
    void ShowHem(bool bShow, const FTransform& Eyes);

    /** Server time. */
    UPROPERTY(Replicated)
    double RestedAt = 0.0;

    /** One foot in a striped sock. */
    UPROPERTY(VisibleAnywhere, Category = "Bed")
    TObjectPtr<USceneComponent> Sock;

    /** The edge of the blanket, pulled up to the nose of the player who peeks over it. */
    UPROPERTY(VisibleAnywhere, Category = "Bed")
    TObjectPtr<UStaticMeshComponent> Hem;

    UPROPERTY()
    TObjectPtr<USoundBase> WhooshSound;

    UPROPERTY()
    TObjectPtr<USoundBase> AsleepSound;

    UPROPERTY()
    TObjectPtr<USoundBase> AhaSound;

    float Filled = 0.f;
    float Pulled = 0.f;
    bool bSockBuilt = false;
};
