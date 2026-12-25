#include "HouseSpot.h"
#include "HouseBots.h"
#include "HouseWorldRegistry.h"
#include "HouseLighting.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHighlight.h"
#include "HouseMischief.h"
#include "HouseNannyCam.h"
#include "HouseSeeker.h"
#include "HouseSlapstick.h"
#include "HouseSpotAnimatorComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AHouseSpot::AHouseSpot()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetDormancy(DORM_DormantAll);
    SetNetUpdateFrequency(20.f);
    SetMinNetUpdateFrequency(2.f);

    HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Entrance"));
    SetRootComponent(HitBox);
    HitBox->InitBoxExtent(FVector(22, 80, 65));
    HitBox->SetCollisionProfileName(TEXT("BlockAll"));
    HitBox->SetGenerateOverlapEvents(false);

    SpotAnimator = CreateDefaultSubobject<UHouseSpotAnimatorComponent>(TEXT("SpotAnimator"));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PuffMatAsset(TEXT("/Game/House/Materials/M_SkinSolid"));
    PuffMaterial = PuffMatAsset.Object;

    for (int32 i = 0; i < 5; ++i)
    {
        UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("RustlePuff%d"), i));
        Puff->SetupAttachment(HitBox);
        Puff->SetUsingAbsoluteLocation(true);
        Puff->SetUsingAbsoluteRotation(true);
        Puff->SetUsingAbsoluteScale(true);
        Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Puff->SetGenerateOverlapEvents(false);
        Puff->SetCastShadow(false);
        Puff->SetVisibility(false);
        if (SphereAsset.Succeeded())
        {
            Puff->SetStaticMesh(SphereAsset.Object);
        }
        RustlePuffs.Add(Puff);
    }
}

FVector AHouseSpot::GetPromptLocation() const
{
    const FVector HalfSize = HitBox->GetUnscaledBoxExtent();
    return HitBox->GetComponentTransform().TransformPosition(FVector((ExitOffset.X > 0.0 ? 1.0 : -1.0) * (HalfSize.X + 4.0), 0.0, HalfSize.Z + 9.0));
}

void AHouseSpot::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const FLinearColor PuffColor = GetPuffColor();
    for (UStaticMeshComponent* Puff : RustlePuffs)
    {
        if (Puff && PuffMaterial)
        {
            if (UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(PuffMaterial, Puff))
            {
                Dyn->SetVectorParameterValue(TEXT("Color"), PuffColor);
                Dyn->SetScalarParameterValue(TEXT("Roughness"), 0.95f);
                Puff->SetMaterial(0, Dyn);
            }
        }
    }
    if (SpotAnimator)
    {
        SpotAnimator->InitializeVisuals(*this);
    }
    HouseLighting::ReceiveAllFloors(*this);
}

