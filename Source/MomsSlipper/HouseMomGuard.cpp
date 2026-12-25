#include "HouseMomGuard.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseAIController.h"
#include "HouseController.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseTutorial.h"

#if WITH_DEV_AUTOMATION_TESTS
bool UHouseMomGuard::bAllowed = true;
#endif

UHouseMomGuard::UHouseMomGuard()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AHousePlayerState* UHouseMomGuard::GetMember() const { return Mom.IsValid() ? Mom->GetPlayerState<AHousePlayerState>() : nullptr; }

AHouseController* UHouseMomGuard::FindMom() const
{
    const UWorld* World = GetWorld();
    const AHouseGameState* Game = World->GetGameState<AHouseGameState>();
#if WITH_DEV_AUTOMATION_TESTS
    if (!bAllowed) { return nullptr; }
#endif
    if (!Game || Game->Round.Phase != EHousePhase::Hunt || UHouseTutorialDirector::Get(World))
    {
        return nullptr;
    }
    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        AHouseController* Player = Cast<AHouseController>(It->Get());
        const AHousePlayerState* Member = Player ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
        if (Member && Member->IsMom() && (Player == Mom ? Player->GetPawn() || CoPilot : Cast<AHouseSeeker>(Player->GetPawn()) != nullptr)) { return Player; }
    }
    return nullptr;
}

void UHouseMomGuard::Watch(AHouseController* Player)
{
    Mom = Player;
    LastMeaningfulInputServerTime = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    if (Player) { LastLook = Player->GetControlRotation(); }
}

void UHouseMomGuard::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    AHouseController* Player = FindMom();
    if (Player != Mom)
    {
        Stop();
        Watch(Player);
    }
    if (!Player || CoPilot)
    {
        return;
    }
    // What their own machine sends anyway says enough: walking, even into a wall, and looking round.
    const ACharacter* Body = Player->GetCharacter();
    const FRotator Look = Player->GetControlRotation();
    if (!(Look - LastLook).GetNormalized().IsNearlyZero(HouseMomGuardTuning::LookNoiseDegrees) ||
        (Body && !Body->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero()))
    {
        NoteInput(Player);
        return;
    }
    const double Idle = GetWorld()->GetGameState()->GetServerWorldTimeSeconds() - LastMeaningfulInputServerTime;
    if (Idle >= HouseMomGuardTuning::TakeoverSeconds)
    {
        TakeOver();
    }
    else
    {
        SetWarning(Idle >= HouseMomGuardTuning::WarnSeconds ? LastMeaningfulInputServerTime + HouseMomGuardTuning::TakeoverSeconds : 0.0);
    }
}

void UHouseMomGuard::NoteInput(const AController* Player)
{
    const AHouseGameMode* Mode = Player && Player->GetWorld() ? Player->GetWorld()->GetAuthGameMode<AHouseGameMode>() : nullptr;
    UHouseMomGuard* Guard = Mode ? &Mode->GetMomGuard() : nullptr;
    if (Guard && Guard->Mom == Player)
    {
        Guard->HandBack();
        Guard->SetWarning(0.0);
        Guard->Watch(Guard->Mom.Get());
    }
}

void UHouseMomGuard::SetWarning(const double TakeoverAt)
{
    if (AHousePlayerState* Member = GetMember(); Member && Member->AutoPilotAt != TakeoverAt)
    {
        Member->AutoPilotAt = TakeoverAt;
        Member->ForceNetUpdate();
    }
}

void UHouseMomGuard::TakeOver()
{
    AHousePlayerState* Member = GetMember();
    AHouseSeeker* Body = Cast<AHouseSeeker>(Mom->GetPawn());
    CoPilot = Body ? GetWorld()->SpawnActorDeferred<AHouseAIController>(AHouseAIController::StaticClass(), FTransform::Identity) : nullptr;
    if (!CoPilot)
    {
        return;
    }
    // A brain without a name: the round goes on being the player's own.
    CoPilot->bWantsPlayerState = false;
    CoPilot->FinishSpawning(FTransform::Identity);
    CoPilot->SetPlayerState(Member);

    const FRotator Look = Mom->GetControlRotation();
    Body->ChangeHands();
    Mom->UnPossess();
    CoPilot->Possess(Body);
    CoPilot->SetControlRotation(Look);
    // They keep looking through her eyes.
    Mom->SetViewTarget(Body);

    SetWarning(0.0);
    Member->bAutoPilot = true;
    Member->bWasRelieved = true;
    Member->ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("Mom's player is away: AI has the slipper"));
}

void UHouseMomGuard::HandBack()
{
    if (!CoPilot)
    {
        return;
    }
    AHouseSeeker* Body = Cast<AHouseSeeker>(CoPilot->GetPawn());
    const FRotator Look = CoPilot->GetControlRotation();
    if (Body) { Body->ChangeHands(); }
    DismissCoPilot();
    if (Body && Mom.IsValid())
    {
        Mom->Possess(Body);
        Mom->SetControlRotation(Look);
        UE_LOG(LogTemp, Display, TEXT("Mom's player is back"));
    }
}

void UHouseMomGuard::DismissCoPilot()
{
    if (AHousePlayerState* Member = GetMember())
    {
        Member->bAutoPilot = false;
        Member->ForceNetUpdate();
    }
    // The player state was only borrowed, and must not log out with the bot.
    CoPilot->SetPlayerState(nullptr);
    CoPilot->UnPossess();
    CoPilot->Destroy();
    CoPilot = nullptr;
}

void UHouseMomGuard::Stop()
{
    HandBack();
    SetWarning(0.0);
    Mom.Reset();
}

void UHouseMomGuard::NotifyLeaving(const AController* Player)
{
    if (!Mom.IsValid() || Mom != Player)
    {
        return;
    }
    if (CoPilot)
    {
        APawn* Body = CoPilot->GetPawn();
        DismissCoPilot();
        if (Body) { Body->Destroy(); }
    }
    Mom.Reset();
}
