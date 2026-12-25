#include "HouseCharacterMovement.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "HouseCharacter.h"
#include "HouseRulesConfig.h"
#include "HouseSeeker.h"

namespace
{
    /** A player hears of a new speed half a round trip late, and their moves take as long to come back. The rest is for jitter and resent moves. */
    constexpr double SpeedGraceSeconds = 0.25;
    constexpr double MaxSpeedGraceSeconds = 0.6;

    uint16 PackYaw(const FRotator& Rotation) { return FRotator::CompressAxisToShort(Rotation.Yaw); }
    FRotator UnpackYaw(const uint16 Yaw) { return FRotator(0.0, FRotator::DecompressAxisFromShort(Yaw), 0.0); }
}

class FHouseSavedMove final : public FSavedMove_Character
{
    using Super = FSavedMove_Character;

public:
    float WalkSpeed = 0.f;
    FHouseMoveAction Action;

    virtual void Clear() override
    {
        Super::Clear();
        WalkSpeed = 0.f;
        Action = FHouseMoveAction();
    }

    virtual void SetMoveFor(ACharacter* Character, const float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
    {
        const UHouseCharacterMovementComponent* Movement = CastChecked<UHouseCharacterMovementComponent>(Character->GetCharacterMovement());
        WalkSpeed = Movement->MaxWalkSpeed;
        Action = Movement->GetAction();
        Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
    }

    virtual void PrepMoveFor(ACharacter* Character) override
    {
        Super::PrepMoveFor(Character);
        CastChecked<UHouseCharacterMovementComponent>(Character->GetCharacterMovement())->MoveSpeed = WalkSpeed;
    }

    virtual uint8 GetCompressedFlags() const override
    {
        return Super::GetCompressedFlags() | (Action.Kind == EHouseMoveAction::Roll ? FLAG_Custom_0 : 0) | (Action.Kind == EHouseMoveAction::Mantle ? FLAG_Custom_1 : 0);
    }

    virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, const float MaxDelta) const override
    {
        const FHouseSavedMove& Next = static_cast<const FHouseSavedMove&>(*NewMove);
        return WalkSpeed == Next.WalkSpeed && Action.Kind == EHouseMoveAction::None && Next.Action.Kind == EHouseMoveAction::None &&
            Super::CanCombineWith(NewMove, Character, MaxDelta);
    }
};

class FHousePredictionData final : public FNetworkPredictionData_Client_Character
{
public:
    using FNetworkPredictionData_Client_Character::FNetworkPredictionData_Client_Character;
    virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FHouseSavedMove()); }
};

struct FHouseMoveData final : FCharacterNetworkMoveData
{
    float WalkSpeed = 0.f;
    FHouseMoveAction Action;
    /** The last action written in full to this packet, or read from it. The other moves of the same roll or mantle only point to it. */
    FHouseMoveAction* Shared = nullptr;

    virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, const ENetworkMoveType MoveType) override
    {
        FCharacterNetworkMoveData::ClientFillNetworkMoveData(ClientMove, MoveType);
        const FHouseSavedMove& Move = static_cast<const FHouseSavedMove&>(ClientMove);
        WalkSpeed = Move.WalkSpeed;
        Action = Move.Action;
    }

    virtual bool Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* PackageMap, const ENetworkMoveType MoveType) override
    {
        FCharacterNetworkMoveData::Serialize(Movement, Ar, PackageMap, MoveType);
        SerializeOptionalValue<float>(Ar.IsSaving(), Ar, WalkSpeed, 0.f);
        if (Ar.IsLoading())
        {
            Action.Kind = CompressedMoveFlags & FSavedMove_Character::FLAG_Custom_0 ? EHouseMoveAction::Roll
                : CompressedMoveFlags & FSavedMove_Character::FLAG_Custom_1 ? EHouseMoveAction::Mantle : EHouseMoveAction::None;
        }
        if (Action.Kind == EHouseMoveAction::None)
        {
            return !Ar.IsError();
        }
        uint8 bIsShared = Ar.IsSaving() && Shared->IsSame(Action) ? 1 : 0;
        Ar.SerializeBits(&bIsShared, 1);
        if (bIsShared)
        {
            Action = *Shared;
            return !Ar.IsError();
        }
        SerializeAction(Ar, PackageMap);
        *Shared = Action;
        return !Ar.IsError();
    }