void AHouseSpot::EndPlay(EEndPlayReason::Type Reason)
{
    if (GetWorld())
    {
        GetWorldTimerManager().ClearAllTimersForObject(this);
    }
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

FLinearColor AHouseSpot::GetPuffColor() const
{
    return bLeafy ? FLinearColor(0.16f, 0.42f, 0.08f) : bDusty ? FLinearColor(0.88f, 0.84f, 0.72f) : FLinearColor(0.94f, 0.90f, 0.80f);
}

double AHouseSpot::ServerNow() const
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

EHidingSpotArchetype AHouseSpot::GetResolvedArchetype() const
{
    return UHouseSpotAnimatorComponent::ResolveArchetype(SpotName, GetActorNameOrLabel(), Archetype);
}

FVector AHouseSpot::GetExitLocation() const
{
    return GetActorTransform().TransformPosition(ExitOffset);
}

FVector AHouseSpot::GetOutwardDirection() const
{
    const FVector Dir = (GetExitLocation() - GetActorLocation()).GetSafeNormal2D();
    return Dir.IsNearlyZero() ? -GetActorForwardVector().GetSafeNormal2D() : Dir;
}

FVector AHouseSpot::GetHiddenPoseLocation() const
{
    const FVector Extent = HitBox ? HitBox->GetUnscaledBoxExtent() : FVector(22.f, 80.f, 65.f);
    return GetActorLocation() + FVector(0.0, 0.0, -Extent.Z + 54.0);
}

FRotator AHouseSpot::GetHiddenPoseRotation() const
{
    return GetOutwardDirection().Rotation();
}

FTransform AHouseSpot::GetPeekCameraTransform() const
{
    const FVector Outward = GetOutwardDirection();
    const FRotator Facing = Outward.Rotation();
    const FVector Extent = HitBox ? HitBox->GetUnscaledBoxExtent() : FVector(22.f, 80.f, 65.f);
    const EHidingSpotArchetype Kind = GetResolvedArchetype();

    double HeightOffset = 10.0;
    if (Kind == EHidingSpotArchetype::LiftLid)
    {
        HeightOffset = Extent.Z * 0.42;
    }
    else if (Kind == EHidingSpotArchetype::UnderCover)
    {
        HeightOffset = -Extent.Z * 0.22;
    }

    const FVector Anchor = GetActorLocation() + FVector(0.0, 0.0, HeightOffset);
    const FVector Desired = Anchor + Outward * (Extent.X + 20.0);
    if (!GetWorld())
    {
        return FTransform(Facing, Desired);
    }

    FCollisionQueryParams Query(SCENE_QUERY_STAT(HousePeekCamera), false, this);
    if (IsValid(RepState.Occupant))
    {
        Query.AddIgnoredActor(RepState.Occupant.Get());
    }
    const FVector ExitAir = GetExitLocation() + FVector(0.0, 0.0, FMath::Max(24.0, Extent.Z * 0.45));
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, ExitAir, Desired, ECC_Visibility, Query) ||
        Hit.GetActor() == this)
    {
        return FTransform(Facing, Desired);
    }
    const FVector BackedOff = Hit.ImpactPoint + Outward * 14.0;
    return FTransform(Facing, BackedOff);
}

EHouseHighlight AHouseSpot::GetBustHighlight() const { return EHouseHighlight::SpotBust; }

bool AHouseSpot::IsDoorVisuallyOpen() const
{
    return RepState.State == EHidingSpotState::Entering ||
        RepState.State == EHidingSpotState::Exiting ||
        RepState.State == EHidingSpotState::FlushedOpen ||
        IsValid(RepState.CheckingSeeker);
}

bool AHouseSpot::HasActiveSneezeAlert(double LocalNow) const
{
    return SneezeAlertUntil > LocalNow;
}

bool AHouseSpot::CanEnter(const AHouseHider& Hider) const
{
    return IsOpen() && Hider.Detention == EHouseDetention::Free &&
        RepState.State == EHidingSpotState::Empty &&
        !IsValid(RepState.Occupant) &&
        !IsValid(RepState.Decoy) &&
        !IsValid(RepState.CheckingSeeker);
}

void AHouseSpot::SetDecoy(AHouseDecoy* Decoy)
{
    if (HasAuthority())
    {
        RepState.Decoy = Decoy;
        if (Decoy) { RustleDecoy(); }
        else { FlushSpotNet(); }
    }
}

void AHouseSpot::RustleDecoy()
{
    if (HasAuthority() && RepState.State == EHidingSpotState::Empty && IsValid(RepState.Decoy))
    {
        RaiseEvent(EHidingSpotEvent::RestlessTell);
        HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Rustle);
        ApplySpotState();
        FlushSpotNet();
    }
}

bool AHouseSpot::CanManualCheck(const AHouseSeeker& Seeker) const
{
    return IsOpen() && Seeker.DetentionCheckAllowed() &&
        RepState.State != EHidingSpotState::Exiting &&
        RepState.State != EHidingSpotState::FlushedOpen &&
        RepState.State != EHidingSpotState::CheckedEmpty &&
        !IsValid(RepState.CheckingSeeker);
}

