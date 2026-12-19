#include "HouseGameMode.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHUD.h"
#include "HouseChaosEvents.h"
#include "HouseMischief.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "Kismet/GameplayStatics.h"

AHouseGameMode::AHouseGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    GameStateClass = AHouseGameState::StaticClass();
    PlayerStateClass = AHousePlayerState::StaticClass();
    PlayerControllerClass = AHouseController::StaticClass();
    HUDClass = AHouseHUD::StaticClass();

    HiderClass = AHouseHider::StaticClass();
    SeekerClass = AHouseSeeker::StaticClass();
}

void AHouseGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    RestoreTimeDilation();
    Super::EndPlay(Reason);
}

void AHouseGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bClimaxActive)
    {
        return;
    }

    const UWorld* World = GetWorld();
    if (!World)
    {
        RestoreTimeDilation();
        return;
    }

    const double ElapsedReal = World->GetRealTimeSeconds() - ClimaxStartedRealTime;
    if (ElapsedReal < HouseRoundEndTiming::ClimaxHoldSeconds)
    {
        UGameplayStatics::SetGlobalTimeDilation(this, HouseRoundEndTiming::ClimaxMinDilation);
        return;
    }

    if (ElapsedReal < HouseRoundEndTiming::ClimaxTotalSeconds)
    {
        const float Span = FMath::Max(0.05f, HouseRoundEndTiming::ClimaxTotalSeconds - HouseRoundEndTiming::ClimaxHoldSeconds);
        const float Alpha = FMath::Clamp(static_cast<float>((ElapsedReal - HouseRoundEndTiming::ClimaxHoldSeconds) / Span), 0.f, 1.f);
        const float Dilation = FMath::InterpEaseOut(HouseRoundEndTiming::ClimaxMinDilation, 1.0f, Alpha, 2.0f);
        UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
        return;
    }

    RestoreTimeDilation();
    if (!bClimaxPawnsDespawned)
    {
        bClimaxPawnsDespawned = true;
        CleanupGameplayActorsForRoundEnd(true);
    }
}

void AHouseGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    // Each role spawns when its phase begins.
}

void AHouseGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    const UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>();
    if (Instance && !Instance->CanJoinHostedLobby(Address, Options))
    {
        ErrorMessage = TEXT("This lobby requires a current join code or a Steam invite.");
        FGameModeEvents::GameModePreLoginEvent.Broadcast(this, UniqueId, ErrorMessage);
        return;
    }
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
}

void AHouseGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    AHouseController* Player = Cast<AHouseController>(NewPlayer);
    AHouseGameState* RoundState = GetGameState<AHouseGameState>();
    AHousePlayerState* State = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!Player || !State || !RoundState)
    {
        return;
    }

    State->AssignColor();
    const EHousePhase Phase = RoundState->Round.Phase;
    if (Player->IsLocalController())
    {
        Host = Player;
        if (!SeekerPlayer.IsValid())
        {
            SeekerPlayer = Player;
        }
        State->HouseRole = (Player == SeekerPlayer.Get()) ? EHouseRole::Seeker : EHouseRole::Hider;
    }
    else
    {
        State->HouseRole = Phase == EHousePhase::Lobby || Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt
            ? EHouseRole::Hider : EHouseRole::Waiting;
        State->bCaught = false;
        if (State->HouseRole == EHouseRole::Hider && Phase != EHousePhase::Lobby)
        {
            SpawnLateJoiner(Player);
        }
    }
    State->ForceNetUpdate();
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->UpdateHostedLobbySlots(RoundState->PlayerArray.Num());
    }
}

void AHouseGameMode::Logout(AController* Exiting)
{
    const AHousePlayerState* ExitState = Exiting ? Exiting->GetPlayerState<AHousePlayerState>() : nullptr;
    const bool bExitingMom = (Exiting == SeekerPlayer.Get()) || (ExitState && ExitState->HouseRole == EHouseRole::Seeker);

    Super::Logout(Exiting);
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        const int32 Remaining = State->PlayerArray.Num() - (ExitState && State->PlayerArray.Contains(ExitState) ? 1 : 0);
        Instance->UpdateHostedLobbySlots(Remaining);
    }
    const EHousePhase Phase = State->Round.Phase;

    if (bExitingMom)
    {
        SeekerPlayer.Reset();
        if (Phase == EHousePhase::Lobby)
        {
            ApplyLobbyRoles(Exiting);
            if (AHouseController* NewMom = ResolveSeeker(Exiting))
            {
                const AHousePlayerState* NewMomState = NewMom->GetPlayerState<AHousePlayerState>();
                const FString NewMomName = (NewMomState && !NewMomState->GetPlayerName().IsEmpty())
                    ? NewMomState->GetPlayerName()
                    : TEXT("A player");
                State->Round.Result = FString::Printf(TEXT("Mom left. %s is now Mom!"), *NewMomName);
                State->ForceNetUpdate();
            }
            return;
        }
        if (Phase == EHousePhase::Results)
        {
            ResolveSeeker(Exiting);
            return;
        }
        if (Phase == EHousePhase::Glance || Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt)
        {
            ReturnToLobby(TEXT("Mom left the house! Pick a new Mom."), Exiting);
            return;
        }
    }

    if (Phase == EHousePhase::Glance || Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt)
    {
        RefreshHiderCount(Exiting);
        if (State->Round.HidersRemaining > 0 || GetWorldTimerManager().IsTimerActive(CageWinTimer))
        {
            return;
        }
        // Count every kid still connected, caught or not. A round only ends in Mom's favour when
        // Mom has actually been hunting and some kid is still around to have lost.
        int32 KidsConnected = 0;
        for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const APlayerController* Player = It->Get();
            const AHousePlayerState* PlayerState = Player && Player != Exiting ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
            KidsConnected += PlayerState && PlayerState->HouseRole == EHouseRole::Hider ? 1 : 0;
        }
        if (Phase == EHousePhase::Hunt && KidsConnected > 0)
        {
            Finish(TEXT("MOM WINS! Every baby is in the time-out playpen."), true);
        }
        else
        {
            ReturnToLobby(TEXT("All the kids left the house. Invite more troublemakers!"), Exiting);
        }
    }
}

