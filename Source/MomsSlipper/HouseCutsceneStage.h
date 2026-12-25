#pragma once

#include "HouseCutscene.h"
#include "HouseStageBase.h"
#include "HouseVoice.h"
#include "HouseCutsceneStage.generated.h"

class APlayerState;
class UCameraComponent;
class UHouseTalker;
enum class EHouseMatchMode : uint8;
struct FHouseRound;

namespace HouseCutscene
{
    inline double Ease(const double Time, const double From, const double To) { return FMath::SmoothStep(From, To, Time); }
    /** Fast away, slow to arrive. */
    inline double Arrive(const double Alpha) { return 1.0 - FMath::Pow(1.0 - FMath::Clamp(Alpha, 0.0, 1.0), 3.0); }
    inline float YawTo(const FVector& From, const FVector& To) { return static_cast<float>((To - From).Rotation().Yaw); }

    /** Where in Mom's waiting animation a shot joins it: a toss of the slipper is about to start. */
    inline constexpr double MomWaitFrom = 0.45;
    inline const FLinearColor Party[] = {FLinearColor(1.f, 0.55f, 0.03f), FLinearColor(0.9f, 0.07f, 0.05f), FLinearColor(0.04f, 0.45f, 0.95f),
        FLinearColor(0.08f, 0.65f, 0.16f), FLinearColor(0.95f, 0.12f, 0.5f)};
}

/**
 * A player's stand-in for a cutscene, on this machine only. The real bodies are out of the way meanwhile, so this takes over
 * their microphone, their recorded lines and the head that bobs to them. A player who leaves keeps their double, silent.
 */
UCLASS(Transient, NotBlueprintable)
class AHouseCutsceneDouble : public AActor, public IHouseSpeaker
{
    GENERATED_BODY()

public:
    AHouseCutsceneDouble();

    /** Once, straight after spawning. Player may be null for an extra nobody plays. */
    void Dress(const AHouseStageBase& Stage, bool bMomBody, int32 InColor, APlayerState* InPlayer);
    /** Feet on Place, looking along Yaw. */
    void Stand(const FVector& Place, float Yaw);
    /** Starts an animation unless it is already the one playing. */
    void Perform(UAnimSequence* Anim, bool bLoop = true, float BlendSeconds = 0.16f, double StartTime = 0.0);
    /** Acts out an emote key the player has just pressed, then goes back to Idle. */
    void UpdateEmote(UAnimSequence* Idle);
    /** The player's own recording of it if this machine has one to play, otherwise the game's line. */
    void Say(EHouseVoiceEvent Event);

    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    virtual const APlayerState* GetSpeakerState() const override { return Player.Get(); }
    virtual USkeletalMeshComponent* GetSpeakerBody() const override { return Puppet.Body.Get(); }
    virtual bool IsLocalSpeaker() const override;
    virtual bool WantsBabyVoice() const override;
    virtual EHouseVoice GetVoiceSpace() const override { return EHouseVoice::Open; }
    virtual float GetMouthHeight() const override { return bMom ? 250.f : 90.f; }

    bool IsMom() const { return bMom; }
    int32 GetColor() const { return Color; }
    bool IsEmoting() const { return bEmoting; }
    float GetMouthLevel() const { return HeadBob.MouthLevel; }
    UHouseTalker* GetTalker() const { return Talker; }
    const UHouseVoiceComponent* GetVoice() const { return Voice; }
    const FHousePuppet& GetPuppet() const { return Puppet; }
    FVector GetHead() const;

    /** Added to the head by the choreography: a nod, or a shake. */
    FRotator Gesture = FRotator::ZeroRotator;

private:
    void UpdateMicrophone();
    void ApplyHeadBob();

    UPROPERTY(VisibleAnywhere, Category = "Stage")
    TObjectPtr<USceneComponent> Feet;

    /** The puppet's mark: mannequins look along +Y. */
    UPROPERTY(VisibleAnywhere, Category = "Stage")
    TObjectPtr<USceneComponent> Mark;

    UPROPERTY(VisibleAnywhere, Category = "Voice")
    TObjectPtr<UHouseVoiceComponent> Voice;

    UPROPERTY(Transient)
    TObjectPtr<UHouseTalker> Talker;

    TWeakObjectPtr<APlayerState> Player;
    TWeakObjectPtr<const AHouseCharacter> Role;
    FHousePuppet Puppet;
    FHouseHeadBob HeadBob;
    FDelegateHandle HeadBobHandle;
    int32 Color = INDEX_NONE;
    uint8 SeenEmote = 0;
    bool bMom = false;
    bool bEmoting = false;
};

/**
 * What every cutscene's set shares: a double for everybody on the round's roster, the camera, the cues, toys in the air and
 * Mom's slipper. Everything follows from the clock its UHouseCutsceneDirector hands it, so all machines show the same
 * thing. It is its own view target: Lens is the camera.
 */