bool AHouseSpot::BeginEnter(AHouseHider& Hider, const double EnteredAt)
{
    if (!HasAuthority() || !CanEnter(Hider) || !GetWorld())
    {
        return false;
    }
    GetWorldTimerManager().ClearTimer(StateTimer);
    const double Now = ServerNow();
    RepState.State = EHidingSpotState::Entering;
    RepState.Occupant = &Hider;
    RepState.CheckingSeeker = nullptr;
    RepState.bOccupantTalking = false;
    RepState.StateStartedAt = EnteredAt > 0.0 ? EnteredAt : Now;
    RepState.StateEndsAt = RepState.StateStartedAt + HouseHidingTiming::EnterDuration;
    RaiseEvent(EHidingSpotEvent::Enter);
    AHouseNannyCam::Hear(*this, GetActorLocation(), EHouseCamAlert::Cupboard);
    ApplySpotState();
    FlushSpotNet();

    TWeakObjectPtr<AHouseHider> Expected(&Hider);
    GetWorldTimerManager().SetTimer(StateTimer, FTimerDelegate::CreateWeakLambda(this, [this, Expected]
    {
        FinishEnter(Expected.Get());
    }), static_cast<float>(FMath::Max(0.01, RepState.StateEndsAt - Now)), false);
    return true;
}

void AHouseSpot::FinishEnter(AHouseHider* Expected)
{
    if (!HasAuthority() || RepState.State != EHidingSpotState::Entering)
    {
        return;
    }
    if (Expected && RepState.Occupant.Get() != Expected)
    {
        return;
    }
    if (!IsValid(RepState.Occupant) || RepState.Occupant->Detention != EHouseDetention::Free)
    {
        ClearOccupantImmediate();
        return;
    }
    RepState.State = EHidingSpotState::Occupied;
    RepState.LastEvent = EHidingSpotEvent::None;
    RepState.StateStartedAt = ServerNow();
    RepState.StateEndsAt = 0.0;
    ApplySpotState();
    FlushSpotNet();
}

bool AHouseSpot::BeginExit(AHouseHider& Hider)
{
    if (!HasAuthority() || RepState.Occupant.Get() != &Hider || !GetWorld())
    {
        return false;
    }
    if (RepState.State != EHidingSpotState::Entering && RepState.State != EHidingSpotState::Occupied)
    {
        return false;
    }
    GetWorldTimerManager().ClearTimer(StateTimer);
    const double Now = ServerNow();
    RepState.State = EHidingSpotState::Exiting;
    RepState.bOccupantTalking = false;
    RepState.StateStartedAt = Now;
    RepState.StateEndsAt = Now + HouseHidingTiming::ExitDuration;
    RaiseEvent(EHidingSpotEvent::Exit);
    AHouseNannyCam::Hear(*this, GetActorLocation(), EHouseCamAlert::Cupboard);
    ApplySpotState();
    FlushSpotNet();

    TWeakObjectPtr<AHouseHider> Expected(&Hider);
    GetWorldTimerManager().SetTimer(StateTimer, FTimerDelegate::CreateWeakLambda(this, [this, Expected]
    {
        FinishExit(Expected.Get());
    }), HouseHidingTiming::ExitDuration, false);
    return true;
}

void AHouseSpot::FinishExit(AHouseHider* Expected)
{
    if (!HasAuthority() || RepState.State != EHidingSpotState::Exiting)
    {
        return;
    }
    if (Expected && RepState.Occupant.Get() != Expected)
    {
        return;
    }
    RepState.State = EHidingSpotState::Empty;
    RepState.LastEvent = EHidingSpotEvent::None;
    RepState.Occupant = nullptr;
    RepState.CheckingSeeker = nullptr;
    RepState.bOccupantTalking = false;
    RepState.StateStartedAt = ServerNow();
    RepState.StateEndsAt = 0.0;
    ApplySpotState();
    FlushSpotNet();
}