UClass* AHouseGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
    const AHousePlayerState* State = InController ? InController->GetPlayerState<AHousePlayerState>() : nullptr;
    return State && State->HouseRole == EHouseRole::Seeker ? SeekerClass.Get() : HiderClass.Get();
}

void AHouseGameMode::RequestStart(AHouseController* Requester)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }
    if (GetNumPlayers() < 2)
    {
        State->Round.Result = TEXT("Mom needs at least 1 kid to ground before starting.");
        State->ForceNetUpdate();
        return;
    }

    ApplyLobbyRoles();
    ResetAllPlayerRoundStats();
    State->Round.Result.Reset();
    State->Round.LastEvent.Reset();
    State->Round.LastEventUntil = 0;
    State->Round.ClimaxBanner.Reset();
    State->Round.Awards.Reset();
    State->Round.RosterSummary.Reset();
    State->Round.bMomWon = false;
    State->Round.RoundDurationSeconds = 0;
    State->Round.bAutoReturnPaused = false;
    State->Round.bAutoRotateMom = bAutoRotateMom;
    ++State->Round.RoundNumber;
    RoundStartedAt = State->GetServerWorldTimeSeconds();
    HuntStartedAt = 0.0;
    RefreshHiderCount();
    SetPhase(EHousePhase::Glance, GlanceSeconds);
}

void AHouseGameMode::RequestSetMom(AHouseController* Requester, int32 TargetPlayerId)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }

    AHouseController* CurrentMom = ResolveSeeker();
    if (Requester != Host.Get() && Requester != CurrentMom)
    {
        return;
    }

    AHouseController* Target = nullptr;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (AHouseController* Player = Cast<AHouseController>(It->Get()))
        {
            const AHousePlayerState* PlayerState = Player->GetPlayerState<AHousePlayerState>();
            if (PlayerState && PlayerState->GetPlayerId() == TargetPlayerId)
            {
                Target = Player;
                break;
            }
        }
    }

    if (!Target || Target == CurrentMom)
    {
        return;
    }

    SeekerPlayer = Target;
    ApplyLobbyRoles();

    const AHousePlayerState* TargetState = Target->GetPlayerState<AHousePlayerState>();
    const FString TargetName = (TargetState && !TargetState->GetPlayerName().IsEmpty())
        ? TargetState->GetPlayerName()
        : TEXT("A player");
    State->Round.Result = FString::Printf(TEXT("%s is now Mom!"), *TargetName);
    State->ForceNetUpdate();
}

void AHouseGameMode::SetPhase(EHousePhase Phase, float Seconds)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    State->Round.Phase = Phase;
    State->Round.EndsAt = Seconds > 0 ? State->GetServerWorldTimeSeconds() + Seconds : 0;
    State->ForceNetUpdate();
    // Every way out of the Hunt comes through here, so this is the one place chaos starts and stops.
    if (Phase == EHousePhase::Hunt) { State->GetChaos()->BeginHunt(); }
    else { State->GetChaos()->EndHunt(); }
    if (Phase == EHousePhase::Glance || Phase == EHousePhase::Lobby)
    {
        RestoreTimeDilation();
    }
    if (Phase == EHousePhase::Glance)
    {
        for (TActorIterator<AHouseCage> It(GetWorld()); It; ++It)
        {
            It->ResetForNewRound();
        }
        for (TActorIterator<AHouseSpot> It(GetWorld()); It; ++It)
        {
            It->ResetForNewRound();
        }
        HouseMischief::SpawnRound(*GetWorld());
    }
    GetWorldTimerManager().ClearTimer(PhaseTimer);
    GetWorldTimerManager().ClearTimer(CageWinTimer);
    if (Seconds > 0)
    {
        GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, Seconds);
    }

