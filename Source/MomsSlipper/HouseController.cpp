#include "HouseController.h"
#include "HouseBindings.h"
#include "HouseCharacter.h"
#include "HouseCookieHeist.h"
#include "HouseMischief.h"
#include "HouseAchievements.h"
#include "HouseChaosEvents.h"
#include "HouseControlSettings.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "HouseCage.h"
#include "HouseGameInstance.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseMatchRules.h"
#include "HouseNannyMonitor.h"
#include "HouseModeration.h"
#include "HouseMomGuard.h"
#include "HouseInputDevice.h"
#include "HouseToast.h"
#include "InputKeyEventArgs.h"
#include "HouseHider.h"
#include "HouseHUD.h"
#include "HouseLobbyWidget.h"
#include "HousePlayerState.h"
#include "HouseRulesConfig.h"
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"
#include "HouseSpectatorCam.h"
#include "HouseSpot.h"
#include "HouseTypes.h"
#include "HouseCutscene.h"
#include "HouseIntroCutsceneDirector.h"
#include "HouseIntroStage.h"
#include "HouseVictoryCutsceneDirector.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
    /** Enough answers to have caught a quick one. */
    constexpr int32 ClockSettledAnswers = 6;
    constexpr double ClockStallSeconds = 0.25;
}

AHouseController::AHouseController()
{
    bAutoManageActiveCameraTarget = false;
    SpectatorCam = CreateDefaultSubobject<UHouseSpectatorCamComponent>(TEXT("SpectatorCam"));
}

void AHouseController::SetupInputComponent()
{
    Super::SetupInputComponent();
    FHouseBindings::Get().OnChanged.RemoveAll(this);
    FHouseBindings::Get().OnChanged.AddUObject(this, &ThisClass::BindKeys);
    BindKeys();
}

void AHouseController::BindKeys()
{
    if (!InputComponent)
    {
        return;
    }
    InputComponent->KeyBindings.Reset();
    const FHouseBindings& Keys = FHouseBindings::Get();
    Keys.Bind(*InputComponent, EHouseAction::Talk, IE_Pressed, this, &ThisClass::StartVoice);
    Keys.Bind(*InputComponent, EHouseAction::Talk, IE_Released, this, &ThisClass::StopVoice);
    Keys.Bind(*InputComponent, EHouseAction::Laugh, IE_Pressed, this, &ThisClass::EmoteLaugh, false);
    Keys.Bind(*InputComponent, EHouseAction::Flop, IE_Pressed, this, &ThisClass::EmoteFlop, false);
    Keys.Bind(*InputComponent, EHouseAction::Dance, IE_Pressed, this, &ThisClass::EmoteDance, false);
    Keys.Bind(*InputComponent, EHouseAction::Spin, IE_Pressed, this, &ThisClass::EmoteSpin, false);
    // The D-pad answers a sneeze or the Lullaby Lock before it plays an emote.
    InputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &ThisClass::PadUp);
    InputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Released, this, &ThisClass::PadUpReleased);
    InputComponent->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &ThisClass::PadRight);
    InputComponent->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &ThisClass::PadDown);
    InputComponent->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &ThisClass::PadLeft);
    for (const FKey& Key : {Keys.GetKey(EHouseAction::SkipScene), FHouseBindings::GetInfo(EHouseAction::SkipScene).Pad})
    {
        // The body may use the same keys, so they are only overheard here.
        InputComponent->BindKey(Key, IE_Pressed, this, &ThisClass::SkipCutscene).bConsumeInput = false;
    }
    // Ahead of every body's own keys, and heard while House Boot Camp is paused.
    for (const FKey& Key : {Keys.GetKey(EHouseAction::Menu), FHouseBindings::GetInfo(EHouseAction::Menu).Pad})
    {
        InputComponent->BindKey(Key, IE_Pressed, this, &ThisClass::MenuKey).bExecuteWhenPaused = true;
    }
}

void AHouseController::SkipCutscene()
{
    if (UHouseCutsceneDirector* Director = UHouseCutsceneDirector::FindPlaying(GetWorld()))
    {
        Director->NoteSkipAsked();
        ServerSkipCutscene();
    }
}

void AHouseController::ServerSkipCutscene_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->RequestSkipCutscene(this); }
}

void AHouseController::MenuKey()
{
    AHouseHUD* Hud = GetHUD<AHouseHUD>();
    if (!Hud)
    {
        return;
    }
    if (Hud->IsPauseOpen())
    {
        Hud->HandlePauseKey();
    }
    else if (AHouseHider* Kid = GetPawn<AHouseHider>(); Kid && AHouseCage::FindActiveFor(*Kid))
    {
        // Backing away from the Lullaby Lock comes first; the menu waits for the next press.
        CancelRescue();
    }
    else
    {
        Hud->OpenPause();
    }
}

EHouseEmote AHouseController::EmoteForKey(const FKey& Key)
{
    constexpr EHouseAction Actions[] = {EHouseAction::Laugh, EHouseAction::Flop, EHouseAction::Dance, EHouseAction::Spin};
    constexpr EHouseEmote Emotes[] = {EHouseEmote::PointAndLaugh, EHouseEmote::FloorFlop, EHouseEmote::VictoryDance, EHouseEmote::SpinTPose};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Actions); ++Index)
    {
        if (!Key.IsGamepadKey() && FHouseBindings::Get().Matches(Actions[Index], Key)) { return Emotes[Index]; }
    }
    return EHouseEmote::None;
}

