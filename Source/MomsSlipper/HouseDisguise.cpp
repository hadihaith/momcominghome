#include "HouseDisguise.h"
#include "HouseBots.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HouseCage.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseMischief.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float ShellPopSeconds = 0.3f;
    constexpr float TauntWobbleSeconds = 0.7f;
    /** A comic book lying flat still has to be hittable. */
    constexpr double ShellMinHalfSize = 9.0;
}

UHouseDisguiseComponent::UHouseDisguiseComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    SetIsReplicatedByDefault(true);
    static ConstructorHelpers::FObjectFinder<USoundBase> ChangeAsset(TEXT("/Game/House/Audio/Modes/SC_Disguise"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TauntAsset(TEXT("/Game/House/Audio/Modes/SC_PropTaunt"));
    ChangeSound = ChangeAsset.Object;
    TauntSound = TauntAsset.Object;
}

void UHouseDisguiseComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHouseDisguiseComponent, State);
    DOREPLIFETIME(UHouseDisguiseComponent, Taunt);
    DOREPLIFETIME_CONDITION(UHouseDisguiseComponent, NextTauntAt, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UHouseDisguiseComponent, ReadyAt, COND_OwnerOnly);
}

AHouseHider& UHouseDisguiseComponent::GetKid() const { return *CastChecked<AHouseHider>(GetOwner()); }

float UHouseDisguiseComponent::GetCooldownRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(ReadyAt - HouseMischief::ServerNow(GetWorld())));
}

bool UHouseDisguiseComponent::IsShell(const UPrimitiveComponent* Component) const { return Component && Component == HitBox; }

bool UHouseDisguiseComponent::CanDisguise() const
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    return Game && Game->MatchMode == EHouseMatchMode::ToyPropHunt &&
        (Game->Round.Phase == EHousePhase::Chaos || Game->Round.Phase == EHousePhase::Hunt) &&
        GetKid().IsFreeOnFoot() && !AHouseCage::FindActiveFor(GetKid());
}

bool UHouseDisguiseComponent::CanReach(const AHouseProp& Prop, const float Slack) const
{
    const UStaticMesh* Asset = Prop.Mesh ? Prop.Mesh->GetStaticMesh().Get() : nullptr;
    if (!Asset || Prop.IsActorBeingDestroyed() || Prop.Mesh->Bounds.BoxExtent.GetMax() > HouseDisguiseTuning::MaxHalfSize)
    {
        return false;
    }
    const FVector From = GetKid().GetActorLocation();
    const FVector To = Prop.Mesh->Bounds.Origin;
    if (FVector::DistSquared(From, To) > FMath::Square(HouseDisguiseTuning::Reach + Slack))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseDisguiseReach), false, GetOwner());
    Query.AddIgnoredActor(&Prop);
    return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Query);
}

AHouseProp* UHouseDisguiseComponent::FindPropInView() const
{
    const APlayerController* Player = Cast<APlayerController>(GetKid().GetController());
    if (!Player || !CanDisguise())
    {
        return nullptr;
    }
    FVector Eye;
    FRotator Look;
    Player->GetPlayerViewPoint(Eye, Look);
    const FVector Aim = Look.Vector();
    AHouseProp* Best = nullptr;
    double BestDot = FMath::Cos(FMath::DegreesToRadians(HouseDisguiseTuning::LookDegrees));
    for (AHouseProp* Prop : UHouseWorldRegistry::Get<AHouseProp>(GetWorld()))
    {
        const double Dot = FVector::DotProduct((Prop->Mesh->Bounds.Origin - Eye).GetSafeNormal(), Aim);
        if (Prop != State.Prop && Dot > BestDot && CanReach(*Prop, 0.f))
        {
            Best = Prop;
            BestDot = Dot;
        }
    }
    return Best;
}

