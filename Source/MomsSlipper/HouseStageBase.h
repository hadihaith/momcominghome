#pragma once

#include "Animation/AnimInstance.h"
#include "HouseMischief.h"
#include "HouseStageBase.generated.h"

class AHouseHider;
class AHouseSeeker;
class UAnimSequence;
class USkeletalMesh;
class USoundBase;
class USpotLightComponent;

/** Crossfades from one sequence to the next, so the cast never snaps between acts. */
UCLASS(Transient, NotBlueprintable)
class UHouseStageAnim : public UAnimInstance
{
    GENERATED_BODY()

public:
    struct FTrack
    {
        TWeakObjectPtr<UAnimSequence> Anim;
        double Time = 0.0;
        bool bLoop = true;
    };

    void Play(UAnimSequence* Anim, bool bLoop, float BlendSeconds = 0.16f, double StartTime = 0.0);
    /** Locks the current sequence to an outside clock. */
    void SetTime(const double Time) { To.Time = Time; }
    UAnimSequence* GetPlaying() const { return To.Anim.Get(); }
    double GetTime() const { return To.Time; }
    /** A one-shot has reached its last frame. */
    bool IsFinished() const;

    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
    friend struct FHouseStageAnimProxy;
    FTrack From;
    FTrack To;
    float Blend = 1.f;
    float BlendRate = 0.f;
};

/** An actor's double: a hidden mannequin acts, and the visible body is retargeted from it, as on a real player. */
struct FHousePuppet
{
    TWeakObjectPtr<USkeletalMeshComponent> Pose;
    /** The pose itself when there is no retargeted body. */
    TWeakObjectPtr<USkeletalMeshComponent> Body;
    TWeakObjectPtr<UHouseStageAnim> Anim;
};

/**
 * What the lobby's living room and the victory cutscene share: puppets of the cast, Mom's slipper prop, and pools of
 * puffs and confetti. Stages are built from code on each machine and never replicate.
 */
UCLASS(Abstract, NotBlueprintable)
class AHouseStageBase : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseStageBase();

    /** Builds a member of the cast on a mark of any actor. Kids wear Color; Mom ignores it. */
    FHousePuppet BuildPuppet(AActor& Wearer, USceneComponent& Mark, bool bMom, int32 Color) const;
    const AHouseCharacter& GetRole(bool bMom) const;

protected:
    /** One puff of gas or scrap of confetti from a pool. */
    struct FBit
    {
        TWeakObjectPtr<UStaticMeshComponent> Part;
        FVector Velocity = FVector::ZeroVector;
        FVector Size = FVector::OneVector;
        FRotator Spin = FRotator::ZeroRotator;
        float Age = 0.f;
        float Life = 0.f;
    };

    static constexpr FLinearColor TootGreen = FLinearColor(0.36f, 0.75f, 0.10f);

    void FillPools(int32 PuffCount, int32 ScrapCount);
    USceneComponent* AddMark(USceneComponent& Parent, const FVector& Place, const FRotator& Rotation = FRotator::ZeroRotator, float Size = 1.f);
    USpotLightComponent* AddSpot(const FVector& From, const FVector& At, const FLinearColor& Color, float Lumens, float Cone, bool bShadows);
    void BuildSlipper();
    /** Where the slipper sits when this body brandishes it. Facing is the way the character looks. */
    static FTransform GetSlipperGrip(const USkeletalMeshComponent& Body, const FVector& Facing, float Size);
    /** Up out of one grip and down into the next, spinning. Alpha runs from 0 to 1 over Seconds. */
    static FTransform GetSlipperToss(const FTransform& From, const FTransform& To, double Alpha, double Seconds, double Turns);
    void Puff(const FVector& From, const FVector& Along, const FLinearColor& Color, float Scale);
    void Confetti(const FVector& From, int32 Count, float Power);
    void UpdateBits(float DeltaSeconds);
    void PlayCue(USoundBase* Sound, float Volume, float Pitch = 1.f) const;

    UPROPERTY()
    TObjectPtr<const AHouseSeeker> MomRole;

    UPROPERTY()
    TObjectPtr<const AHouseHider> KidRole;

    UPROPERTY()
    TObjectPtr<USkeletalMesh> MomMesh;

    UPROPERTY()
    TObjectPtr<USkeletalMesh> KidMesh;

    UPROPERTY()
    TObjectPtr<UAnimSequence> IdleAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> MomWaitAnim;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Slipper;

    TArray<FBit> Puffs;
    TArray<FBit> Scraps;

private:
    int32 NextPuff = 0;
    int32 NextScrap = 0;
};
