#include "HouseGameMode.h"
#include "Algo/Rotate.h"
#include "GameFramework/GameSession.h"
#include "HouseAIController.h"
#include "HouseAchievements.h"
#include "HouseBots.h"
#include "HouseCutscene.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHighlightCapture.h"
#include "HouseHUD.h"
#include "HouseChaosEvents.h"
#include "HouseMatchRules.h"
#include "HouseMischief.h"
#include "HouseModeration.h"
#include "HouseMomGuard.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "HouseVoiceClips.h"
#include "HouseTattletale.h"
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
    TattletaleClass = AHouseTattletale::StaticClass();
    Moderator = CreateDefaultSubobject<UHouseModerator>(TEXT("Moderator"));
    MomGuard = CreateDefaultSubobject<UHouseMomGuard>(TEXT("MomGuard"));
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
    BeginCutscene();
}

void AHouseGameMode::BeginCutscene()
{
    CleanupGameplayActorsForRoundEnd(true, true);
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State && State->Round.Phase == EHousePhase::Results)
    {
        State->Round.CutsceneStartedAt = State->GetServerWorldTimeSeconds();
        SetResultsClock(static_cast<float>(HouseVictory::Settle) + ResultsSeconds);
    }
}

void AHouseGameMode::SetResultsClock(const float Seconds)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (bAutoReturnPaused)
    {
        RemainingAutoReturnSeconds = Seconds;
    }
    else
    {
        State->Round.PhaseEndServerTime = State->GetServerWorldTimeSeconds() + Seconds;
        GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, Seconds);
    }
    State->ForceNetUpdate();
}

void AHouseGameMode::RequestSkipCutscene(AHouseController* Requester)
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State && Requester && (State->Round.Phase == EHousePhase::IntroCutscene || State->Round.Phase == EHousePhase::Results) &&
        State->Round.CutsceneStartedAt > 0.0)
    {
        SkipVoters.Add(Requester);
        CountSkipVotes();
    }
}

void AHouseGameMode::CountSkipVotes(const AController* Leaving)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    const bool bIntro = State->Round.Phase == EHousePhase::IntroCutscene;
    const double SkipTo = bIntro ? HouseIntro::HandOff : HouseVictory::Settle;
    const double Now = State->GetServerWorldTimeSeconds();
    if (State->Round.bCutsceneSkipped || Now - State->Round.CutsceneStartedAt >= SkipTo)
    {
        return;
    }
    int32 Votes = 0, Watching = 0;
    bool bHostAsked = false;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Player = It->Get();
        if (!Player || Player == Leaving)
        {
            continue;
        }
        const bool bAsked = SkipVoters.Contains(Player);
        ++Watching;
        Votes += bAsked ? 1 : 0;
        bHostAsked |= bAsked && Player == Host.Get();
    }
    State->Round.SkipVotes = static_cast<uint8>(Votes);
    if (bHostAsked || Votes >= (bIntro ? HouseIntro::GetVotesNeeded(Watching) : HouseVictory::GetVotesNeeded(Watching)))
    {
        State->Round.bCutsceneSkipped = true;
        State->Round.CutsceneStartedAt = Now - SkipTo;
        if (bIntro)
        {
            GetWorldTimerManager().ClearTimer(StageTimer);
            State->Round.bStageHeld = false;
            constexpr double Left = HouseIntro::End - HouseIntro::HandOff;
            State->Round.PhaseEndServerTime = Now + Left;
            GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, static_cast<float>(Left));
        }
        else
        {
            SetResultsClock(ResultsSeconds);
        }
    }
    State->ForceNetUpdate();
}

void AHouseGameMode::ResetSkipVotes()
{
    FHouseRound& Round = GetGameState<AHouseGameState>()->Round;
    Round.CutsceneStartedAt = 0.0;
    Round.bStageHeld = false;
    Round.bCutsceneSkipped = false;
    Round.SkipVotes = 0;
    SkipVoters.Reset();
    StageAwaits.Reset();
    GetWorldTimerManager().ClearTimer(StageTimer);
}

void AHouseGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    // Each role spawns when its phase begins.
}

void AHouseGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    const UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>();
    const bool bBanned = Instance && Instance->IsBannedFromSession(UniqueId, Address);
    if (bBanned || (Instance && !Instance->CanJoinHostedLobby(Address, Options)))
    {
        ErrorMessage = bBanned ? HouseBanRefusal : HouseJoinCodeRefusal;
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
    const bool bHosting = Player->IsLocalController();
    if (bHosting)
    {
        Host = Player;
        State->bHost = true;
        if (!SeekerPlayer.IsValid())
        {
            SeekerPlayer = Player;
        }
        State->HouseRole = (Player == SeekerPlayer.Get()) ? EHouseRole::Seeker : EHouseRole::Hider;
    }
    else
    {
        State->HouseRole = Phase == EHousePhase::Lobby || Phase == EHousePhase::IntroCutscene || Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt
            ? EHouseRole::Hider : EHouseRole::Waiting;
        State->bCaught = false;
    }
    // Not before they count: the bot that goes may have been the last kid still free.
    MakeRoom(Phase == EHousePhase::Lobby ? HouseBots::FullHouse : HouseBots::MostPlayers);
    State->AssignColor();
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->AddListener(*Player); }
    if (!bHosting && State->HouseRole == EHouseRole::Hider && Phase != EHousePhase::Lobby)
    {
        SpawnLateJoiner(Player);
    }
    State->ForceNetUpdate();
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->UpdateHostedLobbySlots(HouseBots::CountHumans(GetWorld()));
    }
}

