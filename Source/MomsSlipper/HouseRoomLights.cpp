#include "HouseRoomLights.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AHouseLightSwitch::AHouseLightSwitch()
{
    PrimaryActorTick.TickInterval = 0.1f;
    Rocker = CreateDefaultSubobject<USceneComponent>(TEXT("Rocker"));
    Rocker->SetupAttachment(GetRootComponent());
    Rocker->SetRelativeLocation(FVector(3, 0, 0));
    static ConstructorHelpers::FObjectFinder<USoundBase> ClickAsset(TEXT("/Game/House/Audio/Detective/SC_SwitchClick"));
    ClickSound = ClickAsset.Object;
}

void AHouseLightSwitch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseLightSwitch, FlickedAt);
}

void AHouseLightSwitch::BeginPlay()
{
    Super::BeginPlay();
    Room = HouseRooms::FindIndex(GetActorLocation() + GetActorForwardVector() * 60.0);
}

bool AHouseLightSwitch::IsOn() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return !State || State->IsRoomLit(Room);
}

bool AHouseLightSwitch::IsAvailable() const
{
    return Super::IsAvailable() && Room != INDEX_NONE && HouseMischief::ServerNow(GetWorld()) >= FlickedAt + HouseSwitchTuning::CooldownSeconds;
}

void AHouseLightSwitch::Flick()
{
    AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    if (HasAuthority() && State && IsAvailable())
    {
        FlickedAt = HouseMischief::ServerNow(GetWorld());
        State->SetRoomLit(Room, !State->IsRoomLit(Room));
        ApplyFlick();
        ForceNetUpdate();
    }
}

void AHouseLightSwitch::UseByMom(AHouseSeeker& Mom) { Flick(); }

void AHouseLightSwitch::FinishHold(AHouseHider& Kid)
{
    Flick();
    Kid.ReachOut();
}

void AHouseLightSwitch::OnRep_FlickedAt() { ApplyFlick(); }

void AHouseLightSwitch::ApplyFlick()
{
    if (GetNetMode() != NM_DedicatedServer && HouseMischief::IsFresh(GetWorld(), FlickedAt))
    {
        UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetInteractPoint(), 0.8f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 220.f, 1100.f));
    }
}

void AHouseLightSwitch::BuildLook()
{
    const FLinearColor Plate(0.80f, 0.78f, 0.72f), Key(0.92f, 0.91f, 0.87f), Mark(0.95f, 0.45f, 0.10f);
    AddPart(*this, *GetRootComponent(), CubeMesh, FVector(1.1f, 0, 0), FVector(2.2f, 13, 19), Plate);
    AddPart(*this, *GetRootComponent(), CubeMesh, FVector(2.3f, 0, 0), FVector(0.8f, 8.4f, 14), Plate * 0.72f);
    AddPart(*this, *Rocker, CubeMesh, FVector::ZeroVector, FVector(2.4f, 7, 12), Key);
    // Glows a little, as such switches do, so it can be found in the dark.
    AddPart(*this, *Rocker, CubeMesh, FVector(1.25f, 0, -3.6f), FVector(0.3f, 3, 0.9f), Mark, 1.6f);
}

void AHouseLightSwitch::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() != NM_DedicatedServer) { Rocker->SetRelativeRotation(FRotator(IsOn() ? 9.f : -9.f, 0, 0)); }
}
