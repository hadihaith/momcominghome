#include "HouseNannyMonitor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HouseNannyCam.h"
#include "HouseSeeker.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UHouseNannyMonitor::UHouseNannyMonitor()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ScreenAsset(TEXT("/Game/House/Materials/M_NannyMonitor"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> NightAsset(TEXT("/Game/House/Materials/M_NannyNightVision"));
    static ConstructorHelpers::FObjectFinder<USoundBase> OpenAsset(TEXT("/Game/House/Audio/Detective/SC_MonitorOn"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CloseAsset(TEXT("/Game/House/Audio/Detective/SC_MonitorOff"));
    ScreenMaterial = ScreenAsset.Object;
    NightVision = NightAsset.Object;
    OpenSound = OpenAsset.Object;
    CloseSound = CloseAsset.Object;
}

AHouseSeeker& UHouseNannyMonitor::GetMom() const { return *CastChecked<AHouseSeeker>(GetOwner()); }

void UHouseNannyMonitor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (const UWorld* World = GetWorld()) { World->GetTimerManager().ClearAllTimersForObject(this); }
    bOpen = false;
    if (Feed) { Feed->ReleaseResource(); }
    Super::EndPlay(Reason);
}

void UHouseNannyMonitor::Press()
{
    PressedAt = bOpen ? -1.0 : GetWorld()->GetTimeSeconds();
    if (bOpen) { Close(); }
    else { Open(); }
}

void UHouseNannyMonitor::Release()
{
    if (bOpen && PressedAt >= 0.0 && GetWorld()->GetTimeSeconds() - PressedAt > HouseMonitorTuning::HoldSeconds) { Close(); }
    PressedAt = -1.0;
}

void UHouseNannyMonitor::PadPress()
{
    if (bOpen)
    {
        Close();
        return;
    }
    GetWorld()->GetTimerManager().SetTimer(PadTimer, this, &ThisClass::Open, HouseMonitorTuning::HoldSeconds);
}

bool UHouseNannyMonitor::PadRelease()
{
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    const bool bTap = Timers.IsTimerActive(PadTimer);
    Timers.ClearTimer(PadTimer);
    return bTap;
}

void UHouseNannyMonitor::Open()
{
    if (bOpen || !GetMom().CanPeek())
    {
        return;
    }
    bOpen = true;
    Prepare();
    GetMom().SetPeeking(true);
    UGameplayStatics::PlaySound2D(this, OpenSound, 0.6f);
    FTimerManagerTimerParameters Often;
    Often.bLoop = true;
    Often.bMaxOncePerFrame = true;
    Often.FirstDelay = 0.f;
    GetWorld()->GetTimerManager().SetTimer(FrameTimer, this, &ThisClass::TakeFrame, HouseMonitorTuning::FrameSeconds, Often);
}

void UHouseNannyMonitor::Close()
{
    if (bOpen)
    {
        bOpen = false;
        GetWorld()->GetTimerManager().ClearTimer(FrameTimer);
        GetMom().SetPeeking(false);
        UGameplayStatics::PlaySound2D(this, CloseSound, 0.6f);
    }
}

AHouseNannyCam* UHouseNannyMonitor::GetCam() const
{
    const auto Cams = AHouseNannyCam::GetActive(GetWorld());
    AHouseNannyCam* const* Chosen = Cams.FindByPredicate([this](const AHouseNannyCam* Cam) { return Cam->GetNumber() == Shown; });
    return Chosen ? *Chosen : Cams.IsEmpty() ? nullptr : Cams[0];
}

void UHouseNannyMonitor::Cycle()
{
    const auto Cams = AHouseNannyCam::GetActive(GetWorld());
    const int32 Now = Cams.IndexOfByKey(GetCam());
    if (Cams.Num() > 1) { Shown = Cams[(Now + 1) % Cams.Num()]->GetNumber(); }
}

void UHouseNannyMonitor::Prepare()
{
    using namespace HouseMonitorTuning;
    if (Feed)
    {
        return;
    }
    Feed = NewObject<UTextureRenderTarget2D>(this, TEXT("Feed"));
    Feed->RenderTargetFormat = RTF_RGBA8;
    Feed->ClearColor = FLinearColor::Black;
    Feed->InitAutoFormat(Width, Height);
    Feed->UpdateResourceImmediate(true);

    Lens = NewObject<USceneCaptureComponent2D>(GetOwner(), TEXT("NannyLens"));
    Lens->PrimaryComponentTick.bCanEverTick = false;
    Lens->bCaptureEveryFrame = false;
    Lens->bCaptureOnMovement = false;
    Lens->bExcludeFromSceneTextureExtents = true;
    Lens->CaptureSource = SCS_FinalColorLDR;
    Lens->FOVAngle = HouseNannyCamTuning::ConeDegrees;
    Lens->MaxViewDistanceOverride = ViewDistance;
    // An infrared picture needs none of the house's own light: the night vision material shades it from depth and shape alone.
    FEngineShowFlags& Show = Lens->ShowFlags;
    Show.SetLighting(false);
    Show.SetDynamicShadows(false);
    Show.SetGlobalIllumination(false);
    Show.SetLumenGlobalIllumination(false);
    Show.SetLumenReflections(false);
    Show.SetReflectionEnvironment(false);
    Show.SetScreenSpaceReflections(false);
    Show.SetAmbientOcclusion(false);
    Show.SetDistanceFieldAO(false);
    Show.SetSkyLighting(false);
    Show.SetVolumetricFog(false);
    Show.SetFog(false);
    Show.SetAtmosphere(false);
    Show.SetCloud(false);
    Show.SetTranslucency(false);
    Show.SetAntiAliasing(false);
    Show.SetMotionBlur(false);
    Show.SetBloom(false);
    Show.SetEyeAdaptation(false);
    Show.SetLensFlares(false);
    Show.SetDepthOfField(false);
    Lens->PostProcessSettings.AddBlendable(NightVision, 1.f);
    Lens->RegisterComponent();

    Screen = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
    Screen->SetTextureParameterValue(TEXT("Feed"), Feed);
}

void UHouseNannyMonitor::TakeFrame()
{
    if (!GetMom().CanPeek())
    {
        Close();
        return;
    }
    AHouseNannyCam* Cam = GetCam();
    const bool bBlind = Cam && (Cam->IsStickered() || Cam->IsFogged());
    if (Cam) { Shown = Cam->GetNumber(); }
    if (Screen)
    {
        Screen->SetScalarParameterValue(TEXT("Sticker"), Cam && Cam->IsStickered() ? 1.f : 0.f);
        Screen->SetScalarParameterValue(TEXT("Stink"), Cam && Cam->IsFogged() ? 1.f : 0.f);
        Screen->SetScalarParameterValue(TEXT("Signal"), Cam ? 1.f : 0.f);
    }
    if (!Cam || bBlind || !Lens || !Feed)
    {
        return;
    }
    Lens->SetWorldLocationAndRotation(Cam->GetLens(), Cam->GetActorRotation());
    Lens->HiddenActors.Reset();
    Lens->HiddenActors.Add(Cam);
    Lens->TextureTarget = Feed;
    Lens->CaptureScene();
    Lens->TextureTarget = nullptr;
    ++FramesTaken;
}
