#include "HouseSenses.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseMischief.h"
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "HouseWorldRegistry.h"
#include "Sound/SoundAttenuation.h"

float FHouseTension::Measure(const AHouseHider& Kid, const float DeltaSeconds)
{
    const UWorld* World = Kid.GetWorld();
    const AHouseSeeker* Nearest = nullptr;
    double Closest = FMath::Square(HouseSensesTuning::TensionRange);
    for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(World))
    {
        const double Distance = Mom->bPassedOut ? UE_DOUBLE_BIG_NUMBER : FVector::DistSquared(Mom->GetActorLocation(), Kid.GetActorLocation());
        if (Distance < Closest)
        {
            Closest = Distance;
            Nearest = Mom;
        }
    }
    if (!Nearest)
    {
        LookLeft = 0.f;
        return 0.f;
    }
    LookLeft -= DeltaSeconds;
    if (LookLeft <= 0.f)
    {
        LookLeft = 0.12f;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTension), false, &Kid);
        Query.AddIgnoredActor(Nearest);
        // A kid peeks out of whatever they are hiding in.
        if (Kid.HideSpot) { Query.AddIgnoredActor(Kid.HideSpot); }
        bSeen = !World->LineTraceTestByChannel(Kid.GetPawnViewLocation(), Nearest->GetPawnViewLocation(), ECC_Visibility, Query);
    }
    const float Near = 1.f - static_cast<float>(FMath::Sqrt(Closest) / HouseSensesTuning::TensionRange);
    return (0.35f + 0.65f * Near) * (bSeen ? 1.f : HouseSensesTuning::UnseenShare);
}

void FHouseTension::Update(APlayerController& Player, USoundBase* Heartbeat, TObjectPtr<UAudioComponent>& Heart, const float DeltaSeconds)
{
    const AHouseGameState* State = Player.GetWorld()->GetGameState<AHouseGameState>();
    const AHouseHider* Kid = Cast<AHouseHider>(Player.GetPawn());
    const bool bChased = State && State->Round.Phase == EHousePhase::Hunt && Kid && Kid->Detention == EHouseDetention::Free;
    const float Target = bChased ? Measure(*Kid, DeltaSeconds) : 0.f;
    Amount = FMath::FInterpTo(Amount, Target, DeltaSeconds, Target > Amount ? 4.f : 2.5f);
    BeatAge += DeltaSeconds;
    BeatLeft -= DeltaSeconds;
    if (Amount < 0.02f)
    {
        Amount = Target > 0.f ? Amount : 0.f;
        BeatLeft = 0.f;
        return;
    }
    if (BeatLeft > 0.f)
    {
        return;
    }
    BeatLeft = FMath::Lerp(HouseSensesTuning::SlowBeat, HouseSensesTuning::FastBeat, Amount);
    BeatAge = 0.f;
    if (!Heart && Heartbeat)
    {
        Heart = NewObject<UAudioComponent>(&Player, NAME_None, RF_Transient);
        Heart->bAutoActivate = false;
        Heart->bAutoDestroy = false;
        Heart->bAllowSpatialization = false;
        Heart->SetSound(Heartbeat);
        Heart->RegisterComponent();
    }
    if (Heart)
    {
        Heart->SetVolumeMultiplier(FMath::Lerp(0.18f, 0.7f, Amount));
        Heart->Play();
    }
}

float FHouseTension::GetThump() const
{
    // Lub, and a softer dub.
    return FMath::Exp(-7.f * BeatAge) + (BeatAge > 0.2f ? 0.6f * FMath::Exp(-7.f * (BeatAge - 0.2f)) : 0.f);
}

void FHouseSoundCues::Report(const AActor& Source, const EHouseSoundCue Kind, const FVector& Where, const float Volume, const USoundAttenuation* Attenuation)
{
    const UWorld* World = Source.GetWorld();
    if (!FHouseSocialSettings::Get().bVisualSoundCues || !World || !Attenuation)
    {
        return;
    }
    const APlayerController* Player = World->GetFirstPlayerController();
    AHouseHUD* HUD = Player && Player->IsLocalController() ? Player->GetHUD<AHouseHUD>() : nullptr;
    if (HUD)
    {
        HUD->GetSoundCues().Hear(*Player, Source, Kind, Where, Volume, *Attenuation);
    }
}

float FHouseSoundCues::GetLoudness(const UWorld& World, const FSoundAttenuationSettings& Settings, const float Volume, const FVector& Where, const FVector& Ear)
{
    if (FVector::DistSquared(Where, Ear) >= FMath::Square(Settings.GetMaxDimension()))
    {
        return 0.f;
    }
    float Loudness = Volume * Settings.Evaluate(FTransform(Where), Ear);
    if (Settings.bEnableOcclusion && World.LineTraceTestByChannel(Where, Ear, Settings.OcclusionTraceChannel, FCollisionQueryParams(SCENE_QUERY_STAT(HouseSoundCue), false)))
    {
        Loudness *= Settings.OcclusionVolumeAttenuation;
    }
    return FMath::Clamp(Loudness, 0.f, 1.f);
}

void FHouseSoundCues::Hear(const APlayerController& Player, const AActor& Source, const EHouseSoundCue Kind, const FVector& Where, const float Volume,
    const USoundAttenuation& Attenuation)
{
    const APawn* Self = Player.GetPawn();
    const AHouseSeeker* Mom = Cast<AHouseSeeker>(Self);
    // Their own noise, a kid in their own arms, or another Mom, who is no threat to this one.
    if (&Source == Self || (Mom && (Mom->CarriedKid == &Source || Kind == EHouseSoundCue::Footstep)))
    {
        return;
    }
    FVector Ear, Front, Right;
    Player.GetAudioListenerPosition(Ear, Front, Right);
    const float Loudness = GetLoudness(*Player.GetWorld(), Attenuation.Attenuation, Volume, Where, Ear);
    if (Loudness < HouseSensesTuning::FaintestCue)
    {
        return;
    }
    FCue* Slot = &Cues[0];
    for (FCue& Cue : Cues)
    {
        if (Cue.Source == &Source && Cue.Kind == Kind)
        {
            Slot = &Cue;
            break;
        }
        if (Cue.Age > Slot->Age) { Slot = &Cue; }
    }
    *Slot = FCue{&Source, Kind, Where, Loudness, 0.f};
}

void FHouseSoundCues::Update(const APlayerController& Player, const float DeltaSeconds)
{
    const bool bOn = FHouseSocialSettings::Get().bVisualSoundCues;
    for (FCue& Cue : Cues)
    {
        Cue.Age = bOn ? Cue.Age + DeltaSeconds : HouseSensesTuning::CueSeconds;
    }
    ApplianceIn -= DeltaSeconds;
    if (!bOn || ApplianceIn > 0.f)
    {
        return;
    }
    // These go on and on, so they pulse.
    ApplianceIn = 0.7f;
    for (const AHouseAppliance* Appliance : UHouseWorldRegistry::Get<AHouseAppliance>(Player.GetWorld()))
    {
        const UAudioComponent& Noise = Appliance->GetNoise();
        if (Appliance->IsRunning() && Noise.AttenuationSettings)
        {
            Hear(Player, *Appliance, EHouseSoundCue::Appliance, Noise.GetComponentLocation(), Noise.VolumeMultiplier, *Noise.AttenuationSettings);
        }
    }
}

int32 FHouseSoundCues::CountLive() const
{
    int32 Live = 0;
    for (const FCue& Cue : Cues) { Live += Cue.IsLive() ? 1 : 0; }
    return Live;
}
