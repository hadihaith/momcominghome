#include "HouseTattletale.h"
#include "Algo/Count.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseKidColors.h"
#include "HouseSkins.h"
#include "TimerManager.h"

namespace
{
    /** The kid this player used to be. Clients have no game mode, so this goes through the class the game state names. */
    const AHouseHider* FindKidDefaults(const UWorld& World)
    {
        const AGameStateBase* State = World.GetGameState();
        const AHouseGameMode* Mode = State ? State->GetDefaultGameMode<AHouseGameMode>() : nullptr;
        return Mode && Mode->HiderClass ? Mode->HiderClass->GetDefaultObject<AHouseHider>() : GetDefault<AHouseHider>();
    }
}

AHouseTattletale::AHouseTattletale()
{
    SetBodySize(1.08f, HouseTattletaleTuning::WalkSpeed);
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->SetCrouchedHalfHeight(54.f);
    Move->MaxWalkSpeedCrouched = GetDefault<AHouseHider>()->GetCharacterMovement()->MaxWalkSpeedCrouched;
    Move->MaxAcceleration = 2750.f;
    Move->GroundFriction = 8.2f;
    Move->BrakingDecelerationWalking = 1900.f;
    CrouchedEyeHeight = 35.f;
    StepInnerRadius = HouseFootstepTuning::KidInnerRadius;
    StepFalloff = HouseFootstepTuning::KidFalloff;
}

void AHouseTattletale::BeginPlay()
{
    // The Blueprints hold the body and the slipper. Both have to be in place before the base class builds on them.
    WearBodyOf(*FindKidDefaults(*GetWorld()));
    if (const AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>(); Mode && Mode->SeekerClass)
    {
        SlipperClass = Mode->SeekerClass->GetDefaultObject<AHouseSeeker>()->SlipperClass;
    }
    Super::BeginPlay();
}

void AHouseTattletale::RefreshSkin()
{
    if (GetNetMode() == NM_DedicatedServer || !HasRetargetedBody())
    {
        return;
    }
    const AHousePlayerState* Player = GetPlayerState<AHousePlayerState>();
    FindKidDefaults(*GetWorld())->DressBody(*GetVisibleBody(), Player ? Player->ColorIndex : HouseKidColors::None);
    if (SkinCosmetics.IsEmpty())
    {
        HouseSkins::TieHeadscarf(GetVisibleBody(), SkinSolidMaterial, SkinCosmetics);
    }
}

bool AHouseTattletale::WantsBabyVoice() const
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    return State && State->bBabyVoicePitch;
}

bool AHouseTattletale::GetStepProfile(const float Speed2D, FHouseStepProfile& OutProfile) const
{
    if (bPassedOut)
    {
        return false;
    }
    // Small feet in big slippers: quick and slappy, louder than a kid on the run and nothing like Mom.
    OutProfile.StrideDistance = 96.f;
    OutProfile.Volume = FMath::GetMappedRangeValueClamped(FVector2D(120.f, 520.f), FVector2D(0.4f, 0.85f), Speed2D);
    OutProfile.Pitch = FMath::FRandRange(0.86f, 0.96f);
    return true;
}

void UHouseTattletaleRules::EndRound()
{
    FTimerManager& Timers = GetMode().GetWorldTimerManager();
    for (FTimerHandle& Handle : Grounded)
    {
        Timers.ClearTimer(Handle);
    }
    Grounded.Reset();
}

void UHouseTattletaleRules::OnKidCaged(AHouseHider& Kid)
{
    AController* Player = Kid.GetController();
    AHousePlayerState* State = Kid.GetPlayerState<AHousePlayerState>();
    if (!Player || !State)
    {
        return;
    }
    State->SwitchesSidesAt = GetMode().GetGameState<AHouseGameState>()->GetServerWorldTimeSeconds() + HouseTattletaleTuning::GroundedSeconds;
    State->ForceNetUpdate();
    GetMode().GetWorldTimerManager().SetTimer(Grounded.AddDefaulted_GetRef(),
        FTimerDelegate::CreateUObject(this, &ThisClass::SwitchSides, MakeWeakObjectPtr(Player)), HouseTattletaleTuning::GroundedSeconds, false);
}

void UHouseTattletaleRules::SwitchSides(const TWeakObjectPtr<AController> Player)
{
    AHousePlayerState* State = Player.IsValid() ? Player->GetPlayerState<AHousePlayerState>() : nullptr;
    const AHouseGameState* Game = GetMode().GetGameState<AHouseGameState>();
    if (!State || Game->Round.Phase != EHousePhase::Hunt || State->SwitchesSidesAt > Game->GetServerWorldTimeSeconds() + 0.1)
    {
        // Gone home, round over, or freed and caught again, which has a timer of its own.
        return;
    }
    State->SwitchesSidesAt = 0.0;
    State->ForceNetUpdate();
    const AHouseHider* Kid = Cast<AHouseHider>(Player->GetPawn());
    if (!Kid || Kid->Detention != EHouseDetention::Caged)
    {
        // Somebody broke them out in time.
        return;
    }
    GetMode().TurnIntoTattletale(*Player);
    HouseNews::Post(GetMode().GetWorld(), EHouseNews::TurnedTattletale, State);
}