bool UHouseDisguiseComponent::HandleInteract()
{
    if (GetCooldownRemaining() <= 0.f)
    {
        if (AHouseProp* Prop = FindPropInView())
        {
            ServerBecome(Prop);
            return true;
        }
    }
    if (IsDisguised())
    {
        ServerDrop();
        return true;
    }
    return false;
}

void UHouseDisguiseComponent::RequestToggleLock() { ServerToggleLock(); }
void UHouseDisguiseComponent::ServerBecome_Implementation(AHouseProp* Prop) { Become(Prop); }
void UHouseDisguiseComponent::ServerDrop_Implementation() { Drop(); }
void UHouseDisguiseComponent::ServerToggleLock_Implementation() { SetLocked(!State.bLocked); }

bool UHouseDisguiseComponent::Become(AHouseProp* Prop)
{
    if (!GetOwner()->HasAuthority() || !IsValid(Prop) || Prop == State.Prop || GetCooldownRemaining() > 0.f ||
        !CanDisguise() || !CanReach(*Prop, HouseMischiefTuning::ServerRangeSlack))
    {
        return false;
    }
    State.Prop = Prop;
    State.bLocked = false;
    ReadyAt = HouseMischief::ServerNow(GetWorld()) + HouseDisguiseTuning::CooldownSeconds;
    PutOffTaunt();
    ApplyDisguise();
    GetOwner()->ForceNetUpdate();
    return true;
}

void UHouseDisguiseComponent::Drop()
{
    if (GetOwner()->HasAuthority() && IsDisguised())
    {
        State = FHouseDisguise();
        ReadyAt = HouseMischief::ServerNow(GetWorld()) + HouseDisguiseTuning::CooldownSeconds;
        ApplyDisguise();
        GetOwner()->ForceNetUpdate();
    }
}

void UHouseDisguiseComponent::SetLocked(const bool bLock)
{
    if (GetOwner()->HasAuthority() && IsDisguised())
    {
        State.bLocked = bLock;
        // Squared up a little: things people put down rarely stand at 37 degrees.
        State.LockedYaw = FMath::GridSnap(static_cast<float>(GetOwner()->GetActorRotation().Yaw), 15.f);
        GetOwner()->ForceNetUpdate();
    }
}

float UHouseDisguiseComponent::GetTauntRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(NextTauntAt - HouseMischief::ServerNow(GetWorld())));
}

void UHouseDisguiseComponent::PutOffTaunt()
{
    NextTauntAt = HouseMischief::ServerNow(GetWorld()) + FMath::FRandRange(HouseDisguiseTuning::TauntMinSeconds, HouseDisguiseTuning::TauntMaxSeconds);
}

void UHouseDisguiseComponent::OnRep_State() { ApplyDisguise(); }

void UHouseDisguiseComponent::ApplyDisguise()
{
    if (ShownProp == State.Prop)
    {
        return;
    }
    ClearShell();
    ShownProp = State.Prop;
    if (State.Prop)
    {
        BuildShell(*State.Prop);
    }
    SetComponentTickEnabled(IsDisguised());
    GetKid().SyncHiddenVisibility();
    if (GetNetMode() != NM_DedicatedServer && ChangeSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, ChangeSound, GetOwner()->GetActorLocation(), 1.f, IsDisguised() ? 1.f : 0.8f, 0.f,
            HouseMischief::MakeAttenuation(*this, 220.f, 1300.f));
    }
}

void UHouseDisguiseComponent::OnRep_Taunt()
{
    if (Taunt.Count > 0 && GetNetMode() != NM_DedicatedServer && TauntSound && HouseMischief::IsFresh(GetWorld(), Taunt.At))
    {
        UGameplayStatics::PlaySoundAtLocation(this, TauntSound, GetOwner()->GetActorLocation(), 1.f, 1.f, 0.f,
            HouseMischief::MakeAttenuation(*this, 350.f, 2400.f));
    }
}

