#include "HouseFeel.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

FVector HouseFeel::GetSquash(const float Age, const float Strength)
{
    const float Alpha = Age / SquashSeconds;
    if (Alpha < 0.f || Alpha >= 1.f)
    {
        return FVector::OneVector;
    }
    constexpr float Turn = 0.5f;
    const float Curve = Alpha < Turn ? FMath::Lerp(SquashedHeight, StretchedHeight, FMath::SmoothStep(0.f, Turn, Alpha))
        : FMath::Lerp(StretchedHeight, 1.f, FMath::SmoothStep(Turn, 1.f, Alpha));
    const double Height = FMath::Max(0.5f, 1.f + (Curve - 1.f) * Strength);
    const double Width = 1.0 / FMath::Sqrt(Height);
    return FVector(Width, Width, Height);
}

float HouseFeel::GetRicochetPitch(const int32 Bounce)
{
    static constexpr float Steps[] = {1.f, 1.12f, 1.25f};
    return Steps[FMath::Clamp(Bounce - 1, 0, 2)];
}

void FHouseHitStop::Begin(AActor& Actor)
{
    EndsAt = Actor.GetWorld()->GetRealTimeSeconds() + HouseFeel::HitStopSeconds;
    Actor.CustomTimeDilation = HouseFeel::HitStopDilation;
}

bool FHouseHitStop::Update(AActor& Actor)
{
    if (!IsOn() || Actor.GetWorld()->GetRealTimeSeconds() < EndsAt)
    {
        return false;
    }
    EndsAt = 0.0;
    Actor.CustomTimeDilation = 1.f;
    return true;
}

void FHouseCameraKick::Start(const FVector2D& Way)
{
    Push = Way.GetSafeNormal();
    Age = 0.f;
}

FRotator FHouseCameraKick::Update(const float DeltaSeconds)
{
    constexpr float Seconds = 0.42f;
    Age += DeltaSeconds;
    if (Age >= Seconds)
    {
        return FRotator::ZeroRotator;
    }
    const double Swing = FMath::Exp(-9.f * Age) * FMath::Cos(UE_TWO_PI * 6.5f * Age) * (1.f - Age / Seconds);
    return FRotator(-3.4 * Push.X * Swing, 2.2 * Push.Y * Swing, 4.2 * Push.Y * Swing);
}

namespace
{
    constexpr int32 StarCount = 5;
    constexpr int32 PointCount = 5;
}

UHouseBonkStars::UHouseBonkStars()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Game/House/Materials/M_Mischief"));
    PointMesh = Cone.Object;
    Paint = PaintAsset.Object;
}

void UHouseBonkStars::Build()
{
    for (int32 Index = 0; Index < StarCount; ++Index)
    {
        // Five flattened cones, points outwards.
        UInstancedStaticMeshComponent* Star = NewObject<UInstancedStaticMeshComponent>(GetOwner());
        Star->SetupAttachment(GetOwner()->GetRootComponent());
        Star->SetUsingAbsoluteLocation(true);
        Star->SetUsingAbsoluteRotation(true);
        Star->SetUsingAbsoluteScale(true);
        Star->SetStaticMesh(PointMesh);
        Star->SetCollisionProfileName(TEXT("NoCollision"));
        Star->SetGenerateOverlapEvents(false);
        Star->SetCanEverAffectNavigation(false);
        Star->SetCastShadow(false);
        Star->SetLightingChannels(true, true, true);
        if (UMaterialInstanceDynamic* Material = Star->CreateDynamicMaterialInstance(0, Paint))
        {
            Material->SetVectorParameterValue(TEXT("Color"), Index % 2 == 0 ? FLinearColor(1.f, 0.62f, 0.04f) : FLinearColor(1.f, 0.84f, 0.28f));
            Material->SetScalarParameterValue(TEXT("Glow"), 1.1f);
        }
        Star->SetVisibility(false);
        Star->RegisterComponent();
        for (int32 Point = 0; Point < PointCount; ++Point)
        {
            const FQuat Turn(FVector::ForwardVector, UE_DOUBLE_TWO_PI * Point / PointCount);
            Star->AddInstance(FTransform(Turn, Turn.RotateVector(FVector(0, 0, 4.2)), FVector(0.028, 0.062, 0.072)));
        }
        Stars.Add(Star);
    }
}

void UHouseBonkStars::Play()
{
    if (Stars.IsEmpty())
    {
        Build();
    }
    Age = 0.f;
}

void UHouseBonkStars::Update(const FVector& Head, const bool bVisible, const float DeltaSeconds)
{
    if (!IsPlaying())
    {
        return;
    }
    Age += DeltaSeconds;
    const bool bShow = Age < HouseFeel::StarSeconds && bVisible;
    const FVector Middle = Head + FVector(0, 0, 30);
    // They pop out, circle, and shrink away.
    const float Size = FMath::Min(FMath::SmoothStep(0.f, 0.12f, Age), 1.f - FMath::SmoothStep(HouseFeel::StarSeconds - 0.35f, HouseFeel::StarSeconds, Age));
    for (int32 Index = 0; Index < Stars.Num(); ++Index)
    {
        UInstancedStaticMeshComponent& Star = *Stars[Index];
        if (Star.IsVisible() != bShow) { Star.SetVisibility(bShow); }
        if (bShow)
        {
            const double Angle = UE_DOUBLE_TWO_PI * (Index / static_cast<double>(StarCount) + Age * 0.85);
            const FVector Way(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
            const FVector Place = Middle + Way * (30.0 * Size) + FVector(0, 0, 5.0 * FMath::Sin(2.0 * Angle + Age * 3.0));
            Star.SetWorldLocationAndRotation(Place, FRotator(0.0, FMath::RadiansToDegrees(Angle), Age * 220.0 + Index * 30.0));
            Star.SetWorldScale3D(FVector(FMath::Max(0.01f, Size)));
        }
    }
}