void AHouseGameMode::Logout(AController* Exiting)
{
    MomGuard->NotifyLeaving(Exiting);
    if (bClosingHouse)
    {
        Super::Logout(Exiting);
        return;
    }
    const bool bBot = HouseBots::IsBot(Exiting);
    const AHousePlayerState* ExitState = Exiting ? Exiting->GetPlayerState<AHousePlayerState>() : nullptr;
    const bool bExitingMom = (Exiting == SeekerPlayer.Get()) || (ExitState && ExitState->IsMom());
    if (ExitState && !bBot)
    {
        if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->Forget(ExitState->GetPlayerId()); }
        Moderator->NotifyLeaving(*Exiting);
    }

    Super::Logout(Exiting);
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->UpdateHostedLobbySlots(HouseBots::CountHumans(GetWorld(), ExitState));
    }
    const EHousePhase Phase = State->Round.Phase;
    if (const TArray<AHouseAIController*> Bots = GetBots(Exiting); !bBot && !Bots.IsEmpty() && HouseBots::CountHumans(GetWorld(), ExitState) == 0)
    {
        // Bots do not play on by themselves.
        TGuardValue<bool> Closing(bClosingHouse, true);
        for (AHouseAIController* Bot : Bots) { RemoveBot(*Bot); }
        SeekerPlayer.Reset();
        ReturnToLobby(FString(), Exiting);
        return;
    }
    if (StageAwaits.Remove(Exiting) > 0 && StageAwaits.IsEmpty())
    {
        OpenStage();
    }

    if (bExitingMom)
    {
        SeekerPlayer.Reset();
        if (Phase == EHousePhase::Lobby)
        {
            ApplyRolePreference(Exiting);
            if (const AController* NewMom = ResolveSeeker(Exiting))
            {
                const AHousePlayerState* NewMomState = NewMom->GetPlayerState<AHousePlayerState>();
                const FString NewMomName = (NewMomState && !NewMomState->GetPlayerName().IsEmpty())
                    ? NewMomState->GetPlayerName()
                    : TEXT("A player");
                State->Round.Result = TEXT("Mom left. ") + NewMomName + HouseMatch::IsNowMom;
                State->ForceNetUpdate();
            }
            return;
        }
        if (Phase == EHousePhase::Results)
        {
            ResolveSeeker(Exiting);
            CountSkipVotes(Exiting);
            return;
        }
        if (HouseMatch::IsUnderWay(Phase))
        {
            ReturnToLobby(TEXT("Mom left the house! Pick a new Mom."), Exiting);
            return;
        }
    }

    if (Phase == EHousePhase::Results || Phase == EHousePhase::IntroCutscene)
    {
        CountSkipVotes(Exiting);
    }
    if (HouseMatch::IsUnderWay(Phase))
    {
        if (Phase == EHousePhase::Glance) { AdmitWaiting(); }
        RefreshHiderCount(Exiting);
        if (State->Round.HidersRemaining > 0 || GetWorldTimerManager().IsTimerActive(CageWinTimer))
        {
            return;
        }
        // Count every kid still connected: free, caught or turned tattletale. A round only ends in Mom's favour when
        // Mom has actually been hunting and some kid is still around to have lost.
        int32 KidsConnected = 0;
        for (const AController* Player : HouseBots::GetPlayers(*GetWorld(), Exiting))
        {
            const AHousePlayerState* PlayerState = Player->GetPlayerState<AHousePlayerState>();
            KidsConnected += (PlayerState->HouseRole == EHouseRole::Hider || PlayerState->bTattletale) ? 1 : 0;
        }
        if (Phase == EHousePhase::Hunt && KidsConnected > 0)
        {
            EndRound(EHouseEnding::AllCaught);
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
    if (!State || State->HouseRole != EHouseRole::Seeker)
    {
        return HiderClass;
    }
    return State->bTattletale ? TattletaleClass.Get() : SeekerClass.Get();
}

UHouseMatchRules& AHouseGameMode::GetRules()
{
    if (!Rules)
    {
        Rules = UHouseMatchRules::Create(*this, HouseMatch::GetMode(GetWorld()));
    }
    return *Rules;
}

void AHouseGameMode::RequestSetMatchMode(AHouseController* Requester, const EHouseMatchMode Match)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State && Requester && Requester == Host.Get() && static_cast<int32>(Match) < HouseMatch::ModeCount)
    {
        State->SetMatchMode(Match);
    }
}

void AHouseGameMode::RequestSetHouseRules(AHouseController* Requester, const FHouseRulesConfig& Wanted)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State && Requester && Requester == Host.Get())
    {
        State->SetHouseRules(Wanted);
    }
}

void AHouseGameMode::RequestStart(AHouseController* Requester)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }
    if (HouseBots::GetPlayers(*GetWorld()).Num() < 2)
    {
        State->Round.Result = TEXT("Mom needs at least 1 kid to ground before starting.");
        State->ForceNetUpdate();
        return;
    }
    StartRound();
}

void AHouseGameMode::StartRound()
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State->Roles == EHouseRolePreference::Random)
    {
        // Anybody but last round's Mom, as long as that still leaves something to guess.
        TArray<AController*> Hat(HouseBots::GetPlayers(*GetWorld()));
        if (Hat.Num() > 2) { Hat.Remove(SeekerPlayer.Get()); }
        SeekerPlayer = Hat[FMath::RandHelper(Hat.Num())];
    }
    ApplyLobbyRoles();
    ResetAllPlayerRoundStats();
    State->Round.Result.Reset();
    State->ClearNews();
    State->Round.ClimaxBanner.Reset();
    State->Round.Subtitle.Reset();
    State->Round.CookiesStolen = State->Round.StolenSnacks = State->Round.TargetSnacks = 0;
    State->Round.Awards.Reset();
    State->Round.bMomWon = false;
    State->Round.RoundDurationSeconds = 0;
    State->Round.bAutoReturnPaused = false;
    State->Round.bAutoRotateMom = bAutoRotateMom;
    ++State->Round.RoundNumber;
    if (UHouseHighlightCaptureSubsystem* Fridge = UHouseHighlightCaptureSubsystem::Get(GetWorld())) { Fridge->StartNewRound(); }
    RoundStartedAt = State->GetServerWorldTimeSeconds();
    HuntStartedAt = 0.0;
    RefreshHiderCount();
    ResetSkipVotes();
    if (State->Intro != EHouseIntro::Off)
    {
        BeginIntro(State->Intro);
        return;
    }
    State->Round.RosterSummary.Reset();
    SetPhase(EHousePhase::Glance, GlanceSeconds);
}

