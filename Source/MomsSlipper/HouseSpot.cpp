#include "HouseSpot.h"
#include "HouseWorldRegistry.h"
#include "HouseLighting.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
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

    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
    Label->SetupAttachment(HitBox);
    Label->SetRelativeLocation(FVector(-24, 0, 72));
    Label->SetRelativeRotation(FRotator(0, 180, 0));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(30);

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

void AHouseSpot::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Label->SetText(FText::AsCultureInvariant(SpotName));
    const FVector HalfSize = HitBox->GetUnscaledBoxExtent();
    BaseLabelLocation = FVector(-HalfSize.X - 4, 0, HalfSize.Z + 9);
    Label->SetRelativeLocation(BaseLabelLocation);
}

void AHouseSpot::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    BaseLabelLocation = Label->GetRelativeLocation();
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const FLinearColor PuffColor = bDusty ? FLinearColor(0.88f, 0.84f, 0.72f) : FLinearColor(0.94f, 0.90f, 0.80f);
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

bool AHouseSpot::HasActiveBustedBanner(double LocalNow) const
{
    return BustedBannerUntil > LocalNow;
}

void AHouseSpot::SetOccupant(AHouseHider* Hider)
{
    if (!HasAuthority())
    {
        return;
    }
    if (Hider)
    {
        RepState.Occupant = Hider;
        RepState.State = EHidingSpotState::Occupied;
        RepState.StateStartedAt = ServerNow();
        RepState.StateEndsAt = 0.0;
        OnRep_SpotState();
        FlushSpotNet();
    }
    else
    {
        ClearOccupantImmediate();
    }
}

bool AHouseSpot::CanEnter(const AHouseHider& Hider) const
{
    return Hider.Detention == EHouseDetention::Free &&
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
        RepState.LastEvent = EHidingSpotEvent::RestlessTell;
        ++RepState.EventId;
        OnRep_SpotState();
        FlushSpotNet();
    }
}

bool AHouseSpot::CanManualCheck(const AHouseSeeker& Seeker) const
{
    return Seeker.DetentionCheckAllowed() &&
        RepState.State != EHidingSpotState::Exiting &&
        RepState.State != EHidingSpotState::FlushedOpen &&
        RepState.State != EHidingSpotState::CheckedEmpty &&
        !IsValid(RepState.CheckingSeeker);
}

bool AHouseSpot::BeginEnter(AHouseHider& Hider)
{
    if (!HasAuthority() || !CanEnter(Hider) || !GetWorld())
    {
        return false;
    }
    GetWorldTimerManager().ClearTimer(StateTimer);
    const double Now = ServerNow();
    RepState.State = EHidingSpotState::Entering;
    RepState.LastEvent = EHidingSpotEvent::Enter;
    RepState.Occupant = &Hider;
    RepState.CheckingSeeker = nullptr;
    RepState.bOccupantTalking = false;
    RepState.StateStartedAt = Now;
    RepState.StateEndsAt = Now + HouseHidingTiming::EnterDuration;
    ++RepState.EventId;
    OnRep_SpotState();
    FlushSpotNet();

    TWeakObjectPtr<AHouseHider> Expected(&Hider);
    GetWorldTimerManager().SetTimer(StateTimer, [this, Expected]()
    {
        FinishEnter(Expected.Get());
    }, HouseHidingTiming::EnterDuration, false);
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
    OnRep_SpotState();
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
    RepState.LastEvent = EHidingSpotEvent::Exit;
    RepState.bOccupantTalking = false;
    RepState.StateStartedAt = Now;
    RepState.StateEndsAt = Now + HouseHidingTiming::ExitDuration;
    ++RepState.EventId;
    OnRep_SpotState();
    FlushSpotNet();

    TWeakObjectPtr<AHouseHider> Expected(&Hider);
    GetWorldTimerManager().SetTimer(StateTimer, [this, Expected]()
    {
        FinishExit(Expected.Get());
    }, HouseHidingTiming::ExitDuration, false);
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
    OnRep_SpotState();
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
    RepState.LastEvent = EHidingSpotEvent::MomCheckStart;
    ++RepState.EventId;
    Seeker.BeginSpotCheck(*this, HouseHidingTiming::MomCheckWindup);
    OnRep_SpotState();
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
                return Mode->CatchFromSpot(Hider, *this, false);
            }
            return Hider->FlushFromSpot(*this, false);
        }();

        if (bCaught)
        {
            GetWorldTimerManager().ClearTimer(StateTimer);
            const double Now = ServerNow();
            RepState.State = EHidingSpotState::FlushedOpen;
            RepState.LastEvent = EHidingSpotEvent::FlushedManual;
            RepState.Occupant = nullptr;
            RepState.bOccupantTalking = false;
            RepState.StateStartedAt = Now;
            RepState.StateEndsAt = Now + HouseHidingTiming::FlushedOpenDuration;
            ++RepState.EventId;
            OnRep_SpotState();
            FlushSpotNet();
            GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishFlushedOpen,
                HouseHidingTiming::FlushedOpenDuration, false);
            return;
        }

        RepState = PriorState;
        RepState.CheckingSeeker = nullptr;
        OnRep_SpotState();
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
        RepState.LastEvent = EHidingSpotEvent::MomCheckEmpty;
        RepState.bOccupantTalking = false;
        RepState.StateStartedAt = Now;
        RepState.StateEndsAt = Now + HouseHidingTiming::EmptyCheckFlashDuration;
        ++RepState.EventId;
        OnRep_SpotState();
        FlushSpotNet();

        if (GetWorld())
        {
            GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishCheckedEmpty,
                HouseHidingTiming::EmptyCheckFlashDuration, false);
        }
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
            bCaught = Mode->CatchFromSpot(Hider, *this, true);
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
            RepState.LastEvent = EHidingSpotEvent::FlushedSlipper;
            RepState.Occupant = nullptr;
            RepState.bOccupantTalking = false;
            RepState.StateStartedAt = Now;
            RepState.StateEndsAt = Now + HouseHidingTiming::FlushedOpenDuration;
            ++RepState.EventId;
            OnRep_SpotState();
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
        RepState.LastEvent = EHidingSpotEvent::MomCheckEmpty;
        RepState.StateStartedAt = Now;
        RepState.StateEndsAt = Now + HouseHidingTiming::EmptyCheckFlashDuration;
        ++RepState.EventId;
        OnRep_SpotState();
        FlushSpotNet();

        if (GetWorld())
        {
            GetWorldTimerManager().SetTimer(StateTimer, this, &ThisClass::FinishCheckedEmpty,
                HouseHidingTiming::EmptyCheckFlashDuration, false);
        }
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
    OnRep_SpotState();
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
    OnRep_SpotState();
    FlushSpotNet();
}