#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home phase %s, %d hiders remaining"),
        *UEnum::GetValueAsString(Phase), State->Round.HidersRemaining);
#endif
}

void AHouseGameMode::PostEvent(const FString& Message, float Duration)
{
    if (AHouseGameState* State = GetGameState<AHouseGameState>())
    {
        State->Round.LastEvent = Message;
        State->Round.LastEventUntil = State->GetServerWorldTimeSeconds() + Duration;
        State->ForceNetUpdate();
    }
}

void AHouseGameMode::AdvancePhase()
{
    switch (GetGameState<AHouseGameState>()->Round.Phase)
    {
    case EHousePhase::Glance:
        SetPhase(EHousePhase::Chaos, ChaosSeconds);
        for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const APlayerController* Player = It->Get();
            AHousePlayerState* PlayerState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
            if (PlayerState && PlayerState->HouseRole == EHouseRole::Waiting)
            {
                PlayerState->HouseRole = EHouseRole::Hider;
                PlayerState->bCaught = false;
                PlayerState->ForceNetUpdate();
            }
        }
        SpawnRole(EHouseRole::Hider, TEXT("Kid"));
        RefreshHiderCount();
        if (GetGameState<AHouseGameState>()->Round.HidersRemaining == 0)
        {
            ReturnToLobby(TEXT("Nobody showed up to do the dishes."));
        }
        break;
    case EHousePhase::Chaos:
        HuntStartedAt = GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds();
        SetPhase(EHousePhase::Hunt, HuntSeconds);
        SpawnRole(EHouseRole::Seeker, TEXT("Mom"));
        {
            AHouseController* ActiveMom = ResolveSeeker();
            if (!ActiveMom || !ActiveMom->GetPawn())
            {
                ReturnToLobby(TEXT("Mom got stuck in traffic."));
            }
        }
        break;
    case EHousePhase::Hunt:
        if (!GetWorldTimerManager().IsTimerActive(CageWinTimer))
        {
            Finish(TEXT("KIDS WIN! Mom forgot why she walked into the room."), false);
        }
        break;
    case EHousePhase::Results:
        ReturnToLobby(FString());
        break;
    default:
        break;
    }
}

void AHouseGameMode::SpawnRole(EHouseRole SpawnHouseRole, FName StartTag)
{
    TArray<APlayerStart*> Starts;
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        if (It->PlayerStartTag == StartTag)
        {
            Starts.Add(*It);
        }
    }
    Starts.Sort([](const APlayerStart& A, const APlayerStart& B) { return A.GetName() < B.GetName(); });

    int32 Index = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* Player = It->Get();
        AHousePlayerState* State = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
        if (!State || State->HouseRole != SpawnHouseRole || State->bCaught)
        {
            continue;
        }
        if (Starts.IsValidIndex(Index))
        {
            RestartPlayerAtPlayerStart(Player, Starts[Index++]);
        }
        if (!Player->GetPawn())
        {
            State->HouseRole = EHouseRole::Waiting;
            State->ForceNetUpdate();
        }
    }
}

void AHouseGameMode::SpawnLateJoiner(AHouseController* Player)
{
    AHousePlayerState* State = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!State || State->HouseRole != EHouseRole::Hider)
    {
        return;
    }

    TArray<APlayerStart*> Starts;
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        if (It->PlayerStartTag == TEXT("Kid"))
        {
            Starts.Add(*It);
        }
    }

    FVector SeekerLocation = FVector::ZeroVector;
    bool bHasSeeker = false;
    for (TActorIterator<AHouseSeeker> It(GetWorld()); It; ++It)
    {
        SeekerLocation = It->GetActorLocation();
        bHasSeeker = true;
        break;
    }
    if (!bHasSeeker)
    {
        for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
        {
            if (It->PlayerStartTag == TEXT("Mom"))
            {
                SeekerLocation = It->GetActorLocation();
                bHasSeeker = true;
                break;
            }
        }
    }

    if (bHasSeeker)
    {
        Starts.Sort([SeekerLocation](const APlayerStart& A, const APlayerStart& B)
        {
            return FVector::DistSquared(A.GetActorLocation(), SeekerLocation) >
                FVector::DistSquared(B.GetActorLocation(), SeekerLocation);
        });
    }
    else
    {
        Starts.Sort([](const APlayerStart& A, const APlayerStart& B) { return A.GetName() < B.GetName(); });
    }

    if (!Starts.IsEmpty())
    {
        RestartPlayerAtPlayerStart(Player, Starts[0]);
    }
    if (!Player->GetPawn())
    {
        State->HouseRole = EHouseRole::Waiting;
        State->ForceNetUpdate();
        return;
    }

    State->bCaught = false;
    RefreshHiderCount();
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home late join: %s entered as a kid"), *State->GetPlayerName());
#endif
}