void AHouseGameMode::BeginIntro(const EHouseIntro Intro)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    AdmitWaiting();
    // The roles and colours travel in the same packet as the phase, so nobody can cast it wrong.
    State->Round.RosterSummary.Reset();
    for (const APlayerState* Each : State->PlayerArray)
    {
        if (const AHousePlayerState* Member = Cast<AHousePlayerState>(Each)) { State->Round.RosterSummary.Add(Member->Summarize()); }
    }
    StageHeldAt = State->GetServerWorldTimeSeconds();
    State->Round.CutsceneStartedAt = StageHeldAt - HouseIntro::GetStart(Intro);
    State->Round.bStageHeld = true;
    SetPhase(EHousePhase::IntroCutscene);
    SpawnKids();
    if (State->Round.Phase != EHousePhase::IntroCutscene)
    {
        return;
    }
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (It->IsValid() && !It->Get()->IsLocalController()) { StageAwaits.Add(It->Get()); }
    }
    if (StageAwaits.IsEmpty())
    {
        OpenStage();
    }
    else
    {
        GetWorldTimerManager().SetTimer(StageTimer, this, &ThisClass::OpenStage, HouseIntro::StageWaitSeconds);
    }
}

void AHouseGameMode::NotifyStageReady(const AHouseController& Player, const int32 RoundNumber)
{
    const FHouseRound& Round = GetGameState<AHouseGameState>()->Round;
    if (Round.bStageHeld && Round.RoundNumber == RoundNumber && StageAwaits.Remove(&Player) > 0 && StageAwaits.IsEmpty())
    {
        OpenStage();
    }
}

void AHouseGameMode::OpenStage()
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State->Round.bStageHeld)
    {
        return;
    }
    float Ping = 0.f;
    for (const APlayerState* Each : State->PlayerArray)
    {
        const AController* Player = Each ? Each->GetOwningController() : nullptr;
        if (Player && !Player->IsLocalController()) { Ping = FMath::Max(Ping, Each->GetPingInMilliseconds()); }
    }
    const double Now = State->GetServerWorldTimeSeconds();
    const double Opens = Now + (Ping > 0.f ? FMath::Clamp(Ping * 0.0005f + 0.05f, 0.05f, 0.25f) : 0.f);
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home intro opens after %.0f ms, %d machines not ready"), (Now - StageHeldAt) * 1000.0, StageAwaits.Num());
#endif
    StageAwaits.Reset();
    GetWorldTimerManager().ClearTimer(StageTimer);
    State->Round.bStageHeld = false;
    State->Round.CutsceneStartedAt = Opens - HouseIntro::GetStart(State->Intro);
    State->Round.PhaseStartServerTime = Opens;
    State->Round.PhaseEndServerTime = State->Round.CutsceneStartedAt + HouseIntro::End;
    GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, static_cast<float>(State->Round.PhaseEndServerTime - Now));
    State->ForceNetUpdate();
}

void AHouseGameMode::AdmitWaiting()
{
    for (const AController* Player : HouseBots::GetPlayers(*GetWorld()))
    {
        AHousePlayerState* PlayerState = Player->GetPlayerState<AHousePlayerState>();
        if (PlayerState->HouseRole == EHouseRole::Waiting)
        {
            PlayerState->HouseRole = EHouseRole::Hider;
            PlayerState->bCaught = false;
            PlayerState->ForceNetUpdate();
        }
    }
}

void AHouseGameMode::SpawnKids()
{
    AdmitWaiting();
    SpawnRole(EHouseRole::Hider, TEXT("Kid"));
    RefreshHiderCount();
    if (GetGameState<AHouseGameState>()->Round.HidersRemaining == 0)
    {
        ReturnToLobby(TEXT("Nobody showed up to do the dishes."));
    }
}

void AHouseGameMode::RequestSetMom(AHouseController* Requester, int32 TargetPlayerId)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }

    const AController* CurrentMom = ResolveSeeker();
    if (Requester != Host.Get() && Requester != CurrentMom)
    {
        return;
    }

    AController* Target = nullptr;
    for (AController* Player : HouseBots::GetPlayers(*GetWorld()))
    {
        if (Player->GetPlayerState<AHousePlayerState>()->GetPlayerId() == TargetPlayerId) { Target = Player; }
    }

    if (!Target || Target == CurrentMom)
    {
        return;
    }

    SeekerPlayer = Target;
    State->Roles = EHouseRolePreference::HandPicked;
    ApplyLobbyRoles();

    const AHousePlayerState* TargetState = Target->GetPlayerState<AHousePlayerState>();
    const FString TargetName = (TargetState && !TargetState->GetPlayerName().IsEmpty())
        ? TargetState->GetPlayerName()
        : TEXT("A player");
    State->Round.Result = TargetName + HouseMatch::IsNowMom;
    State->ForceNetUpdate();
}