void AHouseController::EmoteLaugh() { EmoteKey(EHouseEmote::PointAndLaugh); }
void AHouseController::EmoteFlop() { EmoteKey(EHouseEmote::FloorFlop); }
void AHouseController::EmoteDance() { EmoteKey(EHouseEmote::VictoryDance); }
void AHouseController::EmoteSpin() { EmoteKey(EHouseEmote::SpinTPose); }
void AHouseController::PadUp()
{
    if (const AHouseSeeker* Mom = GetPawn<AHouseSeeker>()) { Mom->GetMonitor().PadPress(); }
    else { PadKey(2, EHouseEmote::PointAndLaugh); }
}

void AHouseController::PadUpReleased()
{
    const AHouseSeeker* Mom = GetPawn<AHouseSeeker>();
    if (Mom && Mom->GetMonitor().PadRelease()) { EmoteKey(EHouseEmote::PointAndLaugh); }
}
void AHouseController::PadRight() { PadKey(3, EHouseEmote::FloorFlop); }
void AHouseController::PadDown() { PadKey(0, EHouseEmote::VictoryDance); }
void AHouseController::PadLeft() { PadKey(1, EHouseEmote::SpinTPose); }

void AHouseController::PadKey(const uint8 Cue, const EHouseEmote Emote)
{
    AHouseHider* Kid = GetPawn<AHouseHider>();
    if (!Kid || !Kid->AnswerCue(Cue)) { EmoteKey(Emote); }
}

void AHouseController::EmoteKey(const EHouseEmote Emote)
{
    // The lobby and results screens read these keys themselves, so a typed join code never emotes.
    if (GetPawn())
    {
        RequestEmote(Emote);
    }
}

void AHouseController::RequestEmote(const EHouseEmote Emote)
{
    if (IsLocalController() && Emote != EHouseEmote::None)
    {
        ServerPlayEmote(Emote);
    }
}

void AHouseController::ServerPlayEmote_Implementation(const EHouseEmote Emote)
{
    UHouseMomGuard::NoteInput(this);
    AHousePlayerState* State = GetPlayerState<AHousePlayerState>();
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (!State || !Game || Emote == EHouseEmote::None || Emote > EHouseEmote::Toot ||
        (Emote == EHouseEmote::Toot && Game->Round.Phase != EHousePhase::Lobby))
    {
        return;
    }
    const bool bOnScreenWithoutPawn = Game->Round.Phase == EHousePhase::Lobby || Game->Round.Phase == EHousePhase::Results;
    const AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn());
    if (Body ? Body->CanEmote() : bOnScreenWithoutPawn)
    {
        State->TriggerEmote(Emote);
    }
}

void AHouseController::LobbyToggleBabyVoice()
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Game && Game->HasAuthority() && IsLocalController())
    {
        Game->bBabyVoicePitch = !Game->bBabyVoicePitch;
        Game->ForceNetUpdate();
        FHouseSocialSettings::Get().bBabyVoicePitch = Game->bBabyVoicePitch;
        FHouseSocialSettings::Get().Save();
    }
}

void AHouseController::LobbyToggleChaosEvents()
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Game && Game->HasAuthority() && IsLocalController() && Game->Round.Phase == EHousePhase::Lobby)
    {
        Game->GetChaos()->SetEventsEnabled(!Game->GetChaos()->AreEventsEnabled());
        FHouseSocialSettings::Get().bChaosEvents = Game->GetChaos()->AreEventsEnabled();
        FHouseSocialSettings::Get().Save();
    }
}

void AHouseController::LobbyCycleIntro()
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    constexpr int32 Settings = static_cast<int32>(EHouseIntro::Off) + 1;
    if (Game && IsLocalController() && Game->SetIntro(static_cast<EHouseIntro>((static_cast<int32>(Game->Intro) + 1) % Settings)))
    {
        FHouseSocialSettings::Get().Intro = Game->Intro;
        FHouseSocialSettings::Get().Save();
    }
}

void AHouseController::LobbyAddBot()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->RequestAddBot(this); }
}

void AHouseController::LobbyRemoveBot()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->RequestRemoveBot(this); }
}

void AHouseController::LobbyKickBot(const int32 PlayerId)
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->RequestKickBot(this, PlayerId); }
}

void AHouseController::LobbyRemove(const int32 PlayerId, const bool bBan)
{
    if (const AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->GetModerator().RequestRemove(this, PlayerId, bBan); }
}

void AHouseController::LobbyCallVote(const int32 PlayerId) { ServerCallVote(PlayerId); }

void AHouseController::ServerCallVote_Implementation(const int32 PlayerId)
{
    if (const AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->GetModerator().RequestVote(*this, PlayerId); }
}

void AHouseController::ServerCastVote_Implementation(const int32 VoteNumber, const bool bYes)
{
    if (const AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->GetModerator().CastVote(*this, VoteNumber, bYes); }
}