bool AHouseGameMode::Catch(AHouseHider* Hider, const FVector* KnockbackImpulse)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase != EHousePhase::Hunt || !IsValid(Hider))
    {
        return false;
    }
    APlayerController* Player = Cast<APlayerController>(Hider->GetController());
    AHousePlayerState* PlayerState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!PlayerState || PlayerState->HouseRole != EHouseRole::Hider || !Hider->KnockDown(KnockbackImpulse))
    {
        return false;
    }

    if (AHouseController* MomCtrl = ResolveSeeker())
    {
        if (AHousePlayerState* MomPS = MomCtrl->GetPlayerState<AHousePlayerState>())
        {
            ++MomPS->SlipperBonks;
            if (MomPS->FirstBonkSeconds < 0.f)
            {
                const double Origin = HuntStartedAt > 0.0 ? HuntStartedAt : RoundStartedAt;
                MomPS->FirstBonkSeconds = FMath::Max(0.f, static_cast<float>(State->GetServerWorldTimeSeconds() - Origin));
            }
            MomPS->ForceNetUpdate();
        }
    }

    const FString KidName = PlayerState->GetPlayerName().IsEmpty() ? TEXT("A KID") : PlayerState->GetPlayerName().ToUpper();
    PostEvent(KidName + TEXT(" IS BONKED! MOM HAS 20 SECONDS TO GET TO THE PLAYPEN."));
    return true;
}

bool AHouseGameMode::CatchFromSpot(AHouseHider* Hider, AHouseSpot& Spot, bool bFromSlipper)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase != EHousePhase::Hunt || !IsValid(Hider))
    {
        return false;
    }
    APlayerController* Player = Cast<APlayerController>(Hider->GetController());
    AHousePlayerState* PlayerState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!PlayerState || PlayerState->HouseRole != EHouseRole::Hider || !Hider->FlushFromSpot(Spot, bFromSlipper))
    {
        return false;
    }

    if (AHouseController* MomCtrl = ResolveSeeker())
    {
        if (AHousePlayerState* MomPS = MomCtrl->GetPlayerState<AHousePlayerState>())
        {
            ++MomPS->SlipperBonks;
            if (MomPS->FirstBonkSeconds < 0.f)
            {
                const double Origin = HuntStartedAt > 0.0 ? HuntStartedAt : RoundStartedAt;
                MomPS->FirstBonkSeconds = FMath::Max(0.f, static_cast<float>(State->GetServerWorldTimeSeconds() - Origin));
            }
            MomPS->ForceNetUpdate();
        }
    }

    const FString KidName = PlayerState->GetPlayerName().IsEmpty() ? TEXT("A KID") : PlayerState->GetPlayerName().ToUpper();
    const FString SpotLabel = Spot.SpotName.IsEmpty() ? TEXT("A HIDING SPOT") : Spot.SpotName.ToUpper();
    PostEvent(FString::Printf(TEXT("BUSTED! %s WAS HIDING IN %s!"), *KidName, *SpotLabel), 3.2f);
    return true;
}

void AHouseGameMode::UpdateCageScore()
{
    RefreshHiderCount();
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State->Round.Phase == EHousePhase::Hunt && State->Round.HidersRemaining == 0)
    {
        if (!GetWorldTimerManager().IsTimerActive(CageWinTimer))
        {
            GetWorldTimerManager().SetTimer(CageWinTimer, this, &ThisClass::FinishCageWin,
                HousePlaypenTiming::Place + .18f);
        }
    }
}

void AHouseGameMode::FinishCageWin()
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State->Round.HidersRemaining == 0)
    {
        Finish(TEXT("MOM WINS! Every baby is in the time-out playpen."), true);
    }
    else if (State->GetServerWorldTimeSeconds() >= State->Round.EndsAt)
    {
        Finish(TEXT("KIDS WIN! Mom forgot why she walked into the room."), false);
    }
}

void AHouseGameMode::RefreshHiderCount(const AController* Leaving)
{
    int32 Remaining = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Player = It->Get();
        const AHousePlayerState* State = Player && Player != Leaving ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
        Remaining += State && State->HouseRole == EHouseRole::Hider && !State->bCaught ? 1 : 0;
    }
    AHouseGameState* State = GetGameState<AHouseGameState>();
    State->Round.HidersRemaining = Remaining;
    State->ForceNetUpdate();
}

void AHouseGameMode::Despawn(APlayerController* Player)
{
    if (APawn* Pawn = Player->GetPawn())
    {
        Player->ClientEnableNetworkVoice(false);
        Player->UnPossess();
        Pawn->Destroy();
    }
}