TArray<const AHousePlayerState*> UHouseTattletaleRules::FindFreeKids() const
{
    TArray<const AHousePlayerState*> Kids;
    for (const APlayerState* Player : GetMode().GetGameState<AHouseGameState>()->PlayerArray)
    {
        const AHousePlayerState* Kid = Cast<AHousePlayerState>(Player);
        if (Kid && Kid->HouseRole == EHouseRole::Hider && !Kid->bCaught)
        {
            Kids.Add(Kid);
        }
    }
    Kids.Sort([](const AHousePlayerState& A, const AHousePlayerState& B) { return A.TimeSurvivedSeconds > B.TimeSurvivedSeconds; });
    return Kids;
}

const AHousePlayerState* UHouseTattletaleRules::FindMom() const
{
    const TArray<TObjectPtr<APlayerState>>& Players = GetMode().GetGameState<AHouseGameState>()->PlayerArray;
    const TObjectPtr<APlayerState>* Found = Players.FindByPredicate([](const APlayerState* Player)
    {
        const AHousePlayerState* State = Cast<AHousePlayerState>(Player);
        return State && State->IsMom();
    });
    return Found ? Cast<AHousePlayerState>(*Found) : nullptr;
}

FHouseVerdict UHouseTattletaleRules::Judge(const EHouseEnding Ending) const
{
    if (Ending == EHouseEnding::AllCaught)
    {
        const AHousePlayerState* Mom = FindMom();
        return {true, TEXT("MOM WINS! Nobody in this family can keep a secret."), TEXT("ALL GROUNDED!"),
            FString::Printf(TEXT("%s turned the whole family against itself."), Mom ? *NameOf(*Mom) : TEXT("Mom"))};
    }
    const TArray<const AHousePlayerState*> Free = FindFreeKids();
    const FString Subtitle = Free.Num() == 1 ? FString::Printf(TEXT("%s is the last kid standing."), *NameOf(*Free[0]))
        : FString::Printf(TEXT("%d kids never told a soul."), Free.Num());
    return {false, TEXT("KIDS WIN! Somebody kept quiet till bedtime."), TEXT("TIME'S UP!"), Subtitle};
}

void UHouseTattletaleRules::AddAwards(TConstArrayView<const AHousePlayerState*> Players, const bool bMomWon, TArray<FHouseAward>& Awards) const
{
    if (bMomWon)
    {
        if (const AHousePlayerState* Mom = FindMom())
        {
            const int32 Helpers = Algo::CountIf(Players, [](const AHousePlayerState* Player) { return Player->bTattletale; });
            FHouseAward& Award = Awards.AddDefaulted_GetRef();
            Award.Id = EHouseAwardId::OriginalMom;
            Award.Title = TEXT("THE ORIGINAL MOM");
            Award.WinnerName = NameOf(*Mom);
            Award.StatLine = Helpers == 0 ? FString(TEXT("Did It All Alone"))
                : FString::Printf(TEXT("Raised %d %s"), Helpers, Helpers == 1 ? TEXT("Tattletale") : TEXT("Tattletales"));
            Award.bMomAward = true;
        }
    }
    else if (const TArray<const AHousePlayerState*> Free = FindFreeKids(); !Free.IsEmpty())
    {
        FHouseAward& Award = Awards.AddDefaulted_GetRef();
        Award.Id = EHouseAwardId::LastKidStanding;
        Award.Title = TEXT("LAST KID STANDING");
        Award.WinnerName = NameOf(*Free[0]);
        Award.StatLine = TEXT("Never Told on Anyone");
    }

    const AHousePlayerState* Best = nullptr;
    for (const AHousePlayerState* Player : Players)
    {
        if (Player->bTattletale && Player->SlipperBonks > (Best ? Best->SlipperBonks : 0)) { Best = Player; }
    }
    if (Best)
    {
        FHouseAward& Award = Awards.AddDefaulted_GetRef();
        Award.Id = EHouseAwardId::TopTattletale;
        Award.Title = TEXT("BIGGEST TATTLETALE");
        Award.WinnerName = NameOf(*Best);
        Award.StatLine = FString::Printf(TEXT("Ratted Out %d"), Best->SlipperBonks);
        Award.bMomAward = true;
    }
}