bool AHouseController::CanAnswerVote() const
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    const int32 Me = PlayerState ? PlayerState->GetPlayerId() : 0;
    return Game && PlayerState && Game->KickVote.IsOpen() && Game->KickVote.Number != AnsweredVote && Game->KickVote.TargetId != Me && Game->KickVote.StarterId != Me;
}

bool AHouseController::AnswerVote(const FKey& Key)
{
    const bool bYes = FHouseBindings::Get().Matches(EHouseAction::VoteYes, Key);
    if (!(bYes || FHouseBindings::Get().Matches(EHouseAction::VoteNo, Key)) || !CanAnswerVote())
    {
        return false;
    }
    AnsweredVote = GetWorld()->GetGameState<AHouseGameState>()->KickVote.Number;
    ServerCastVote(AnsweredVote, bYes);
    if (AHouseHUD* Hud = GetHUD<AHouseHUD>()) { Hud->PlayUiClick(); }
    return true;
}

void AHouseController::ClientVoteRefused_Implementation(const int32 SecondsLeft)
{
    if (UHouseToastSubsystem* Toasts = UHouseToastSubsystem::Get(this))
    {
        Toasts->ShowNotice(TEXT("You called a vote just now."), FString::Printf(TEXT("You can call another in %d seconds."), SecondsLeft));
    }
}

void AHouseController::SendHome(const EHouseSentHome Why)
{
    bSentHome = true;
    ClientSentHome(Why);
}

void AHouseController::ClientSentHome_Implementation(const EHouseSentHome Why)
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>()) { Instance->SentHome(Why); }
}

bool AHouseController::InputKey(const FInputKeyEventArgs& Args)
{
    if (Args.Event == IE_Pressed && !Args.Key.IsAnalog() && AnswerVote(Args.Key))
    {
        return true;
    }
    NoteInput(Args);
    return Super::InputKey(Args);
}

void AHouseController::NoteInput(const FInputKeyEventArgs& Args)
{
    const AHousePlayerState* Me = GetPlayerState<AHousePlayerState>();
    if (!Me || !(Me->bAutoPilot || Me->AutoPilotAt > 0.0))
    {
        return;
    }
    bool bMeant = Args.Event == IE_Pressed;
    if (Args.Key.IsGamepadKey() && Args.Key.IsAnalog())
    {
        bMeant = FMath::Abs(Args.AmountDepressed) >= FHouseInputDevice::StickThreshold;
    }
    else if (Args.Key.IsAnalog())
    {
        // A desk that shakes moves the mouse a little as well.
        constexpr float Travel = 4.f;
        const double Now = FPlatformTime::Seconds();
        if (Now - MouseSince > FHouseInputDevice::MouseWindow)
        {
            MouseSince = Now;
            MouseMoved = 0.f;
        }
        MouseMoved += FMath::Abs(Args.AmountDepressed);
        bMeant = MouseMoved >= Travel;
    }
    if (bMeant) { WakeUp(); }
}

void AHouseController::WakeUp()
{
    if (const double Now = FPlatformTime::Seconds(); Now >= NextWakeUpAt)
    {
        NextWakeUpAt = Now + 0.2;
        ServerWakeUp();
    }
}

void AHouseController::ServerWakeUp_Implementation() { UHouseMomGuard::NoteInput(this); }

APawn* AHouseController::GetBody() const
{
    APawn* Mine = GetPawn();
    return Mine ? Mine : LentBody.Get();
}

void AHouseController::SetPawn(APawn* InPawn)
{
    // On a guest's machine the pawn is already gone by the time this hears of it.
    AHouseSeeker* Before = LastMom.Get();
    LastMom = Cast<AHouseSeeker>(InPawn);
    Super::SetPawn(InPawn);
    if (Before && !InPawn && !Before->IsActorBeingDestroyed() && IsLocalController())
    {
        // AI has taken over. The view goes on from here rather than from wherever this player last watched somebody.
        Before->ChangeHands();
        LentBody = Before;
        BlendedTargetViewRotation = TargetViewRotation = GetControlRotation();
    }
    else if (InPawn)
    {
        // Back again, looking where she looks. The server has its own way of knowing.
        if (InPawn == LentBody && !HasAuthority()) { SetControlRotation(FRotator(BlendedTargetViewRotation.Pitch, BlendedTargetViewRotation.Yaw, 0.0)); }
        LentBody.Reset();
    }
}

void AHouseController::LobbyCycleBotSkill()
{
    AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    constexpr int32 Skills = static_cast<int32>(EHouseBotSkill::Menace) + 1;
    if (Game && IsLocalController() && Game->SetBotSkill(static_cast<EHouseBotSkill>((static_cast<int32>(Game->BotSkill) + 1) % Skills)))
    {
        FHouseSocialSettings::Get().BotSkill = Game->BotSkill;
        FHouseSocialSettings::Get().Save();
    }
}

