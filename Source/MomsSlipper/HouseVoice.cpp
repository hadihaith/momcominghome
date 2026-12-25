#include "HouseVoice.h"
#include "HouseSenses.h"
#include "HouseAchievements.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "HouseAudioSettings.h"
#include "HouseCharacter.h"
#include "HouseMischief.h"
#include "HousePlayerState.h"
#include "HouseVoiceClips.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundGenerator.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** One playback of a clip, on the audio thread. A clip that is wiped halfway simply ends. */
    class FHouseClipGenerator final : public ISoundGenerator
    {
    public:
        FHouseClipGenerator(const FHouseClipSamplesRef& InSamples, const int32 Start)
            : Samples(InSamples)
            , Position(Start)
        {
        }

        virtual int32 OnGenerateAudio(float* OutAudio, const int32 NumSamples) override
        {
            const int32 Written = Samples->Read(Position, OutAudio, NumSamples);
            Position += Written;
            return Written;
        }

        virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override { return 256; }
        virtual bool IsFinished() const override { return Position >= Samples->Num(); }

    private:
        FHouseClipSamplesRef Samples;
        int32 Position;
    };
}

EHouseVoiceEvent HouseVoice::GetSlot(const EHouseVoiceEvent Event)
{
    return IsSlot(Event) ? Event : Event == EHouseVoiceEvent::Mom_Stink ? EHouseVoiceEvent::Mom_LegoStep : EHouseVoiceEvent::Count;
}

float HouseVoice::GetKidPitch(const uint8 ColorIndex)
{
    constexpr float Pitches[] = {1.f, 1.09f, 0.93f, 1.15f, 0.97f, 1.12f, 0.9f, 1.05f};
    return ColorIndex == HouseKidColors::None ? 1.f : Pitches[ColorIndex % UE_ARRAY_COUNT(Pitches)];
}

const FHouseVoiceLine* UHouseVoiceBank::Find(const EHouseVoiceEvent Event) const
{
    return Lines.FindByPredicate([Event](const FHouseVoiceLine& Line) { return Line.Event == Event; });
}

UHouseClipWave::UHouseClipWave(const FObjectInitializer& Initializer)
    : Super(Initializer)
{
    bProcedural = true;
    // Without it the engine cuts a stopped clip off with a click.
    bRequiresStopFade = true;
    SoundGroup = SOUNDGROUP_Voice;
    NumChannels = 1;
}

UHouseClipWave* UHouseClipWave::Create(UObject& Outer, const FHouseClipSamplesRef& InSamples)
{
    UHouseClipWave* Wave = NewObject<UHouseClipWave>(&Outer, NAME_None, RF_Transient);
    Wave->SetSampleRate(HouseClipTuning::SampleRate);
    Wave->SetNumFrames(InSamples->Num());
    Wave->TotalSamples = InSamples->Num();
    Wave->Duration = InSamples->GetSeconds();
    Wave->Samples = InSamples;
    return Wave;
}

ISoundGeneratorPtr UHouseClipWave::CreateSoundGenerator(const FSoundGeneratorInitParams& Params)
{
    return MakeShared<FHouseClipGenerator, ESPMode::ThreadSafe>(Samples.ToSharedRef(), FMath::FloorToInt32(Params.StartTime * HouseClipTuning::SampleRate));
}

UHouseVoiceComponent::UHouseVoiceComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinder<UHouseVoiceBank> BankAsset(TEXT("/Game/House/Imported/Audio/Voices/DA_HouseVoices"));
    Bank = BankAsset.Object;
}

void UHouseVoiceComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Silence();
    Super::EndPlay(Reason);
}

FHouseClipSamplesPtr UHouseVoiceComponent::FindClip(const EHouseVoiceEvent Event) const
{
    const EHouseVoiceEvent Slot = HouseVoice::GetSlot(Event);
    const UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld());
    return Clips && HouseVoice::IsSlot(Slot) ? Clips->FindAudible(Speaker->GetSpeakerState(), Slot) : nullptr;
}

