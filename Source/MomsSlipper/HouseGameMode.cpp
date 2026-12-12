#include "HouseGameMode.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHUD.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseSeeker.h"

AHouseGameMode::AHouseGameMode()
{
    GameStateClass = AHouseGameState::StaticClass();
    PlayerStateClass = AHousePlayerState::StaticClass();
    PlayerControllerClass = AHouseController::StaticClass();
    HUDClass = AHouseHUD::StaticClass();

    HiderClass = AHouseHider::StaticClass();
    SeekerClass = AHouseSeeker::StaticClass();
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
        if (Phase == EHousePhase::Glance || Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt)
        {
            ReturnToLobby(TEXT("Mom left the house! Pick a new Mom."), Exiting);
            return;
        }
    }

    if (Phase == EHousePhase::Glance || Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt)
    {
        RefreshHiderCount(Exiting);
        if (State->Round.HidersRemaining == 0 && !GetWorldTimerManager().IsTimerActive(CageWinTimer))
        {
            Finish(TEXT("MOM WINS! The kids fled the country."), true);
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
    State->Round.Result.Reset();
    State->Round.LastEvent.Reset();
    State->Round.LastEventUntil = 0;
    ++State->Round.RoundNumber;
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
    State->Round.Phase = Phase;
    State->Round.EndsAt = Seconds > 0 ? State->GetServerWorldTimeSeconds() + Seconds : 0;
    State->ForceNetUpdate();
    if (Phase == EHousePhase::Glance)
    {
        for (TActorIterator<AHouseCage> It(GetWorld()); It; ++It)
        {
            It->ResetForNewRound();
        }
    }
    GetWorldTimerManager().ClearTimer(PhaseTimer);
    GetWorldTimerManager().ClearTimer(CageWinTimer);
    if (Seconds > 0)
    {
        GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, Seconds);
    }

    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home phase %s, %d hiders remaining"),
        *UEnum::GetValueAsString(Phase), State->Round.HidersRemaining);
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
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home late join: %s entered as a kid"), *State->GetPlayerName());
}

bool AHouseGameMode::Catch(AHouseHider* Hider)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase != EHousePhase::Hunt || !IsValid(Hider))
    {
        return false;
    }
    APlayerController* Player = Cast<APlayerController>(Hider->GetController());
    AHousePlayerState* PlayerState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!PlayerState || PlayerState->HouseRole != EHouseRole::Hider || !Hider->KnockDown())
    {
        return false;
    }

    const FString KidName = PlayerState->GetPlayerName().IsEmpty() ? TEXT("A KID") : PlayerState->GetPlayerName().ToUpper();
    PostEvent(KidName + TEXT(" IS BONKED! MOM HAS 20 SECONDS TO GET TO THE PLAYPEN."));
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
    State->Round.Result = Result;
    if (bMomWon)
    {
        ++State->Round.MomWins;
    }
    else
    {
        ++State->Round.KidsWins;
    }
    SetPhase(EHousePhase::Results, 8.f);
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* Player = It->Get())
        {
            Despawn(Player);
        }
    }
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

    for (TActorIterator<AHouseProp> It(GetWorld()); It; ++It)
    {
        It->ResetProp();
    }
    for (TActorIterator<AHouseCage> It(GetWorld()); It; ++It)
    {
        It->ResetForNewRound();
    }

    AHouseGameState* State = GetGameState<AHouseGameState>();
    State->Round.Result = Message;
    State->Round.LastEvent.Reset();
    State->Round.LastEventUntil = 0;
    State->Round.HidersRemaining = 0;
    SetPhase(EHousePhase::Lobby);
}