void AHouseController::LobbyChangeRoles(const int32 Step)
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
    if (Game && Mode)
    {
        // Picking Mom by hand is done in the roster, and any step leaves it behind.
        constexpr int32 Settings = static_cast<int32>(EHouseRolePreference::HandPicked);
        const int32 Now = Game->Roles == EHouseRolePreference::HandPicked ? (Step > 0 ? Settings - 1 : 0) : static_cast<int32>(Game->Roles);
        Mode->RequestSetRoles(this, static_cast<EHouseRolePreference>((Now + Step + Settings) % Settings));
    }
}

void AHouseController::LobbyChangeMatchMode(const int32 Step)
{
    AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>();
    if (Mode && IsLocalController())
    {
        const int32 Next = static_cast<int32>(HouseMatch::GetMode(GetWorld())) + Step;
        Mode->RequestSetMatchMode(this, static_cast<EHouseMatchMode>((Next % HouseMatch::ModeCount + HouseMatch::ModeCount) % HouseMatch::ModeCount));
    }
}

void AHouseController::LobbyChangeHouseRule(const EHouseRule Rule, const int32 Step)
{
    FHouseRulesConfig Wanted = HouseRules::Get(GetWorld());
    Wanted.Step(Rule, Step);
    LobbyApplyHouseRules(Wanted);
}

void AHouseController::LobbyApplyHouseRules(const FHouseRulesConfig& Wanted)
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>(); Mode && IsLocalController())
    {
        Mode->RequestSetHouseRules(this, Wanted);
    }
}

void AHouseController::EndPlay(const EEndPlayReason::Type Reason)
{
    FHouseBindings::Get().OnChanged.RemoveAll(this);
    if (IsValid(LobbyCamera))
    {
        LobbyCamera->Destroy();
    }
    if (IsValid(PeekCamera))
    {
        PeekCamera->Destroy();
    }
    // Only this machine's own player: somebody else leaving must not cut the host's round-end slow motion short.
    if (UWorld* World = GetWorld(); World && IsLocalController())
    {
        UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
    }
    Super::EndPlay(Reason);
}

void AHouseController::UpdateServerClock(AHouseGameState& State)
{
    const double Now = GetWorld()->GetRealTimeSeconds();
    // The slow motion at the end of a round reaches each machine at its own moment, so the clocks part a little.
    const bool bBent = !FMath::IsNearlyEqual(GetWorldSettings()->GetEffectiveTimeDilation(), 1.f);
    const bool bStalled = LastClockTickAt > 0.0 && Now - LastClockTickAt > ClockStallSeconds;
    LastClockTickAt = Now;
    if (bBent != bClockBent)
    {
        bClockBent = bBent;
        State.GetClock().Restart();
        NextTimeQuestionAt = 0.0;
    }
    if (bStalled || Now >= NextTimeQuestionAt)
    {
        NextTimeQuestionAt = Now + (State.GetClock().Num() < ClockSettledAnswers ? 0.15 : 1.0);
        ServerAskTime(Now);
    }
}

void AHouseController::ServerAskTime_Implementation(const double Sent)
{
    ClientTellTime(Sent, GetWorld()->GetTimeSeconds());
}

void AHouseController::ClientTellTime_Implementation(const double Sent, const double ServerTime)
{
    if (AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>(); State && !HasAuthority())
    {
        State->GetClock().AddAnswer(Sent, GetWorld()->GetRealTimeSeconds(), GetWorld()->GetTimeSeconds(), ServerTime);
    }
}

bool AHouseController::IsStageReady(const AHouseGameState& State) const
{
    const UHouseIntroCutsceneDirector* Intro = UHouseIntroCutsceneDirector::Get(GetWorld());
    if (!State.GetClock().IsSet() || !PlayerState || !Intro || !Intro->GetStage())
    {
        return false;
    }
    for (const FHousePlayerSummary& Each : State.Round.RosterSummary)
    {
        const TObjectPtr<APlayerState>* Member = State.PlayerArray.FindByPredicate([&Each](const APlayerState* Who) { return Who && Who->GetPlayerId() == Each.PlayerId; });
        if (Each.Role == EHouseRole::Hider && Member && !(*Member)->GetPawn())
        {
            return false;
        }
    }
    return true;
}

void AHouseController::ServerReportClientStageReady_Implementation(const int32 RoundNumber)
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->NotifyStageReady(*this, RoundNumber); }
}

