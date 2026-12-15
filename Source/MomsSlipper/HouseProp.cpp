#include "HouseProp.h"
#include "HouseWorldRegistry.h"
#include "HouseLighting.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AHouseProp::AHouseProp()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetDormancy(DORM_DormantAll);
    SetNetUpdateFrequency(15.f);
    SetMinNetUpdateFrequency(2.f);
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Furniture"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
    Mesh->SetLinearDamping(0.35f);
    Mesh->SetAngularDamping(0.6f);

    static ConstructorHelpers::FObjectFinder<USoundBase> YeetAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_Move_2-1_Cue"));
    YeetSound = YeetAsset.Object;
}

void AHouseProp::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    HouseLighting::ReceiveAllFloors(*this);
    if (ActorHasTag(TEXT("SmallThrowable")))
    {
        Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    }
    CleanTransform = GetActorTransform();
}

void AHouseProp::EndPlay(EEndPlayReason::Type Reason)
{
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

bool AHouseProp::Sabotage(const FVector& Direction)
{
    if (!HasAuthority() || bSabotaged)
    {
        return false;
    }
    bSabotaged = true;
    FlushNetDormancy();
    PhysicsActiveSeconds = 0.f;
    SetActorTickEnabled(true);
    Mesh->SetSimulatePhysics(true);
    Mesh->AddImpulse(Direction * 420.f + FVector(0, 0, 260), NAME_None, true);
    Mesh->AddAngularImpulseInDegrees(FVector(280, 380, 220), NAME_None, true);
    MulticastPlayYeetSound();
    ForceNetUpdate();
    return true;
}

bool AHouseProp::ApplySlipperImpact(const FVector& Impulse, const FVector& ImpactPoint)
{
    if (!HasAuthority() || !Mesh)
    {
        return false;
    }
    FlushNetDormancy();
    bSabotaged = true;
    PhysicsActiveSeconds = 0.f;
    SetActorTickEnabled(true);
    Mesh->SetSimulatePhysics(true);
    Mesh->WakeAllRigidBodies();
    Mesh->AddImpulse(Impulse, NAME_None, true);
    Mesh->AddAngularImpulseInDegrees(FVector(240.f, 340.f, 200.f), NAME_None, true);
    MulticastPlayYeetSound();
    ForceNetUpdate();
    return true;
}

void AHouseProp::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Mesh || !Mesh->IsSimulatingPhysics())
    {
        SetActorTickEnabled(false);
        return;
    }
    PhysicsActiveSeconds += DeltaSeconds;
    if (PhysicsActiveSeconds >= 3.0f &&
        ((Mesh->GetComponentVelocity().SizeSquared() < 25.f && Mesh->GetPhysicsAngularVelocityInDegrees().SizeSquared() < 25.f) ||
         PhysicsActiveSeconds >= 8.0f))
    {
        Mesh->PutRigidBodyToSleep();
        Mesh->SetSimulatePhysics(false);
        SetActorTickEnabled(false);
        ForceNetUpdate();
    }
}

void AHouseProp::MulticastPlayYeetSound_Implementation()
{
    if (GetNetMode() != NM_DedicatedServer && YeetSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, YeetSound, GetActorLocation(), 1.f, FMath::FRandRange(0.9f, 1.15f));
    }
}

void AHouseProp::ResetProp()
{
    if (!HasAuthority())
    {
        return;
    }
    FlushNetDormancy();
    bSabotaged = false;
    PhysicsActiveSeconds = 0.f;
    SetActorTickEnabled(false);
    Mesh->PutRigidBodyToSleep();
    Mesh->SetSimulatePhysics(false);
    SetActorTransform(CleanTransform, false, nullptr, ETeleportType::TeleportPhysics);
    ForceNetUpdate();
}