void AHouseGameMode::Finish(const FString& Result, bool bMomWon)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase == EHousePhase::Results)
    {
        return;
    }

    const double ServerNow = State->GetServerWorldTimeSeconds();
    const double Origin = HuntStartedAt > 0.0 ? HuntStartedAt : RoundStartedAt;
    State->Round.Result = Result;
    State->Round.bMomWon = bMomWon;
    State->Round.RoundDurationSeconds = Origin > 0.0 ? FMath::Max(1, FMath::RoundToInt(ServerNow - Origin)) : 1;
    State->Round.ClimaxBanner = bMomWon ? TEXT("ALL CAUGHT!") : TEXT("TIME'S UP!");
    State->Round.ResultsStartedAt = ServerNow;
    bAutoReturnPaused = false;
    State->Round.bAutoReturnPaused = false;
    State->Round.bAutoRotateMom = bAutoRotateMom;
    State->Round.LastEvent.Reset();
    State->Round.LastEventUntil = 0.0;
    RemainingAutoReturnSeconds = ResultsSeconds;
    BuildRoundEndSummary(State->Round, bMomWon);
    CleanupGameplayActorsForRoundEnd(false);

    if (bMomWon)
    {
        ++State->Round.MomWins;
    }
    else
    {
        ++State->Round.KidsWins;
    }

    SetPhase(EHousePhase::Results, ResultsSeconds);
    bClimaxActive = true;
    SetActorTickEnabled(true);
    bClimaxPawnsDespawned = false;
    ClimaxStartedRealTime = GetWorld()->GetRealTimeSeconds();
    UGameplayStatics::SetGlobalTimeDilation(this, HouseRoundEndTiming::ClimaxMinDilation);
}

void AHouseGameMode::RestoreTimeDilation()
{
    bClimaxActive = false;
    SetActorTickEnabled(false);
    if (UWorld* World = GetWorld())
    {
        UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
    }
}

void AHouseGameMode::ResetAllPlayerRoundStats()
{
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (const APlayerController* Player = It->Get())
        {
            if (AHousePlayerState* PS = Player->GetPlayerState<AHousePlayerState>())
            {
                PS->ResetRoundStats();
            }
        }
    }
}

void AHouseGameMode::CleanupGameplayActorsForRoundEnd(bool bDespawnPawns)
{
    HouseMischief::ClearRound(*GetWorld());
    for (TActorIterator<AHouseCage> It(GetWorld()); It; ++It)
    {
        It->ResetForNewRound();
    }
    for (TActorIterator<AHouseSpot> It(GetWorld()); It; ++It)
    {
        It->ResetForNewRound();
    }
    for (TActorIterator<AHouseSeeker> It(GetWorld()); It; ++It)
    {
        It->CarriedKid = nullptr;
        It->StunnedUntil = 0.0;
        It->CheckBusyUntil = 0.0;
        It->LegoHopUntil = 0.0;
        GetWorldTimerManager().ClearAllTimersForObject(*It);
        if (It->GetCharacterMovement())
        {
            It->GetCharacterMovement()->StopMovementImmediately();
        }
    }
    for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It)
    {
        GetWorldTimerManager().ClearAllTimersForObject(*It);
        It->HideSpot = nullptr;
        It->ClearDust();
        if (It->GetCharacterMovement())
        {
            It->GetCharacterMovement()->StopMovementImmediately();
        }
    }
    if (bDespawnPawns)
    {
        for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            if (APlayerController* Player = It->Get())
            {
                Despawn(Player);
            }
        }
    }
}

