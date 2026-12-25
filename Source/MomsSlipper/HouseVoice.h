#pragma once

#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "HouseClipAudio.h"
#include "HouseTypes.h"
#include "Sound/SoundWave.h"
#include "HouseVoice.generated.h"

class AHouseCharacter;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USoundWave;

/** Everything a character can blurt out. The first eight are the ones players can record themselves. */
UENUM(BlueprintType)
enum class EHouseVoiceEvent : uint8
{
    Mom_Arrives,
    Mom_CatchKid,
    Mom_SlipperBonk,
    Mom_LegoStep,
    Kid_PickedUp,
    Kid_Cry,
    Kid_Fart,
    Kid_Jailbreak,
    Mom_Stink,
    Mom_Mutter,
    Kid_Bonked,
    Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EHouseVoicePriority : uint8
{
    Low, Medium, High
};

namespace HouseVoice
{
    inline constexpr int32 SlotCount = static_cast<int32>(EHouseVoiceEvent::Kid_Jailbreak) + 1;

    inline bool IsSlot(const EHouseVoiceEvent Event) { return static_cast<int32>(Event) < SlotCount; }
    /** The recording that covers an event: gagging in a stink cloud shares the Lego one. Count when none does. */
    EHouseVoiceEvent GetSlot(EHouseVoiceEvent Event);
    /** Mom keeps the voice she was given; every kid's is a little higher or lower, always the same for one colour. */
    float GetKidPitch(uint8 ColorIndex);
}

USTRUCT(BlueprintType)
struct FHouseVoiceLine
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    EHouseVoiceEvent Event = EHouseVoiceEvent::Count;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    EHouseVoicePriority Priority = EHouseVoicePriority::Medium;

    /** The player asked for it with a key, so it always plays, even over their own last line or while they hold V. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    bool bPlayerPressed = false;

    /** One is picked at random by the server. The farts are only heard in the lobby's preview: in a round AHouseHider plays them, where they happen. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    TArray<TObjectPtr<USoundBase>> Sounds;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    float Volume = 1.f;

    /** Extra turn-down for the default sounds alone, which are recorded hotter than a player's levelled clip. */
    UPROPERTY(EditAnywhere, Category = "Voice", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DefaultTrim = 1.f;

    /** Full volume up to here, then fading out over Falloff. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    float InnerRadius = 350.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    float Falloff = 2400.f;

    /** Seconds before the same character says it again. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    float Cooldown = 0.f;
};

/** What everybody says when they have not recorded anything. Filled by Scripts/create_voice_bank.py. */
UCLASS(BlueprintType)
class UHouseVoiceBank : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
    TArray<FHouseVoiceLine> Lines;

    const FHouseVoiceLine* Find(EHouseVoiceEvent Event) const;
};

/**
 * Plays a recorded clip straight out of its memory. The engine's USoundWavePCMBuffer does the same from a copy of its own,
 * which nobody could wipe. Every playback has its own place in the clip and ends with it.
 */
UCLASS(Transient)
class UHouseClipWave : public USoundWave
{
    GENERATED_BODY()

public:
    UHouseClipWave(const FObjectInitializer& Initializer);
    static UHouseClipWave* Create(UObject& Outer, const FHouseClipSamplesRef& InSamples);
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& Params) override;

private:
    /** Set once, before the wave is ever played. */
    FHouseClipSamplesPtr Samples;
};

/** Whoever a voice belongs to: a character in a round, or their double in the victory cutscene. */
class IHouseSpeaker
{
public:
    virtual ~IHouseSpeaker() = default;
    virtual const APlayerState* GetSpeakerState() const = 0;
    virtual USkeletalMeshComponent* GetSpeakerBody() const = 0;
    /** The player sits at this machine. */
    virtual bool IsLocalSpeaker() const = 0;
    virtual bool WantsBabyVoice() const = 0;
    virtual EHouseVoice GetVoiceSpace() const = 0;
    /** Above the actor, for a body without a head to hang the voice on. */
    virtual float GetMouthHeight() const = 0;
};