void AHouseController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (!IsLocalController())
    {
        return;
    }
    AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    if (!State)
    {
        return;
    }
    if (!HasAuthority())
    {
        UpdateServerClock(*State);
        if (State->Round.bStageHeld && StageReportedFor != State->Round.RoundNumber && IsStageReady(*State))
        {
            StageReportedFor = State->Round.RoundNumber;
            ServerReportClientStageReady(StageReportedFor);
        }
    }
    if ((!GlanceCamera || !SpectatorCamera || !BlackoutCamera || !LobbyCameraAnchor) &&
        GetWorld()->GetRealTimeSeconds() >= NextCameraSearch)
    {
        NextCameraSearch = GetWorld()->GetRealTimeSeconds() + .35;
        for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
        {
            if (It->ActorHasTag(TEXT("GlanceCamera")))
            {
                GlanceCamera = *It;
            }
            if (It->ActorHasTag(TEXT("SpectatorCamera")))
            {
                SpectatorCamera = *It;
            }
            if (It->ActorHasTag(TEXT("BlackoutCamera")))
            {
                BlackoutCamera = *It;
            }
            if (It->ActorHasTag(TEXT("LobbyCamera")))
            {
                LobbyCameraAnchor = *It;
            }
        }
    }

    const AHousePlayerState* Me = GetPlayerState<AHousePlayerState>();
    if (Me && (Me->AutoPilotAt > 0.0 || Me->bAutoPilot))
    {
        // The menus take the keys for themselves, and somebody in a menu is not away.
        const AHouseHUD* Hud = GetHUD<AHouseHUD>();
        if (Hud && Hud->IsPauseOpen() && FPlatformTime::Seconds() - FHouseInputDevice::Get().GetLastUsedAt() < 0.25) { WakeUp(); }
    }

    AActor* Target = GetBody();
    bool bExitingPeek = false;
    const bool bResultsPhase = (State->Round.Phase == EHousePhase::Results);
    if (IsInCutscene())
    {
        bTalkedOverCutscene |= HouseKeys::IsDown(*this, EHouseAction::Talk);
    }
    else if (bTalkedOverCutscene)
    {
        bTalkedOverCutscene = false;
        // After the intro a kid carries on in their own voice. Without a body there is nobody to take the microphone.
        if (!Target) { StopVoice(); }
    }
    UHouseIntroCutsceneDirector* Intro = UHouseIntroCutsceneDirector::Get(GetWorld());

    if (AActor* Followed = SpectatorCam->Update(DeltaSeconds)) { Target = Followed; }
    const AHouseHider* HiderPawn = Cast<AHouseHider>(Target);
    if (!bResultsPhase && HiderPawn && HiderPawn->IsHiding() && IsValid(HiderPawn->HideSpot))
    {
        UpdatePeekCamera(DeltaSeconds, *HiderPawn->HideSpot);
        if (PeekCamera)
        {
            Target = PeekCamera.Get();
        }
        bWasPeeking = true;
    }
    else
    {
        if (bWasPeeking)
        {
            bExitingPeek = true;
            bWasPeeking = false;
            ActivePeekSpot.Reset();
        }
        if (AActor* Cutscene = bResultsPhase ? UHouseVictoryCutsceneDirector::GetCamera(GetWorld()) : Intro ? Intro->GetCamera() : nullptr)
        {
            Target = Cutscene;
        }
        else if (!Target && State->Round.Phase == EHousePhase::IntroCutscene)
        {
            // The body is still on its way over the network: hold the last shot, if there is one.
            Target = Intro ? Intro->GetStage() : nullptr;
            if (!Target) { Target = BlackoutCamera; }
        }
        else if (!Target && !bResultsPhase)
        {
            const bool bMom = Me && Me->HouseRole == EHouseRole::Seeker;
            if (State->Round.Phase == EHousePhase::Lobby)
            {
                UpdateLobbyCamera(DeltaSeconds);
                Target = LobbyCamera ? LobbyCamera.Get() : GlanceCamera.Get();
            }
            else if (State->Round.Phase == EHousePhase::Glance && bMom)
            {
                Target = GlanceCamera;
            }
            else if (UHouseSpectatorCamComponent::GetKind(Me) != EHouseSpectator::Waiting &&
                (State->Round.Phase == EHousePhase::Glance || State->Round.Phase == EHousePhase::Chaos))
            {
                Target = BlackoutCamera;
            }
            else
            {
                Target = SpectatorCamera;
            }
        }
    }
    if (Target && RequestedViewTarget.Get() != Target)
    {
        RequestedViewTarget = Target;
        const bool bBlendFromLobby = GetViewTarget() == LobbyCamera && Target == GlanceCamera;
        if (bBlendFromLobby)
        {
            SetViewTargetWithBlend(Target, 0.7f, VTBlend_Cubic);
        }
        else if (Intro && GetViewTarget() && GetViewTarget() == Intro->GetStage())
        {
            SetViewTargetWithBlend(Target, HouseIntro::BlendSeconds, VTBlend_Cubic);
        }
        else if (Target == PeekCamera)
        {
            SetViewTargetWithBlend(Target, HouseHidingTiming::PeekCameraBlend, VTBlend_Cubic);
        }
        else if (bExitingPeek && Target == GetPawn())
        {
            SetViewTargetWithBlend(Target, HouseHidingTiming::PeekExitBlend, VTBlend_Cubic);
        }
        else
        {
            SetViewTarget(Target);
        }
    }
    LiftLid(GlanceCamera && RequestedViewTarget.Get() == GlanceCamera);
    if (const bool bFar = Intro && Intro->IsOnPorch() && Intro->GetTime() >= HouseIntro::End && BlackoutCamera; bFar != bOutOfEarshot)
    {
        bOutOfEarshot = bFar;
        if (bFar) { SetAudioListenerOverride(BlackoutCamera->GetRootComponent(), FVector::ZeroVector, FRotator::ZeroRotator); }
        else { ClearAudioListenerOverride(); }
    }
}

void AHouseController::LiftLid(const bool bLift)
{
    if (bLidLifted == bLift) { return; }
    bLidLifted = bLift;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("HouseLid"))) { It->SetActorHiddenInGame(bLift); }
    }
}