void AHouseGameMode::BuildRoundEndSummary(FHouseRound& OutRound, bool bMomWon) const
{
    OutRound.RosterSummary.Reset();
    OutRound.Awards.Reset();

    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }

    TArray<const AHousePlayerState*> Players;
    for (APlayerState* BasePS : State->PlayerArray)
    {
        if (const AHousePlayerState* HPS = Cast<AHousePlayerState>(BasePS))
        {
            Players.Add(HPS);
        }
    }

    Players.Sort([](const AHousePlayerState& A, const AHousePlayerState& B)
    {
        if (A.HouseRole != B.HouseRole)
        {
            if (A.HouseRole == EHouseRole::Seeker) return true;
            if (B.HouseRole == EHouseRole::Seeker) return false;
            if (A.HouseRole == EHouseRole::Hider) return true;
            if (B.HouseRole == EHouseRole::Hider) return false;
        }
        if (A.bCaught != B.bCaught)
        {
            return !A.bCaught;
        }
        if (!FMath::IsNearlyEqual(A.TimeSurvivedSeconds, B.TimeSurvivedSeconds, 0.5f))
        {
            return A.TimeSurvivedSeconds > B.TimeSurvivedSeconds;
        }
        return A.GetPlayerName() < B.GetPlayerName();
    });

    auto SafeName = [](const AHousePlayerState* PS) -> FString
    {
        if (!PS || PS->GetPlayerName().IsEmpty())
        {
            return PS && PS->HouseRole == EHouseRole::Seeker ? TEXT("Mom") : TEXT("Kid");
        }
        return PS->GetPlayerName();
    };

    const AHousePlayerState* MomPS = nullptr;
    const AHousePlayerState* TopRescuer = nullptr;
    const AHousePlayerState* TopGhost = nullptr;
    const AHousePlayerState* TopChaos = nullptr;
    const AHousePlayerState* TopNostrils = nullptr;
    const AHousePlayerState* TopSurvivor = nullptr;
    float BestGhostScore = 0.f;

    for (const AHousePlayerState* PS : Players)
    {
        FHousePlayerSummary Entry;
        Entry.PlayerId = PS->GetPlayerId();
        Entry.PlayerName = SafeName(PS);
        Entry.ColorIndex = PS->ColorIndex;
        Entry.Role = PS->HouseRole;
        Entry.bDetained = PS->bCaught;
        Entry.SlipperBonks = PS->SlipperBonks;
        Entry.KidsRescued = PS->KidsRescued;
        Entry.PropsYeeted = PS->PropsYeeted;
        Entry.SneezesSuppressed = PS->SneezesSuppressed;
        Entry.SecondsSurvived = FMath::RoundToInt(PS->TimeSurvivedSeconds);
        Entry.SecondsHidden = FMath::RoundToInt(PS->TimeHiddenSeconds);
        OutRound.RosterSummary.Add(MoveTemp(Entry));

        if (PS->HouseRole == EHouseRole::Seeker)
        {
            MomPS = PS;
        }
        else if (PS->HouseRole == EHouseRole::Hider)
        {
            if (PS->KidsRescued > 0 && (!TopRescuer || PS->KidsRescued > TopRescuer->KidsRescued))
            {
                TopRescuer = PS;
            }
            const float GhostScore = PS->TimeHiddenSeconds * 2.0f + PS->TimeSurvivedSeconds;
            if ((PS->TimeHiddenSeconds >= 5.f || PS->TimeSurvivedSeconds >= 15.f) &&
                (!TopGhost || GhostScore > BestGhostScore))
            {
                TopGhost = PS;
                BestGhostScore = GhostScore;
            }
            if (PS->PropsYeeted > 0 && (!TopChaos || PS->PropsYeeted > TopChaos->PropsYeeted))
            {
                TopChaos = PS;
            }
            if (PS->SneezesSuppressed > 0 && (!TopNostrils || PS->SneezesSuppressed > TopNostrils->SneezesSuppressed))
            {
                TopNostrils = PS;
            }
            if (!TopSurvivor || (!PS->bCaught && TopSurvivor->bCaught) ||
                (PS->bCaught == TopSurvivor->bCaught && PS->TimeSurvivedSeconds > TopSurvivor->TimeSurvivedSeconds))
            {
                TopSurvivor = PS;
            }
        }
    }

    TArray<FHouseAward> Candidates;
    if (MomPS && MomPS->SlipperBonks > 0)
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::SlipperSniper;
        Award.Title = TEXT("SLIPPER SNIPER");
        Award.WinnerName = SafeName(MomPS);
        Award.bMomAward = true;
        if (MomPS->FirstBonkSeconds >= 0.f)
        {
            Award.StatLine = FString::Printf(TEXT("%d %s · 1st in %ds"),
                MomPS->SlipperBonks, MomPS->SlipperBonks == 1 ? TEXT("Bonk") : TEXT("Bonks"),
                FMath::RoundToInt(MomPS->FirstBonkSeconds));
        }
        else
        {
            Award.StatLine = FString::Printf(TEXT("%d %s"),
                MomPS->SlipperBonks, MomPS->SlipperBonks == 1 ? TEXT("Bonk") : TEXT("Bonks"));
        }
        Candidates.Add(MoveTemp(Award));
    }
    if (TopRescuer)
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::MasterJailbreaker;
        Award.Title = TEXT("MASTER JAILBREAKER");
        Award.WinnerName = SafeName(TopRescuer);
        Award.StatLine = FString::Printf(TEXT("%d %s Freed"),
            TopRescuer->KidsRescued, TopRescuer->KidsRescued == 1 ? TEXT("Kid") : TEXT("Kids"));
        Candidates.Add(MoveTemp(Award));
    }
    if (TopGhost)
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::GhostOfLivingRoom;
        Award.Title = TEXT("GHOST OF THE LIVING ROOM");
        Award.WinnerName = SafeName(TopGhost);
        if (TopGhost->TimeHiddenSeconds >= 5.f)
        {
            Award.StatLine = FString::Printf(TEXT("Hidden %ds"), FMath::RoundToInt(TopGhost->TimeHiddenSeconds));
        }
        else
        {
            const int32 Surv = FMath::RoundToInt(TopGhost->TimeSurvivedSeconds);
            Award.StatLine = FString::Printf(TEXT("Survived %d:%02d"), Surv / 60, Surv % 60);
        }
        Candidates.Add(MoveTemp(Award));
    }
    if (TopChaos)
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::AgentOfChaos;
        Award.Title = TEXT("AGENT OF CHAOS");
        Award.WinnerName = SafeName(TopChaos);
        Award.StatLine = FString::Printf(TEXT("%d %s Yeeted"),
            TopChaos->PropsYeeted, TopChaos->PropsYeeted == 1 ? TEXT("Prop") : TEXT("Props"));
        Candidates.Add(MoveTemp(Award));
    }
    if (TopNostrils)
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::IronNostrils;
        Award.Title = TEXT("IRON NOSTRILS");
        Award.WinnerName = SafeName(TopNostrils);
        Award.StatLine = FString::Printf(TEXT("%d %s Held"),
            TopNostrils->SneezesSuppressed, TopNostrils->SneezesSuppressed == 1 ? TEXT("Sneeze") : TEXT("Sneezes"));
        Candidates.Add(MoveTemp(Award));
    }

    if (Candidates.Num() > 3)
    {
        const int32 LeadIdx = Candidates.IndexOfByPredicate([bMomWon](const FHouseAward& Item)
        {
            return Item.bMomAward == bMomWon;
        });
        if (LeadIdx > 0)
        {
            Swap(Candidates[0], Candidates[LeadIdx]);
        }
        Candidates.SetNum(3);
    }

    auto HasAwardId = [&Candidates](EHouseAwardId Id)
    {
        return Candidates.ContainsByPredicate([Id](const FHouseAward& Item) { return Item.Id == Id; });
    };

    if (Candidates.Num() < 2 && bMomWon && MomPS && !HasAwardId(EHouseAwardId::SpeedySweeper))
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::SpeedySweeper;
        Award.Title = TEXT("SPEEDY SWEEPER");
        Award.WinnerName = SafeName(MomPS);
        Award.StatLine = FString::Printf(TEXT("Cleared in %d:%02d"), OutRound.RoundDurationSeconds / 60, OutRound.RoundDurationSeconds % 60);
        Award.bMomAward = true;
        Candidates.Add(MoveTemp(Award));
    }
    if (Candidates.Num() < 2 && !bMomWon && TopSurvivor && !HasAwardId(EHouseAwardId::LastKidStanding))
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::LastKidStanding;
        Award.Title = TopSurvivor->bCaught ? TEXT("BRAVEST TROUBLEMAKER") : TEXT("LAST KID STANDING");
        Award.WinnerName = SafeName(TopSurvivor);
        Award.StatLine = TopSurvivor->bCaught ? TEXT("Fought Till the End") : TEXT("Escaped Mom");
        Candidates.Add(MoveTemp(Award));
    }
    if (Candidates.Num() < 2)
    {
        const AHousePlayerState* MvpPS = bMomWon ? (MomPS ? MomPS : TopSurvivor) : (TopSurvivor ? TopSurvivor : MomPS);
        if (MvpPS)
        {
            FHouseAward Award;
            Award.Id = EHouseAwardId::HouseMvp;
            Award.Title = TEXT("HOUSE MVP");
            Award.WinnerName = SafeName(MvpPS);
            Award.StatLine = bMomWon ? TEXT("Bedtime Enforced") : TEXT("Living Room Legend");
            Award.bMomAward = (MvpPS->HouseRole == EHouseRole::Seeker);
            Candidates.Add(MoveTemp(Award));
        }
    }

    OutRound.Awards = MoveTemp(Candidates);
}