private:
    void SerializeAction(FArchive& Ar, UPackageMap* PackageMap)
    {
        Ar << Action.Id << Action.MoveTime << Action.StartedAt;
        FHouseMantlePlan& Plan = Action.Plan;
        uint16 Yaw = PackYaw(Action.Kind == EHouseMoveAction::Roll ? Action.Direction : Plan.Facing);
        Ar << Yaw;
        if (Action.Kind == EHouseMoveAction::Roll)
        {
            Action.Direction = UnpackYaw(Yaw);
            return;
        }
        Plan.Facing = UnpackYaw(Yaw);
        FVector_NetQuantize10 Floor(Plan.Floor);
        bool bOk = true;
        Floor.NetSerialize(Ar, PackageMap, bOk);
        Plan.Floor = Floor;
        uint8 Shape = static_cast<uint8>(static_cast<uint8>(Plan.Tier) << 1 | (Plan.bEndCrouched ? 1 : 0));
        Ar << Shape;
        Plan.Tier = static_cast<EHouseMantleTier>(FMath::Min<uint8>(Shape >> 1, static_cast<uint8>(EHouseMantleTier::HighMantle)));
        Plan.bEndCrouched = (Shape & 1) != 0;
        Ar << Plan.CarrySpeed;
        UObject* Obstacle = Plan.Obstacle.Get();
        PackageMap->SerializeObject(Ar, UPrimitiveComponent::StaticClass(), Obstacle);
        Plan.Obstacle = Cast<UPrimitiveComponent>(Obstacle);
    }
};

struct FHouseMoveDataContainer final : FCharacterNetworkMoveDataContainer
{
    /** Moves sent before and not yet acknowledged, oldest first. */
    static constexpr uint8 MaxRepeats = 3;
    FHouseMoveData Repeats[MaxRepeats];
    uint8 NumRepeats = 0;

    FHouseMoveDataContainer()
    {
        NewMoveData = &Moves[0];
        PendingMoveData = &Moves[1];
        OldMoveData = &Moves[2];
        for (FHouseMoveData& Move : Moves) { Move.Shared = &Shared; }
        for (FHouseMoveData& Move : Repeats) { Move.Shared = &Shared; }
    }

    void FillRepeats(const FNetworkPredictionData_Client_Character& ClientData, const FSavedMove_Character* NewMove, const FSavedMove_Character* PendingMove)
    {
        TArray<const FSavedMove_Character*, TInlineAllocator<MaxRepeats>> Earlier;
        for (int32 Index = ClientData.SavedMoves.Num() - 1; Index >= 0 && Earlier.Num() < MaxRepeats; --Index)
        {
            const FSavedMove_Character* Move = ClientData.SavedMoves[Index].Get();
            if (Move->bOldTimeStampBeforeReset) { break; }
            if (Move != NewMove && Move != PendingMove) { Earlier.Add(Move); }
        }
        NumRepeats = static_cast<uint8>(Earlier.Num());
        for (int32 Index = 0; Index < NumRepeats; ++Index)
        {
            Repeats[Index].ClientFillNetworkMoveData(*Earlier[NumRepeats - 1 - Index], FCharacterNetworkMoveData::ENetworkMoveType::OldMove);
        }
    }

    virtual bool Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* PackageMap) override
    {
        Shared = FHouseMoveAction();
        if (!FCharacterNetworkMoveDataContainer::Serialize(Movement, Ar, PackageMap)) { return false; }
        Ar.SerializeBits(&NumRepeats, 2);
        for (int32 Index = 0; Index < NumRepeats; ++Index)
        {
            if (!Repeats[Index].Serialize(Movement, Ar, PackageMap, FCharacterNetworkMoveData::ENetworkMoveType::OldMove)) { return false; }
        }
        return !Ar.IsError();
    }

private:
    FHouseMoveData Moves[3];
    FHouseMoveAction Shared;
};

void FHouseMantlePlan::Quantize()
{
    Floor = FVector(FMath::RoundToDouble(Floor.X * 10.0), FMath::RoundToDouble(Floor.Y * 10.0), FMath::RoundToDouble(Floor.Z * 10.0)) / 10.0;
    Facing = UnpackYaw(PackYaw(Facing));
}

UHouseCharacterMovementComponent::UHouseCharacterMovementComponent()
{
    MoveData = MakeShared<FHouseMoveDataContainer>();
    SetNetworkMoveDataContainer(*MoveData);
    ProcessRootMotionPostConvertToWorld.BindUObject(this, &ThisClass::SteadyRootMotion);
}

