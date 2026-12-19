#pragma once

#include "Animation/AnimInstance.h"
#include "HouseMischief.h"
#include "HouseStageShow.h"
#include "HouseLobbyStage.generated.h"

class AHouseHider;
class AHouseSeeker;
class APlayerState;
class UAnimSequence;
class USkeletalMesh;
class USoundBase;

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

/**
 * The living room behind the menus, on this machine only. The title plays a looping cartoon: Mom waits for the kids to
 * slip up, and they clown about whenever she looks away (HouseStageShow has the timing). A connected lobby shows everyone
 * in the house instead, in their own colours, acting out the emote keys. AHouseHUD opens it and destroys it.
 */
UCLASS(NotBlueprintable)
class AHouseLobbyStage : public AHouseMischiefActor
{
    GENERATED_BODY()

public:
    AHouseLobbyStage();

    /** Opens the stage for one local player. The role defaults supply the bodies, emotes and toots. */
    static AHouseLobbyStage* Open(UWorld& World, AActor& Owner, const AHouseSeeker& Mom, const AHouseHider& Kid, bool bInParty);

    virtual void Tick(float DeltaSeconds) override;

    /** The title's easter egg: the kids jump out of their skins in a pop of confetti. */
    void Startle();

    bool IsParty() const { return bParty; }
    int32 CountTroupe() const { return Troupe.Num(); }
    /** Players whose emote is being acted out right now. */
    int32 CountActing() const;
    int32 CountStartled() const;
    int32 CountPuffs() const;
    int32 CountConfetti() const;
    /** The outfit this player's character wears, or INDEX_NONE if they are not on stage as a kid. */
    int32 GetShownColor(const APlayerState* Player) const;
    bool IsMomOnStage(const APlayerState* Player) const;
    double GetShowTime() const { return ShowTime; }
    /** How far the kid behind the sofa sticks out, 0 to 1. */
    float GetPeek() const { return Peek.Value; }
    bool IsPretendingToBeALamp() const { return bLamp; }
    /** How far the toy cupboard's door stands open, in degrees. */
    float GetDoorAngle() const { return Door.Value; }

protected:
    virtual void BuildLook() override;

private:
    /** A damped spring that overshoots like rubber. */
    struct FSpring
    {
        float Value = 0.f;
        float Speed = 0.f;
        void Update(float Target, float Stiffness, float Damping, float DeltaSeconds);
    };

    enum class ETootStep : uint8 { None, WindingUp, LetGo };

    struct FMember
    {
        TWeakObjectPtr<USceneComponent> Mark;
        TWeakObjectPtr<USkeletalMeshComponent> Pose;
        TWeakObjectPtr<USkeletalMeshComponent> Body;
        TWeakObjectPtr<UHouseStageAnim> Anim;
        TWeakObjectPtr<const APlayerState> Player;
        TWeakObjectPtr<UAnimSequence> Idle;
        FVector Place = FVector::ZeroVector;
        float Yaw = 0.f;
        float Size = 1.f;
        float PopAge = 0.f;
        double NextFidget = 0.0;
        /** Turned sideways for a toot, so it reads in profile. */
        FSpring Turn;
        int32 Color = INDEX_NONE;
        uint8 SeenEmote = 0;
        uint8 TootVariant = 0;
        ETootStep TootStep = ETootStep::None;
        bool bMom = false;
        bool bEmoting = false;
        bool bStartled = false;
    };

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

    FMember& AddMember(bool bMom, int32 Color, const FVector& Place, UAnimSequence* Idle);
    void RemoveMember(int32 Index);
    void PlaceMember(FMember& Member) const;
    float FacingCamera(const FVector& Place, bool bMom) const;
    void PlayOneShot(FMember& Member, UAnimSequence* Anim) const;
    void Jump(FMember& Member) const;
    void LetGo(FMember& Member);
    void UpdateTroupe(float DeltaSeconds);
    void UpdateShow(float DeltaSeconds);
    void UpdateParty();
    void UpdateCupboard(float DeltaSeconds);
    void UpdateSlipper();
    void UpdateShade(float DeltaSeconds);
    void UpdateBits(float DeltaSeconds);

    void BuildProps();
    void BuildCupboard();
    void BuildSlipper();
    void BuildShade();
    void BuildLights();
    USceneComponent* AddMark(USceneComponent& Parent, const FVector& Place, const FRotator& Rotation = FRotator::ZeroRotator, float Size = 1.f);
    void Puff(const FVector& From, const FVector& Along, const FLinearColor& Color, float Scale);
    void Confetti(const FVector& From, int32 Count, float Power);
    void PlayCue(USoundBase* Sound, float Volume, float Pitch = 1.f) const;
    /** A spot at Height above the floor that the lobby camera sees at Across (0 left, 1 right) and Depth. */
    FVector OnScreen(float Across, float Depth, float Height) const;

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

    UPROPERTY()
    TObjectPtr<UAnimSequence> PeekAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> InnocentAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> BounceAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> TootAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> StartleAnim;

    UPROPERTY()
    TObjectPtr<USoundBase> SqueakSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SneezeSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CreakSound;

    UPROPERTY()
    TObjectPtr<USoundBase> ShutSound;

    UPROPERTY()
    TObjectPtr<USoundBase> PopSound;

    UPROPERTY(VisibleAnywhere, Category = "Stage")
    TObjectPtr<USceneComponent> Cupboard;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> DoorHinge;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Eyes;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Slipper;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Shade;

    TArray<FMember> Troupe;
    TArray<FBit> Puffs;
    TArray<FBit> Scraps;
    FTransform View;
    float ViewWidth = 1.4f;
    /** Seconds into the loop, and seconds since the stage opened. */
    double ShowTime = 0.0;
    double Clock = 0.0;
    double ScaredUntil = 0.0;
    int32 ShowCycle = 0;
    FSpring Peek;
    FSpring Door;
    FSpring ShadeDrop;
    FTransform TossFrom;
    float ShadeFlight = 1.f;
    int32 TossIndex = INDEX_NONE;
    int32 PeekIndex = INDEX_NONE;
    int32 DoorIndex = INDEX_NONE;
    int32 NextPuff = 0;
    int32 NextScrap = 0;
    bool bDoorGagDone = true;
    bool bLamp = false;
    bool bParty = false;
};
