#include "HouseHUD.h"
#include "HouseAudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Engine/Texture2D.h"
#include "HouseWorldRegistry.h"
#include "Components/TextRenderComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseControlsHudWidget.h"
#include "HouseLobbyWidget.h"
#include "HouseLullabyLockWidget.h"
#include "HousePlayerState.h"
#include "HouseRoundEndWidget.h"
#include "HouseSeeker.h"
#include "HouseSkins.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AHouseHUD::AHouseHUD()
{
    PrimaryActorTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<USoundBase> ThemeAsset(TEXT("/Game/House/Audio/S_HomeTheme"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AmbienceAsset(TEXT("/Game/Free_Sounds_Pack/cue/Ambient_Birds_Loop_04_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ClickAsset(TEXT("/Game/Free_Sounds_Pack/cue/Interface_1-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TabAsset(TEXT("/Game/Free_Sounds_Pack/cue/Interface_3-3_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ClimaxAsset(TEXT("/Game/Free_Sounds_Pack/cue/Explosion_Medium_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> MomWinAsset(TEXT("/Game/Free_Sounds_Pack/cue/Magical_Interface_8-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> MomBellAsset(TEXT("/Game/Free_Sounds_Pack/cue/Cash_Register_1-2_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> KidsWinAsset(TEXT("/Game/Free_Sounds_Pack/cue/Special_Collectible_26-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AwardAsset(TEXT("/Game/Free_Sounds_Pack/cue/Coins_2-1_Cue"));
    HomeThemeSound = ThemeAsset.Object;
    HomeAmbienceSound = AmbienceAsset.Object;
    UiClickSound = ClickAsset.Object;
    UiTabSound = TabAsset.Object;
    ClimaxImpactSound = ClimaxAsset.Object;
    MomVictorySound = MomWinAsset.Object;
    MomVictoryBellSound = MomBellAsset.Object;
    KidsVictorySound = KidsWinAsset.Object;
    AwardRevealSound = AwardAsset.Object;
    static ConstructorHelpers::FObjectFinder<USoundClass> MusicClassAsset(HouseAudio::MusicClassPath);
    static ConstructorHelpers::FObjectFinder<USoundClass> SfxClassAsset(HouseAudio::SfxClassPath);
    static ConstructorHelpers::FObjectFinder<USoundMix> VolumeMixAsset(HouseAudio::VolumeMixPath);
    MusicSoundClass = MusicClassAsset.Object;
    SfxSoundClass = SfxClassAsset.Object;
    VolumeSoundMix = VolumeMixAsset.Object;

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MomMeshAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> KidMeshAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> MomAnimAsset(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadAnimAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Lie_05"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SnackAnimAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_EatingOnParty"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> PeekAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> VicMomWinAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_AirKiss"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> VicMomLoseAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Computer/AS_Angry_People_Computer_02"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> VicKidCheerAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Jump/anim_InPlace_Jump_L"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> VicKidDanceAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_RightLegKick2"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> VicKidPoutAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Sit_03"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> VicKidFlailAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_FlyingUp"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SlipperMeshAsset(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SlipperMatAsset(TEXT("/Game/House/Materials/M_Yellow"));
    DioramaMomMesh = MomMeshAsset.Object;
    DioramaKidMesh = KidMeshAsset.Object;
    DioramaMomAnim = MomAnimAsset.Object;
    DioramaKidDeadAnim = DeadAnimAsset.Object;
    DioramaKidSnackAnim = SnackAnimAsset.Object;
    DioramaKidPeekAnim = PeekAnimAsset.Object;
    VictoryMomWinAnim = VicMomWinAsset.Object;
    VictoryMomLoseAnim = VicMomLoseAsset.Object;
    VictoryKidCheerAnim = VicKidCheerAsset.Object;
    VictoryKidDanceAnim = VicKidDanceAsset.Object;
    VictoryKidPoutAnim = VicKidPoutAsset.Object;
    VictoryKidFlailAnim = VicKidFlailAsset.Object;
    SlipperSphereMesh = SlipperMeshAsset.Object;
    SlipperMaterial = SlipperMatAsset.Object;

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SkinMatAsset(TEXT("/Game/House/Materials/M_SkinSolid"));
    SkinSolidMaterial = SkinMatAsset.Object;
}

namespace
{
    const FLinearColor Ink(.055f, .035f, .09f, .93f);
    const FLinearColor Cream(1.f, .95f, .83f);
    const FLinearColor Yellow(1.f, .8f, .39f);
    const FLinearColor Rose(1.f, .55f, .58f);
}

void AHouseHUD::Text(const FString& Value, float X, float Y, float Size, const FLinearColor& Color)
{
    DrawText(Value, Color, X, Y, GEngine->GetMediumFont(), Size * Scale);
}

void AHouseHUD::Center(const FString& Value, float Y, float Size, const FLinearColor& Color)
{
    float Width, Height;
    GetTextSize(Value, Width, Height, GEngine->GetMediumFont(), Size * Scale);
    Text(Value, (Canvas->ClipX - Width) * .5f, Y, Size, Color);
}

void AHouseHUD::BeginPlay()
{
    Super::BeginPlay();
    if (PlayerOwner && PlayerOwner->IsLocalController() && GetNetMode() != NM_DedicatedServer)
    {
        // Saved Master/Music/SFX levels apply before any music or effect plays.
        FHouseVolumeSettings::Load().Apply(GetWorld());
    }
    if (FSlateApplication::IsInitialized() && PlayerOwner && PlayerOwner->IsLocalController())
    {
        ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &ThisClass::OnAppActivation);
        if (IOnlineSubsystem* Steam = Online::GetSubsystem(GetWorld(), STEAM_SUBSYSTEM))
        {
            SteamExternalUI = Steam->GetExternalUIInterface();
            if (SteamExternalUI)
            {
                SteamOverlayHandle = SteamExternalUI->AddOnExternalUIChangeDelegate_Handle(
                    FOnExternalUIChangeDelegate::CreateUObject(this, &ThisClass::OnSteamOverlayChanged));
            }
        }
    }
}

void AHouseHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (SlipperBloom > 0.f)
    {
        SlipperBloom = FMath::Max(0.f, SlipperBloom - DeltaSeconds * 3.4f);
    }
    if (!PlayerOwner || !PlayerOwner->IsLocalController())
    {
        return;
    }
    if (!ControlsWidget)
    {
        if (ULocalPlayer* Local = PlayerOwner->GetLocalPlayer(); Local && Local->ViewportClient)
        {
            SAssignNew(ControlsWidget, SHouseControlsHudWidget).OwnerHUD(this);
            Local->ViewportClient->AddViewportWidgetForPlayer(Local, ControlsWidget.ToSharedRef(), 4);
        }
    }
    if (!LockWidget)
    {
        if (ULocalPlayer* Local = PlayerOwner->GetLocalPlayer(); Local && Local->ViewportClient)
        {
            SAssignNew(LockWidget, SHouseLullabyLockWidget).OwnerHUD(this);
            Local->ViewportClient->AddViewportWidgetForPlayer(Local, LockWidget.ToSharedRef(), 5);
        }
    }
    const UWorld* World = GetWorld();
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    const bool bShouldShowLobby = State && State->Round.Phase == EHousePhase::Lobby;
    const bool bShouldShowResults = State && State->Round.Phase == EHousePhase::Results;

    if (!bShouldShowResults && bResultsShown)
    {
        SetResultsVisible(false, !bShouldShowLobby);
    }
    if (bShouldShowLobby != bLobbyShown || (bShouldShowLobby && !LobbyWidget))
    {
        SetLobbyVisible(bShouldShowLobby);
    }
    if (bShouldShowResults && !bResultsShown)
    {
        SetResultsVisible(true, true);
    }

    if (bRestoreLobbyInput)
    {
        bRestoreLobbyInput = false;
        if (bLobbyShown && LobbyWidget && FSlateApplication::IsInitialized())
        {
            FSlateApplication& Slate = FSlateApplication::Get();
            const TSharedPtr<SWindow> Active = Slate.GetActiveTopLevelWindow();
            if (!Active || Active == Slate.FindWidgetWindow(LobbyWidget.ToSharedRef()))
            {
                ApplyLobbyInput();
            }
        }
    }
    if (bRestoreResultsInput)
    {
        bRestoreResultsInput = false;
        if (bResultsShown && RoundEndWidget && FSlateApplication::IsInitialized())
        {
            FSlateApplication& Slate = FSlateApplication::Get();
            const TSharedPtr<SWindow> Active = Slate.GetActiveTopLevelWindow();
            if (!Active || Active == Slate.FindWidgetWindow(RoundEndWidget.ToSharedRef()))
            {
                ApplyResultsInput();
            }
        }
    }
    if (bLobbyShown && DioramaActors.IsEmpty() && World->GetTimeSeconds() >= NextDioramaAttempt)
    {
        NextDioramaAttempt = World->GetTimeSeconds() + .35;
        UpdateLobbyDiorama(true);
    }
    if (bResultsShown && State)
    {
        const double ElapsedReal = GetResultsElapsedReal();
        if (ElapsedReal >= (HouseRoundEndTiming::ClimaxTotalSeconds - 0.15))
        {
            if (!bResultsInputActive)
            {
                ApplyResultsInput();
            }
            if (!bResultsAudioPlayed && GetNetMode() != NM_DedicatedServer)
            {
                bResultsAudioPlayed = true;
                USoundBase* VictoryCue = State->Round.bMomWon ? MomVictorySound.Get() : KidsVictorySound.Get();
                if (VictoryCue)
                {
                    ResultsStingAudio = UGameplayStatics::CreateSound2D(this, VictoryCue, 0.72f, 1.f, 0.f, nullptr, false, true);
                    if (ResultsStingAudio)
                    {
                        ResultsStingAudio->bIsUISound = true;
                        ResultsStingAudio->SoundClassOverride = MusicSoundClass;
                        ResultsStingAudio->Play();
                    }
                }
                if (State->Round.bMomWon && MomVictoryBellSound)
                {
                    UGameplayStatics::PlaySound2D(this, MomVictoryBellSound, 0.50f, 1.04f, 0.f, nullptr, nullptr, true);
                }
            }
        }
        if (ElapsedReal >= HouseRoundEndTiming::ClimaxTotalSeconds && VictoryDioramaActors.IsEmpty() &&
            World->GetRealTimeSeconds() >= NextVictoryDioramaAttempt)
        {
            NextVictoryDioramaAttempt = World->GetRealTimeSeconds() + .25;
            UpdateVictoryDiorama(true, State->Round.bMomWon);
        }
    }
}

void AHouseHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ActivationHandle.IsValid() && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
    }
    if (SteamExternalUI && SteamOverlayHandle.IsValid())
    {
        SteamExternalUI->ClearOnExternalUIChangeDelegate_Handle(SteamOverlayHandle);
        SteamExternalUI.Reset();
    }
    SetLobbyVisible(false);
    SetResultsVisible(false, false);
    UpdateLobbyAudio(false, true);
    StopResultsAudio();
    if (UWorld* World = GetWorld())
    {
        UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
    }
    if (LobbyWidget.IsValid())
    {
        ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
        if (UGameViewportClient* Viewport = Local ? Local->ViewportClient.Get() : nullptr)
        {
            Viewport->RemoveViewportWidgetForPlayer(Local, LobbyWidget.ToSharedRef());
        }
        LobbyWidget.Reset();
    }
    if (RoundEndWidget.IsValid())
    {
        ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
        if (UGameViewportClient* Viewport = Local ? Local->ViewportClient.Get() : nullptr)
        {
            Viewport->RemoveViewportWidgetForPlayer(Local, RoundEndWidget.ToSharedRef());
        }
        RoundEndWidget.Reset();
    }
    if (LockWidget.IsValid())
    {
        ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
        if (UGameViewportClient* Viewport = Local ? Local->ViewportClient.Get() : nullptr)
        {
            Viewport->RemoveViewportWidgetForPlayer(Local, LockWidget.ToSharedRef());
        }
        LockWidget.Reset();
    }
    if (ControlsWidget.IsValid())
    {
        ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
        if (UGameViewportClient* Viewport = Local ? Local->ViewportClient.Get() : nullptr)
        {
            Viewport->RemoveViewportWidgetForPlayer(Local, ControlsWidget.ToSharedRef());
        }
        ControlsWidget.Reset();
    }
    Super::EndPlay(EndPlayReason);
}

void AHouseHUD::PlayUiClick()
{
    if (GetNetMode() != NM_DedicatedServer && UiClickSound)
    {
        UGameplayStatics::PlaySound2D(this, UiClickSound, 0.55f, 1.f, 0.f, nullptr, nullptr, true);
    }
}

void AHouseHUD::PlayUiTab()
{
    if (GetNetMode() != NM_DedicatedServer && UiTabSound)
    {
        UGameplayStatics::PlaySound2D(this, UiTabSound, 0.55f, 1.f, 0.f, nullptr, nullptr, true);
    }
}

void AHouseHUD::PlayUiHover()
{
    const double Now = FPlatformTime::Seconds();
    if (GetNetMode() != NM_DedicatedServer && UiTabSound && Now - LastUiHover >= .115)
    {
        LastUiHover = Now;
        UGameplayStatics::PlaySound2D(this, UiTabSound, .15f, 1.12f, 0.f, nullptr, nullptr, true);
    }
}

void AHouseHUD::NotifySlipperThrown(float ChargeAlpha)
{
    SlipperBloom = FMath::Max(SlipperBloom, 0.9f + ChargeAlpha * 0.45f);
}

void AHouseHUD::NotifySlipperHitmarker(EHouseSlipperImpact Impact)
{
    if (!GetWorld() || Impact == EHouseSlipperImpact::None)
    {
        return;
    }
    const bool bGold = (Impact == EHouseSlipperImpact::KidBonk || Impact == EHouseSlipperImpact::SpotFlush);
    HitmarkerUntil = GetWorld()->GetTimeSeconds() + (bGold ? 0.34 : 0.22);
    bHitmarkerGold = bGold;
}

void AHouseHUD::PlayAwardRevealChime(int32 Index)
{
    if (GetNetMode() != NM_DedicatedServer && AwardRevealSound)
    {
        const float Pitch = 1.0f + FMath::Clamp(Index, 0, 4) * 0.08f;
        UGameplayStatics::PlaySound2D(this, AwardRevealSound, 0.48f, Pitch, 0.f, nullptr, nullptr, true);
    }
}

double AHouseHUD::GetResultsElapsedReal() const
{
    const UWorld* World = GetWorld();
    if (!bResultsShown || ResultsShownRealTime < 0.0 || !World)
    {
        return -1.0;
    }
    return World->GetRealTimeSeconds() - ResultsShownRealTime;
}

void AHouseHUD::StopResultsAudio()
{
    if (ResultsStingAudio)
    {
        ResultsStingAudio->Stop();
        ResultsStingAudio = nullptr;
    }
}

void AHouseHUD::StopLobbyAudio()
{
    if (HomeThemeAudio) { HomeThemeAudio->Stop(); }
    if (HomeAmbienceAudio) { HomeAmbienceAudio->Stop(); }
}

void AHouseHUD::UpdateLobbyAudio(bool bPlay, bool bImmediateStop)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    GetWorldTimerManager().ClearTimer(LobbyFadeTimer);
    if (bImmediateStop)
    {
        StopLobbyAudio();
        return;
    }
    auto SyncLoop = [this, bPlay](TObjectPtr<UAudioComponent>& Comp, USoundBase* Sound, float TargetVol, USoundClass* Class)
    {
        if (bPlay)
        {
            if (!Comp && Sound)
            {
                Comp = UGameplayStatics::CreateSound2D(this, Sound, TargetVol, 1.f, 0.f, nullptr, false, false);
                if (Comp)
                {
                    Comp->bIsUISound = true;
                    Comp->bAutoDestroy = false;
                    Comp->SoundClassOverride = Class;
                }
            }
            if (Comp)
            {
                if (Comp->IsPlaying()) { Comp->AdjustVolume(.7f, TargetVol); }
                else { Comp->FadeIn(1.1f, TargetVol); }
            }
        }
        else if (Comp && Comp->IsPlaying())
        {
            Comp->AdjustVolume(.62f, .001f);
        }
    };

    SyncLoop(HomeThemeAudio, HomeThemeSound, 0.42f, MusicSoundClass);
    SyncLoop(HomeAmbienceAudio, HomeAmbienceSound, 0.20f, SfxSoundClass);
    if (!bPlay)
    {
        GetWorldTimerManager().SetTimer(LobbyFadeTimer, this, &ThisClass::StopLobbyAudio, .65f);
    }
}

void AHouseHUD::UpdateLobbyDiorama(bool bShow)
{
    if (!bShow)
    {
        for (AActor* Actor : DioramaActors)
        {
            if (IsValid(Actor))
            {
                Actor->Destroy();
            }
        }
        DioramaActors.Empty();
        return;
    }

    if (!DioramaActors.IsEmpty() || GetNetMode() == NM_DedicatedServer || !PlayerOwner || !PlayerOwner->IsLocalController())
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const AHouseGameState* State = World->GetGameState<AHouseGameState>();
    const AHouseGameMode* Mode = State ? State->GetDefaultGameMode<AHouseGameMode>() : nullptr;
    if (!Mode)
    {
        return;
    }

    auto SpawnPoser = [this, World, Mode](USkeletalMesh* Mesh, UAnimSequence* Anim, const FVector& Loc, float Yaw, bool bMom, int32 KidSkinIdx)
    {
        if (!Mesh)
        {
            return;
        }
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.Owner = this;
        Params.ObjectFlags |= RF_Transient;
        if (ASkeletalMeshActor* Actor = World->SpawnActor<ASkeletalMeshActor>(Loc, FRotator(0.f, Yaw, 0.f), Params))
        {
            const AHouseCharacter* Role = bMom
                ? static_cast<AHouseCharacter*>(Mode->SeekerClass.GetDefaultObject())
                : static_cast<AHouseCharacter*>(Mode->HiderClass.GetDefaultObject());
            USkeletalMeshComponent* MeshComp = Actor->GetSkeletalMeshComponent();
            MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            MeshComp->SetSkeletalMeshAsset(Mesh);
            if (Role)
            {
                Actor->SetActorScale3D(Role->GetMesh()->GetRelativeScale3D());
            }
            if (Anim)
            {
                MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                MeshComp->PlayAnimation(Anim, true);
            }
            if (Role && Role->HasRetargetedBody())
            {
                USkeletalMeshComponent* Visual = NewObject<USkeletalMeshComponent>(Actor);
                Visual->SetupAttachment(MeshComp);
                Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Visual->PrimaryComponentTick.TickGroup = TG_PostPhysics;
                Visual->RegisterComponent();
                Role->InitializeRetargetedBody(*MeshComp, *Visual);
            }
            else
            {
                TArray<TObjectPtr<UStaticMeshComponent>> TempCosmetics;
                if (bMom)
                {
                    HouseSkins::ApplyMomSkin(MeshComp, SkinSolidMaterial, TempCosmetics);
                }
                else
                {
                    HouseSkins::ApplyKidSkin(MeshComp, KidSkinIdx, SkinSolidMaterial, TempCosmetics);
                }
            }
            DioramaActors.Add(Actor);
        }
    };

    SpawnPoser(DioramaMomMesh, DioramaMomAnim, FVector(-1234, 640, 3), -46.f, true, 0);
    SpawnPoser(DioramaKidMesh, DioramaKidDeadAnim, FVector(-755, -42, 4), -32.f, false, 0);
    SpawnPoser(DioramaKidMesh, DioramaKidSnackAnim, FVector(-950, 189, 73), -56.f, false, 1);
    SpawnPoser(DioramaKidMesh, DioramaKidPeekAnim, FVector(-1140, 400, 3), -77.f, false, 2);
    auto StageLight = [this, World](const FVector& Location, const FVector& Target, FLinearColor Color, float Intensity)
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.ObjectFlags |= RF_Transient;
        if (ASpotLight* Actor = World->SpawnActor<ASpotLight>(Location, (Target - Location).Rotation(), Params))
        {
            USpotLightComponent* Spot = CastChecked<USpotLightComponent>(Actor->GetLightComponent());
            Spot->SetMobility(EComponentMobility::Movable);
            Spot->SetIntensityUnits(ELightUnits::Lumens);
            Spot->SetIntensity(Intensity);
            Spot->SetLightColor(Color, false);
            Spot->SetAttenuationRadius(1200.f);
            Spot->SetCastShadows(false);
            Spot->SetInnerConeAngle(23.f);
            Spot->SetOuterConeAngle(47.f);
            DioramaActors.Add(Actor);
        }
    };
    StageLight(FVector(-593, 106, 479), FVector(-1070, 567, 143), FLinearColor(1.f, .76f, .51f), 1500.f);
    StageLight(FVector(-1525, 792, 358), FVector(-1195, 578, 151), FLinearColor(.53f, .72f, 1.f), 720.f);
}

void AHouseHUD::UpdateVictoryDiorama(bool bShow, bool bMomWon)
{
    if (!bShow)
    {
        for (AActor* Actor : VictoryDioramaActors)
        {
            if (IsValid(Actor))
            {
                Actor->Destroy();
            }
        }
        VictoryDioramaActors.Empty();
        return;
    }

    if (!VictoryDioramaActors.IsEmpty() || GetNetMode() == NM_DedicatedServer || !PlayerOwner || !PlayerOwner->IsLocalController())
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const AHouseGameState* State = World->GetGameState<AHouseGameState>();
    const AHouseGameMode* Mode = State ? State->GetDefaultGameMode<AHouseGameMode>() : nullptr;
    if (!Mode)
    {
        return;
    }

    auto SpawnVictoryPoser = [this, World, Mode](USkeletalMesh* Mesh, UAnimSequence* Anim, const FVector& Loc, float Yaw,
        bool bMom, int32 KidSkinIdx, bool bWithSlipper)
    {
        if (!Mesh)
        {
            return;
        }
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.Owner = this;
        Params.ObjectFlags |= RF_Transient;
        if (ASkeletalMeshActor* Actor = World->SpawnActor<ASkeletalMeshActor>(Loc, FRotator(0.f, Yaw, 0.f), Params))
        {
            const AHouseCharacter* Role = bMom
                ? static_cast<AHouseCharacter*>(Mode->SeekerClass.GetDefaultObject())
                : static_cast<AHouseCharacter*>(Mode->HiderClass.GetDefaultObject());
            USkeletalMeshComponent* MeshComp = Actor->GetSkeletalMeshComponent();
            MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            MeshComp->SetSkeletalMeshAsset(Mesh);
            if (Role)
            {
                Actor->SetActorScale3D(Role->GetMesh()->GetRelativeScale3D());
            }
            if (Anim)
            {
                MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                MeshComp->PlayAnimation(Anim, true);
            }
            USkeletalMeshComponent* AttachMesh = MeshComp;
            if (Role && Role->HasRetargetedBody())
            {
                USkeletalMeshComponent* Visual = NewObject<USkeletalMeshComponent>(Actor);
                Visual->SetupAttachment(MeshComp);
                Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Visual->PrimaryComponentTick.TickGroup = TG_PostPhysics;
                Visual->RegisterComponent();
                Role->InitializeRetargetedBody(*MeshComp, *Visual);
                AttachMesh = Visual;
            }
            else
            {
                TArray<TObjectPtr<UStaticMeshComponent>> TempCosmetics;
                if (bMom)
                {
                    HouseSkins::ApplyMomSkin(MeshComp, SkinSolidMaterial, TempCosmetics);
                }
                else
                {
                    HouseSkins::ApplyKidSkin(MeshComp, KidSkinIdx, SkinSolidMaterial, TempCosmetics);
                }
            }

            if (bMom && bWithSlipper && SlipperSphereMesh)
            {
                const FName HandSocket = AttachMesh->DoesSocketExist(TEXT("WeaponR")) ? FName(TEXT("WeaponR")) : NAME_None;
                UStaticMeshComponent* Sole = NewObject<UStaticMeshComponent>(Actor);
                Sole->SetStaticMesh(SlipperSphereMesh);
                Sole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Sole->SetRelativeScale3D(FVector(0.50f, 0.23f, 0.06f));
                if (SlipperMaterial) { Sole->SetMaterial(0, SlipperMaterial); }
                Sole->SetupAttachment(AttachMesh, HandSocket);
                Sole->RegisterComponent();

                UStaticMeshComponent* Strap = NewObject<UStaticMeshComponent>(Actor);
                Strap->SetStaticMesh(SlipperSphereMesh);
                Strap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Strap->SetRelativeLocation(FVector(8.f, 0.f, 4.f));
                Strap->SetRelativeScale3D(FVector(0.20f, 0.24f, 0.16f));
                if (SlipperMaterial) { Strap->SetMaterial(0, SlipperMaterial); }
                Strap->SetupAttachment(Sole);
                Strap->RegisterComponent();
            }

            VictoryDioramaActors.Add(Actor);
        }
    };

    auto StageVictoryLight = [this, World](const FVector& Location, const FVector& Target, FLinearColor Color, float Intensity)
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.ObjectFlags |= RF_Transient;
        if (ASpotLight* Actor = World->SpawnActor<ASpotLight>(Location, (Target - Location).Rotation(), Params))
        {
            USpotLightComponent* Spot = CastChecked<USpotLightComponent>(Actor->GetLightComponent());
            Spot->SetMobility(EComponentMobility::Movable);
            Spot->SetIntensityUnits(ELightUnits::Lumens);
            Spot->SetIntensity(Intensity);
            Spot->SetLightColor(Color, false);
            Spot->SetAttenuationRadius(1350.f);
            Spot->SetCastShadows(false);
            Spot->SetInnerConeAngle(24.f);
            Spot->SetOuterConeAngle(48.f);
            VictoryDioramaActors.Add(Actor);
        }
    };

    int32 KidCount = 0;
    if (State)
    {
        for (const FHousePlayerSummary& Row : State->Round.RosterSummary)
        {
            KidCount += (Row.Role == EHouseRole::Hider) ? 1 : 0;
        }
    }
    KidCount = FMath::Clamp(KidCount, 1, 3);

    if (bMomWon)
    {
        const AHouseCage* Cage = AHouseCage::FindAny(World);
        const FTransform Anchor = Cage ? Cage->GetActorTransform() : FTransform(FVector(-1050.0, 320.0, 0.0));
        const FVector MomLoc = Anchor.TransformPosition(FVector(235.0, 25.0, 3.0));
        const FVector CamHint = Anchor.TransformPosition(FVector(490.0, 230.0, 3.0));
        const float MomYaw = (CamHint - MomLoc).Rotation().Yaw;
        SpawnVictoryPoser(DioramaMomMesh, VictoryMomWinAnim ? VictoryMomWinAnim.Get() : DioramaMomAnim.Get(),
            MomLoc, MomYaw, true, 0, true);

        const FVector CageSeats[] = { FVector(-75.0, -52.0, 3.0), FVector(12.0, 56.0, 3.0), FVector(78.0, -40.0, 3.0) };
        UAnimSequence* PoutAnims[] = {
            VictoryKidPoutAnim ? VictoryKidPoutAnim.Get() : DioramaKidPeekAnim.Get(),
            VictoryKidFlailAnim ? VictoryKidFlailAnim.Get() : DioramaKidPeekAnim.Get(),
            DioramaKidPeekAnim.Get()
        };
        const FVector GateHint = Anchor.TransformPosition(FVector(210.0, 0.0, 3.0));
        for (int32 i = 0; i < KidCount; ++i)
        {
            const FVector KidLoc = Anchor.TransformPosition(CageSeats[i]);
            SpawnVictoryPoser(DioramaKidMesh, PoutAnims[i % UE_ARRAY_COUNT(PoutAnims)],
                KidLoc, (GateHint - KidLoc).Rotation().Yaw, false, i, false);
        }

        StageVictoryLight(Anchor.TransformPosition(FVector(420.0, -140.0, 340.0)), MomLoc + FVector(0.0, 0.0, 90.0),
            FLinearColor(1.f, 0.78f, 0.42f), 2200.f);
        StageVictoryLight(Anchor.TransformPosition(FVector(-260.0, 260.0, 320.0)), Anchor.GetLocation() + FVector(0.0, 0.0, 75.0),
            FLinearColor(0.48f, 0.68f, 1.f), 1200.f);
    }
    else
    {
        const FVector KidLocs[] = {
            FVector(-1130.0, 920.0, 304.0),
            FVector(-940.0, 40.0, 265.0),
            FVector(-830.0, 380.0, 4.0)
        };
        const float KidYaws[] = { -72.f, -68.f, -64.f };
        UAnimSequence* PartyAnims[] = {
            VictoryKidCheerAnim ? VictoryKidCheerAnim.Get() : DioramaKidSnackAnim.Get(),
            VictoryKidDanceAnim ? VictoryKidDanceAnim.Get() : DioramaKidSnackAnim.Get(),
            DioramaKidSnackAnim.Get()
        };
        for (int32 i = 0; i < KidCount; ++i)
        {
            SpawnVictoryPoser(DioramaKidMesh, PartyAnims[i % UE_ARRAY_COUNT(PartyAnims)],
                KidLocs[i], KidYaws[i], false, i, false);
        }
        SpawnVictoryPoser(DioramaMomMesh, VictoryMomLoseAnim ? VictoryMomLoseAnim.Get() : DioramaMomAnim.Get(),
            FVector(-1285.0, 740.0, 4.0), -62.f, true, 0, false);

        StageVictoryLight(FVector(-580.0, 120.0, 480.0), FVector(-980.0, 520.0, 140.0),
            FLinearColor(1.f, 0.80f, 0.46f), 2200.f);
        StageVictoryLight(FVector(-1520.0, 820.0, 360.0), FVector(-1240.0, 720.0, 145.0),
            FLinearColor(0.52f, 0.72f, 1.f), 980.f);
    }
}

void AHouseHUD::SetResultsVisible(bool bVisible, bool bRestoreGameInput)
{
    if (bVisible && !RoundEndWidget && PlayerOwner)
    {
        if (ULocalPlayer* Local = PlayerOwner->GetLocalPlayer(); Local && Local->ViewportClient)
        {
            SAssignNew(RoundEndWidget, SHouseRoundEndWidget).OwnerHUD(this);
            Local->ViewportClient->AddViewportWidgetForPlayer(Local, RoundEndWidget.ToSharedRef(), 9);
        }
    }
    if (bVisible == bResultsShown || (bVisible && !RoundEndWidget))
    {
        return;
    }

    bResultsShown = bVisible;
    if (bVisible)
    {
        const UWorld* World = GetWorld();
        ResultsShownRealTime = World ? World->GetRealTimeSeconds() : 0.0;
        NextVictoryDioramaAttempt = 0.0;
        bResultsAudioPlayed = false;
        bResultsInputActive = false;
        RoundEndWidget->Show();
        if (GetNetMode() != NM_DedicatedServer && ClimaxImpactSound)
        {
            UGameplayStatics::PlaySound2D(this, ClimaxImpactSound, 0.62f, 0.94f, 0.f, nullptr, nullptr, true);
        }
    }
    else
    {
        ResultsShownRealTime = -1.0;
        bResultsAudioPlayed = false;
        bRestoreResultsInput = false;
        if (RoundEndWidget)
        {
            RoundEndWidget->Hide();
        }
        UpdateVictoryDiorama(false, false);
        if (ResultsStingAudio)
        {
            ResultsStingAudio->FadeOut(0.45f, 0.0f);
            ResultsStingAudio = nullptr;
        }
        if (bResultsInputActive && bRestoreGameInput && PlayerOwner)
        {
            PlayerOwner->SetShowMouseCursor(false);
            PlayerOwner->SetInputMode(FInputModeGameOnly());
        }
        bResultsInputActive = false;
    }
}

void AHouseHUD::ApplyResultsInput()
{
    if (!RoundEndWidget || !PlayerOwner || !PlayerOwner->IsLocalController())
    {
        return;
    }
    const ULocalPlayer* Local = PlayerOwner->GetLocalPlayer();
    const TSharedPtr<const FSlateUser> User = Local ? Local->GetSlateUser() : nullptr;
    TSharedPtr<SWidget> Focus = User && RoundEndWidget->HasFocusedDescendants() ? User->GetFocusedWidget() : nullptr;
    PlayerOwner->SetShowMouseCursor(true);
    FInputModeGameAndUI Mode;
    Mode.SetWidgetToFocus(Focus ? Focus : RoundEndWidget);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetHideCursorDuringCapture(false);
    PlayerOwner->SetInputMode(Mode);
    if (!Focus)
    {
        RoundEndWidget->RestoreFocus();
    }
    bResultsInputActive = true;
}

void AHouseHUD::SetLobbyVisible(bool bVisible)
{
    if (bVisible && !LobbyWidget && PlayerOwner)
    {
        if (ULocalPlayer* Local = PlayerOwner->GetLocalPlayer(); Local && Local->ViewportClient)
        {
            SAssignNew(LobbyWidget, SHouseLobbyWidget).OwnerHUD(this);
            Local->ViewportClient->AddViewportWidgetForPlayer(Local, LobbyWidget.ToSharedRef(), 10);
        }
    }
    if (bVisible == bLobbyShown || (bVisible && !LobbyWidget))
    {
        return;
    }
    bLobbyShown = bVisible;
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(GetWorld()))
    {
        Spot->Label->SetVisibility(!bVisible);
    }
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("LobbyScenery")))
        {
            It->SetActorHiddenInGame(!bVisible);
        }
    }
    UpdateLobbyAudio(bVisible);
    if (bVisible)
    {
        LobbyWidget->Show();
        NextDioramaAttempt = 0.0;
        ApplyLobbyInput();
    }
    else
    {
        if (LobbyWidget) { LobbyWidget->Hide(); }
        UpdateLobbyDiorama(false);
        if (bLobbyInputActive && PlayerOwner)
        {
            PlayerOwner->SetShowMouseCursor(false);
            PlayerOwner->SetInputMode(FInputModeGameOnly());
        }
        bLobbyInputActive = false;
    }
}

void AHouseHUD::OnAppActivation(bool bActive)
{
    if (bActive && bLobbyShown)
    {
        bRestoreLobbyInput = true;
    }
    if (bActive && bResultsShown)
    {
        bRestoreResultsInput = true;
    }
}

void AHouseHUD::OnSteamOverlayChanged(bool bOverlayOpen)
{
    OnAppActivation(!bOverlayOpen);
}

void AHouseHUD::ApplyLobbyInput()
{
    if (!LobbyWidget || !PlayerOwner || !PlayerOwner->IsLocalController())
    {
        return;
    }
    const ULocalPlayer* Local = PlayerOwner->GetLocalPlayer();
    const TSharedPtr<const FSlateUser> User = Local ? Local->GetSlateUser() : nullptr;
    TSharedPtr<SWidget> Focus = User && LobbyWidget->HasFocusedDescendants() ? User->GetFocusedWidget() : nullptr;
    PlayerOwner->SetShowMouseCursor(true);
    FInputModeGameAndUI Mode;
    Mode.SetWidgetToFocus(Focus ? Focus : LobbyWidget);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetHideCursorDuringCapture(false);
    PlayerOwner->SetInputMode(Mode);
    if (!Focus) { LobbyWidget->RestoreFocus(); }
    bLobbyInputActive = true;
}

EHouseLobbyView AHouseHUD::GetLobbyView() const
{
    if (LobbyWidget) { return LobbyWidget->GetView(); }
    const UWorld* World = GetWorld();
    return World && World->GetNetMode() == NM_Standalone && !World->IsPlayInEditor()
        ? EHouseLobbyView::Title : EHouseLobbyView::Connected;
}

const AHouseHUD::FPlaypenPrompt& AHouseHUD::GetPlaypenPrompt(AHouseHider& Kid)
{
    const bool bCanSolve = Kid.CanSolveCage();
    const double Now = GetWorld()->GetRealTimeSeconds();
    if (PlaypenPromptKid.Get() == &Kid && PlaypenPromptDetention == Kid.Detention &&
        bPlaypenPromptCanSolve == bCanSolve && Now < NextPlaypenPromptUpdate)
    {
        return PlaypenPrompt;
    }

    PlaypenPromptKid = &Kid;
    PlaypenPromptDetention = Kid.Detention;
    bPlaypenPromptCanSolve = bCanSolve;
    NextPlaypenPromptUpdate = Now + .08;
    PlaypenPrompt = {};

    AHouseCage* Cage = nullptr;
    if (Kid.Detention == EHouseDetention::Caged)
    {
        Cage = AHouseCage::FindAny(GetWorld());
    }
    else if (bCanSolve)
    {
        Cage = AHouseCage::FindActiveFor(Kid);
        PlaypenPrompt.bSolving = Cage != nullptr;
        if (!Cage)
        {
            Cage = AHouseCage::FindReachable(Kid);
        }
    }

    PlaypenPrompt.Cage = Cage;
    PlaypenPrompt.PrisonerCount = Cage ? Cage->GetPrisonerCount() : 0;
    return PlaypenPrompt;
}

void AHouseHUD::DrawHUD()
{
    Super::DrawHUD();
    const AHouseController* Player = Cast<AHouseController>(PlayerOwner);
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const AHousePlayerState* LocalState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!Canvas || !State || !LocalState || State->Round.Phase == EHousePhase::Lobby || State->Round.Phase == EHousePhase::Results)
    {
        return;
    }

    Scale = FMath::Clamp(Canvas->ClipX / 1180.f, .53f, 1.42f);
    const float Margin = 26 * Scale;
    const float Mid = Canvas->ClipY * .5f;
    const EHousePhase Phase = State->Round.Phase;

    const bool bMom = LocalState->HouseRole == EHouseRole::Seeker;
    const bool bBlackout = (Phase == EHousePhase::Chaos && bMom) || (Phase == EHousePhase::Glance && !bMom);
    const float Now = GetWorld()->GetTimeSeconds();
    if (bBlackout)
    {
        DrawRect(FLinearColor::Black, 0, 0, Canvas->ClipX, Canvas->ClipY);
        if (Phase == EHousePhase::Chaos && bMom)
        {
            Center(TEXT("MOM IS UNLOADING GROCERIES"), Mid - 34 * Scale, 1.55f, Cream);
            Center(TEXT("The kids are definitely destroying the living room..."), Mid + 14 * Scale, 0.95f, Yellow);
        }
        else
        {
            Center(TEXT("MOM JUST PULLED INTO THE DRIVEWAY!"), Mid - 34 * Scale, 1.55f, Cream);
            Center(TEXT("Don't panic. Wait for her to park..."), Mid + 14 * Scale, 0.95f, Yellow);
        }
    }

    const TCHAR* PhaseName = TEXT("MOM IS HOME!");
    if (Phase == EHousePhase::Glance)
    {
        PhaseName = TEXT("MOM'S PARKING");
    }
    else if (Phase == EHousePhase::Chaos)
    {
        PhaseName = TEXT("PANIC MODE!");
    }
    else if (Phase == EHousePhase::Results)
    {
        PhaseName = TEXT("ROUND OVER");
    }

    const int32 Seconds = State->GetSecondsLeft();
    const bool bUrgent = Seconds <= 10 && (Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt);
    const FLinearColor TimerColor = (bUrgent && FMath::Fmod(Now, 0.5f) < 0.25f) ? Rose : Yellow;

    DrawRect(Ink, Margin, Margin, 290 * Scale, 88 * Scale);
    Text(FString::Printf(TEXT("%s   %d:%02d"), PhaseName, Seconds / 60, Seconds % 60),
        Margin + 13 * Scale, Margin + 8 * Scale, 1.22f, TimerColor);
    Text(FString::Printf(TEXT("%d  babies outside the playpen"), State->Round.HidersRemaining), Margin + 13 * Scale,
        Margin + 39 * Scale, .97f, Cream);
    if (State->Round.RoundNumber > 0)
    {
        Text(FString::Printf(TEXT("Round %d   Mom %d - %d Kids"), State->Round.RoundNumber,
            State->Round.MomWins, State->Round.KidsWins), Margin + 13 * Scale, Margin + 63 * Scale, .85f, Rose);
    }

    if (!bBlackout && !State->Round.LastEvent.IsEmpty() && State->GetServerWorldTimeSeconds() < State->Round.LastEventUntil)
    {
        float EventW = 0.f, EventH = 0.f;
        GetTextSize(State->Round.LastEvent, EventW, EventH, GEngine->GetMediumFont(), 1.12f * Scale);
        DrawRect(Ink, (Canvas->ClipX - EventW) * 0.5f - 20 * Scale, Margin + 6 * Scale, EventW + 40 * Scale, EventH + 16 * Scale);
        Center(State->Round.LastEvent, Margin + 14 * Scale, 1.12f, Yellow);
    }

    if (Phase == EHousePhase::Glance && bMom)
    {
        Center(TEXT("Memorize the house. Someone definitely broke something."), Canvas->ClipY - 80 * Scale, 1.2f, Cream);
    }
    else if (LocalState->HouseRole == EHouseRole::Waiting)
    {
        const TCHAR* Waiting = Phase == EHousePhase::Glance ? TEXT("You'll join when the kids panic.") : TEXT("You'll join the next round.");
        Center(Waiting, Canvas->ClipY - 74 * Scale, 1.1f, Cream);
    }
    else if (AHouseHider* Hider = Cast<AHouseHider>(Player->GetPawn()))
    {
        DrawHider(Hider);
    }
    else if (AHouseSeeker* Seeker = Cast<AHouseSeeker>(Player->GetPawn()))
    {
        DrawSeeker(Seeker, State->GetServerWorldTimeSeconds());
    }
}