void AHouseGameMode::RotateSeekerForNextRound()
{
    TArray<AHouseController*> Controllers;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (AHouseController* Player = Cast<AHouseController>(It->Get()))
        {
            if (Player->GetPlayerState<AHousePlayerState>())
            {
                Controllers.Add(Player);
            }
        }
    }
    if (Controllers.Num() < 2)
    {
        return;
    }
    Controllers.Sort([](const AHouseController& A, const AHouseController& B)
    {
        const APlayerState* PSA = A.GetPlayerState<APlayerState>();
        const APlayerState* PSB = B.GetPlayerState<APlayerState>();
        return (PSA ? PSA->GetPlayerId() : 0) < (PSB ? PSB->GetPlayerId() : 0);
    });
    AHouseController* CurrentMom = ResolveSeeker();
    const int32 CurrentIdx = Controllers.IndexOfByKey(CurrentMom);
    const int32 NextIdx = CurrentIdx == INDEX_NONE ? 0 : (CurrentIdx + 1) % Controllers.Num();
    SeekerPlayer = Controllers[NextIdx];
}

void AHouseGameMode::RequestPlayAgain(AHouseController* Requester)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Results)
    {
        return;
    }

    RestoreTimeDilation();
    GetWorldTimerManager().ClearTimer(PhaseTimer);
    GetWorldTimerManager().ClearTimer(CageWinTimer);
    CleanupGameplayActorsForRoundEnd(true);

    for (TActorIterator<AHouseProp> It(GetWorld()); It; ++It)
    {
        It->ResetProp();
    }

    if (GetNumPlayers() < 2)
    {
        ReturnToLobby(TEXT("Mom needs at least 1 kid to ground before starting."));
        return;
    }

    if (bAutoRotateMom)
    {
        RotateSeekerForNextRound();
    }
    ApplyLobbyRoles();
    ResetAllPlayerRoundStats();
    State->Round.Result.Reset();
    State->Round.LastEvent.Reset();
    State->Round.LastEventUntil = 0.0;
    State->Round.ClimaxBanner.Reset();
    State->Round.Awards.Reset();
    State->Round.RosterSummary.Reset();
    State->Round.bMomWon = false;
    State->Round.RoundDurationSeconds = 0;
    State->Round.bAutoReturnPaused = false;
    State->Round.bAutoRotateMom = bAutoRotateMom;
    ++State->Round.RoundNumber;
    RoundStartedAt = State->GetServerWorldTimeSeconds();
    HuntStartedAt = 0.0;
    RefreshHiderCount();
    SetPhase(EHousePhase::Glance, GlanceSeconds);
}

