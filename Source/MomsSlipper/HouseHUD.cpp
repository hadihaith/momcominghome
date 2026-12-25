#include "HouseHUD.h"
#include "HouseAlerts.h"
#include "HouseAudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Engine/Texture2D.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameMode.h"
#include "HouseGameInstance.h"
#include "HouseGameplayHud.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseControlsHudWidget.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseIntroWidget.h"
#include "HouseLobbyStage.h"
#include "HouseMatchRules.h"
#include "HouseLobbyWidget.h"
#include "HouseLullabyLockWidget.h"
#include "HousePauseMenu.h"
#include "HouseTutorial.h"
#include "HousePlayerState.h"
#include "HouseRoundEndWidget.h"
#include "HouseSeeker.h"
#include "HouseTutorialWidget.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "HouseVictoryCutsceneDirector.h"
#include "HouseVictoryStage.h"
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
    // House Boot Camp's pause menu still has to notice the round ending underneath it.
    PrimaryActorTick.bTickEvenWhenPaused = true;
    static ConstructorHelpers::FObjectFinder<USoundBase> ThemeAsset(TEXT("/Game/House/Audio/S_HomeTheme"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AmbienceAsset(TEXT("/Game/Free_Sounds_Pack/cue/Ambient_Birds_Loop_04_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ClickAsset(TEXT("/Game/House/Audio/Interface/SC_UiClick"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TabAsset(TEXT("/Game/House/Audio/Interface/SC_UiTab"));
    static ConstructorHelpers::FObjectFinder<USoundBase> HoverAsset(TEXT("/Game/House/Audio/Interface/SC_UiHover"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SqueakAsset(TEXT("/Game/House/Audio/Mischief/SC_Squeak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SlapAsset(TEXT("/Game/Free_Sounds_Pack/cue/Punch_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TootAsset(TEXT("/Game/House/Audio/Farts/SC_Fart"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ClimaxAsset(TEXT("/Game/Free_Sounds_Pack/cue/Explosion_Medium_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AwardAsset(TEXT("/Game/Free_Sounds_Pack/cue/Coins_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> AlarmAsset(TEXT("/Game/House/Audio/Chaos/SC_ChaosSting"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TickAsset(TEXT("/Game/House/Audio/Interface/SC_UiPop"));
    static ConstructorHelpers::FObjectFinder<USoundBase> HeartbeatAsset(TEXT("/Game/House/Audio/Feel/SC_Heartbeat"));
    HeartbeatSound = HeartbeatAsset.Object;
    WakeUpSound = AlarmAsset.Object;
    CountdownSound = TickAsset.Object;
    HomeThemeSound = ThemeAsset.Object;
    HomeAmbienceSound = AmbienceAsset.Object;
    UiClickSound = ClickAsset.Object;
    UiTabSound = TabAsset.Object;
    UiHoverSound = HoverAsset.Object;
    TitlePokeSounds = {SqueakAsset.Object, SlapAsset.Object, TootAsset.Object};
    ClimaxImpactSound = ClimaxAsset.Object;
    AwardRevealSound = AwardAsset.Object;
    static ConstructorHelpers::FObjectFinder<USoundClass> MusicClassAsset(HouseAudio::MusicClassPath);
    static ConstructorHelpers::FObjectFinder<USoundClass> SfxClassAsset(HouseAudio::SfxClassPath);
    static ConstructorHelpers::FObjectFinder<USoundMix> VolumeMixAsset(HouseAudio::VolumeMixPath);
    MusicSoundClass = MusicClassAsset.Object;
    SfxSoundClass = SfxClassAsset.Object;
    VolumeSoundMix = VolumeMixAsset.Object;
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

void AHouseHUD::CreateGameplayWidgets()
{
    ULocalPlayer* Local = PlayerOwner->GetLocalPlayer();
    if (GameplayWidget || !Local || !Local->ViewportClient)
    {
        return;
    }
    StinkVignette = MakeVignette(0.52f, 1.f);
    EdgeVignette = MakeVignette(0.58f, 0.f);
    SAssignNew(GameplayWidget, SHouseGameplayHUD).OwnerHUD(this);
    SAssignNew(ControlsWidget, SHouseControlsHudWidget).OwnerHUD(this);
    SAssignNew(LockWidget, SHouseLullabyLockWidget).OwnerHUD(this);
    Local->ViewportClient->AddViewportWidgetForPlayer(Local, GameplayWidget.ToSharedRef(), 3);
    Local->ViewportClient->AddViewportWidgetForPlayer(Local, ControlsWidget.ToSharedRef(), 4);
    Local->ViewportClient->AddViewportWidgetForPlayer(Local, LockWidget.ToSharedRef(), 5);
    if (UHouseTutorialDirector::Get(GetWorld()))
    {
        SAssignNew(TutorialWidget, SHouseTutorialWidget).OwnerHUD(this);
        Local->ViewportClient->AddViewportWidgetForPlayer(Local, TutorialWidget.ToSharedRef(), 6);
        return;
    }
    SAssignNew(AlertsWidget, SHouseAlerts).OwnerHUD(this);
    Local->ViewportClient->AddViewportWidgetForPlayer(Local, AlertsWidget.ToSharedRef(), 50);
    SAssignNew(IntroWidget, SHouseIntroWidget).OwnerHUD(this);
    Local->ViewportClient->AddViewportWidgetForPlayer(Local, IntroWidget.ToSharedRef(), 7);
}

void AHouseHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (SlipperBloom > 0.f)
    {
        SlipperBloom = FMath::Max(0.f, SlipperBloom - DeltaSeconds * 3.4f);
    }
    if (!PlayerOwner || !PlayerOwner->IsLocalController() || bResetForTitle)
    {
        return;
    }
    CreateGameplayWidgets();
    UpdatePause();
    Tension.Update(*PlayerOwner, HeartbeatSound, Heart, DeltaSeconds);
    SoundCues.Update(*PlayerOwner, DeltaSeconds);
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
    if (bLobbyAudioWaits && !IsBehindLogos())
    {
        UpdateLobbyAudio(bLobbyShown);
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
    if (bRestorePauseInput || bRecaptureGameInput)
    {
        const TSharedPtr<SWidget> Ours = bPauseOpen ? StaticCastSharedPtr<SWidget>(PauseWidget) : StaticCastSharedPtr<SWidget>(GameplayWidget);
        if (Ours && FSlateApplication::IsInitialized())
        {
            FSlateApplication& Slate = FSlateApplication::Get();
            const TSharedPtr<SWindow> Active = Slate.GetActiveTopLevelWindow();
            if (!Active || Active == Slate.FindWidgetWindow(Ours.ToSharedRef()))
            {
                if (bPauseOpen)
                {
                    ApplyPauseInput();
                }
                else if (!bLobbyShown && !bResultsShown && State && HouseMatch::IsUnderWay(State->Round.Phase))
                {
                    PlayerOwner->SetShowMouseCursor(false);
                    PlayerOwner->SetInputMode(FInputModeGameOnly());
                }
            }
        }
        bRestorePauseInput = false;
        bRecaptureGameInput = false;
    }
    if (bLobbyShown && !LobbyStage && World->GetTimeSeconds() >= NextStageAttempt)
    {
        NextStageAttempt = World->GetTimeSeconds() + .35;
        OpenLobbyStage();
    }
    if (bResultsShown && !bResultsInputActive && AreResultsReady())
    {
        ApplyResultsInput();
    }
    const UHouseIntroCutsceneDirector* Intro = UHouseIntroCutsceneDirector::Get(World);
    ShowScenery(bLobbyShown || UHouseVictoryCutsceneDirector::GetCamera(World) || (Intro && Intro->IsPlaying()));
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
    ClosePause();
    SetLobbyVisible(false);
    SetResultsVisible(false, false);
    UpdateLobbyAudio(false, true);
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
    if (ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr; GameplayWidget && Local && Local->ViewportClient)
    {
        Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, GameplayWidget.ToSharedRef());
        Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, ControlsWidget.ToSharedRef());
        Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, LockWidget.ToSharedRef());
        if (TutorialWidget)
        {
            Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, TutorialWidget.ToSharedRef());
        }
        if (IntroWidget)
        {
            Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, IntroWidget.ToSharedRef());
            Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, AlertsWidget.ToSharedRef());
        }
    }
    if (ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr; PauseWidget && Local && Local->ViewportClient)
    {
        Local->ViewportClient->RemoveViewportWidgetForPlayer(Local, PauseWidget.ToSharedRef());
    }
    GameplayWidget.Reset();
    ControlsWidget.Reset();
    LockWidget.Reset();
    TutorialWidget.Reset();
    IntroWidget.Reset();
    AlertsWidget.Reset();
    PauseWidget.Reset();
    Super::EndPlay(EndPlayReason);
}

void AHouseHUD::PlayUiClick()
{
    if (GetNetMode() != NM_DedicatedServer && UiClickSound)
    {
        UGameplayStatics::PlaySound2D(this, UiClickSound, 0.55f, 1.f, 0.f, nullptr, nullptr, true);
    }
}

void AHouseHUD::PlayWakeUp(const bool bFirst)
{
    if (USoundBase* Sound = bFirst ? WakeUpSound : CountdownSound; Sound && GetNetMode() != NM_DedicatedServer)
    {
        UGameplayStatics::PlaySound2D(this, Sound, bFirst ? 1.f : 0.8f, bFirst ? 1.35f : 1.f, 0.f, nullptr, nullptr, true);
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
    if (GetNetMode() != NM_DedicatedServer && UiHoverSound && Now - LastUiHover >= .09)
    {
        LastUiHover = Now;
        UGameplayStatics::PlaySound2D(this, UiHoverSound, .30f, 1.f, 0.f, nullptr, nullptr, true);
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

bool AHouseHUD::AreResultsReady() const
{
    const UHouseVictoryCutsceneDirector* Director = UHouseVictoryCutsceneDirector::Get(GetWorld());
    return bResultsShown && Director && Director->IsSettled();
}

void AHouseHUD::ShowScenery(const bool bShow)
{
    if (bShow == bSceneryShown)
    {
        return;
    }
    bSceneryShown = bShow;
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("LobbyScenery")))
        {
            It->SetActorHiddenInGame(!bShow);
        }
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

void AHouseHUD::StopLobbyAudio()
{
    if (HomeThemeAudio) { HomeThemeAudio->Stop(); }
    if (HomeAmbienceAudio) { HomeAmbienceAudio->Stop(); }
}

bool AHouseHUD::IsBehindLogos() const
{
    const UHouseGameInstance* Game = GetGameInstance<UHouseGameInstance>();
    return Game && Game->IsBehindLogos();
}

void AHouseHUD::UpdateLobbyAudio(bool bPlay, bool bImmediateStop)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    GetWorldTimerManager().ClearTimer(LobbyFadeTimer);
    // The music comes in with the home screen, not over the logos.
    bLobbyAudioWaits = bPlay && IsBehindLogos();
    if (bLobbyAudioWaits)
    {
        return;
    }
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

void AHouseHUD::OpenLobbyStage()
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const AHouseGameMode* Mode = State ? State->GetDefaultGameMode<AHouseGameMode>() : nullptr;
    if (!LobbyStage && Mode && GetNetMode() != NM_DedicatedServer)
    {
        LobbyStage = AHouseLobbyStage::Open(*GetWorld(), *this, *Mode->SeekerClass.GetDefaultObject(),
            *Mode->HiderClass.GetDefaultObject(), !IsTitleScreen());
    }
}

void AHouseHUD::CloseLobbyStage()
{
    if (IsValid(LobbyStage))
    {
        LobbyStage->Destroy();
    }
    LobbyStage = nullptr;
}

bool AHouseHUD::IsTitleScreen() const
{
    const UWorld* World = GetWorld();
    return World && World->GetNetMode() == NM_Standalone && !World->IsPlayInEditor();
}

void AHouseHUD::PokeTitle()
{
    if (TitlePokeSounds.Num() > 1)
    {
        // Never the same joke twice in a row.
        LastTitlePoke = LastTitlePoke == INDEX_NONE ? FMath::RandHelper(TitlePokeSounds.Num())
            : (LastTitlePoke + FMath::RandRange(1, TitlePokeSounds.Num() - 1)) % TitlePokeSounds.Num();
        UGameplayStatics::PlaySound2D(this, TitlePokeSounds[LastTitlePoke], 0.7f, FMath::FRandRange(0.96f, 1.1f), 0.f, nullptr, nullptr, true);
    }
    if (LobbyStage)
    {
        LobbyStage->Startle();
    }
}

#if WITH_DEV_AUTOMATION_TESTS
int32 AHouseHUD::CountEmotingPosers() const
{
    const UHouseVictoryCutsceneDirector* Director = UHouseVictoryCutsceneDirector::Get(GetWorld());
    const AHouseVictoryStage* Victory = Director ? Director->GetStage() : nullptr;
    return (Victory ? Victory->CountEmoting() : 0) + (LobbyStage ? LobbyStage->CountActing() : 0);
}
#endif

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
        bResultsInputActive = false;
        RoundEndWidget->Show();
        if (PlayerOwner && !bPauseOpen)
        {
            // Space skips the cutscene, so the keys go to the game until the results are up.
            PlayerOwner->SetShowMouseCursor(false);
            PlayerOwner->SetInputMode(FInputModeGameOnly());
        }
        if (GetNetMode() != NM_DedicatedServer && ClimaxImpactSound)
        {
            UGameplayStatics::PlaySound2D(this, ClimaxImpactSound, 0.62f, 0.94f, 0.f, nullptr, nullptr, true);
        }
    }
    else
    {
        ResultsShownRealTime = -1.0;
        bRestoreResultsInput = false;
        if (RoundEndWidget)
        {
            RoundEndWidget->Hide();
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
    UpdateLobbyAudio(bVisible);
    if (bVisible)
    {
        LobbyWidget->Show();
        NextStageAttempt = 0.0;
        ApplyLobbyInput();
    }
    else
    {
        if (LobbyWidget) { LobbyWidget->Hide(); }
        CloseLobbyStage();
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
    if (bActive && !bLobbyShown && !bResultsShown)
    {
        bRestorePauseInput = bPauseOpen;
        bRecaptureGameInput = !bPauseOpen;
    }
}

void AHouseHUD::OnSteamOverlayChanged(bool bOverlayOpen)
{
    if (bOverlayOpen && PlayerOwner)
    {
        // Shift+Tab mid-round: nothing stays held behind the overlay, and the match menu waits underneath it.
        if (!bPauseOpen && !bLobbyShown && !bResultsShown && CanOpenPause())
        {
            OpenPause();
        }
        else
        {
            PlayerOwner->FlushPressedKeys();
            if (AHouseController* House = Cast<AHouseController>(PlayerOwner)) { House->StopVoice(); }
        }
    }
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

bool AHouseHUD::CanOpenPause() const
{
    const UWorld* World = GetWorld();
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    if (!State || !PlayerOwner || !PlayerOwner->IsLocalController() || bLobbyShown || bResultsShown)
    {
        return false;
    }
    const EHousePhase Phase = State->Round.Phase;
    // The intro is over before anybody could read a menu.
    return HouseMatch::IsUnderWay(Phase) && Phase != EHousePhase::IntroCutscene;
}

APawn* AHouseHUD::GetOwnBody() const
{
    const AHouseController* Player = Cast<AHouseController>(PlayerOwner);
    return Player ? Player->GetBody() : nullptr;
}

void AHouseHUD::OpenPause()
{
    ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
    if (bPauseOpen || !CanOpenPause() || !Local || !Local->ViewportClient)
    {
        return;
    }
    if (!PauseWidget)
    {
        SAssignNew(PauseWidget, SHousePauseMenuWidget).OwnerHUD(this);
        Local->ViewportClient->AddViewportWidgetForPlayer(Local, PauseWidget.ToSharedRef(), 20);
    }
    bPauseOpen = true;
    PausedPawn = GetOwnBody();
    const AHouseHider* Kid = Cast<AHouseHider>(PausedPawn.Get());
    PausedDetention = Kid ? Kid->Detention : EHouseDetention::Free;
    // Let go of everything: the keys still held, the slipper being wound up and the microphone.
    PlayerOwner->FlushPressedKeys();
    if (AHouseSeeker* Mom = Cast<AHouseSeeker>(PausedPawn.Get()))
    {
        Mom->EndAimCharge();
    }
    if (AHouseController* House = Cast<AHouseController>(PlayerOwner))
    {
        House->StopVoice();
    }
    PlayerOwner->SetIgnoreMoveInput(true);
    PlayerOwner->SetIgnoreLookInput(true);
    // Only House Boot Camp stops the clock. In a match everybody else plays on.
    if (UHouseTutorialDirector::Get(GetWorld()))
    {
        bPausedGame = UGameplayStatics::SetGamePaused(this, true);
    }
    PauseWidget->SetVisibility(EVisibility::Visible);
    PauseWidget->Open();
    PlayUiTab();
    ApplyPauseInput();
}

void AHouseHUD::ResetForTitle()
{
    ClosePause();
    SetResultsVisible(false, false);
    UHouseCutsceneDirector::DismissAll(GetWorld());
    bResetForTitle = true;
    const TSharedPtr<SWidget> Panels[] = {GameplayWidget, LockWidget, ControlsWidget, TutorialWidget, IntroWidget, RoundEndWidget, LobbyWidget, AlertsWidget};
    for (const TSharedPtr<SWidget>& Panel : Panels)
    {
        if (Panel) { Panel->SetVisibility(EVisibility::Collapsed); }
    }
    if (PlayerOwner)
    {
        PlayerOwner->FlushPressedKeys();
        PlayerOwner->SetIgnoreMoveInput(true);
        PlayerOwner->SetIgnoreLookInput(true);
        PlayerOwner->SetShowMouseCursor(true);
        PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    }
}

void AHouseHUD::ClosePause()
{
    if (!bPauseOpen)
    {
        return;
    }
    bPauseOpen = false;
    bRestorePauseInput = false;
    PausedPawn.Reset();
    if (PauseWidget)
    {
        PauseWidget->Close();
        PauseWidget->SetVisibility(EVisibility::Collapsed);
    }
    if (bPausedGame)
    {
        bPausedGame = false;
        UGameplayStatics::SetGamePaused(this, false);
    }
    if (PlayerOwner)
    {
        PlayerOwner->SetIgnoreMoveInput(false);
        PlayerOwner->SetIgnoreLookInput(false);
        if (!bLobbyShown && !bResultsShown)
        {
            PlayerOwner->SetShowMouseCursor(false);
            PlayerOwner->SetInputMode(FInputModeGameOnly());
        }
    }
}

void AHouseHUD::HandlePauseKey()
{
    if (bPauseOpen && PauseWidget && !PauseWidget->Back())
    {
        ClosePause();
    }
}

void AHouseHUD::ApplyPauseInput()
{
    if (!PauseWidget || !PlayerOwner)
    {
        return;
    }
    PlayerOwner->SetShowMouseCursor(true);
    FInputModeGameAndUI Mode;
    Mode.SetWidgetToFocus(PauseWidget);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetHideCursorDuringCapture(false);
    PlayerOwner->SetInputMode(Mode);
    // The input mode focuses the menu itself once this key press is over; its first entry takes over on the next frame.
    PauseWidget->RequestFocus();
}

void AHouseHUD::UpdatePause()
{
    if (!bPauseOpen)
    {
        return;
    }
    const AHouseHider* Kid = Cast<AHouseHider>(PausedPawn.Get());
    const bool bNewBody = PausedPawn.IsStale() || GetOwnBody() != PausedPawn.Get();
    if (!CanOpenPause() || bNewBody || (Kid && Kid->Detention != PausedDetention))
    {
        ClosePause();
    }
}

EHouseLobbyView AHouseHUD::GetLobbyView() const
{
    return LobbyWidget ? LobbyWidget->GetView() : IsTitleScreen() ? EHouseLobbyView::Title : EHouseLobbyView::Connected;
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

float AHouseHUD::GetBottomUsed() const
{
    return GameplayWidget ? FMath::Max3(ControlsWidget->GetBottomUsed(), LockWidget->GetBottomUsed(), GameplayWidget->GetDock().GetBottomUsed()) : 0.f;
}

float AHouseHUD::GetHitmarker(bool& bOutGold) const
{
    bOutGold = bHitmarkerGold;
    const double Left = HitmarkerUntil - GetWorld()->GetTimeSeconds();
    return FMath::Clamp(static_cast<float>(Left / (bHitmarkerGold ? 0.34 : 0.22)), 0.f, 1.f);
}

UTexture2D* AHouseHUD::MakeVignette(const float Clear, const float Ripple)
{
    constexpr int32 Size = 128;
    UTexture2D* Vignette = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
    if (!Vignette)
    {
        return nullptr;
    }
    Vignette->SRGB = false;
    Vignette->Filter = TF_Bilinear;
    Vignette->AddressX = TA_Clamp;
    Vignette->AddressY = TA_Clamp;
    FTexture2DMipMap& Mip = Vignette->GetPlatformData()->Mips[0];
    FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
    for (int32 Y = 0; Y < Size; ++Y)
    {
        for (int32 X = 0; X < Size; ++X)
        {
            const float U = (X + 0.5f) / Size * 2.f - 1.f;
            const float V = (Y + 0.5f) / Size * 2.f - 1.f;
            // A squarish ellipse so the corners fill. A rippled inner edge reads as liquid.
            const float Radius = FMath::Pow(FMath::Pow(FMath::Abs(U), 3.f) + FMath::Pow(FMath::Abs(V), 3.f), 1.f / 3.f);
            const float Angle = FMath::Atan2(V, U);
            const float Edge = Clear + Ripple * (0.05f * FMath::Sin(Angle * 9.f) + 0.03f * FMath::Sin(Angle * 17.f + 1.3f));
            const float Alpha = FMath::SmoothStep(Edge, 1.02f, Radius);
            Pixels[Y * Size + X] = FColor(255, 255, 255, static_cast<uint8>(FMath::Clamp(Alpha, 0.f, 1.f) * 255.f));
        }
    }
    Mip.BulkData.Unlock();
    Vignette->UpdateResource();
    return Vignette;
}
