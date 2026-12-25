#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "HouseTypes.h"
#include "HouseCharacterMovement.generated.h"

struct FHouseMantlePlan
{
    FVector Floor = FVector::ZeroVector;
    FRotator Facing = FRotator::ZeroRotator;
    TWeakObjectPtr<UPrimitiveComponent> Obstacle;
    EHouseMantleTier Tier = EHouseMantleTier::None;
    bool bEndCrouched = false;
    float CarrySpeed = 0.f;

    /** Rounds it to what a move can carry, so that the player and the server follow the very same one. */
    void Quantize();
};

enum class EHouseMoveAction : uint8 { None, Roll, Mantle };

/**
 * A dodge roll or a mantle under way. It travels inside every move it is part of, so the server starts and ends it on the
 * same move as the player's own machine did, whatever the ping and whichever packets go missing.
 */
struct FHouseMoveAction
{
    EHouseMoveAction Kind = EHouseMoveAction::None;
    uint8 Id = 0;
    /** The movement component's own clock when it began, which root motion counts from. Below 0 on the server's own bodies. */
    float MoveTime = -1.f;
    /** The server's clock when the player saw it begin. */
    double StartedAt = 0.0;
    /** Roll. */
    FRotator Direction = FRotator::ZeroRotator;
    /** Mantle. */
    FHouseMantlePlan Plan;

    bool IsSame(const FHouseMoveAction& Other) const { return Kind == Other.Kind && (Kind == EHouseMoveAction::None || Id == Other.Id); }
};

/**
 * Walking speeds and bursts that a remote player can predict. Each move says how fast its player could walk and what they
 * were doing; the server goes along with any speed it gave them itself a moment ago, so a sugar rush, a crash or a Lego
 * stagger may begin and end at different moments on the two machines without either being put back. Every packet repeats the
 * last few moves, so one that is lost or overtaken leaves no gap for the server to guess at.
 */
UCLASS()
class UHouseCharacterMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()

public:
    UHouseCharacterMovementComponent();

    /** From now on, on this machine. */
    void SetWalkSpeed(float Speed);
    const FHouseMoveAction& GetAction() const { return Action; }
    /** Marks this player's next moves, on their own machine. */
    const FHouseMoveAction& BeginAction(EHouseMoveAction Kind, const FRotator& Direction, const FHouseMantlePlan& Plan);
    void EndAction(EHouseMoveAction Kind);
    /** How often the server has had to put this player back. */
    int32 GetCorrections() const { return Corrections; }
    float GetWorstCorrection() const { return WorstCorrection; }
    void ResetCorrections();

    /** What the house rules make of this body's speed. They only change in the lobby, so the player and the server always agree on it. */
    float GetRulesScale() const;
    virtual float GetMaxSpeed() const override;
    /** Up to speed and to a stop as quickly as ever, whatever the rules make of the speed. */
    virtual float GetMaxAcceleration() const override;
    virtual float GetMaxBrakingDeceleration() const override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

protected:
    virtual void CallServerMovePacked(const FSavedMove_Character* NewMove, const FSavedMove_Character* PendingMove, const FSavedMove_Character* OldMove) override;
    virtual void ServerMove_HandleMoveData(const FCharacterNetworkMoveDataContainer& MoveDataContainer) override;
    virtual void TickCharacterPose(float DeltaTime) override;
    virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;
    virtual bool ClientUpdatePositionAfterServerUpdate() override;
    using Super::OnClientCorrectionReceived;
    virtual void OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity,
        FMovementBaseInterfaceData* NewBase, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection) override;

private:
    friend class FHouseSavedMove;

    /** Running, sneaking or in the air, and not climbing, carried or out cold. */
    bool IsOnFoot() const;

    /** An animation that moves the body does so by the upright, unsquashed body. Lean and squash differ from machine to machine. */
    FTransform SteadyRootMotion(const FTransform& WorldMotion, UCharacterMovementComponent* Movement, float DeltaSeconds) const;

    /** Server: whether this player had that speed a moment ago, as far as their ping lets them know. */
    bool IsKnownWalkSpeed(float Speed) const;

    struct FGivenSpeed
    {
        float Speed = 0.f;
        double Until = 0.0;
    };

    FHouseMoveAction Action;
    uint8 LastActionId = 0;
    TSharedPtr<FCharacterNetworkMoveDataContainer> MoveData;
    TArray<FGivenSpeed> GivenSpeeds;
    /** The speed of the move being made again or for a remote player. */
    TOptional<float> MoveSpeed;
    int32 Corrections = 0;
    float WorstCorrection = 0.f;
};
