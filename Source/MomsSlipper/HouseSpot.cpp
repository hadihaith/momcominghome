#include "HouseSpot.h"
#include "HouseHider.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AHouseSpot::AHouseSpot()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;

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

    ShakingProps.Empty();
    const FVector SpotLoc = GetActorLocation();
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        AStaticMeshActor* MeshActor = *It;
        UStaticMeshComponent* Comp = MeshActor ? MeshActor->GetStaticMeshComponent() : nullptr;
        if (!Comp || Comp->Mobility != EComponentMobility::Movable)
        {
            continue;
        }
        if (FVector::DistSquared(SpotLoc, MeshActor->GetActorLocation()) <= FMath::Square(380.f))
        {
            FShakingProp Prop;
            Prop.Actor = MeshActor;
            Prop.BaseLoc = MeshActor->GetActorLocation();
            Prop.BaseRot = MeshActor->GetActorRotation();
            Prop.PhaseOffset = ShakingProps.Num() * 0.45f;
            ShakingProps.Add(Prop);
        }
    }
}

void AHouseSpot::SetOccupant(AHouseHider* Hider)
{
    if (HasAuthority())
    {
        Occupant = Hider;
    }
}

FVector AHouseSpot::GetExitLocation() const
{
    return GetActorTransform().TransformPosition(ExitOffset);
}

void AHouseSpot::TriggerShake(float Intensity, float Duration)
{
    if (HasAuthority())
    {
        MulticastTriggerShake(Intensity, Duration);
    }
}

void AHouseSpot::MulticastTriggerShake_Implementation(float Intensity, float Duration)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    ShakeIntensity = FMath::Max(ShakeIntensity * (ShakeRemaining > 0.f ? 0.5f : 0.f), Intensity);
    ShakeDuration = FMath::Max(0.15f, Duration);
    ShakeRemaining = ShakeDuration;
}

void AHouseSpot::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (ShakeRemaining <= 0.f || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    ShakeRemaining = FMath::Max(0.f, ShakeRemaining - DeltaSeconds);
    const float Alpha = ShakeRemaining / FMath::Max(0.01f, ShakeDuration);
    const float Progress = 1.f - Alpha;
    const float Elapsed = ShakeDuration - ShakeRemaining;

    if (ShakeRemaining <= 0.f)
    {
        Label->SetRelativeLocation(BaseLabelLocation);
        for (const FShakingProp& Prop : ShakingProps)
        {
            if (AActor* Target = Prop.Actor.Get())
            {
                Target->SetActorLocationAndRotation(Prop.BaseLoc, Prop.BaseRot);
            }
        }
        for (UStaticMeshComponent* Puff : RustlePuffs)
        {
            if (Puff)
            {
                Puff->SetVisibility(false);
            }
        }
        ShakeIntensity = 1.f;
        return;
    }

    Label->SetRelativeLocation(BaseLabelLocation + FVector(
        FMath::Sin(Elapsed * 48.f) * 6.f * ShakeIntensity * Alpha,
        FMath::Cos(Elapsed * 39.f) * 8.f * ShakeIntensity * Alpha,
        FMath::Abs(FMath::Sin(Elapsed * 32.f)) * 4.f * Alpha));

    for (const FShakingProp& Prop : ShakingProps)
    {
        if (AActor* Target = Prop.Actor.Get())
        {
            const float S = FMath::Sin(Elapsed * 42.f + Prop.PhaseOffset);
            const float C = FMath::Cos(Elapsed * 36.f + Prop.PhaseOffset);
            Target->SetActorLocationAndRotation(
                Prop.BaseLoc + FVector(S * 10.f * ShakeIntensity * Alpha, C * 10.f * ShakeIntensity * Alpha, FMath::Abs(S) * 4.f * ShakeIntensity * Alpha),
                Prop.BaseRot + FRotator(S * 4.5f * ShakeIntensity * Alpha, C * 2.5f * ShakeIntensity * Alpha, C * 4.5f * ShakeIntensity * Alpha));
        }
    }

    const FVector BaseExitDir = (GetExitLocation() - GetActorLocation()).GetSafeNormal2D();
    for (int32 i = 0; i < RustlePuffs.Num(); ++i)
    {
        UStaticMeshComponent* Puff = RustlePuffs[i];
        if (!Puff)
        {
            continue;
        }
        const float AngleDeg = (i - 2) * 32.f;
        const FVector Dir = BaseExitDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
        const FVector WorldPos = GetActorLocation() + Dir * (40.f + 135.f * Progress * ShakeIntensity)
            + FVector(0.f, 0.f, 15.f + FMath::Sin(Progress * PI) * 55.f + (i % 2) * 18.f);
        const float PuffScale = FMath::Sin(Progress * PI) * (0.34f + 0.08f * (i % 2)) * FMath::Clamp(ShakeIntensity, 0.7f, 1.4f);
        Puff->SetWorldLocation(WorldPos);
        Puff->SetWorldScale3D(FVector(FMath::Max(0.02f, PuffScale)));
        Puff->SetVisibility(PuffScale > 0.03f);
    }
}
