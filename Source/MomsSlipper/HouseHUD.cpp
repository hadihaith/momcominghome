#include "HouseHUD.h"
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
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseLobbyWidget.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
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
    HomeThemeSound = ThemeAsset.Object;
    HomeAmbienceSound = AmbienceAsset.Object;
    UiClickSound = ClickAsset.Object;
    UiTabSound = TabAsset.Object;

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MomMeshAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> KidMeshAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> MomAnimAsset(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadAnimAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Lie_05"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SnackAnimAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_EatingOnParty"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> PeekAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Idle"));
    DioramaMomMesh = MomMeshAsset.Object;
    DioramaKidMesh = KidMeshAsset.Object;
    DioramaMomAnim = MomAnimAsset.Object;
    DioramaKidDeadAnim = DeadAnimAsset.Object;
    DioramaKidSnackAnim = SnackAnimAsset.Object;
    DioramaKidPeekAnim = PeekAnimAsset.Object;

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
    if (!PlayerOwner || !PlayerOwner->IsLocalController())
    {
        return;
    }
    const UWorld* World = GetWorld();
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    const bool bShouldShow = State && State->Round.Phase == EHousePhase::Lobby;
    if (bShouldShow != bLobbyShown || (bShouldShow && !LobbyWidget))
    {
        SetLobbyVisible(bShouldShow);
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
    if (bLobbyShown && DioramaActors.IsEmpty() && World->GetTimeSeconds() >= NextDioramaAttempt)
    {
        NextDioramaAttempt = World->GetTimeSeconds() + .35;
        UpdateLobbyDiorama(true);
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
    UpdateLobbyAudio(false, true);
    if (LobbyWidget.IsValid())
    {
        ULocalPlayer* Local = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
        if (UGameViewportClient* Viewport = Local ? Local->ViewportClient.Get() : nullptr)
        {
            Viewport->RemoveViewportWidgetForPlayer(Local, LobbyWidget.ToSharedRef());
        }
        LobbyWidget.Reset();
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
    auto SyncLoop = [this, bPlay](TObjectPtr<UAudioComponent>& Comp, USoundBase* Sound, float TargetVol)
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

    SyncLoop(HomeThemeAudio, HomeThemeSound, 0.42f);
    SyncLoop(HomeAmbienceAudio, HomeAmbienceSound, 0.20f);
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

    auto SpawnPoser = [this, World, Mode](USkeletalMesh* Mesh, UAnimSequence* Anim, const FVector& Loc, float Yaw, float ScaleVal, bool bMom, int32 KidSkinIdx)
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
            USkeletalMeshComponent* MeshComp = Actor->GetSkeletalMeshComponent();
            MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            MeshComp->SetSkeletalMeshAsset(Mesh);
            Actor->SetActorScale3D(FVector(ScaleVal));
            if (Anim)
            {
                MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
                MeshComp->PlayAnimation(Anim, true);
            }
            const AHouseCharacter* Role = bMom
                ? static_cast<AHouseCharacter*>(Mode->SeekerClass.GetDefaultObject())
                : static_cast<AHouseCharacter*>(Mode->HiderClass.GetDefaultObject());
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

    SpawnPoser(DioramaMomMesh, DioramaMomAnim, FVector(-847, 515, 4), -63.f, 1.5f, true, 0);
    SpawnPoser(DioramaKidMesh, DioramaKidDeadAnim, FVector(-578, 25, 5), -36.f, .55f, false, 0);
    SpawnPoser(DioramaKidMesh, DioramaKidSnackAnim, FVector(-795, 105, 264), -56.f, .55f, false, 1);
    SpawnPoser(DioramaKidMesh, DioramaKidPeekAnim, FVector(-900, 749, 4), -77.f, .55f, false, 2);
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
            Spot->SetInnerConeAngle(23.f);
            Spot->SetOuterConeAngle(47.f);
            DioramaActors.Add(Actor);
        }
    };
    StageLight(FVector(-505, 82, 462), FVector(-900, 465, 140), FLinearColor(1.f, .76f, .51f), 2100.f);
    StageLight(FVector(-1530, 735, 348), FVector(-889, 505, 150), FLinearColor(.53f, .72f, 1.f), 1200.f);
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

void AHouseHUD::DrawHUD()
{
    Super::DrawHUD();
    const AHouseController* Player = Cast<AHouseController>(PlayerOwner);
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const AHousePlayerState* LocalState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!Canvas || !State || !LocalState || State->Round.Phase == EHousePhase::Lobby)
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
    else if (Phase == EHousePhase::Results)
    {
        DrawRect(Ink, Canvas->ClipX * .15f, Mid - 32 * Scale, Canvas->ClipX * .7f, 108 * Scale);
        Center(State->Round.Result, Mid - 12 * Scale, 1.35f, Yellow);
        Center(FString::Printf(TEXT("Round %d   Mom %d - %d Kids"), State->Round.RoundNumber,
            State->Round.MomWins, State->Round.KidsWins), Mid + 22 * Scale, 1.f, Cream);
        Center(FString::Printf(TEXT("Back to the lobby in %d"), Seconds), Mid + 48 * Scale, .9f, Rose);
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
    if (Hider->Detention != EHouseDetention::Free)
    {
        FString Message;
        const float TimeLeft = static_cast<float>(Hider->KnockdownEndsAt - ServerNow);
        if (Hider->Detention == EHouseDetention::Caged)
        {
            Message = TEXT("LOCKED IN THE PLAYPEN   A free baby needs to play Lullaby Lock");
        }
        else
        {
            const int32 Seconds = FMath::Max(0, FMath::CeilToInt(TimeLeft));
            Message = Hider->Detention == EHouseDetention::Downed
                ? FString::Printf(TEXT("BONKED   Back on your feet in %ds"), Seconds)
                : FString::Printf(TEXT("MOM PICKED YOU UP   %ds until you wriggle free"), Seconds);
        }
        constexpr float Width = 510.f;
        const float X = (Canvas->ClipX - Width * Scale) * .5f;
        DrawRect(Ink, X, Footer - 8 * Scale, Width * Scale, 44 * Scale);
        Center(Message, Footer + 3 * Scale, 1.10f, Yellow);
        if (Hider->Detention != EHouseDetention::Caged)
        {
            const float Ratio = FMath::Clamp(TimeLeft / HousePlaypenTiming::Knockdown, 0.f, 1.f);
            const float Urgency = TimeLeft < 4.f ? .58f + .42f * FMath::Sin(Now * 9.f) : 0.f;
            DrawRect(FMath::Lerp(Yellow, Rose, Urgency), X, Footer + 31 * Scale, Width * Scale * Ratio, 5 * Scale);
        }
        return;
    }
    if (Hider->CanSolveCage())
    {
        if (const AHouseCage* Cage = AHouseCage::FindReachable(*Hider); Cage && Cage->HasPrisoner())
        {
            const FHouseLockVisual Visual = Cage->LockVisual(ServerNow);
            const float Middle = Canvas->ClipX * .5f;
            const float Top = Footer - 108 * Scale;
            DrawRect(Ink, Middle - 204 * Scale, Top, 408 * Scale, 137 * Scale);
            Center(TEXT("LULLABY LOCK"), Top + 8 * Scale, 1.24f, Cream);
            Center(Cage->PuzzlePrompt(*Hider, ServerNow), Top + 36 * Scale, 1.04f, Visual.bWrong ? Rose : Cream);
            const TCHAR* const Labels[] = {TEXT("1  Moon"), TEXT("2  Star"), TEXT("3  Cloud")};
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
            {
                const FLinearColor& Color = AHouseCage::NoteColor(Index);
                const float Pulse = Visual.Note == Index + 1 ? Visual.Pulse : 0.f;
                const FLinearColor Flash = Visual.bWrong ? Rose : Color;
                const float X = Middle + (Index * 128 - 186) * Scale;
                const float Y = Top + (66.f + 3.f * Pulse) * Scale;
                DrawRect(FMath::Lerp(Color * .17f, Flash, Pulse * .82f), X, Y, 116 * Scale, 38 * Scale);
                DrawRect(FMath::Lerp(Color * .55f, Flash, Pulse), X, Y + 35 * Scale, 116 * Scale, 3 * Scale);
                Text(Labels[Index], X + 12 * Scale, Y + 7 * Scale, 1.06f, Cream);
            }
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const FLinearColor Color = Index < Visual.Progress ? Yellow : FLinearColor(.18f, .22f, .31f);
                DrawRect(Color, Middle + (Index * 30 - 57) * Scale, Top + 119 * Scale, 24 * Scale, 5 * Scale);
            }
            return;
        }
    }

    DrawRect(Ink, 26 * Scale, Footer, 565 * Scale, 45 * Scale);
    Text(TEXT("Space Parkour   Ctrl Crouch   C Roll   R Faint   1-5 Emotes   V Mic"), 39 * Scale, Footer + 10 * Scale, .95f, Cream);

    FString Prompt;
    if (Hider->HideSpot)
    {
        Prompt = FString::Printf(TEXT("%s    E  Escape"), *Hider->HideSpot->SpotName);
        if (Hider->HideSpot->bDusty)
        {
            const float Y = Canvas->ClipY * .67f;
            const float X = Canvas->ClipX * .5f - 104 * Scale;
            DrawRect(Ink, X, Y, 208 * Scale, 38 * Scale);
            DrawRect(Rose, X, Y + 33 * Scale, Hider->DustPercent * 2.08f * Scale, 5 * Scale);
            Center(TEXT("DUST"), Y + 7 * Scale, 1.f, Cream);
            if (Hider->SneezeKey)
            {
                const TCHAR Key = TEXT("FGH")[FMath::Clamp<int32>(Hider->SneezeKey, 1, 3) - 1];
                const float BounceY = FMath::Abs(FMath::Sin(Now * 14.f)) * 7.f * Scale;
                Center(FString::Printf(TEXT("DON'T SNEEZE!! PRESS [ %c ]"), Key), Y - 45 * Scale - BounceY, 1.55f, Rose);
            }
        }
    }
    else if (Hider->bRagdoll)
    {
        Prompt = TEXT("R  Stop being dramatic (Get up)");
    }
    else if (const AHouseSpot* Spot = Hider->FindNearbySpot())
    {
        Prompt = FString::Printf(TEXT("E  Dive into %s"), *Spot->SpotName);
    }

    if (State->Round.Phase == EHousePhase::Chaos && !Hider->bUsedSabotage && !Hider->bRagdoll && !Hider->HideSpot)
    {
        if (const AHouseProp* Prop = Hider->FindNearbyProp())
        {
            const FString Sabotage = FString::Printf(TEXT("Q  YEET %s"), *Prop->PropName);
            Prompt = Prompt.IsEmpty() ? Sabotage : Prompt + TEXT("     ") + Sabotage;
        }
    }
    Center(Prompt, Footer - 61 * Scale, 1.25f, Yellow);
}

void AHouseHUD::DrawSeeker(AHouseSeeker* Seeker, double ServerNow)
{
    const float Now = GetWorld()->GetTimeSeconds();
    const float MidX = Canvas->ClipX * .5f;
    const float MidY = Canvas->ClipY * .5f;
    DrawRect(Cream, MidX - 6, MidY - 1, 12, 2);
    DrawRect(Cream, MidX - 1, MidY - 6, 2, 12);

    const float Footer = Canvas->ClipY - 70 * Scale;
    DrawRect(Ink, 26 * Scale, Footer, 390 * Scale, 45 * Scale);
    const TCHAR* Status = Seeker->Slipper && !Seeker->Slipper->bInFlight ? TEXT("LMB  Launch Tactical Slipper     V  Yell at Kids") : TEXT("Slipper in orbit...");
    if (Seeker->CarriedKid)
    {
        Status = TEXT("Carry the baby to the living room playpen");
        const bool bAtGate = AHouseCage::FindReachable(*Seeker) != nullptr;
        const int32 Seconds = FMath::Max(0, FMath::CeilToInt(Seeker->CarriedKid->KnockdownEndsAt - ServerNow));
        Center(FString::Printf(TEXT("%s   %ds"), bAtGate ? TEXT("E  Put baby in playpen") : TEXT("Reach the lock side of the playpen"),
            Seconds), Footer - 50 * Scale, 1.2f, Yellow);
    }
    else if (Seeker->StunnedUntil <= ServerNow && Seeker->FindDownedKid())
    {
        Center(TEXT("E  Pick up bonked baby"), Footer - 50 * Scale, 1.2f, Yellow);
    }
    if (Seeker->StunnedUntil > ServerNow)
    {
        Status = TEXT("Mom passed out from whiffing!");
        const FString StunText = FString::Printf(TEXT("MOM PASSED OUT! GETTING UP IN %.1fs"), Seeker->StunnedUntil - ServerNow);
        float StunW = 0.f, StunH = 0.f;
        GetTextSize(StunText, StunW, StunH, GEngine->GetMediumFont(), 1.4f * Scale);
        const float ShakeX = FMath::Sin(Now * 42.f) * 5.f * Scale;
        Text(StunText, (Canvas->ClipX - StunW) * 0.5f + ShakeX, MidY + 45 * Scale, 1.4f, Rose);
    }
    Text(Status, 39 * Scale, Footer + 10 * Scale, 1.f, Cream);

    for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It)
    {
        if (It->Detention == EHouseDetention::Downed)
        {
            FVector2D Point;
            if (PlayerOwner->ProjectWorldLocationToScreen(It->GetActorLocation() + FVector(0, 0, 46), Point))
            {
                const int32 Seconds = FMath::Max(0, FMath::CeilToInt(It->KnockdownEndsAt - ServerNow));
                Text(FString::Printf(TEXT("BONKED  %ds"), Seconds), Point.X - 45 * Scale, Point.Y, 1.05f, Yellow);
            }
        }
        else if (It->SneezeVisibleUntil > Now)
        {
            FVector2D Point;
            if (PlayerOwner->ProjectWorldLocationToScreen(It->GetActorLocation() + FVector(0, 0, 68), Point))
            {
                const float BounceY = FMath::Abs(FMath::Sin(Now * 12.f)) * 8.f * Scale;
                Text(TEXT("ACHOO!! (4K CAUGHT)"), Point.X - 65 * Scale, Point.Y - BounceY, 1.3f, Rose);
            }
        }
    }
}