void AHouseHUD::DrawHider(AHouseHider* Hider)
{
    const float Now = GetWorld()->GetTimeSeconds();
    const float Footer = Canvas->ClipY - 70 * Scale;
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double ServerNow = State->GetServerWorldTimeSeconds();
    if (Hider->Detention == EHouseDetention::Downed || Hider->Detention == EHouseDetention::Carried)
    {
        const float TimeLeft = static_cast<float>(Hider->KnockdownEndsAt - ServerNow);
        const int32 Seconds = FMath::Max(0, FMath::CeilToInt(TimeLeft));
        const FString Message = Hider->Detention == EHouseDetention::Downed
            ? FString::Printf(TEXT("BONKED   Back on your feet in %ds"), Seconds)
            : FString::Printf(TEXT("MOM PICKED YOU UP   %ds until you wriggle free"), Seconds);
        constexpr float Width = 510.f;
        const float X = (Canvas->ClipX - Width * Scale) * .5f;
        DrawRect(Ink, X, Footer - 8 * Scale, Width * Scale, 44 * Scale);
        Center(Message, Footer + 3 * Scale, 1.10f, Yellow);
        const float Ratio = FMath::Clamp(TimeLeft / HousePlaypenTiming::Knockdown, 0.f, 1.f);
        const float Urgency = TimeLeft < 4.f ? .58f + .42f * FMath::Sin(Now * 9.f) : 0.f;
        DrawRect(FMath::Lerp(Yellow, Rose, Urgency), X, Footer + 31 * Scale, Width * Scale * Ratio, 5 * Scale);
        return;
    }
    if (Hider->Detention == EHouseDetention::Caged)
    {
        return;
    }
}