FTransform UHouseCharacterMovementComponent::SteadyRootMotion(const FTransform& WorldMotion, UCharacterMovementComponent*, float) const
{
    const AHouseCharacter* Body = Cast<AHouseCharacter>(CharacterOwner);
    // A mantle is warped onto its ledge, with the lean already counted in.
    if (!Body || MovementMode == MOVE_Flying)
    {
        return WorldMotion;
    }
    FTransform Steady = WorldMotion;
    const FVector Local = Body->GetMesh()->GetComponentTransform().InverseTransformVector(WorldMotion.GetTranslation());
    Steady.SetTranslation(Body->GetUprightMeshTransform().TransformVector(Local));
    return Steady;
}

void UHouseCharacterMovementComponent::SetWalkSpeed(const float Speed)
{
    if (CharacterOwner && CharacterOwner->HasAuthority() && !CharacterOwner->IsLocallyControlled())
    {
        const double Now = GetWorld()->GetTimeSeconds();
        GivenSpeeds.RemoveAll([Now, Speed](const FGivenSpeed& Old) { return Now - Old.Until > MaxSpeedGraceSeconds || Old.Speed == Speed; });
        GivenSpeeds.Add({Speed, Now});
    }
    MaxWalkSpeed = Speed;
}

bool UHouseCharacterMovementComponent::IsKnownWalkSpeed(const float Speed) const
{
    const APlayerState* Player = CharacterOwner ? CharacterOwner->GetPlayerState() : nullptr;
    const double Grace = FMath::Min(MaxSpeedGraceSeconds, SpeedGraceSeconds + (Player ? Player->GetPingInMilliseconds() * 0.001 : 0.0));
    const double Now = GetWorld()->GetTimeSeconds();
    return GivenSpeeds.ContainsByPredicate([&](const FGivenSpeed& Given) { return Now - Given.Until <= Grace && FMath::IsNearlyEqual(Given.Speed, Speed, 0.5f); });
}

const FHouseMoveAction& UHouseCharacterMovementComponent::BeginAction(const EHouseMoveAction Kind, const FRotator& Direction, const FHouseMantlePlan& Plan)
{
    Action.Kind = Kind;
    Action.Id = ++LastActionId;
    Action.Direction = UnpackYaw(PackYaw(Direction));
    Action.Plan = Plan;
    Action.Plan.Quantize();
    Action.StartedAt = GetWorld()->GetGameState() ? GetWorld()->GetGameState()->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    Action.MoveTime = CharacterOwner->GetLocalRole() == ROLE_AutonomousProxy ? GetPredictionData_Client_Character()->CurrentTimeStamp : -1.f;
    return Action;
}

void UHouseCharacterMovementComponent::EndAction(const EHouseMoveAction Kind)
{
    if (Action.Kind == Kind) { Action = FHouseMoveAction(); }
}

void UHouseCharacterMovementComponent::ResetCorrections()
{
    Corrections = 0;
    WorstCorrection = 0.f;
}

float UHouseCharacterMovementComponent::GetRulesScale() const
{
    const FHouseRulesConfig& Rules = HouseRules::Get(GetWorld());
    return Cast<AHouseSeeker>(CharacterOwner) ? Rules.MomSpeedScale : Rules.KidSpeedScale;
}

float UHouseCharacterMovementComponent::GetMaxAcceleration() const { return Super::GetMaxAcceleration() * (IsOnFoot() ? GetRulesScale() : 1.f); }

float UHouseCharacterMovementComponent::GetMaxBrakingDeceleration() const { return Super::GetMaxBrakingDeceleration() * (IsOnFoot() ? GetRulesScale() : 1.f); }

bool UHouseCharacterMovementComponent::IsOnFoot() const
{
    return MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking || MovementMode == MOVE_Falling;
}

float UHouseCharacterMovementComponent::GetMaxSpeed() const
{
    if (!IsOnFoot())
    {
        return Super::GetMaxSpeed();
    }
    return (MoveSpeed.IsSet() && !IsCrouching() ? MoveSpeed.GetValue() : Super::GetMaxSpeed()) * GetRulesScale();
}

FNetworkPredictionData_Client* UHouseCharacterMovementComponent::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
    {
        const_cast<ThisClass*>(this)->ClientPredictionData = new FHousePredictionData(*this);
    }
    return ClientPredictionData;
}