bool AHouseController::IsInCutscene() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return State && (State->Round.Phase == EHousePhase::Results || State->Round.Phase == EHousePhase::IntroCutscene);
}

void AHouseController::UpdatePeekCamera(float DeltaSeconds, AHouseSpot& Spot)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    if (!IsValid(PeekCamera))
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        PeekCamera = World->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
        if (PeekCamera && PeekCamera->GetCameraComponent())
        {
            PeekCamera->GetCameraComponent()->SetFieldOfView(88.f);
            PeekCamera->GetCameraComponent()->bConstrainAspectRatio = false;
        }
    }
    if (!IsValid(PeekCamera))
    {
        return;
    }

    const FTransform BaseXform = Spot.GetPeekCameraTransform();
    PeekBaseRot = BaseXform.Rotator();
    if (ActivePeekSpot.Get() != &Spot)
    {
        ActivePeekSpot = &Spot;
        SetControlRotation(PeekBaseRot);
    }

    FRotator Delta = (GetControlRotation() - PeekBaseRot).GetNormalized();
    Delta.Yaw = FMath::Clamp(Delta.Yaw, -HouseHidingTiming::PeekMaxYawDeg, HouseHidingTiming::PeekMaxYawDeg);
    Delta.Pitch = FMath::Clamp(Delta.Pitch, -HouseHidingTiming::PeekMaxPitchDeg, HouseHidingTiming::PeekMaxPitchDeg);
    Delta.Roll = 0.f;
    const FRotator ClampedRot = (PeekBaseRot + Delta).GetNormalized();
    if (!GetControlRotation().Equals(ClampedRot, 0.01f))
    {
        SetControlRotation(ClampedRot);
    }

    const double Time = World->GetTimeSeconds();
    FVector BobOffset(0.0, 0.0, FMath::Sin(Time * 1.9) * 1.1);
    if (Spot.HasActiveSneezeAlert(Time))
    {
        BobOffset += FVector(0.0, FMath::Sin(Time * 42.0) * 1.8, FMath::Cos(Time * 35.0) * 1.4);
    }
    PeekCamera->SetActorLocationAndRotation(BaseXform.GetLocation() + BobOffset, ClampedRot);
}

void AHouseController::UpdateLobbyCamera(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Time = World->GetRealTimeSeconds();
    const FVector BaseLoc = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorLocation() : FVector(-465, -1070, 249);
    const FRotator BaseRot = LobbyCameraAnchor ? LobbyCameraAnchor->GetActorRotation()
        : (FVector(-576, 750, 65) - BaseLoc).Rotation();
    const AHouseHUD* HUD = GetHUD<AHouseHUD>();
    const EHouseLobbyView View = HUD ? HUD->GetLobbyView() : EHouseLobbyView::Title;
    FVector TargetOffset = FVector::ZeroVector;
    float TargetYaw = 0.f;
    switch (View)
    {
    case EHouseLobbyView::Browser: TargetOffset = FVector(29, -26, 4); TargetYaw = -.45f; break;
    case EHouseLobbyView::Connected: TargetOffset = FVector(47, 18, 0); TargetYaw = .35f; break;
    case EHouseLobbyView::Match:
    case EHouseLobbyView::Rules:
    case EHouseLobbyView::Invite:
    case EHouseLobbyView::Clips:
    case EHouseLobbyView::Guide:
    case EHouseLobbyView::Options: TargetOffset = FVector(77, -16, 7); TargetYaw = -.70f; break;
    default: break;
    }
    LobbyCameraOffset = FMath::VInterpTo(LobbyCameraOffset, TargetOffset, DeltaSeconds, 2.4f);
    LobbyCameraYaw = FMath::FInterpTo(LobbyCameraYaw, TargetYaw, DeltaSeconds, 2.4f);
    // Leans a little towards the pointer, turning back as it goes, so the near and far of the room slide past each other.
    FVector2D Pointer = FVector2D::ZeroVector;
    double MouseX = 0.0, MouseY = 0.0;
    int32 Width = 0, Height = 0;
    GetViewportSize(Width, Height);
    if (Width > 0 && Height > 0 && GetMousePosition(MouseX, MouseY))
    {
        Pointer = FVector2D(FMath::Clamp(MouseX / Width * 2.0 - 1.0, -1.0, 1.0), FMath::Clamp(MouseY / Height * 2.0 - 1.0, -1.0, 1.0));
    }
    LobbyPointer = FMath::Vector2DInterpTo(LobbyPointer, Pointer, DeltaSeconds, 3.2f);
    const FVector CamLoc = BaseLoc + BaseRot.RotateVector(LobbyCameraOffset +
        FVector(FMath::Cos(Time * .24) * 4.0, FMath::Sin(Time * .23) * 7.0 + LobbyPointer.X * 24.0, FMath::Sin(Time * .29) * 3.0 - LobbyPointer.Y * 11.0));
    const FRotator CamRot = BaseRot + FRotator(
        FMath::Sin(Time * .23) * .14 - LobbyPointer.Y * .35, LobbyCameraYaw + FMath::Cos(Time * .19) * .2 - LobbyPointer.X * .75, 0.0);

    bool bNewCamera = false;
    if (!LobbyCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.ObjectFlags |= RF_Transient;
        Params.Owner = this;
        LobbyCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamLoc, CamRot, Params);
        bNewCamera = LobbyCamera != nullptr;
    }
    if (!LobbyCamera)
    {
        return;
    }
    if (bNewCamera || AppliedLobbyCameraAnchor.Get() != LobbyCameraAnchor)
    {
        AppliedLobbyCameraAnchor = LobbyCameraAnchor;
        UCameraComponent* Camera = LobbyCamera->GetCameraComponent();
        const UCameraComponent* Anchor = LobbyCameraAnchor ? LobbyCameraAnchor->GetCameraComponent() : nullptr;
        Camera->bConstrainAspectRatio = false;
        Camera->bOverrideAspectRatioAxisConstraint = true;
        Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
        if (Anchor)
        {
            Camera->PostProcessSettings = Anchor->PostProcessSettings;
            Camera->PostProcessBlendWeight = Anchor->PostProcessBlendWeight;
        }
    }
    if (LobbyCameraAnchor)
    {
        const float AnchorFocus = LobbyCameraAnchor->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance;
        LobbyCamera->GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance =
            FMath::Max(100.f, AnchorFocus - static_cast<float>(LobbyCameraOffset.X));
    }

    LobbyCamera->GetCameraComponent()->SetFieldOfView(HouseCutscene::Widen(*World, LobbyCameraAnchor ? LobbyCameraAnchor->GetCameraComponent()->FieldOfView : 64.f));
    LobbyCamera->SetActorLocationAndRotation(CamLoc, CamRot);
}