bool UHouseVoiceComponent::HasClip(const EHouseVoiceEvent Event) const
{
    return FindClip(Event).IsValid();
}

bool UHouseVoiceComponent::IsSpeaking() const
{
    return Speaking != EHouseVoiceEvent::Count && GetWorld() && GetWorld()->GetRealTimeSeconds() < EndsAt;
}

bool UHouseVoiceComponent::Speak(const EHouseVoiceEvent Event, const uint8 Seed)
{
    const FHouseVoiceLine* Line = Bank ? Bank->Find(Event) : nullptr;
    UWorld* World = GetWorld();
    if (!Line || !World || World->GetNetMode() == NM_DedicatedServer)
    {
        return false;
    }
    const double Now = World->GetRealTimeSeconds();
    double& Ready = ReadyAt[static_cast<int32>(Event)];
    // Something urgent cuts in on anything. The rest waits its turn, and a missed turn is simply skipped.
    const bool bUrgent = Line->bPlayerPressed || Line->Priority == EHouseVoicePriority::High;
    if ((!Line->bPlayerPressed && Now < Ready) || (IsSpeaking() && !bUrgent && Line->Priority <= SpeakingPriority))
    {
        return false;
    }

    const FHouseClipSamplesPtr Found = FindClip(Event);
    USoundBase* Sound = Line->Sounds.IsEmpty() ? nullptr : Line->Sounds[Seed % Line->Sounds.Num()].Get();
    if ((!Found && !Sound) || !PrepareEmitter())
    {
        return false;
    }
    Silence();

    const AHousePlayerState* State = Cast<AHousePlayerState>(Speaker->GetSpeakerState());
    if (Found)
    {
        // A recording is left alone, unless the host has switched everybody's baby voice on.
        Sound = UHouseClipWave::Create(*this, Found.ToSharedRef());
        Pitch = Speaker->WantsBabyVoice() ? FMath::Pow(2.f, HouseVoiceTuning::BabySemitones / 12.f) : 1.f;
    }
    else
    {
        constexpr float TattletalePitch = 1.3f;
        Pitch = Event < EHouseVoiceEvent::Kid_PickedUp || Event == EHouseVoiceEvent::Mom_Stink || Event == EHouseVoiceEvent::Mom_Mutter
            ? (State && State->bTattletale ? TattletalePitch : 1.f) : HouseVoice::GetKidPitch(State ? State->ColorIndex : HouseKidColors::None);
    }
    if (Found && Speaker->IsLocalSpeaker())
    {
        // The player's own lobby recording, heard in a match.
        if (UHouseAchievementSubsystem* Achievements = UHouseAchievementSubsystem::Get(this))
        {
            Achievements->Unlock(EHouseAchievement::VoiceStar);
        }
    }
    Clip = Found;
    Speaking = Event;
    SpeakingPriority = Line->Priority;
    bPressed = Line->bPlayerPressed;
    StartedAt = Now;
    EndsAt = Now + (Found ? Found->GetSeconds() : Sound->GetDuration()) / Pitch;
    Ready = Now + Line->Cooldown;
    Envelope = 0.f;

    TObjectPtr<USoundAttenuation>& Attenuation = Attenuations.FindOrAdd(Event);
    if (!Attenuation)
    {
        Attenuation = HouseMischief::MakeAttenuation(*this, Line->InnerRadius, Line->Falloff);
    }
    Emitter->AttenuationSettings = Attenuation;
    Emitter->SetSound(Sound);
    Emitter->SetPitchMultiplier(Pitch);
    ApplySpace(Speaker->GetVoiceSpace());
    Emitter->Play();
    if (Event == EHouseVoiceEvent::Kid_Cry)
    {
        FHouseSoundCues::Report(*GetOwner(), EHouseSoundCue::Cry, Emitter->GetComponentLocation(), Emitter->VolumeMultiplier, Attenuation);
    }
    return true;
}