bool AHouseSpot::BeginManualCheck(AHouseSeeker& Seeker)
{
    if (!HasAuthority() || IsValid(RepState.CheckingSeeker) || !GetWorld())
    {
        return false;
    }
    if (RepState.State == EHidingSpotState::Exiting || RepState.State == EHidingSpotState::FlushedOpen ||
        RepState.State == EHidingSpotState::CheckedEmpty)
    {
        return false;
    }
    RepState.CheckingSeeker = &Seeker;
    RaiseEvent(EHidingSpotEvent::MomCheckStart);
    Seeker.BeginSpotCheck(*this, HouseHidingTiming::MomCheckWindup);
    ApplySpotState();
    FlushSpotNet();

    GetWorldTimerManager().ClearTimer(CheckTimer);
    GetWorldTimerManager().SetTimer(CheckTimer, this, &ThisClass::ResolveManualCheck,
        HouseHidingTiming::MomCheckWindup, false);
    return true;
}

void AHouseSpot::ResolveManualCheck()
{
    if (!HasAuthority())
    {
        return;
    }
    AHouseSeeker* Seeker = RepState.CheckingSeeker.Get();
    AHouseHider* Hider = RepState.Occupant.Get();
    RepState.CheckingSeeker = nullptr;

    if (IsValid(Hider) && Hider->HideSpot == this && Hider->Detention == EHouseDetention::Free)
    {
        // Detach the occupant before flushing so FlushFromSpot does not reset the spot itself.
        // If the flush is refused (wrong phase, protected kid), restore the spot so it never
        // reports "empty" while a kid is still inside it.
        const FHouseSpotRepState PriorState = RepState;
        RepState.Occupant = nullptr;
        const bool bCaught = [&]()
        {
            if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
            {
                return Mode->CatchFromSpot(Hider, *this, false, Seeker);
            }
            return Hider->FlushFromSpot(*this, false);
        }();

        if (bCaught)
        {
            GetWorldTimerManager().ClearTimer(StateTimer);
            const double Now = ServerNow();
            RepState.State = EHidingSpotState::FlushedOpen;
            RepState.Occupant = nullptr;
            RepState.bOccupantTalking = false;
            RepState.StateStartedAt = Now;
            RepState.StateEndsAt = Now + HouseHidingTiming::FlushedOpenDuration;
            RaiseEvent(EHidingSpotEvent::FlushedManual);
            ApplySpotState();
            FlushSpotNet();
            GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishFlushedOpen,
                HouseHidingTiming::FlushedOpenDuration, false);
            return;
        }

        RepState = PriorState;
        RepState.CheckingSeeker = nullptr;
        ApplySpotState();
        FlushSpotNet();
        if (IsValid(Seeker))
        {
            Seeker->BeginSpotCheckRecovery(HouseHidingTiming::MomCheckEmptyRecovery);
        }
        return;
    }

    if (AHouseDecoy* Decoy = RepState.Decoy.Get())
    {
        Decoy->Pop(Seeker);
    }
    const double Now = ServerNow();
    if (RepState.State == EHidingSpotState::Empty || !IsValid(Hider))
    {
        RepState.Occupant = nullptr;
        RepState.State = EHidingSpotState::CheckedEmpty;
        RepState.bOccupantTalking = false;
        RepState.StateStartedAt = Now;
        RepState.StateEndsAt = Now + HouseHidingTiming::EmptyCheckFlashDuration;
        RaiseEvent(EHidingSpotEvent::MomCheckEmpty);
        ApplySpotState();
        FlushSpotNet();

        if (GetWorld())
        {
            GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishCheckedEmpty,
                HouseHidingTiming::EmptyCheckFlashDuration, false);
        }
    }
    else
    {
        ApplySpotState();
        FlushSpotNet();
    }
    if (IsValid(Seeker))
    {
        Seeker->BeginSpotCheckRecovery(HouseHidingTiming::MomCheckEmptyRecovery);
    }
}