void AHouseController::LobbyStartRound()
{
    ServerStartRound();
}

void AHouseController::LobbyAssignMom(int32 TargetPlayerId)
{
    ServerAssignMom(TargetPlayerId);
}

void AHouseController::LobbySetReady(const bool bReady) { ServerSetReady(bReady); }

void AHouseController::LobbyHost()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->HostLobby();
    }
}

void AHouseController::LobbyFind()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        SelectedLobby = 0;
        Instance->FindLobbies();
    }
}

void AHouseController::LobbyJoin(int32 Index)
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        LobbySelect(Index);
        Instance->JoinLobby(SelectedLobby);
    }
}

void AHouseController::LobbyInvite()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->InviteFriends();
    }
}

void AHouseController::LobbyLeave()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>(); Instance && !GetWorld()->IsPlayInEditor())
    {
        Instance->LeaveLobby();
    }
}

void AHouseController::LobbySelect(int32 Index)
{
    if (const UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        const int32 Count = Instance->GetLobbyCount();
        SelectedLobby = Count > 0 ? FMath::Clamp(Index, 0, Count - 1) : 0;
    }
    else
    {
        SelectedLobby = FMath::Max(0, Index);
    }
}

void AHouseController::LobbyQuit()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->QuitToDesktop();
        return;
    }
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AHouseController::ClientNotifyHostClosingSession_Implementation()
{
    if (UHouseGameInstance* Instance = GetGameInstance<UHouseGameInstance>())
    {
        Instance->HostClosedSession();
    }
}

void AHouseController::ResultsPlayAgain()
{
    ServerPlayAgain();
}

void AHouseController::ReturnPartyToLobby()
{
    ServerReturnToLobby();
}

void AHouseController::ResultsToggleAutoRotateMom()
{
    ServerToggleAutoRotateMom();
}

void AHouseController::ResultsToggleAutoReturn()
{
    ServerToggleAutoReturn();
}

void AHouseController::ServerStartRound_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestStart(this);
    }
}

void AHouseController::ServerAssignMom_Implementation(int32 TargetPlayerId)
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestSetMom(this, TargetPlayerId);
    }
}

void AHouseController::ServerSetReady_Implementation(const bool bReady)
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    AHousePlayerState* Me = GetPlayerState<AHousePlayerState>();
    if (Me && Game && Game->Round.Phase == EHousePhase::Lobby)
    {
        Me->bReady = bReady;
        Me->ForceNetUpdate();
    }
}

void AHouseController::ServerPlayAgain_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestPlayAgain(this);
    }
}

void AHouseController::ServerReturnToLobby_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestReturnToLobby(this);
    }
}

void AHouseController::ServerToggleAutoRotateMom_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestToggleAutoRotateMom(this);
    }
}

void AHouseController::ServerToggleAutoReturn_Implementation()
{
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->RequestToggleAutoReturn(this);
    }
}

void AHouseController::RequestInteract(AActor* Target)
{
    AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn());
    if (!IsLocalController() || !Body || (Target && GetPendingInteract() == Target))
    {
        return;
    }
    if (!HasAuthority() && Target)
    {
        PendingInteract = Target;
        PendingInteractAt = GetWorld()->GetTimeSeconds();
        Body->PredictInteract(*Target);
    }
    ServerRequestInteract(Target, HouseMischief::ServerNow(GetWorld()));
}

AActor* AHouseController::GetPendingInteract() const
{
    constexpr double AnswerSeconds = 0.6;
    return GetWorld()->GetTimeSeconds() - PendingInteractAt < AnswerSeconds ? PendingInteract.Get() : nullptr;
}

