#include "HouseProp.h"
#include "HouseWorldRegistry.h"
#include "HouseLighting.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

FString HouseProps::WithArticle(const FString& PropName)
{
    FString Name = PropName.ToLower();
    for (const TCHAR* Owner : {TEXT("the "), TEXT("mom's "), TEXT("kid's ")})
    {
        Name.RemoveFromStart(Owner);
    }
    if (Name.IsEmpty())
    {
        return TEXT("furniture");
    }
    int32 Vowel = INDEX_NONE;
    const bool bVowel = FStringView(TEXT("aeiou")).FindChar(Name[0], Vowel);
    return (bVowel ? TEXT("an ") : TEXT("a ")) + Name;
}

AHouseProp::AHouseProp()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bReplicates = true;
    SetReplicateMovement(true);
    // By default this rounds to 1 cm and 1.4 degrees, enough for a player brushing past to be put back by the server.
    GetReplicatedMovement_Mutable().LocationQuantizationLevel = EVectorQuantization::RoundTwoDecimals;
    GetReplicatedMovement_Mutable().RotationQuantizationLevel = ERotatorQuantization::ShortComponents;
    SetNetDormancy(DORM_DormantAll);
    SetNetUpdateFrequency(15.f);
    SetMinNetUpdateFrequency(2.f);
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Furniture"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
    Mesh->SetCanEverAffectNavigation(false);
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

void AHouseProp::StartTumbling()
{
    bSabotaged = true;
    PhysicsActiveSeconds = 0.f;
    // Awake for the whole flight. A dormant prop stops sending its movement, and each client would land it somewhere else.
    SetNetDormancy(DORM_Awake);
    SetActorTickEnabled(true);
    Mesh->SetSimulatePhysics(true);
}

bool AHouseProp::Sabotage(const FVector& Direction)
{
    if (!HasAuthority() || bSabotaged)
    {
        return false;
    }
    StartTumbling();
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
    StartTumbling();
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
        SetNetDormancy(DORM_DormantAll);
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
    bSabotaged = false;
    PhysicsActiveSeconds = 0.f;
    SetActorTickEnabled(false);
    Mesh->PutRigidBodyToSleep();
    Mesh->SetSimulatePhysics(false);
    SetActorTransform(CleanTransform, false, nullptr, ETeleportType::TeleportPhysics);
    SetNetDormancy(DORM_DormantAll);
    FlushNetDormancy();
    ForceNetUpdate();
}