bool AHouseSpot::HandleSlipperImpact(const FVector& ImpactPoint, AHouseSeeker* Thrower)
{
    if (!HasAuthority())
    {
        return false;
    }
    GetWorldTimerManager().ClearTimer(CheckTimer);
    RepState.CheckingSeeker = nullptr;

    AHouseHider* Hider = RepState.Occupant.Get();
    if (IsValid(Hider) && Hider->HideSpot == this && Hider->Detention == EHouseDetention::Free)
    {
        const FHouseSpotRepState PriorState = RepState;
        RepState.Occupant = nullptr;
        bool bCaught = false;
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            bCaught = Mode->CatchFromSpot(Hider, *this, true, Thrower);
        }
        else
        {
            bCaught = Hider->FlushFromSpot(*this, true);
        }

        if (bCaught)
        {
            GetWorldTimerManager().ClearTimer(StateTimer);
            const double Now = ServerNow();
            RepState.State = EHidingSpotState::FlushedOpen;
            RepState.Occupant = nullptr;
            RepState.bOccupantTalking = false;
            RepState.StateStartedAt = Now;
            RepState.StateEndsAt = Now + HouseHidingTiming::FlushedOpenDuration;
            RaiseEvent(EHidingSpotEvent::FlushedSlipper);
            ApplySpotState();
            FlushSpotNet();

            if (GetWorld())
            {
                GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishFlushedOpen,
                    HouseHidingTiming::FlushedOpenDuration, false);
            }
            return true;
        }
        RepState = PriorState;
    }

    if (AHouseDecoy* Decoy = RepState.Decoy.Get())
    {
        // Still a miss: the slipper carries on and Mom pays for it.
        Decoy->Pop(Thrower);
    }
    if (RepState.State == EHidingSpotState::Empty)
    {
        GetWorldTimerManager().ClearTimer(StateTimer);
        const double Now = ServerNow();
        RepState.State = EHidingSpotState::CheckedEmpty;
        RepState.StateStartedAt = Now;
        RepState.StateEndsAt = Now + HouseHidingTiming::EmptyCheckFlashDuration;
        RaiseEvent(EHidingSpotEvent::MomCheckEmpty);
        ApplySpotState();
        FlushSpotNet();

        if (GetWorld())
        {
            GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishCheckedEmpty,
                HouseHidingTiming::EmptyCheckFlashDuration, false);
        }
    }
    else
    {
        // Nobody was caught, but the slipper may have cut Mom's check short: shut the door for everyone.
        ApplySpotState();
        FlushSpotNet();
    }
    return false;
}