/** The head and jaw that bob to a voice, on top of whatever the body is doing. */
struct FHouseHeadBob
{
    /** Voice is the microphone, Bark the character's own line, both 0 to 1. Once per frame. */
    void Update(float Voice, float Bark, float DeltaSeconds);
    /** Straight after the body's pose is final: nothing has read it yet. Gesture adds a nod or a shake of the head. */
    void Apply(USkeletalMeshComponent& Body, const FVector& WorldRight, const FVector& WorldForward, const FRotator& Gesture = FRotator::ZeroRotator);
    /** How far the whole body bounces along. */
    float GetLift() const;

    float VoiceLevel = 0.f;
    /** The microphone or a bark, whichever is louder. */
    float MouthLevel = 0.f;

private:
    float Phase = 0.f;
    TWeakObjectPtr<const USkeletalMesh> Mesh;
    TArray<int32> HeadBones;
    TArray<int32> JawBones;
};

/**
 * One character's mouth: a single emitter on the head, so a character never talks over itself.
 * AHouseCharacter::Bark decides on the server, then every machine speaks the same line here.
 */
UCLASS()
class UHouseVoiceComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseVoiceComponent();
    /** Whose mouth this is. Once, by the actor that owns it. */
    void SetSpeaker(const IHouseSpeaker& InSpeaker) { Speaker = &InSpeaker; }

    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    const UHouseVoiceBank* GetBank() const { return Bank; }
    /** Says it on this machine: the player's own clip if there is one to hear, otherwise the bank's. Seed picks the line. */
    bool Speak(EHouseVoiceEvent Event, uint8 Seed);
    /** There is a recording for this event that this machine may play. */
    bool HasClip(EHouseVoiceEvent Event) const;
    void Silence(float FadeSeconds = 0.f);
    /** Saying something that gives way to the player's own voice. */
    bool IsSpeakingCasually() const { return IsSpeaking() && !bPressed && SpeakingPriority != EHouseVoicePriority::High; }
    /** Muffled in a closet, boxy in the bath: the same as the player's microphone. */
    void ApplySpace(EHouseVoice Space);

    bool IsSpeaking() const;
    EHouseVoiceEvent GetSpeaking() const { return IsSpeaking() ? Speaking : EHouseVoiceEvent::Count; }
    bool IsSpeakingClip() const { return IsSpeaking() && Clip.IsValid(); }
    const UAudioComponent* GetEmitter() const { return Emitter; }
    /** Every frame: stops a clip that has just been muted, cleared or filtered out. */
    void Update();
    /** 0 to 1, in step with what is heard; drives the head and the jaw. */
    float GetLevel() const;

private:
    /** The owning actor itself, so it lives as long as this does. */
    const IHouseSpeaker* Speaker = nullptr;
    FHouseClipSamplesPtr FindClip(EHouseVoiceEvent Event) const;
    bool PrepareEmitter();
    void OnEnvelope(const UAudioComponent* Audio, const USoundWave* Wave, float Value);

    UPROPERTY(EditDefaultsOnly, Category = "Voice")
    TObjectPtr<UHouseVoiceBank> Bank;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Emitter;

    UPROPERTY(Transient)
    TMap<EHouseVoiceEvent, TObjectPtr<USoundAttenuation>> Attenuations;

    FHouseClipSamplesPtr Clip;
    EHouseVoiceEvent Speaking = EHouseVoiceEvent::Count;
    EHouseVoicePriority SpeakingPriority = EHouseVoicePriority::Low;
    bool bPressed = false;
    double StartedAt = 0.0;
    double EndsAt = 0.0;
    float Pitch = 1.f;
    float Envelope = 0.f;
    double ReadyAt[static_cast<int32>(EHouseVoiceEvent::Count)] = {};
};