void UHouseDisguiseComponent::BuildShell(const AHouseProp& Prop)
{
    Shell = NewObject<USceneComponent>(GetOwner());
    Shell->SetupAttachment(GetOwner()->GetRootComponent());
    Shell->SetUsingAbsoluteRotation(true);
    Shell->RegisterComponent();
    ShellYaw = GetOwner()->GetActorRotation().Yaw;
    ShellAge = 0.f;

    // The way it stands in the level, minus the way it faces, so a copy of something lying on its side lies there as well.
    const FTransform& Clean = Prop.GetCleanTransform();
    const FTransform Facing(FRotator(0, Clean.Rotator().Yaw, 0), Clean.GetLocation());
    TInlineComponentArray<UStaticMeshComponent*> Sources(&Prop);
    TArray<FTransform> Places;
    FBox Bounds(ForceInit);
    for (const UStaticMeshComponent* Source : Sources)
    {
        const FTransform InProp = Source->GetComponentTransform().GetRelativeTransform(Prop.GetActorTransform());
        const FTransform& Place = Places.Add_GetRef((InProp * Clean).GetRelativeTransform(Facing));
        if (Source->GetStaticMesh() && Source->IsVisible())
        {
            Bounds += Source->GetStaticMesh()->GetBoundingBox().TransformBy(Place);
        }
    }
    const FVector ToFloor(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z);

    if (GetNetMode() != NM_DedicatedServer)
    {
        for (int32 Index = 0; Index < Sources.Num(); ++Index)
        {
            const UStaticMeshComponent* Source = Sources[Index];
            if (!Source->GetStaticMesh() || !Source->IsVisible())
            {
                continue;
            }
            UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
            Part->SetupAttachment(Shell);
            Part->SetStaticMesh(Source->GetStaticMesh());
            for (int32 Slot = 0; Slot < Source->GetNumMaterials(); ++Slot)
            {
                Part->SetMaterial(Slot, Source->GetMaterial(Slot));
            }
            Part->SetCollisionProfileName(TEXT("NoCollision"));
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetLightingChannels(true, true, true);
            // As far as the real one, or the one still standing in the distance would be the kid.
            Part->SetCullDistance(Source->LDMaxDrawDistance);
            Part->SetRelativeTransform(FTransform(Places[Index].GetRotation(), Places[Index].GetLocation() + ToFloor, Places[Index].GetScale3D()));
            Part->RegisterComponent();
            Parts.Add(Part);
        }
    }

    HitBox = NewObject<UBoxComponent>(GetOwner());
    HitBox->SetupAttachment(Shell);
    const FVector Half = Bounds.GetExtent().ComponentMax(FVector(ShellMinHalfSize));
    HitBox->SetBoxExtent(Half, false);
    HitBox->SetRelativeLocation(FVector(0, 0, Half.Z));
    HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    HitBox->SetCollisionObjectType(ECC_WorldDynamic);
    HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    // The slipper, and the line of sight Mom aims it along.
    HitBox->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
    HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    HitBox->SetGenerateOverlapEvents(false);
    HitBox->SetCanEverAffectNavigation(false);
    HitBox->RegisterComponent();
    MoveShell(0.f);
}

void UHouseDisguiseComponent::ClearShell()
{
    for (UStaticMeshComponent* Part : Parts)
    {
        Part->DestroyComponent();
    }
    Parts.Reset();
    if (HitBox)
    {
        HitBox->DestroyComponent();
        HitBox = nullptr;
    }
    if (Shell)
    {
        Shell->DestroyComponent();
        Shell = nullptr;
    }
}