void AHouseSpot::FinishFlushedOpen()
{
    if (!HasAuthority() || RepState.State != EHidingSpotState::FlushedOpen)
    {
        return;
    }
    RepState.State = EHidingSpotState::Empty;
    RepState.LastEvent = EHidingSpotEvent::None;
    RepState.StateStartedAt = ServerNow();
    RepState.StateEndsAt = 0.0;
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::FinishCheckedEmpty()
{
    if (!HasAuthority() || RepState.State != EHidingSpotState::CheckedEmpty)
    {
        return;
    }
    RepState.State = EHidingSpotState::Empty;
    RepState.LastEvent = EHidingSpotEvent::None;
    RepState.StateStartedAt = ServerNow();
    RepState.StateEndsAt = 0.0;
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::NotifySneeze(bool bSuppressed)
{
    if (!HasAuthority())
    {
        return;
    }
    RaiseEvent(bSuppressed ? EHidingSpotEvent::SneezeSuppress : EHidingSpotEvent::SneezeFail);
    if (!bSuppressed)
    {
        HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Sneeze);
        AHouseNannyCam::Hear(*this, GetActorLocation(), EHouseCamAlert::Sneeze);
    }
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::NotifyRestlessTell()
{
    if (!HasAuthority() || RepState.State != EHidingSpotState::Occupied)
    {
        return;
    }
    RaiseEvent(EHidingSpotEvent::RestlessTell);
    HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Rustle);
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::NotifyFart()
{
    if (!HasAuthority())
    {
        return;
    }
    RaiseEvent(EHidingSpotEvent::Fart);
    HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Fart);
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::SetOccupantTalking(bool bTalking)
{
    if (!HasAuthority() || RepState.bOccupantTalking == bTalking)
    {
        return;
    }
    RepState.bOccupantTalking = bTalking;
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::ClearOccupantImmediate(AHouseHider* Expected)
{
    if (!HasAuthority())
    {
        return;
    }
    if (Expected && RepState.Occupant.Get() != Expected)
    {
        return;
    }
    GetWorldTimerManager().ClearTimer(StateTimer);
    RepState.Occupant = nullptr;
    RepState.bOccupantTalking = false;
    if (RepState.State == EHidingSpotState::Entering || RepState.State == EHidingSpotState::Occupied ||
        RepState.State == EHidingSpotState::Exiting)
    {
        RepState.State = EHidingSpotState::Empty;
        RepState.LastEvent = EHidingSpotEvent::None;
        RepState.StateStartedAt = ServerNow();
        RepState.StateEndsAt = 0.0;
    }
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::ClearCheckingSeeker(AHouseSeeker* Expected)
{
    if (!HasAuthority() || (Expected && RepState.CheckingSeeker.Get() != Expected))
    {
        return;
    }
    GetWorldTimerManager().ClearTimer(CheckTimer);
    RepState.CheckingSeeker = nullptr;
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::ResetForNewRound()
{
    if (!HasAuthority())
    {
        return;
    }
    if (GetWorld())
    {
        GetWorldTimerManager().ClearTimer(StateTimer);
        GetWorldTimerManager().ClearTimer(CheckTimer);
    }
    RepState = FHouseSpotRepState();
    ApplySpotState();
    FlushSpotNet();
}

void AHouseSpot::RaiseEvent(const EHidingSpotEvent Event)
{
    RepState.LastEvent = Event;
    RepState.EventAt = ServerNow();
    ++RepState.EventId;
}

void AHouseSpot::FlushSpotNet()
{
    FlushNetDormancy();
    ForceNetUpdate();
}

void AHouseSpot::OnRep_SpotState()
{
    ApplySpotState();
}

void AHouseSpot::ApplySpotState()
{
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (RepState.EventId == 0 && LastProcessedEventId != 0)
    {
        // A new round.
        LastProcessedEventId = 0;
        SneezeAlertUntil = 0.0;
        if (SpotAnimator)
        {
            SpotAnimator->ResetVisuals();
        }
        return;
    }
    EHidingSpotEvent Event = EHidingSpotEvent::None;
    if (RepState.EventId != LastProcessedEventId)
    {
        LastProcessedEventId = RepState.EventId;
        // Late joiners get the spot as it is now, without the old sneeze, fart or bust that led there.
        if (HouseMischief::IsFresh(GetWorld(), RepState.EventAt))
        {
            Event = RepState.LastEvent;
        }
        if (Event == EHidingSpotEvent::SneezeFail)
        {
            SneezeAlertUntil = Now + HouseHidingTiming::SneezeAlertDuration;
        }
    }
    if (SpotAnimator)
    {
        SpotAnimator->HandleSpotEvent(RepState.State, Event, RepState.bOccupantTalking);
    }
    if (Event != EHidingSpotEvent::None) { OnSpotEvent(Event); }

    if (AHouseHider* Hider = RepState.Occupant.Get())
    {
        Hider->SyncHiddenVisibility();
    }
}

void AHouseSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseSpot, RepState);
}