void AHouseHUD::DrawSeeker(AHouseSeeker* Seeker, double ServerNow)
{
    const float Now = GetWorld()->GetTimeSeconds();
    const float MidX = Canvas->ClipX * .5f;
    const float MidY = Canvas->ClipY * .5f;

    const float ChargeAlpha = Seeker->GetChargeAlpha();
    const float CdRatio = Seeker->GetSlipperCooldownRatio(ServerNow);
    const bool bInFlight = Seeker->Slipper && Seeker->Slipper->bInFlight;
    const float Gap = (5.f + SlipperBloom * 11.f - ChargeAlpha * 2.5f + (bInFlight ? 5.f : 0.f)) * Scale;
    const float TickLen = (7.f + ChargeAlpha * 2.f) * Scale;
    const float Thick = FMath::Max(1.5f, 2.f * Scale);
    const FLinearColor ReticleColor = ChargeAlpha > 0.02f
        ? FMath::Lerp(Cream, Yellow, ChargeAlpha)
        : (bInFlight || CdRatio > 0.f ? Cream.CopyWithNewOpacity(0.55f) : Cream);

    DrawRect(ReticleColor, MidX - 1.f * Scale, MidY - 1.f * Scale, 2.f * Scale, 2.f * Scale);
    DrawRect(ReticleColor, MidX - Gap - TickLen, MidY - Thick * 0.5f, TickLen, Thick);
    DrawRect(ReticleColor, MidX + Gap, MidY - Thick * 0.5f, TickLen, Thick);
    DrawRect(ReticleColor, MidX - Thick * 0.5f, MidY - Gap - TickLen, Thick, TickLen);
    DrawRect(ReticleColor, MidX - Thick * 0.5f, MidY + Gap, Thick, TickLen);

    if (ChargeAlpha > 0.02f)
    {
        const float BarW = 46.f * Scale;
        const float BarH = 4.f * Scale;
        const float BarX = MidX - BarW * 0.5f;
        const float BarY = MidY + 24.f * Scale;
        DrawRect(Ink, BarX - 1.f, BarY - 1.f, BarW + 2.f, BarH + 2.f);
        DrawRect(FMath::Lerp(Cream, Yellow, ChargeAlpha), BarX, BarY, BarW * ChargeAlpha, BarH);
    }

    if (CdRatio > 0.001f && Canvas)
    {
        constexpr int32 ArcSteps = 24;
        const float Radius = 19.f * Scale;
        const float FillSpan = (1.f - CdRatio) * 2.f * PI;
        const FLinearColor ArcColor = (Seeker->StunnedUntil > ServerNow ? Rose : Yellow).CopyWithNewOpacity(0.92f);
        for (int32 i = 0; i < ArcSteps; ++i)
        {
            const float A0 = -PI * 0.5f + (static_cast<float>(i) / ArcSteps) * 2.f * PI;
            const float A1 = -PI * 0.5f + (static_cast<float>(i + 1) / ArcSteps) * 2.f * PI;
            const bool bFilled = (static_cast<float>(i) / ArcSteps) * 2.f * PI <= FillSpan;
            const FVector2D P0(MidX + FMath::Cos(A0) * Radius, MidY + FMath::Sin(A0) * Radius);
            const FVector2D P1(MidX + FMath::Cos(A1) * Radius, MidY + FMath::Sin(A1) * Radius);
            Canvas->K2_DrawLine(P0, P1, bFilled ? 2.4f * Scale : 1.2f * Scale,
                bFilled ? ArcColor : Ink.CopyWithNewOpacity(0.45f));
        }
    }

    if (HitmarkerUntil > Now && Canvas)
    {
        const float RemainingRatio = FMath::Clamp(static_cast<float>((HitmarkerUntil - Now) / (bHitmarkerGold ? 0.34 : 0.22)), 0.f, 1.f);
        const FLinearColor HitColor = (bHitmarkerGold ? Yellow : FLinearColor::White).CopyWithNewOpacity(RemainingRatio);
        const float Inner = (5.f + (1.f - RemainingRatio) * 4.f) * Scale;
        const float Outer = Inner + 7.f * Scale;
        const float LineWidth = (bHitmarkerGold ? 2.8f : 2.f) * Scale;
        Canvas->K2_DrawLine(FVector2D(MidX - Outer, MidY - Outer), FVector2D(MidX - Inner, MidY - Inner), LineWidth, HitColor);
        Canvas->K2_DrawLine(FVector2D(MidX + Inner, MidY - Inner), FVector2D(MidX + Outer, MidY - Outer), LineWidth, HitColor);
        Canvas->K2_DrawLine(FVector2D(MidX - Outer, MidY + Outer), FVector2D(MidX - Inner, MidY + Inner), LineWidth, HitColor);
        Canvas->K2_DrawLine(FVector2D(MidX + Inner, MidY + Inner), FVector2D(MidX + Outer, MidY + Outer), LineWidth, HitColor);
    }

    if (Seeker->IsStinkSlowed())
    {
        DrawStinkStagger(*Seeker, ServerNow, Now);
    }

    if (Seeker->StunnedUntil > ServerNow)
    {
        const FString StunText = FString::Printf(TEXT("MOM PASSED OUT! GETTING UP IN %.1fs"), Seeker->StunnedUntil - ServerNow);
        float StunW = 0.f, StunH = 0.f;
        GetTextSize(StunText, StunW, StunH, GEngine->GetMediumFont(), 1.4f * Scale);
        const float ShakeX = FMath::Sin(Now * 42.f) * 5.f * Scale;
        Text(StunText, (Canvas->ClipX - StunW) * 0.5f + ShakeX, MidY + 45 * Scale, 1.4f, Rose);
    }

    if (const AHouseCage* Cage = AHouseCage::FindAny(GetWorld()); Cage && Cage->HasActiveMomAlert(Now))
    {
        const float ShakeX = FMath::Sin(Now * 38.f) * 4.f * Scale;
        const FString AlertText = TEXT("! PLAYPEN ALARM ! SOMEONE JAMMED THE LOCK !");
        float AlertW = 0.f, AlertH = 0.f;
        GetTextSize(AlertText, AlertW, AlertH, GEngine->GetMediumFont(), 1.15f * Scale);
        DrawRect(Ink, MidX - AlertW * 0.5f - 16.f * Scale + ShakeX, 118.f * Scale, AlertW + 32.f * Scale, AlertH + 14.f * Scale);
        Text(AlertText, MidX - AlertW * 0.5f + ShakeX, 125.f * Scale, 1.15f, Rose);

        FVector2D Point;
        if (PlayerOwner->ProjectWorldLocationToScreen(Cage->GetLockWorldLocation() + FVector(0, 0, 55), Point))
        {
            const float BounceY = FMath::Abs(FMath::Sin(Now * 10.f)) * 8.f * Scale;
            Text(TEXT("! PLAYPEN !"), Point.X - 48 * Scale, Point.Y - BounceY, 1.25f, Rose);
        }
    }

    bool bSneezeBannerDrawn = false;
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(GetWorld()))
    {
        if (Spot->HasActiveSneezeAlert(Now))
        {
            if (!bSneezeBannerDrawn)
            {
                bSneezeBannerDrawn = true;
                const float ShakeX = FMath::Sin(Now * 36.f) * 4.f * Scale;
                const FString SneezeAlert = TEXT("! SOMEONE SNEEZED NEARBY !");
                float AlertW = 0.f, AlertH = 0.f;
                GetTextSize(SneezeAlert, AlertW, AlertH, GEngine->GetMediumFont(), 1.15f * Scale);
                DrawRect(Ink, MidX - AlertW * 0.5f - 16.f * Scale + ShakeX, 74.f * Scale, AlertW + 32.f * Scale, AlertH + 14.f * Scale);
                Text(SneezeAlert, MidX - AlertW * 0.5f + ShakeX, 81.f * Scale, 1.15f, Rose);
            }
            FVector2D Point;
            if (PlayerOwner->ProjectWorldLocationToScreen(Spot->GetActorLocation() + FVector(0, 0, 75), Point))
            {
                const float BounceY = FMath::Abs(FMath::Sin(Now * 12.f)) * 8.f * Scale;
                Text(TEXT("! ACHOO !"), Point.X - 42 * Scale, Point.Y - BounceY, 1.25f, Rose);
            }
        }
        else if (Spot->HasActiveBustedBanner(Now))
        {
            FVector2D Point;
            if (PlayerOwner->ProjectWorldLocationToScreen(Spot->GetActorLocation() + FVector(0, 0, 88), Point))
            {
                const float BounceY = FMath::Abs(FMath::Sin(Now * 14.f)) * 9.f * Scale;
                Text(TEXT("BUSTED!"), Point.X - 38 * Scale, Point.Y - BounceY, 1.35f, Yellow);
            }
        }
    }

    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (Kid->Detention == EHouseDetention::Downed)
        {
            FVector2D Point;
            if (PlayerOwner->ProjectWorldLocationToScreen(Kid->GetActorLocation() + FVector(0, 0, 46), Point))
            {
                const int32 Seconds = FMath::Max(0, FMath::CeilToInt(Kid->KnockdownEndsAt - ServerNow));
                Text(FString::Printf(TEXT("BONKED  %ds"), Seconds), Point.X - 45 * Scale, Point.Y, 1.05f, Yellow);
            }
        }
        else if (Kid->SneezeVisibleUntil > Now)
        {
            FVector2D Point;
            if (PlayerOwner->ProjectWorldLocationToScreen(Kid->GetActorLocation() + FVector(0, 0, 68), Point))
            {
                const float BounceY = FMath::Abs(FMath::Sin(Now * 12.f)) * 8.f * Scale;
                Text(TEXT("ACHOO!! (4K CAUGHT)"), Point.X - 65 * Scale, Point.Y - BounceY, 1.3f, Rose);
            }
        }
    }
}