void UHouseDisguiseComponent::MoveShell(const float DeltaSeconds)
{
    const ACharacter& Kid = GetKid();
    ShellAge += DeltaSeconds;
    const float Wanted = State.bLocked ? State.LockedYaw : static_cast<float>(Kid.GetActorRotation().Yaw);
    ShellYaw += FMath::FindDeltaAngleDegrees(ShellYaw, Wanted) * FMath::Min(1.f, DeltaSeconds * 18.f);

    // Hops along when it moves and giggles when it must, but stands as still as any other lamp the rest of the time.
    const float Time = GetWorld()->GetTimeSeconds();
    const float Pace = FMath::Clamp(static_cast<float>(Kid.GetVelocity().Size2D()) / 400.f, 0.f, 1.f);
    const float Since = static_cast<float>(HouseMischief::ServerNow(GetWorld()) - Taunt.At);
    const float Giggle = Since >= 0.f && Since < TauntWobbleSeconds ? 1.f - Since / TauntWobbleSeconds : 0.f;
    const float Hop = 9.f * Pace * FMath::Abs(FMath::Sin(Time * 13.f)) + 6.f * Giggle * FMath::Abs(FMath::Sin(Since * 24.f));
    const float Waddle = 7.f * Pace * FMath::Sin(Time * 13.f) + 9.f * Giggle * FMath::Sin(Since * 34.f);
    const float Pop = FMath::Clamp(ShellAge / ShellPopSeconds, 0.f, 1.f);
    const float Size = Pop >= 1.f ? 1.f : FMath::Lerp(0.3f, 1.f, Pop) + 0.22f * FMath::Sin(Pop * UE_PI);

    Shell->SetRelativeLocation(FVector(0, 0, Hop - Kid.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
    Shell->SetWorldRotation(FRotator(0, ShellYaw, Waddle));
    Shell->SetRelativeScale3D(FVector(Size));
}

void UHouseDisguiseComponent::TickComponent(const float DeltaSeconds, const ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaSeconds, TickType, TickFunction);
    if (!Shell)
    {
        return;
    }
    MoveShell(DeltaSeconds);
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (!GetOwner()->HasAuthority() || !Game || Game->Round.Phase != EHousePhase::Hunt)
    {
        return;
    }
    if (AHousePlayerState* Player = GetKid().GetPlayerState<AHousePlayerState>())
    {
        Player->TimeDisguisedSeconds += DeltaSeconds;
    }
    if (HouseMischief::ServerNow(GetWorld()) >= NextTauntAt)
    {
        ++Taunt.Count;
        Taunt.At = HouseMischief::ServerNow(GetWorld());
        PutOffTaunt();
        OnRep_Taunt();
        HouseBots::MakeNoise(*GetOwner(), GetOwner()->GetActorLocation(), EHouseNoise::Squeak);
        GetOwner()->ForceNetUpdate();
    }
}

void UHousePropHuntRules::BeginHunt()
{
    // Nobody giggles the second Mom walks in, however long ago they dressed up.
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetMode().GetWorld()))
    {
        Kid->GetDisguise()->PutOffTaunt();
    }
}

FHouseVerdict UHousePropHuntRules::Judge(const EHouseEnding Ending) const
{
    if (Ending == EHouseEnding::AllCaught)
    {
        return {true, TEXT("MOM WINS! She knows her own furniture."), TEXT("ALL CAUGHT!"), TEXT("Nobody fools Mom with her own lamp.")};
    }
    return {false, TEXT("KIDS WIN! Mom never found the right lamp."), TEXT("TIME'S UP!"), TEXT("Mom walked right past them. Twice.")};
}

void UHousePropHuntRules::AddAwards(TConstArrayView<const AHousePlayerState*> Players, bool, TArray<FHouseAward>& Awards) const
{
    const AHousePlayerState* Best = nullptr;
    for (const AHousePlayerState* Player : Players)
    {
        if (Player->TimeDisguisedSeconds > (Best ? Best->TimeDisguisedSeconds : 1.f)) { Best = Player; }
    }
    if (Best)
    {
        FHouseAward& Award = Awards.AddDefaulted_GetRef();
        Award.Id = EHouseAwardId::MasterOfDisguise;
        Award.Title = TEXT("MASTER OF DISGUISE");
        Award.WinnerName = NameOf(*Best);
        Award.StatLine = FString::Printf(TEXT("Furniture for %ds"), FMath::RoundToInt(Best->TimeDisguisedSeconds));
    }
}