void AHouseGameMode::SetPhase(EHousePhase Phase, float Seconds)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    // Whoever is Mom has her back before anything else happens to her.
    if (Phase != EHousePhase::Hunt) { MomGuard->Stop(); }
    State->Round.Phase = Phase;
    State->Round.PhaseStartServerTime = State->GetServerWorldTimeSeconds();
    State->Round.PhaseEndServerTime = Seconds > 0 ? State->Round.PhaseStartServerTime + Seconds : 0;
    State->ForceNetUpdate();
    // Every way out of the Hunt comes through here, so this is the one place chaos starts and stops.
    if (Phase == EHousePhase::Hunt) { State->GetChaos()->BeginHunt(); }
    else { State->GetChaos()->EndHunt(); }
    const bool bOpening = Phase == EHousePhase::IntroCutscene || Phase == EHousePhase::Glance;
    if (bOpening || Phase == EHousePhase::Lobby)
    {
        RestoreTimeDilation();
    }
    if (bOpening)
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
        Rules = UHouseMatchRules::Create(*this, State->MatchMode);
        Rules->BeginRound();
    }
    else if (Phase == EHousePhase::Hunt)
    {
        GetRules().BeginHunt();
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

float AHouseGameMode::GetHuntSeconds() const
{
    const FHouseRulesConfig& House = GetGameState<AHouseGameState>()->GetHouseRules();
    return House.IsChanged(EHouseRule::RoundTime) ? House.RoundSeconds : HuntSeconds;
}

void AHouseGameMode::AdvancePhase()
{
    switch (GetGameState<AHouseGameState>()->Round.Phase)
    {
    case EHousePhase::IntroCutscene:
    case EHousePhase::Glance:
        SetPhase(EHousePhase::Chaos, GetRules().GetHeadStart(ChaosSeconds));
        SpawnKids();
        if (GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Chaos)
        {
            for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It) { GetRules().OnKidArrived(**It); }
        }
        break;
    case EHousePhase::Chaos:
        HuntStartedAt = GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds();
        SetPhase(EHousePhase::Hunt, GetHuntSeconds());
        SpawnRole(EHouseRole::Seeker, GetRules().GetMomStart());
        {
            const AController* ActiveMom = ResolveSeeker();
            if (!ActiveMom || !ActiveMom->GetPawn())
            {
                ReturnToLobby(TEXT("Mom got stuck in traffic."));
            }
            else if (AHouseCharacter* Mom = Cast<AHouseCharacter>(ActiveMom->GetPawn()))
            {
                // A moment later, when every machine knows who she is.
                FTimerHandle Arrival;
                GetWorldTimerManager().SetTimer(Arrival, FTimerDelegate::CreateWeakLambda(Mom, [Mom] { Mom->Bark(EHouseVoiceEvent::Mom_Arrives); }), 0.7f, false);
            }
        }
        break;
    case EHousePhase::Hunt:
        if (!GetWorldTimerManager().IsTimerActive(CageWinTimer))
        {
            EndRound(EHouseEnding::TimeUp);
        }
        break;
    case EHousePhase::Results:
        ReturnToLobby(FString());
        break;
    default:
        break;
    }
}

TArray<APlayerStart*> AHouseGameMode::FindStarts(const FName Tag) const
{
    TArray<APlayerStart*> Starts;
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        if (It->PlayerStartTag == Tag) { Starts.Add(*It); }
    }
    Starts.Sort([](const APlayerStart& A, const APlayerStart& B) { return A.GetName() < B.GetName(); });
    return Starts;
}

void AHouseGameMode::EnterAt(AController& Player, const TArray<APlayerStart*>& Starts)
{
    for (const bool bCrowded : {false, true})
    {
        TGuardValue<bool> Squeeze(bSqueezeIn, bCrowded);
        for (APlayerStart* Start : Starts)
        {
            RestartPlayerAtPlayerStart(&Player, Start);
            if (Player.GetPawn())
            {
                return;
            }
        }
    }
}

APawn* AHouseGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
    FActorSpawnParameters Params;
    Params.Instigator = GetInstigator();
    Params.ObjectFlags |= RF_Transient;
    if (bSqueezeIn) { Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn; }
    return GetWorld()->SpawnActor<APawn>(GetDefaultPawnClassForController(NewPlayer), SpawnTransform, Params);
}

void AHouseGameMode::SpawnRole(const EHouseRole SpawnHouseRole, const FName StartTag)
{
    TArray<APlayerStart*> Starts = FindStarts(StartTag);
    for (AController* Player : HouseBots::GetPlayers(*GetWorld()))
    {
        AHousePlayerState* State = Player->GetPlayerState<AHousePlayerState>();
        if (State->HouseRole != SpawnHouseRole || State->bCaught)
        {
            continue;
        }
        if (!Player->GetPawn()) { EnterAt(*Player, Starts); }
        if (!Player->GetPawn())
        {
            State->HouseRole = EHouseRole::Waiting;
            State->ForceNetUpdate();
        }
        if (!Starts.IsEmpty()) { Algo::Rotate(Starts, 1); }
    }
}

void AHouseGameMode::SpawnLateJoiner(AController* Player)
{
    AHousePlayerState* State = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!State || State->HouseRole != EHouseRole::Hider)
    {
        return;
    }

    // Furthest from Mom, or from where she will come in.
    TArray<APlayerStart*> Starts = FindStarts(TEXT("Kid"));
    const TActorIterator<AHouseSeeker> Seeker(GetWorld());
    const TArray<APlayerStart*> FrontDoor = FindStarts(TEXT("Mom"));
    if (Seeker || !FrontDoor.IsEmpty())
    {
        const FVector Threat = Seeker ? Seeker->GetActorLocation() : FrontDoor[0]->GetActorLocation();
        Starts.Sort([&Threat](const APlayerStart& A, const APlayerStart& B)
        {
            return FVector::DistSquared(A.GetActorLocation(), Threat) > FVector::DistSquared(B.GetActorLocation(), Threat);
        });
    }
    EnterAt(*Player, Starts);
    if (!Player->GetPawn())
    {
        State->HouseRole = EHouseRole::Waiting;
        State->ForceNetUpdate();
        return;
    }

    State->bCaught = false;
    RefreshHiderCount();
    if (AHouseHider* Kid = Cast<AHouseHider>(Player->GetPawn()); Kid && Kid->IsInPlay()) { GetRules().OnKidArrived(*Kid); }