void UHouseCharacterMovementComponent::CallServerMovePacked(const FSavedMove_Character* NewMove, const FSavedMove_Character* PendingMove, const FSavedMove_Character* OldMove)
{
    StaticCastSharedPtr<FHouseMoveDataContainer>(MoveData)->FillRepeats(*GetPredictionData_Client_Character(), NewMove, PendingMove);
    Super::CallServerMovePacked(NewMove, PendingMove, OldMove);
}

void UHouseCharacterMovementComponent::ServerMove_HandleMoveData(const FCharacterNetworkMoveDataContainer& MoveDataContainer)
{
    FHouseMoveDataContainer& Received = const_cast<FHouseMoveDataContainer&>(static_cast<const FHouseMoveDataContainer&>(MoveDataContainer));
    auto CatchUp = [this](FCharacterNetworkMoveData& Move)
    {
        if (Move.TimeStamp > GetPredictionData_Server_Character()->CurrentClientTimeStamp)
        {
            SetCurrentNetworkMoveData(&Move);
            ServerMove_PerformMovement(Move);
        }
    };
    if (Received.NumRepeats > 0)
    {
        if (Received.bHasOldMove) { CatchUp(*Received.GetOldMoveData()); }
        for (int32 Index = 0; Index < Received.NumRepeats; ++Index) { CatchUp(Received.Repeats[Index]); }
        // Nothing is left of it that the server does not have.
        Received.bHasOldMove = false;
    }
    Super::ServerMove_HandleMoveData(MoveDataContainer);
}

void UHouseCharacterMovementComponent::TickCharacterPose(const float DeltaTime)
{
    USkeletalMeshComponent* Body = CharacterOwner->GetMesh();
    if (!Body->PoseTickedThisFrame() || !CharacterOwner->IsPlayingRootMotion() || DeltaTime < MIN_TICK_TIME)
    {
        Super::TickCharacterPose(DeltaTime);
        return;
    }
    // The engine moves a body's animation on once a frame. A remote player's moves often arrive several to a frame, each with its own piece of a roll.
    const float Scale = CharacterOwner->GetAnimRootMotionTranslationScale();
    Body->TickPose(DeltaTime, true);
    FRootMotionMovementParams Moved = Body->ConsumeRootMotion();
    if (Moved.bHasRootMotion)
    {
        Moved.ScaleRootMotionTranslation(Scale);
        RootMotionParams.Accumulate(Moved);
    }
}

void UHouseCharacterMovementComponent::MoveAutonomous(const float ClientTimeStamp, const float DeltaTime, const uint8 CompressedFlags, const FVector& NewAccel)
{
    if (!CharacterOwner->HasAuthority())
    {
        // A mantle made again starts on foot, where the server's correction left it.
        if ((CompressedFlags & FSavedMove_Character::FLAG_Custom_1) && MovementMode != MOVE_Flying) { SetMovementMode(MOVE_Flying); }
        Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
        return;
    }
    if (const FHouseMoveData* Move = static_cast<const FHouseMoveData*>(GetCurrentNetworkMoveData()))
    {
        if (IsKnownWalkSpeed(Move->WalkSpeed)) { MoveSpeed = Move->WalkSpeed; }
        CastChecked<AHouseCharacter>(CharacterOwner)->ReceiveMoveAction(Move->Action);
    }
    Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
    MoveSpeed.Reset();
}

bool UHouseCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
    const bool bMoved = Super::ClientUpdatePositionAfterServerUpdate();
    MoveSpeed.Reset();
    return bMoved;
}

void UHouseCharacterMovementComponent::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, const float TimeStamp, const FVector NewLocation,
    const FVector NewVelocity, FMovementBaseInterfaceData* NewBase, const FName NewBaseBoneName, const bool bHasBase, const bool bBaseRelativePosition,
    const uint8 ServerMovementMode, const FVector ServerGravityDirection)
{
    const float Distance = ClientData.LastAckedMove ? static_cast<float>(FVector::Distance(ClientData.LastAckedMove->SavedLocation, NewLocation)) : 0.f;
    ++Corrections;
    WorstCorrection = FMath::Max(WorstCorrection, Distance);
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Verbose, TEXT("%s put back %.1f cm by the server, mode %d here %d, action %d"), *CharacterOwner->GetName(), Distance, ServerMovementMode,
        PackNetworkMovementMode(), static_cast<int32>(Action.Kind));
#endif
    Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewBase, NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);
}