UTexture2D* AHouseHUD::GetStinkVignette()
{
    if (StinkVignette)
    {
        return StinkVignette;
    }
    constexpr int32 Size = 128;
    StinkVignette = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
    if (!StinkVignette)
    {
        return nullptr;
    }
    StinkVignette->SRGB = false;
    StinkVignette->Filter = TF_Bilinear;
    StinkVignette->AddressX = TA_Clamp;
    StinkVignette->AddressY = TA_Clamp;
    FTexture2DMipMap& Mip = StinkVignette->GetPlatformData()->Mips[0];
    FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
    for (int32 Y = 0; Y < Size; ++Y)
    {
        for (int32 X = 0; X < Size; ++X)
        {
            const float U = (X + 0.5f) / Size * 2.f - 1.f;
            const float V = (Y + 0.5f) / Size * 2.f - 1.f;
            // A squarish ellipse so the corners fill, with a rippled inner edge that reads as liquid.
            const float Radius = FMath::Pow(FMath::Pow(FMath::Abs(U), 3.f) + FMath::Pow(FMath::Abs(V), 3.f), 1.f / 3.f);
            const float Angle = FMath::Atan2(V, U);
            const float Ripple = 0.05f * FMath::Sin(Angle * 9.f) + 0.03f * FMath::Sin(Angle * 17.f + 1.3f);
            const float Alpha = FMath::SmoothStep(0.52f + Ripple, 1.02f, Radius);
            Pixels[Y * Size + X] = FColor(255, 255, 255, static_cast<uint8>(FMath::Clamp(Alpha, 0.f, 1.f) * 255.f));
        }
    }
    Mip.BulkData.Unlock();
    StinkVignette->UpdateResource();
    return StinkVignette;
}