#if !UE_BUILD_SHIPPING
    UE_LOG(LogTemp, Display, TEXT("Mom's Coming Home late join: %s entered as a kid"), *State->GetPlayerName());
#endif
}

void AHouseGameMode::CreditBonk(const AHouseSeeker* Catcher)
{
    const AController* Thrower = Catcher ? Catcher->GetController() : ResolveSeeker();
    AHousePlayerState* Player = Thrower ? Thrower->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!Player)
    {
        return;
    }
    ++Player->SlipperBonks;
    if (Player->FirstBonkSeconds < 0.f)
    {
        const double Origin = HuntStartedAt > 0.0 ? HuntStartedAt : RoundStartedAt;
        Player->FirstBonkSeconds = FMath::Max(0.f, static_cast<float>(GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds() - Origin));
    }
    Player->ForceNetUpdate();
}

void AHouseGameMode::BarkBonk(AHouseHider& Hider, const AHouseSeeker* Catcher) const
{
    Hider.Bark(EHouseVoiceEvent::Kid_Bonked);
    if (Catcher) { const_cast<AHouseSeeker*>(Catcher)->Bark(EHouseVoiceEvent::Mom_SlipperBonk); }
}

bool AHouseGameMode::Catch(AHouseHider* Hider, const FVector* KnockbackImpulse, const AHouseSeeker* Catcher)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase != EHousePhase::Hunt || !IsValid(Hider))
    {
        return false;
    }
    const AController* Player = Hider->GetController();
    AHousePlayerState* PlayerState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!PlayerState || PlayerState->HouseRole != EHouseRole::Hider || !Hider->KnockDown(KnockbackImpulse))
    {
        return false;
    }
    ++PlayerState->TimesBusted;

    BarkBonk(*Hider, Catcher);
    CreditBonk(Catcher);
    return true;
}

bool AHouseGameMode::CatchFromSpot(AHouseHider* Hider, AHouseSpot& Spot, bool bFromSlipper, const AHouseSeeker* Catcher)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase != EHousePhase::Hunt || !IsValid(Hider))
    {
        return false;
    }
    const AController* Player = Hider->GetController();
    AHousePlayerState* PlayerState = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!PlayerState || PlayerState->HouseRole != EHouseRole::Hider || !Hider->FlushFromSpot(Spot, bFromSlipper))
    {
        return false;
    }
    ++PlayerState->TimesBusted;
    // Over Mom's shoulder if she stands there, or else from where the kid comes tumbling out to.
    const FVector ToMom = Catcher ? Catcher->GetActorLocation() - Hider->GetActorLocation() : FVector::ZeroVector;
    UHouseHighlightCaptureSubsystem::Report(GetWorld(), Spot.GetBustHighlight(), Hider, Catcher, Spot.GetExitLocation(),
        Catcher && ToMom.Size2D() < HouseHighlightTuning::WidestPair ? FVector(ToMom.RotateAngleAxis(32.0, FVector::UpVector)) : Spot.GetExitLocation() - Spot.GetActorLocation());

    BarkBonk(*Hider, Catcher);
    CreditBonk(Catcher);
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

void AHouseGameMode::NotifyKidCaged(AHouseHider& Kid)
{
    UpdateCageScore();
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State->Round.Phase == EHousePhase::Hunt && State->Round.HidersRemaining > 0)
    {
        GetRules().OnKidCaged(Kid);
    }
}

void AHouseGameMode::TurnIntoTattletale(AController& Player)
{
    AHousePlayerState* State = Player.GetPlayerState<AHousePlayerState>();
    if (!State)
    {
        return;
    }
    Despawn(&Player);
    State->HouseRole = EHouseRole::Seeker;
    State->bTattletale = true;
    State->bCaught = false;
    State->SwitchesSidesAt = 0.0;

    // In through the front door behind Mom. Somebody may be standing there, so the kids' starts come next.
    TArray<APlayerStart*> Starts = FindStarts(TEXT("Mom"));
    Starts.Append(FindStarts(TEXT("Kid")));
    EnterAt(Player, Starts);
    State->ForceNetUpdate();
    RefreshHiderCount();
}

void AHouseGameMode::FinishCageWin()
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State->Round.HidersRemaining == 0)
    {
        EndRound(EHouseEnding::AllCaught);
    }
    else if (State->GetServerWorldTimeSeconds() >= State->Round.PhaseEndServerTime)
    {
        EndRound(EHouseEnding::TimeUp);
    }
}

void AHouseGameMode::RefreshHiderCount(const AController* Leaving)
{
    int32 Remaining = 0;
    for (const AController* Player : HouseBots::GetPlayers(*GetWorld(), Leaving))
    {
        const AHousePlayerState* State = Player->GetPlayerState<AHousePlayerState>();
        Remaining += State->HouseRole == EHouseRole::Hider && !State->bCaught ? 1 : 0;
    }
    AHouseGameState* State = GetGameState<AHouseGameState>();
    State->Round.HidersRemaining = Remaining;
    State->ForceNetUpdate();
}

void AHouseGameMode::Despawn(AController* Player, const bool bKeepVoice)
{
    if (APawn* Pawn = Player->GetPawn())
    {
        if (APlayerController* Person = Cast<APlayerController>(Player); Person && !bKeepVoice) { Person->ClientEnableNetworkVoice(false); }
        Player->UnPossess();
        Pawn->Destroy();
    }
}