void AHouseGameMode::RequestReturnToLobby(AHouseController* Requester)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Results)
    {
        return;
    }
    ReturnToLobby(FString());
}

void AHouseGameMode::RequestToggleAutoRotateMom(AHouseController* Requester)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Results)
    {
        return;
    }
    bAutoRotateMom = !bAutoRotateMom;
    State->Round.bAutoRotateMom = bAutoRotateMom;
    State->ForceNetUpdate();
}

void AHouseGameMode::RequestToggleAutoReturn(AHouseController* Requester)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Results)
    {
        return;
    }

    bAutoReturnPaused = !bAutoReturnPaused;
    if (bAutoReturnPaused)
    {
        RemainingAutoReturnSeconds = State->Round.EndsAt > 0.0
            ? FMath::Max(1.f, static_cast<float>(State->Round.EndsAt - State->GetServerWorldTimeSeconds()))
            : ResultsSeconds;
        GetWorldTimerManager().ClearTimer(PhaseTimer);
        State->Round.EndsAt = 0.0;
        State->Round.bAutoReturnPaused = true;
    }
    else
    {
        const float Duration = FMath::Max(1.f, RemainingAutoReturnSeconds);
        State->Round.EndsAt = State->GetServerWorldTimeSeconds() + Duration;
        State->Round.bAutoReturnPaused = false;
        GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, Duration);
    }
    State->ForceNetUpdate();
}

AHouseController* AHouseGameMode::ResolveSeeker(const AController* Leaving)
{
    if (SeekerPlayer.IsValid() && SeekerPlayer.Get() != Leaving)
    {
        return SeekerPlayer.Get();
    }

    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AHouseController* Player = Cast<AHouseController>(It->Get());
        if (!Player || Player == Leaving)
        {
            continue;
        }
        const AHousePlayerState* State = Player->GetPlayerState<AHousePlayerState>();
        if (State && State->HouseRole == EHouseRole::Seeker)
        {
            SeekerPlayer = Player;
            return Player;
        }
    }

    if (Host.IsValid() && Host.Get() != Leaving)
    {
        SeekerPlayer = Host;
        return Host.Get();
    }

    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AHouseController* Player = Cast<AHouseController>(It->Get());
        if (Player && Player != Leaving)
        {
            SeekerPlayer = Player;
            return Player;
        }
    }

    SeekerPlayer.Reset();
    return nullptr;
}

void AHouseGameMode::ApplyLobbyRoles(const AController* Leaving)
{
    AHouseController* ActiveMom = ResolveSeeker(Leaving);
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AHouseController* Player = Cast<AHouseController>(It->Get());
        if (!Player || Player == Leaving)
        {
            continue;
        }
        if (AHousePlayerState* PlayerState = Player->GetPlayerState<AHousePlayerState>())
        {
            PlayerState->HouseRole = (Player == ActiveMom) ? EHouseRole::Seeker : EHouseRole::Hider;
            PlayerState->bCaught = false;
            PlayerState->ForceNetUpdate();
        }
    }
}

void AHouseGameMode::ReturnToLobby(const FString& Message, const AController* Leaving)
{
    RestoreTimeDilation();
    GetWorldTimerManager().ClearTimer(PhaseTimer);
    GetWorldTimerManager().ClearTimer(CageWinTimer);
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* Player = It->Get())
        {
            if (Player != Leaving)
            {
                Despawn(Player);
            }
        }
    }
    ApplyLobbyRoles(Leaving);
    ResetAllPlayerRoundStats();
    HouseMischief::ClearRound(*GetWorld());

    for (TActorIterator<AHouseProp> It(GetWorld()); It; ++It)
    {
        It->ResetProp();
    }
    for (TActorIterator<AHouseCage> It(GetWorld()); It; ++It)
    {
        It->ResetForNewRound();
    }
    for (TActorIterator<AHouseSpot> It(GetWorld()); It; ++It)
    {
        It->ResetForNewRound();
    }

    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    State->Round.Result = Message;
    State->Round.LastEvent.Reset();
    State->Round.LastEventUntil = 0;
    State->Round.ClimaxBanner.Reset();
    State->Round.bAutoReturnPaused = false;
    State->Round.HidersRemaining = 0;
    bAutoReturnPaused = false;
    SetPhase(EHousePhase::Lobby);
}