void AHouseSpot::NotifySneeze(bool bSuppressed)
{
    if (!HasAuthority())
    {
        return;
    }
    RepState.LastEvent = bSuppressed ? EHidingSpotEvent::SneezeSuppress : EHidingSpotEvent::SneezeFail;
    ++RepState.EventId;
    OnRep_SpotState();
    FlushSpotNet();
}

void AHouseSpot::NotifyRestlessTell()
{
    if (!HasAuthority() || RepState.State != EHidingSpotState::Occupied)
    {
        return;
    }
    RepState.LastEvent = EHidingSpotEvent::RestlessTell;
    ++RepState.EventId;
    OnRep_SpotState();
    FlushSpotNet();
}

void AHouseSpot::NotifyFart()
{
    if (!HasAuthority())
    {
        return;
    }
    RepState.LastEvent = EHidingSpotEvent::Fart;
    ++RepState.EventId;
    OnRep_SpotState();
    FlushSpotNet();
}

void AHouseSpot::SetOccupantTalking(bool bTalking)
{
    if (!HasAuthority() || RepState.bOccupantTalking == bTalking)
    {
        return;
    }
    RepState.bOccupantTalking = bTalking;
    OnRep_SpotState();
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
    OnRep_SpotState();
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
    OnRep_SpotState();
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
    LastProcessedEventId = 0;
    SneezeAlertUntil = 0.0;
    BustedBannerUntil = 0.0;
    if (SpotAnimator)
    {
        SpotAnimator->ResetVisuals();
    }
    FlushSpotNet();
}

void AHouseSpot::FlushSpotNet()
{
    FlushNetDormancy();
    ForceNetUpdate();
}

void AHouseSpot::TriggerShake(float Intensity, float Duration)
{
    if (HasAuthority())
    {
        NotifySneeze(false);
    }
    else if (SpotAnimator)
    {
        SpotAnimator->TriggerLegacyShake(Intensity, Duration);
    }
}

void AHouseSpot::OnRep_SpotState()
{
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (RepState.EventId != LastProcessedEventId)
    {
        LastProcessedEventId = RepState.EventId;
        if (RepState.LastEvent == EHidingSpotEvent::SneezeFail)
        {
            SneezeAlertUntil = Now + HouseHidingTiming::SneezeAlertDuration;
        }
        else if (RepState.LastEvent == EHidingSpotEvent::FlushedSlipper ||
                 RepState.LastEvent == EHidingSpotEvent::FlushedManual)
        {
            BustedBannerUntil = Now + HouseHidingTiming::BustedBannerDuration;
        }
        if (SpotAnimator)
        {
            SpotAnimator->HandleSpotEvent(RepState.State, RepState.LastEvent, RepState.bOccupantTalking);
        }
    }
    else if (SpotAnimator)
    {
        SpotAnimator->SetVoiceActive(RepState.bOccupantTalking);
        if (RepState.State == EHidingSpotState::Empty)
        {
            SpotAnimator->HandleSpotEvent(RepState.State, EHidingSpotEvent::None, false);
        }
    }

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