void AHouseGameMode::EndRound(const EHouseEnding Ending)
{
    Finish(GetRules().Judge(Ending));
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
void AHouseGameMode::Finish(const FString& Result, const bool bMomWon)
{
    FHouseVerdict Verdict = GetDefault<UHouseMatchRules>()->Judge(bMomWon ? EHouseEnding::AllCaught : EHouseEnding::TimeUp);
    Verdict.Result = Result;
    Finish(Verdict);
}
#endif

void AHouseGameMode::Finish(const FHouseVerdict& Verdict)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || State->Round.Phase == EHousePhase::Results)
    {
        return;
    }

    const double ServerNow = State->GetServerWorldTimeSeconds();
    const double Origin = HuntStartedAt > 0.0 ? HuntStartedAt : RoundStartedAt;
    State->Round.Result = Verdict.Result;
    State->Round.bMomWon = Verdict.bMomWon;
    State->Round.RoundDurationSeconds = Origin > 0.0 ? FMath::Max(1, FMath::RoundToInt(ServerNow - Origin)) : 1;
    State->Round.ClimaxBanner = Verdict.Banner;
    State->Round.Subtitle = Verdict.Subtitle;
    State->Round.ResultsStartedAt = ServerNow;
    ResetSkipVotes();
    bAutoReturnPaused = false;
    State->Round.bAutoReturnPaused = false;
    State->Round.bAutoRotateMom = bAutoRotateMom;
    State->ClearNews();
    RemainingAutoReturnSeconds = ResultsSeconds;
    BuildRoundEndSummary(State->Round, Verdict.bMomWon);
    AwardRoundAchievements(*State, Verdict.bMomWon);
    CleanupGameplayActorsForRoundEnd(false);

    if (Verdict.bMomWon)
    {
        ++State->Round.MomWins;
    }
    else
    {
        ++State->Round.KidsWins;
    }

    SetPhase(EHousePhase::Results, static_cast<float>(HouseVictory::Settle) + ResultsSeconds);
    bClimaxActive = true;
    SetActorTickEnabled(true);
    ClimaxStartedRealTime = GetWorld()->GetRealTimeSeconds();
    UGameplayStatics::SetGlobalTimeDilation(this, HouseRoundEndTiming::ClimaxMinDilation);
}

void AHouseGameMode::AwardRoundAchievements(const AHouseGameState& State, const bool bMomWon) const
{
    int32 Jailbreaks = 0;
    const bool bBots = HouseBots::CountHumans(GetWorld()) < State.PlayerArray.Num();
    for (const APlayerState* Player : State.PlayerArray)
    {
        if (const AHousePlayerState* PS = Cast<AHousePlayerState>(Player)) { Jailbreaks += PS->KidsRescued; }
    }
    for (const APlayerState* Player : State.PlayerArray)
    {
        const AHousePlayerState* PS = Cast<AHousePlayerState>(Player);
        // With bots about, or AI at the keys, a round can be won without lifting a finger. That does not count.
        if (!PS || PS->IsABot() || ((bBots || PS->bWasRelieved) && PS->DistanceWalked < HouseBots::TookPartDistance))
        {
            continue;
        }
        if (PS->IsMom() && bMomWon && State.Round.HidersRemaining == 0)
        {
            HouseAchievements::Award(PS, EHouseAchievement::FirstWinMom);
            if (State.Round.RoundDurationSeconds < HouseAchievements::FlawlessSeconds && Jailbreaks == 0)
            {
                HouseAchievements::Award(PS, EHouseAchievement::FlawlessMom);
            }
        }
        if (PS->HouseRole != EHouseRole::Hider)
        {
            continue;
        }
        if (!bMomWon)
        {
            HouseAchievements::Award(PS, EHouseAchievement::FirstWinKid);
            if (State.MatchMode == EHouseMatchMode::CookieHeist) { HouseAchievements::Award(PS, EHouseAchievement::CookieHeist); }
        }
        if (State.MatchMode == EHouseMatchMode::ToyPropHunt && PS->TimesBusted == 0 && !PS->bCaught)
        {
            HouseAchievements::Award(PS, EHouseAchievement::PropSurvivor);
        }
    }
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
    for (const AController* Player : HouseBots::GetPlayers(*GetWorld())) { Player->GetPlayerState<AHousePlayerState>()->ResetRoundStats(); }
}

void AHouseGameMode::CleanupGameplayActorsForRoundEnd(const bool bDespawnPawns, const bool bKeepVoice)
{
    GetRules().EndRound();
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
        It->TiptoeUntil = 0.0;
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
        for (AController* Player : HouseBots::GetPlayers(*GetWorld())) { Despawn(Player, bKeepVoice); }
    }
}

void AHouseGameMode::BuildRoundEndSummary(FHouseRound& OutRound, bool bMomWon)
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
        if (A.bTattletale != B.bTattletale)
        {
            return B.bTattletale;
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

    const auto SafeName = [](const AHousePlayerState* PS) { return PS->GetSafeName(); };

    const AHousePlayerState* MomPS = nullptr;
    const AHousePlayerState* TopRescuer = nullptr;
    const AHousePlayerState* TopGhost = nullptr;
    const AHousePlayerState* TopChaos = nullptr;
    const AHousePlayerState* TopNostrils = nullptr;
    const AHousePlayerState* TopPelter = nullptr;
    const AHousePlayerState* TopSurvivor = nullptr;
    float BestGhostScore = 0.f;

    for (const AHousePlayerState* PS : Players)
    {
        OutRound.RosterSummary.Add(PS->Summarize());

        if (PS->IsMom())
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
            if (PS->ToyHits > 0 && (!TopPelter || PS->ToyHits > TopPelter->ToyHits))
            {
                TopPelter = PS;
            }
            if (!TopSurvivor || (!PS->bCaught && TopSurvivor->bCaught) ||
                (PS->bCaught == TopSurvivor->bCaught && PS->TimeSurvivedSeconds > TopSurvivor->TimeSurvivedSeconds))
            {
                TopSurvivor = PS;
            }
        }
    }

    TArray<FHouseAward> Candidates;
    GetRules().AddAwards(Players, bMomWon, Candidates);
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
    if (TopPelter)
    {
        FHouseAward Award;
        Award.Id = EHouseAwardId::AnkleBiter;
        Award.Title = TEXT("ANKLE BITER");
        Award.WinnerName = SafeName(TopPelter);
        Award.StatLine = FString::Printf(TEXT("%d %s off Mom"), TopPelter->ToyHits, TopPelter->ToyHits == 1 ? TEXT("Toy") : TEXT("Toys"));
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
            Award.bMomAward = MvpPS->IsMom();
            Candidates.Add(MoveTemp(Award));
        }
    }

    OutRound.Awards = MoveTemp(Candidates);
}