void AHouseController::ServerRequestInteract_Implementation(AActor* Target, const double PressedAt)
{
    UHouseMomGuard::NoteInput(this);
    AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn());
    const double Now = HouseMischief::ServerNow(GetWorld());
    const double Grace = Body ? Body->GetGraceSeconds() : 0.0;
    if (!Body || !Body->HandleInteractRequest(Target, FMath::Clamp(PressedAt, Now - Grace, Now)))
    {
        ClientRejectInteract(Target);
    }
}

void AHouseController::ClientRejectInteract_Implementation(AActor* Target)
{
    if (HasAuthority() || !PendingInteract.IsValid() || PendingInteract.Get() != Target)
    {
        return;
    }
    PendingInteract.Reset();
    if (AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn()))
    {
        Body->RollBackInteract();
    }
}

void AHouseController::ReleaseInteract()
{
    if (IsLocalController())
    {
        if (Cast<AHouseHeldPickup>(PendingInteract.Get())) { ForgetPendingInteract(); }
        ServerReleaseInteract();
    }
}

void AHouseController::ServerReleaseInteract_Implementation()
{
    if (const AHouseHider* Kid = Cast<AHouseHider>(GetPawn())) { AHouseHeldPickup::LetGo(*Kid); }
}

void AHouseController::RequestStartRescue()
{
    if (const AHouseHider* Kid = Cast<AHouseHider>(GetPawn())) { RequestInteract(AHouseCage::FindReachable(*Kid)); }
}

void AHouseController::SubmitRescueInput(uint8 Note)
{
    if (IsLocalController())
    {
        const AHouseHider* Kid = Cast<AHouseHider>(GetPawn());
        if (AHouseCage* Cage = Kid ? AHouseCage::FindActiveFor(*Kid) : nullptr) { Cage->PredictNote(*Kid, Note); }
        ServerSubmitRescueInput(Note);
    }
}

void AHouseController::CancelRescue()
{
    if (IsLocalController())
    {
        ServerCancelRescue();
    }
}

void AHouseController::ServerSubmitRescueInput_Implementation(uint8 Note)
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        AHouseCage* Cage = AHouseCage::FindActiveFor(*Kid);
        if (!Cage)
        {
            Cage = AHouseCage::FindReachable(*Kid);
        }
        if (Cage)
        {
            Cage->SubmitNote(*Kid, Note);
        }
    }
}

void AHouseController::ServerCancelRescue_Implementation()
{
    if (AHouseHider* Kid = Cast<AHouseHider>(GetPawn()))
    {
        if (AHouseCage* Cage = AHouseCage::FindActiveFor(*Kid))
        {
            Cage->CancelPuzzle(Kid);
        }
    }
}

void AHouseController::ServerSetVoiceTalking_Implementation(bool bTalking)
{
    if (AHouseCharacter* Body = Cast<AHouseCharacter>(GetPawn()))
    {
        Body->SetVoiceTransmitting(bTalking);
    }
}

// The pieces are wiped as soon as they are put together, so these hand over the received copy itself.
void AHouseController::ServerSendVoiceClip_Implementation(const FHouseClipChunk& Chunk)
{
    // What was still on its way from somebody sent home would undo the wipe.
    if (bSentHome) { return; }
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->ServerReceive(*this, const_cast<FHouseClipChunk&>(Chunk)); }
}

void AHouseController::ClientSendVoiceClip_Implementation(const FHouseClipChunk& Chunk)
{
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->ClientReceive(const_cast<FHouseClipChunk&>(Chunk)); }
}

void AHouseController::ServerClearVoiceClip_Implementation(const EHouseVoiceEvent Slot)
{
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->ServerClear(*this, Slot); }
}

void AHouseController::ClientClearVoiceClip_Implementation(const int32 PlayerId, const EHouseVoiceEvent Slot)
{
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->ClientClear(PlayerId, Slot); }
}

void AHouseController::ClientVoiceClipRefused_Implementation(const EHouseVoiceEvent Slot)
{
    if (UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld())) { Clips->ClientRefused(Slot); }
}

void AHouseController::ClientUnlockAchievement_Implementation(const uint8 Achievement)
{
    UHouseAchievementSubsystem* Achievements = UHouseAchievementSubsystem::Get(this);
    if (Achievements && Achievement < HouseAchievements::Count)
    {
        Achievements->Unlock(static_cast<EHouseAchievement>(Achievement));
    }
}

void AHouseController::StartVoice()
{
    // The microphone records one thing at a time.
    const UHouseVoiceClips* Clips = UHouseVoiceClips::Get(GetWorld());
    // In a cutscene the voice comes from the player's double.
    if ((GetPawn() || IsInCutscene()) && !(Clips && Clips->IsRecording()))
    {
        bTalkedOverCutscene = IsInCutscene();
        StartTalking();
        ServerSetVoiceTalking(true);
    }
}

void AHouseController::StopVoice()
{
    bTalkedOverCutscene = false;
    StopTalking();
    if (GetPawn())
    {
        ServerSetVoiceTalking(false);
    }
}
