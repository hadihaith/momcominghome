#pragma once

#include "Components/ActorComponent.h"
#include "HouseSpectatorCam.generated.h"

class ACameraActor;
class AHouseController;
class APlayerState;
enum class EHouseAction : uint8;

enum class EHouseSpectator : uint8
{
    /** Plays, and has eyes of their own. */
    None,
    /** A kid in the playpen: may look in on friends who are still free, and on nobody else. */
    Detained,
    /** Came in the middle of a round and is on nobody's side: may follow anybody, or see the whole house. */
    Waiting
};

/** The camera over somebody else's shoulder. Everything here happens on the machine of the player who watches. */
UCLASS(NotBlueprintable)
class UHouseSpectatorCamComponent final : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseSpectatorCamComponent();
    virtual void EndPlay(EEndPlayReason::Type Reason) override;

    static EHouseSpectator GetKind(const APlayerState* Viewer);
    /** Whom Viewer may follow right now, in the order they come round. */
    static TArray<const APlayerState*> GetValidSpectateTargetsForPlayer(const APlayerState* Viewer);

    /** Every frame. The camera to look through, or null for the player's own view, or the house's for somebody waiting. */
    AActor* Update(float DeltaSeconds);
    /** In the playpen: over to a friend, or back. */
    void Toggle();
    /** The next or the previous player. For somebody waiting, the house takes the turn after the last one. */
    void Cycle(int32 Step);
    /** A kid is back in their own body, with their own keys, from this moment on. Does nothing for anybody who never left it. */
    void ReturnToBody(float BlendSeconds);

    /** A detained kid is away from their own body. */
    bool IsOrbiting() const { return bOrbiting; }
    const APlayerState* GetTarget() const { return Target.Get(); }

private:
    AHouseController& GetPlayer() const;
    bool JustPressed(EHouseAction Action) const;
    /** 1, -1 or 0, for the keys of this frame. */
    int32 ReadStep();
    void Follow(const APlayerState* Next);
    void PlaceCamera(const APawn& Body, float DeltaSeconds);

    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> Camera;

    TWeakObjectPtr<const APlayerState> Target;
    /** Outlives the player, so that the next one is the one after them. */
    int32 TargetId = INDEX_NONE;
    bool bOrbiting = false;
    /** Somebody waiting asked for the whole house. */
    bool bChoseHouse = false;

    FRotator Look = FRotator::ZeroRotator;
    FVector Pivot = FVector::ZeroVector;
    double Arm = 0.0;
    /** The camera has yet to arrive at this target. */
    bool bJustSwitched = false;
    double ShoulderPressedAt = -10.0;
};