UCLASS(Abstract, Transient, NotBlueprintable)
class AHouseCutsceneStage : public AHouseStageBase
{
    GENERATED_BODY()

public:
    AHouseCutsceneStage();

    /** Builds a stage of this kind and casts everybody on the roster. Null when the game mode has no bodies to offer. */
    static AHouseCutsceneStage* Open(TSubclassOf<AHouseCutsceneStage> Kind, UWorld& World, const FHouseRound& Round, EHouseMatchMode Mode);
    /** Moves the show on to Time, in seconds since the cutscene began. Cues it jumps over stay unheard. */
    void Advance(double Time, float DeltaSeconds);

    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    const TArray<TObjectPtr<AHouseCutsceneDouble>>& GetKids() const { return Kids; }
    /** Mom first, then whoever helps her. */
    const TArray<TObjectPtr<AHouseCutsceneDouble>>& GetSeekers() const { return Seekers; }
    int32 CountEmoting() const;

protected:
    struct FView
    {
        FVector From = FVector::ZeroVector;
        FVector At = FVector::ZeroVector;
        float Fov = 55.f;
        float Focus = 400.f;
        float Fstop = 2.f;
    };

    virtual void BuildLook() override;
    /** Lights, props and cues. The cast is not there yet. */
    virtual void BuildSet(const FHouseRound& Round, EHouseMatchMode Mode) PURE_VIRTUAL(AHouseCutsceneStage::BuildSet, );
    /** The number of the shot that is up at Time, counting from 1. */
    virtual int32 FindShot(double Time) const PURE_VIRTUAL(AHouseCutsceneStage::FindShot, return 0;);
    /** ShotIndex has just changed. */
    virtual void EnterShot() PURE_VIRTUAL(AHouseCutsceneStage::EnterShot, );
    virtual void Perform(double Time) PURE_VIRTUAL(AHouseCutsceneStage::Perform, );
    virtual FView GetView(double Time) const PURE_VIRTUAL(AHouseCutsceneStage::GetView, return FView(););

    void At(double Time, TFunction<void()> Do) { Cues.Add({Time, MoveTemp(Do)}); }
    /** A toy that is in the air from Start. Hang its parts on the result. */
    USceneComponent& Toss(const FVector& From, const FVector& Velocity, double Start, float Floor, float Life = 60.f);
    void BuildPillow(USceneComponent& Mark, const FLinearColor& Color);
    void BuildStar(USceneComponent& Mark, const FLinearColor& Color);
    void BuildBrick(USceneComponent& Mark, const FLinearColor& Color);
    void BuildPlushie(USceneComponent& Mark, const FLinearColor& Color);
    void BuildJar(USceneComponent& Mark);
    /** The slipper in this Mom's hand, or in the air while her waiting animation tosses it. */
    void CarrySlipper(const AHouseCutsceneDouble& Mom);

    /** A little bigger than in a round, like the lobby's troupe. */
    static constexpr float KidSize = 1.25f;

    UPROPERTY(VisibleAnywhere, Category = "Stage")
    TObjectPtr<UCameraComponent> Lens;

    UPROPERTY()
    TObjectPtr<UAnimSequence> RunAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> BounceAnim;

    UPROPERTY()
    TObjectPtr<USoundBase> SlamSound;

    UPROPERTY()
    TObjectPtr<USoundBase> SqueakSound;

    UPROPERTY()
    TObjectPtr<USoundBase> BounceSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CatchSound;

    UPROPERTY()
    TObjectPtr<USoundBase> PopSound;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseCutsceneDouble>> Kids;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AHouseCutsceneDouble>> Seekers;

    /** The same throws on every machine. */
    FRandomStream Dice;
    int32 ShotIndex = 0;

private:
    struct FCue
    {
        double At = 0.0;
        TFunction<void()> Do;
    };

    /** A pillow, star, brick or plushie in the air. Where it is follows from the clock alone. */
    struct FToy
    {
        TWeakObjectPtr<USceneComponent> Mark;
        FVector From = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        FRotator Spin = FRotator::ZeroRotator;
        double Start = 0.0;
        /** It comes to rest here, or vanishes if Life runs out first. */
        float Floor = 0.f;
        float Life = 60.f;
    };

    void CastRoster(const FHouseRound& Round);
    AHouseCutsceneDouble& AddDouble(bool bMomBody, int32 Color, int32 PlayerId);
    void UpdateToys(double Time);
    void PointLens(const FView& View);

    TArray<FCue> Cues;
    TArray<FToy> Toys;
    FTransform TossFrom;
    int32 NextCue = 0;
    int32 TossIndex = INDEX_NONE;
};