void AHouseHUD::DrawStinkStagger(const AHouseSeeker& Seeker, const double ServerNow, const float Now)
{
    const float Elapsed = HouseFartTuning::MomSlowSeconds - static_cast<float>(Seeker.StinkSlowUntil - ServerNow);
    const float Left = static_cast<float>(Seeker.StinkSlowUntil - ServerNow);
    const float Strength = FMath::Clamp(Elapsed / 0.15f, 0.f, 1.f) * FMath::Clamp(Left / 0.5f, 0.f, 1.f);
    if (Strength <= 0.f || !Canvas)
    {
        return;
    }
    const float W = Canvas->ClipX;
    const float H = Canvas->ClipY;
    if (UTexture2D* Vignette = GetStinkVignette())
    {
        // Three layers breathing out of phase, each slightly rotated, give the rim a wavy, sloshing motion.
        static const FLinearColor Greens[] = {
            FLinearColor(0.22f, 0.62f, 0.06f), FLinearColor(0.42f, 0.78f, 0.12f), FLinearColor(0.12f, 0.42f, 0.04f)};
        for (int32 Layer = 0; Layer < 3; ++Layer)
        {
            const float Phase = Now * (2.3f + Layer * 0.9f) + Layer * 2.1f;
            const float Grow = 1.05f + 0.06f * FMath::Sin(Phase) + Layer * 0.05f;
            const FVector2D Wobble(FMath::Sin(Phase * 0.7f) * 0.018f * W, FMath::Cos(Phase * 0.9f) * 0.022f * H);
            const float SizeW = W * Grow;
            const float SizeH = H * Grow;
            DrawTexture(Vignette, (W - SizeW) * 0.5f + Wobble.X, (H - SizeH) * 0.5f + Wobble.Y, SizeW, SizeH, 0.f, 0.f, 1.f, 1.f,
                Greens[Layer].CopyWithNewOpacity((Layer == 0 ? 0.62f : 0.38f) * Strength), BLEND_Translucent, 1.f, false,
                FMath::Sin(Phase * 0.6f) * 2.5f, FVector2D(0.5f, 0.5f));
        }
    }
    DrawRect(FLinearColor(0.35f, 0.75f, 0.12f, 0.07f * Strength), 0, 0, W, H);

    const FString Callout = TEXT("EWW! STINK CLOUD!");
    const float CalloutScale = (1.55f + 0.12f * FMath::Clamp(1.f - Elapsed / 0.25f, 0.f, 1.f)) * Scale;
    float CalloutW = 0.f, CalloutH = 0.f;
    GetTextSize(Callout, CalloutW, CalloutH, GEngine->GetMediumFont(), CalloutScale);
    const float Bob = FMath::Sin(Now * 16.f) * 4.f * Scale;
    const float Sway = FMath::Sin(Now * 7.f) * 6.f * Scale;
    const float TextY = H * 0.5f - 96.f * Scale + Bob;
    Text(Callout, (W - CalloutW) * 0.5f + Sway + 2.f * Scale, TextY + 2.f * Scale, CalloutScale / Scale,
        FLinearColor(0.02f, 0.06f, 0.f, 0.8f * Strength));
    Text(Callout, (W - CalloutW) * 0.5f + Sway, TextY, CalloutScale / Scale, FLinearColor(0.66f, 1.f, 0.26f, Strength));
    if (Seeker.IsStinkFumbling(ServerNow))
    {
        const FString Fumble = TEXT("SLIPPER FUMBLED!");
        float FumbleW = 0.f, FumbleH = 0.f;
        GetTextSize(Fumble, FumbleW, FumbleH, GEngine->GetMediumFont(), 0.95f * Scale);
        Text(Fumble, (W - FumbleW) * 0.5f, TextY + CalloutH + 6.f * Scale, 0.95f, FLinearColor(1.f, 0.86f, 0.42f, Strength));
    }
}

