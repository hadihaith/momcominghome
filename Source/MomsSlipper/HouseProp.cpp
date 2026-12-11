#include "HouseProp.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AHouseProp::AHouseProp()
{
    bReplicates = true;
    SetReplicateMovement(true);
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
    CleanTransform = GetActorTransform();
}

bool AHouseProp::Sabotage(const FVector& Direction)
{
    if (!HasAuthority() || bSabotaged)
    {
        return false;
    }
    bSabotaged = true;
    Mesh->SetSimulatePhysics(true);
    Mesh->AddImpulse(Direction * 420.f + FVector(0, 0, 260), NAME_None, true);
    Mesh->AddAngularImpulseInDegrees(FVector(280, 380, 220), NAME_None, true);
    MulticastPlayYeetSound();
    ForceNetUpdate();
    return true;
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
    bSabotaged = false;
    Mesh->SetSimulatePhysics(false);
    SetActorTransform(CleanTransform, false, nullptr, ETeleportType::TeleportPhysics);
    ForceNetUpdate();
}