bool UHouseVoiceComponent::PrepareEmitter()
{
    USkeletalMeshComponent* Mesh = Speaker->GetSpeakerBody();
    if (!Emitter)
    {
        Emitter = NewObject<UAudioComponent>(GetOwner(), NAME_None, RF_Transient);
        Emitter->bAutoActivate = false;
        Emitter->bAutoDestroy = false;
        Emitter->bAllowSpatialization = true;
        Emitter->SoundClassOverride = HouseAudio::GetVoicesClass();
        Emitter->OnAudioSingleEnvelopeValueNative.AddUObject(this, &ThisClass::OnEnvelope);
        Emitter->SetupAttachment(GetOwner()->GetRootComponent());
        Emitter->RegisterComponent();
    }
    static const FName Head(TEXT("head"));
    if (Mesh && Mesh->DoesSocketExist(Head))
    {
        if (Emitter->GetAttachParent() != Mesh)
        {
            Emitter->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Head);
        }
    }
    else
    {
        Emitter->SetRelativeLocation(FVector(0.f, 0.f, Speaker->GetMouthHeight()));
    }
    return true;
}

void UHouseVoiceComponent::ApplySpace(const EHouseVoice Space)
{
    if (!Emitter)
    {
        return;
    }
    const FHouseVoiceLine* Line = Bank ? Bank->Find(Speaking) : nullptr;
    const bool bEcho = Space == EHouseVoice::Echo;
    const bool bMuffle = Space != EHouseVoice::Open;
    Emitter->bEnableLowPassFilter = bMuffle;
    Emitter->SetLowPassFilterEnabled(bMuffle);
    Emitter->SetLowPassFilterFrequency(bEcho ? HouseVoiceTuning::EchoLowPassHz : HouseVoiceTuning::MuffledLowPassHz);
    Emitter->SetVolumeMultiplier((Line ? Line->Volume * (Clip ? 1.f : Line->DefaultTrim) : 1.f) * (!bMuffle ? 1.f : bEcho ? HouseVoiceTuning::EchoVolume : HouseVoiceTuning::MuffledVolume));
}

void UHouseVoiceComponent::Silence(const float FadeSeconds)
{
    if (Emitter)
    {
        if (FadeSeconds > 0.f) { Emitter->FadeOut(FadeSeconds, 0.f); }
        else { Emitter->Stop(); }
    }
    Speaking = EHouseVoiceEvent::Count;
    Clip.Reset();
    EndsAt = 0.0;
}

void UHouseVoiceComponent::OnEnvelope(const UAudioComponent*, const USoundWave*, const float Value)
{
    Envelope = Value;
}

void UHouseVoiceComponent::Update()
{
    if (IsSpeakingClip() && FindClip(Speaking) != Clip)
    {
        Silence();
    }
}

float UHouseVoiceComponent::GetLevel() const
{
    if (!IsSpeaking())
    {
        return 0.f;
    }
    const float Amplitude = Clip ? Clip->GetLevel(static_cast<float>(GetWorld()->GetRealTimeSeconds() - StartedAt) * Pitch) : Envelope;
    return FMath::Sqrt(FMath::Clamp((Amplitude - HouseVoiceTuning::QuietAmplitude) /
        (HouseVoiceTuning::LoudAmplitude - HouseVoiceTuning::QuietAmplitude), 0.f, 1.f));
}

void FHouseHeadBob::Update(const float Voice, const float Bark, const float DeltaSeconds)
{
    // Snap open on a shout, settle a little slower between words.
    const auto Follow = [DeltaSeconds](float& Level, const float To)
    {
        Level = FMath::FInterpTo(Level, To, DeltaSeconds, To > Level ? 22.f : 11.f);
        if (Level < 0.005f) { Level = 0.f; }
    };
    Follow(VoiceLevel, Voice);
    Follow(MouthLevel, FMath::Max(Voice, Bark));
    Phase = MouthLevel > 0.f ? FMath::Fmod(Phase + DeltaSeconds * (11.f + 9.f * MouthLevel), UE_TWO_PI * 2.f) : 0.f;
}