void AHouseGameMode::RotateSeekerForNextRound()
{
    const bool bBotsOnly = GetGameState<AHouseGameState>()->Roles == EHouseRolePreference::HumansAsKids;
    TArray<AController*> Controllers;
    for (AController* Player : HouseBots::GetPlayers(*GetWorld()))
    {
        if (!bBotsOnly || HouseBots::IsBot(Player)) { Controllers.Add(Player); }
    }
    if (Controllers.Num() < 2)
    {
        return;
    }
    Controllers.Sort([](const AController& A, const AController& B)
    {
        const APlayerState* PSA = A.GetPlayerState<APlayerState>();
        const APlayerState* PSB = B.GetPlayerState<APlayerState>();
        return (PSA ? PSA->GetPlayerId() : 0) < (PSB ? PSB->GetPlayerId() : 0);
    });
    AController* CurrentMom = ResolveSeeker();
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
    MakeRoom(HouseBots::FullHouse);

    for (TActorIterator<AHouseProp> It(GetWorld()); It; ++It)
    {
        It->ResetProp();
    }

    if (HouseBots::GetPlayers(*GetWorld()).Num() < 2)
    {
        ReturnToLobby(TEXT("Mom needs at least 1 kid to ground before starting."));
        return;
    }

    if (bAutoRotateMom)
    {
        RotateSeekerForNextRound();
    }
    StartRound();
}

void AHouseGameMode::RequestReturnToLobby(AHouseController* Requester)
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase == EHousePhase::Lobby)
    {
        return;
    }
    // From the pause menu the round is cut short, and everybody is told why.
    ReturnToLobby(State->Round.Phase == EHousePhase::Results ? FString() : FString(TEXT("The host called everybody back to the lobby.")));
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
        RemainingAutoReturnSeconds = State->Round.PhaseEndServerTime > 0.0
            ? FMath::Max(1.f, static_cast<float>(State->Round.PhaseEndServerTime - State->GetServerWorldTimeSeconds()))
            : ResultsSeconds;
        GetWorldTimerManager().ClearTimer(PhaseTimer);
        State->Round.PhaseEndServerTime = 0.0;
        State->Round.bAutoReturnPaused = true;
    }
    else
    {
        const float Duration = FMath::Max(1.f, RemainingAutoReturnSeconds);
        State->Round.PhaseEndServerTime = State->GetServerWorldTimeSeconds() + Duration;
        State->Round.bAutoReturnPaused = false;
        GetWorldTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AdvancePhase, Duration);
    }
    State->ForceNetUpdate();
}

AController* AHouseGameMode::ResolveSeeker(const AController* Leaving)
{
    if (SeekerPlayer.IsValid() && SeekerPlayer.Get() != Leaving)
    {
        return SeekerPlayer.Get();
    }

    const auto Players = HouseBots::GetPlayers(*GetWorld(), Leaving);
    const bool bWantsBot = GetGameState<AHouseGameState>()->Roles == EHouseRolePreference::HumansAsKids;
    AController* const* Next = Players.FindByPredicate([](const AController* Player) { return Player->GetPlayerState<AHousePlayerState>()->IsMom(); });
    if (!Next && bWantsBot) { Next = Players.FindByPredicate([](const AController* Player) { return HouseBots::IsBot(Player); }); }
    if (Next)
    {
        SeekerPlayer = *Next;
        return *Next;
    }

    if (Host.IsValid() && Host.Get() != Leaving)
    {
        SeekerPlayer = Host;
        return Host.Get();
    }

    SeekerPlayer = Players.IsEmpty() ? nullptr : Players[0];
    return SeekerPlayer.Get();
}

void AHouseGameMode::ApplyLobbyRoles(const AController* Leaving)
{
    const AController* ActiveMom = ResolveSeeker(Leaving);
    for (const AController* Player : HouseBots::GetPlayers(*GetWorld(), Leaving))
    {
        AHousePlayerState* PlayerState = Player->GetPlayerState<AHousePlayerState>();
        PlayerState->HouseRole = Player == ActiveMom ? EHouseRole::Seeker : EHouseRole::Hider;
        PlayerState->bTattletale = false;
        PlayerState->SwitchesSidesAt = 0.0;
        PlayerState->bCaught = false;
        PlayerState->ForceNetUpdate();
    }
}

TArray<AHouseAIController*> AHouseGameMode::GetBots(const AController* Leaving) const
{
    TArray<AHouseAIController*> Bots;
    for (AController* Player : HouseBots::GetPlayers(*GetWorld(), Leaving))
    {
        if (AHouseAIController* Bot = Cast<AHouseAIController>(Player)) { Bots.Add(Bot); }
    }
    return Bots;
}

AHouseAIController* AHouseGameMode::AddBot()
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    const bool bNeedsMom = State->Roles == EHouseRolePreference::HumansAsKids && !HouseBots::IsBot(SeekerPlayer.Get());
    const FString Name = bNeedsMom ? FString(HouseBots::MomName) : HouseBots::PickName(*GetWorld());
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    AHouseAIController* Bot = GetWorld()->SpawnActor<AHouseAIController>(Params);
    AHousePlayerState* Member = Bot ? Bot->GetPlayerState<AHousePlayerState>() : nullptr;
    if (!Member)
    {
        return nullptr;
    }
    Member->SetIsABot(true);
    Member->SetPlayerId(GameSession->GetNextPlayerID());
    Member->SetPlayerName(Name);
    Member->AssignColor();
    Member->HouseRole = EHouseRole::Hider;
    ApplyRolePreference();
    return Bot;
}

void AHouseGameMode::RemoveBot(AHouseAIController& Bot)
{
    Despawn(&Bot);
    Bot.Destroy();
}

void AHouseGameMode::MakeRoom(const int32 Limit)
{
    for (int32 Extra = HouseBots::GetPlayers(*GetWorld()).Num() - Limit; Extra > 0; --Extra)
    {
        const TArray<AHouseAIController*> Bots = GetBots();
        if (Bots.IsEmpty())
        {
            return;
        }
        const int32 Kid = Bots.FindLastByPredicate([this](const AHouseAIController* Bot) { return Bot != SeekerPlayer.Get(); });
        if (Kid == INDEX_NONE && HouseMatch::IsUnderWay(GetGameState<AHouseGameState>()->Round.Phase))
        {
            // Without Mom the round would be over.
            return;
        }
        RemoveBot(*Bots[Kid == INDEX_NONE ? 0 : Kid]);
    }
}

void AHouseGameMode::ApplyRolePreference(const AController* Leaving)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }
    if (State->Roles == EHouseRolePreference::HostAsMom)
    {
        SeekerPlayer = Host;
    }
    else if (State->Roles == EHouseRolePreference::HumansAsKids && (!HouseBots::IsBot(SeekerPlayer.Get()) || SeekerPlayer.Get() == Leaving))
    {
        const TArray<AHouseAIController*> Bots = GetBots(Leaving);
        AHouseAIController* const* Rosa = Bots.FindByPredicate([](const AHouseAIController* Bot) { return Bot->GetPlayerState<APlayerState>()->GetPlayerName() == HouseBots::MomName; });
        if (Rosa || !Bots.IsEmpty())
        {
            SeekerPlayer = Rosa ? *Rosa : Bots[0];
            SeekerPlayer->GetPlayerState<APlayerState>()->SetPlayerName(HouseBots::MomName);
        }
        else
        {
            // Without a bot to be Mom, somebody has to.
            State->Roles = EHouseRolePreference::HostAsMom;
            SeekerPlayer = Host;
        }
    }
    ApplyLobbyRoles(Leaving);
    State->ForceNetUpdate();
}

void AHouseGameMode::RequestAddBot(AHouseController* Requester)
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (State && Requester && Requester == Host.Get() && State->Round.Phase == EHousePhase::Lobby &&
        HouseBots::GetPlayers(*GetWorld()).Num() < HouseBots::FullHouse)
    {
        AddBot();
    }
}

void AHouseGameMode::RequestRemoveBot(AHouseController* Requester)
{
    if (const TArray<AHouseAIController*> Bots = GetBots(); !Bots.IsEmpty())
    {
        const int32 Kid = Bots.FindLastByPredicate([this](const AHouseAIController* Bot) { return Bot != SeekerPlayer.Get(); });
        RequestKickBot(Requester, Bots[Kid == INDEX_NONE ? 0 : Kid]->GetPlayerState<APlayerState>()->GetPlayerId());
    }
}

void AHouseGameMode::RequestKickBot(AHouseController* Requester, const int32 PlayerId)
{
    const AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }
    for (AHouseAIController* Bot : GetBots())
    {
        if (Bot->GetPlayerState<APlayerState>()->GetPlayerId() == PlayerId) { RemoveBot(*Bot); }
    }
}

void AHouseGameMode::RequestSetRoles(AHouseController* Requester, const EHouseRolePreference Roles)
{
    AHouseGameState* State = GetGameState<AHouseGameState>();
    if (!State || !Requester || Requester != Host.Get() || State->Round.Phase != EHousePhase::Lobby)
    {
        return;
    }
    State->Roles = Roles;
    State->Round.Result.Reset();
    if (Roles == EHouseRolePreference::HumansAsKids && GetBots().IsEmpty() && HouseBots::GetPlayers(*GetWorld()).Num() < HouseBots::FullHouse)
    {
        AddBot();
    }
    ApplyRolePreference();
}

void AHouseGameMode::ReturnToLobby(const FString& Message, const AController* Leaving)
{
    RestoreTimeDilation();
    MomGuard->Stop();
    GetWorldTimerManager().ClearTimer(PhaseTimer);
    GetWorldTimerManager().ClearTimer(CageWinTimer);
    for (AController* Player : HouseBots::GetPlayers(*GetWorld(), Leaving)) { Despawn(Player); }
    if (bAutoRotateMom && GetGameState<AHouseGameState>() && GetGameState<AHouseGameState>()->Round.Phase == EHousePhase::Results)
    {
        RotateSeekerForNextRound();
    }
    ApplyLobbyRoles(Leaving);
    ResetAllPlayerRoundStats();
    GetRules().EndRound();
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
    State->ClearNews();
    State->Round.ClimaxBanner.Reset();
    State->Round.Subtitle.Reset();
    State->Round.CookiesStolen = State->Round.StolenSnacks = State->Round.TargetSnacks = 0;
    State->Round.bAutoReturnPaused = false;
    State->Round.HidersRemaining = 0;
    ResetSkipVotes();
    bAutoReturnPaused = false;
    SetPhase(EHousePhase::Lobby);
    // Bots stay for as many rounds as there are, but do not hang around the lobby afterwards.
    MakeRoom(0);
    // An AI Mom who has just left would have the last word otherwise.
    if (!Message.IsEmpty()) { State->Round.Result = Message; }
}