float FHouseHeadBob::GetLift() const
{
    return MouthLevel * HouseVoiceTuning::BodyBobHeight * FMath::Abs(FMath::Sin(Phase));
}

void FHouseHeadBob::Apply(USkeletalMeshComponent& Body, const FVector& WorldRight, const FVector& WorldForward, const FRotator& Gesture)
{
    const USkeletalMesh* Asset = Body.GetSkeletalMeshAsset();
    if ((MouthLevel <= 0.f && Gesture.IsNearlyZero()) || !Asset || Body.IsSimulatingPhysics())
    {
        return;
    }
    if (Mesh.Get() != Asset)
    {
        Mesh = Asset;
        const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
        const auto Gather = [&Skeleton](const TCHAR* Root, TArray<int32>& OutBones)
        {
            OutBones.Reset();
            const int32 RootIndex = Skeleton.FindBoneIndex(Root);
            for (int32 Index = FMath::Max(0, RootIndex); RootIndex != INDEX_NONE && Index < Skeleton.GetNum(); ++Index)
            {
                // Parents always come first, so one pass finds every descendant.
                if (Index == RootIndex || OutBones.Contains(Skeleton.GetParentIndex(Index)))
                {
                    OutBones.Add(Index);
                }
            }
        };
        Gather(TEXT("head"), HeadBones);
        Gather(TEXT("jaw"), JawBones);
    }
    // The pose was just written and nothing has read it yet: sockets, attached parts and the renderer all update after this.
    TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(Body.GetComponentSpaceTransforms());
    if (HeadBones.IsEmpty() || !Pose.IsValidIndex(HeadBones.Last()) || (!JawBones.IsEmpty() && !Pose.IsValidIndex(JawBones.Last())))
    {
        return;
    }
    const FTransform& ToWorld = Body.GetComponentTransform();
    const FVector Right = ToWorld.InverseTransformVectorNoScale(WorldRight).GetSafeNormal();
    const FVector Forward = ToWorld.InverseTransformVectorNoScale(WorldForward).GetSafeNormal();
    const FVector Up = ToWorld.InverseTransformVectorNoScale(FVector::UpVector).GetSafeNormal();
    const auto Swing = [&Pose](const TArray<int32>& Bones, const FQuat& Turn, const double Swell)
    {
        const FVector Pivot = Pose[Bones[0]].GetTranslation();
        for (const int32 Bone : Bones)
        {
            FTransform& Transform = Pose[Bone];
            Transform.SetTranslation(Pivot + Turn.RotateVector(Transform.GetTranslation() - Pivot) * Swell);
            Transform.SetRotation((Turn * Transform.GetRotation()).GetNormalized());
            Transform.SetScale3D(Transform.GetScale3D() * Swell);
        }
    };
    const float Flap = 0.5f + 0.5f * FMath::Sin(Phase * 2.f);
    if (!JawBones.IsEmpty() && MouthLevel > 0.f)
    {
        Swing(JawBones, FQuat(Right, FMath::DegreesToRadians(HouseVoiceTuning::JawDegrees * MouthLevel * (0.35f + 0.65f * Flap))), 1.0);
    }
    const float Back = HouseVoiceTuning::HeadBackDegrees * MouthLevel * (0.45f + 0.55f * Flap) + Gesture.Pitch;
    const float Wag = HouseVoiceTuning::HeadWagDegrees * MouthLevel * FMath::Sin(Phase) + Gesture.Roll;
    Swing(HeadBones, FQuat(Up, FMath::DegreesToRadians(Gesture.Yaw)) * FQuat(Forward, FMath::DegreesToRadians(Wag)) * FQuat(Right, FMath::DegreesToRadians(-Back)),
        1.0 + HouseVoiceTuning::HeadSwell * MouthLevel * Flap);
}
