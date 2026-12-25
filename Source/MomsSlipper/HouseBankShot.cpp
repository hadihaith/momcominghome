#include "HouseBankShot.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseDisguise.h"
#include "HouseHider.h"
#include "HouseMatchRules.h"
#include "HouseProp.h"
#include "HouseRulesConfig.h"
#include "HouseSlipper.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName ShotColor(TEXT("Color"));
    const FName ShotGlow(TEXT("Glow"));
    const FLinearColor BankGold(1.f, 0.6f, 0.08f);
    const FLinearColor ShotCream(0.98f, 0.92f, 0.78f);
    constexpr int32 BeadsPerRing = 14;
    constexpr double BankRingRadius = 24.0;

    void SetUpAimPart(UStaticMeshComponent& Part, USceneComponent& Parent, UStaticMesh* Mesh, UMaterialInterface* Paint)
    {
        Part.SetupAttachment(&Parent);
        Part.SetUsingAbsoluteLocation(true);
        Part.SetUsingAbsoluteRotation(true);
        Part.SetUsingAbsoluteScale(true);
        Part.SetStaticMesh(Mesh);
        Part.SetMaterial(0, Paint);
        Part.SetCollisionProfileName(TEXT("NoCollision"));
        Part.SetGenerateOverlapEvents(false);
        Part.SetCanEverAffectNavigation(false);
        Part.SetCastShadow(false);
        Part.SetLightingChannels(true, true, true);
        Part.SetVisibility(false);
        Part.RegisterComponent();
    }
}

FVector FHouseBankShot::Reflect(const FVector& Velocity, const FVector& Normal, const float Bounciness, const float Friction)
{
    const double Into = Velocity | Normal;
    if (Into > 0.0)
    {
        return Velocity;
    }
    const FVector Out = Normal * -Into;
    return (Velocity + Out) * FMath::Clamp(1.f - Friction, 0.f, 1.f) + Out * FMath::Max(Bounciness, 0.f);
}

void FHouseBankShot::Add(const FVector& Point)
{
    if (PointCount < HouseBankShotTuning::MaxPoints)
    {
        Points[PointCount] = Point;
        Legs[PointCount] = static_cast<uint8>(TurnCount);
        ++PointCount;
    }
}

void FHouseBankShot::Trace(const FThrow& Throw, const FSweep Sweep)
{
    PointCount = 0;
    TurnCount = 0;
    bEnds = false;
    FVector Place = Throw.Origin;
    FVector Velocity = Throw.Velocity;
    const FVector Gravity(0.0, 0.0, Throw.Gravity);
    Add(Place);
    double Left = HouseBankShotTuning::StepSeconds;
    while (PointCount < HouseBankShotTuning::MaxPoints)
    {
        const FVector Next = Place + Velocity * Left + Gravity * (0.5 * Left * Left);
        FHitResult Hit;
        if (!Sweep(Hit, Place, Next))
        {
            Place = Next;
            Velocity += Gravity * Left;
            Left = HouseBankShotTuning::StepSeconds;
            Add(Place);
            continue;
        }
        Velocity += Gravity * (Left * Hit.Time);
        Left *= 1.0 - Hit.Time;
        Place = Hit.Location + Hit.Normal * 0.6;
        Add(Hit.Location);
        const FTurn Turn{Hit.ImpactPoint, Hit.ImpactNormal, FMath::Abs(Hit.ImpactNormal.Z) < 0.7};
        const FVector After = Reflect(Velocity, Hit.Normal, Throw.Bounciness, Throw.Friction);
        if (Hit.bStartPenetrating || TurnCount >= FMath::Min(Throw.Bounces, HouseBankShotTuning::MaxBounces) || After.SizeSquared() < FMath::Square(Throw.StopSpeed) ||
            Cast<AHouseHider>(Hit.GetActor()) || (Throw.bPropsEnd && Cast<AHouseProp>(Hit.GetActor())))
        {
            End = Turn;
            bEnds = true;
            return;
        }
        Velocity = After;
        Turns[TurnCount++] = Turn;
        if (Left < 0.004) { Left = HouseBankShotTuning::StepSeconds; }
    }
}

UHouseBankShotPreview::UHouseBankShotPreview()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Game/House/Materials/M_Mischief"));
    DashMesh = Ball.Object;
    PaintMaterial = Paint.Object;
}

UInstancedStaticMeshComponent* UHouseBankShotPreview::MakeRing(UMaterialInstanceDynamic* Paint)
{
    UInstancedStaticMeshComponent* Ring = NewObject<UInstancedStaticMeshComponent>(GetOwner());
    SetUpAimPart(*Ring, *this, DashMesh, Paint);
    for (int32 Bead = 0; Bead < BeadsPerRing; ++Bead)
    {
        const FQuat Turn(FVector::ForwardVector, UE_DOUBLE_TWO_PI * Bead / BeadsPerRing);
        Ring->AddInstance(FTransform(Turn, Turn.RotateVector(FVector(1.5, 0.0, BankRingRadius)), FVector(0.02, 0.085, 0.034)));
    }
    return Ring;
}

void UHouseBankShotPreview::Build()
{
    LivePaint = UMaterialInstanceDynamic::Create(PaintMaterial, this);
    SpentPaint = UMaterialInstanceDynamic::Create(PaintMaterial, this);
    SpentPaint->SetVectorParameterValue(ShotColor, ShotCream * 0.45f);
    SpentPaint->SetScalarParameterValue(ShotGlow, 0.25f);
    UMaterialInstanceDynamic* GoldPaint = UMaterialInstanceDynamic::Create(PaintMaterial, this);
    GoldPaint->SetVectorParameterValue(ShotColor, BankGold);
    GoldPaint->SetScalarParameterValue(ShotGlow, 1.5f);
    UMaterialInstanceDynamic* CreamPaint = UMaterialInstanceDynamic::Create(PaintMaterial, this);
    CreamPaint->SetVectorParameterValue(ShotColor, ShotCream);
    CreamPaint->SetScalarParameterValue(ShotGlow, 0.7f);
    for (int32 Index = 0; Index < HouseBankShotTuning::MaxPoints - 1; ++Index)
    {
        UStaticMeshComponent* Dash = NewObject<UStaticMeshComponent>(GetOwner());
        SetUpAimPart(*Dash, *this, DashMesh, LivePaint);
        Dashes.Add(Dash);
    }
    for (int32 Index = 0; Index <= HouseBankShotTuning::MaxBounces; ++Index)
    {
        Rings.Add(MakeRing(Index < HouseBankShotTuning::MaxBounces ? GoldPaint : CreamPaint));
    }
}

void UHouseBankShotPreview::PlaceRing(UInstancedStaticMeshComponent& Ring, const FHouseBankShot::FTurn* Turn, const float Size)
{
    if (Ring.IsVisible() != (Turn != nullptr)) { Ring.SetVisibility(Turn != nullptr); }
    if (Turn)
    {
        Ring.SetWorldTransform(FTransform(FRotationMatrix::MakeFromX(Turn->Normal).ToQuat(), Turn->Location, FVector(1.0, Size, Size)));
    }
}

void UHouseBankShotPreview::Show(const AHouseSlipper& Slipper, const FVector& Origin, const FVector& Velocity, const float GravityScale, const float ChargeAlpha)
{
    if (Dashes.IsEmpty())
    {
        Build();
    }
    const UWorld& World = *GetWorld();
    const bool bPropHunt = HouseMatch::IsMode(&World, EHouseMatchMode::ToyPropHunt);
    const UProjectileMovementComponent& Projectile = *Slipper.Projectile;
    FHouseBankShot::FThrow Throw;
    Throw.Origin = Origin;
    Throw.Velocity = Velocity;
    Throw.Gravity = World.GetGravityZ() * GravityScale;
    Throw.Bounciness = Projectile.Bounciness;
    Throw.Friction = Projectile.Friction;
    const FHouseRulesConfig& Rules = HouseRules::Get(&World);
    Throw.Bounces = Rules.SlipperRicochets;
    Throw.bPropsEnd = bPropHunt;

    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBankShot), false, GetOwner());
    Query.AddIgnoredActor(&Slipper);
    const FCollisionResponseParams Responses(Slipper.Contact->GetCollisionResponseToChannels());
    const FCollisionShape Shape = FCollisionShape::MakeSphere(Slipper.Contact->GetScaledSphereRadius());
    Shot.Trace(Throw, [&](FHitResult& Hit, const FVector& From, const FVector& To)
    {
        // A mug that is a kid is swept like any other mug: past the body inside it.
        for (int32 Tries = 0; Tries < 6; ++Tries)
        {
            if (!World.SweepSingleByChannel(Hit, From, To, FQuat::Identity, Slipper.Contact->GetCollisionObjectType(), Shape, Query, Responses))
            {
                return false;
            }
            const AHouseHider* Kid = bPropHunt ? Cast<AHouseHider>(Hit.GetActor()) : nullptr;
            if (!Kid || !Kid->GetDisguise()->IsDisguised() || Kid->GetDisguise()->IsShell(Hit.GetComponent()))
            {
                return true;
            }
            Query.AddIgnoredComponent(Hit.GetComponent());
        }
        return false;
    });

    bShown = true;
    LivePaint->SetVectorParameterValue(ShotColor, FMath::Lerp(ShotCream, BankGold, 0.25f + 0.6f * ChargeAlpha));
    LivePaint->SetScalarParameterValue(ShotGlow, 0.6f + 0.5f * ChargeAlpha);
    for (int32 Index = 0; Index < Dashes.Num(); ++Index)
    {
        UStaticMeshComponent& Dash = *Dashes[Index];
        const FVector From = Index + 1 < Shot.PointCount ? Shot.Points[Index] : FVector::ZeroVector;
        const FVector Along = Index + 1 < Shot.PointCount ? Shot.Points[Index + 1] - From : FVector::ZeroVector;
        const double Length = Along.Size();
        const bool bDraw = Length > 6.0;
        if (Dash.IsVisible() != bDraw) { Dash.SetVisibility(bDraw); }
        if (bDraw)
        {
            const bool bSpent = Shot.Legs[Index + 1] > Rules.GetLethalRicochets();
            UMaterialInterface* Paint = bSpent ? SpentPaint : LivePaint;
            if (Dash.GetMaterial(0) != Paint) { Dash.SetMaterial(0, Paint); }
            const double Width = FMath::Lerp(0.05, 0.03, static_cast<double>(Index) / Dashes.Num()) * (bSpent ? 0.75 : 1.0);
            Dash.SetWorldTransform(FTransform(Along.ToOrientationQuat(), From + Along * 0.5, FVector(Length * 0.0058, Width, Width)));
        }
    }
    const float Pulse = 1.f + 0.07f * FMath::Sin(World.GetTimeSeconds() * 9.f);
    for (int32 Index = 0; Index < HouseBankShotTuning::MaxBounces; ++Index)
    {
        const bool bBank = Index < Shot.TurnCount && Shot.Turns[Index].bBank;
        PlaceRing(*Rings[Index], bBank ? &Shot.Turns[Index] : nullptr, Pulse);
    }
    PlaceRing(*Rings.Last(), Shot.bEnds ? &Shot.End : nullptr, 0.7f);
}

void UHouseBankShotPreview::Hide()
{
    if (!bShown)
    {
        return;
    }
    bShown = false;
    for (UStaticMeshComponent* Dash : Dashes)
    {
        if (Dash->IsVisible()) { Dash->SetVisibility(false); }
    }
    for (UInstancedStaticMeshComponent* Ring : Rings)
    {
        PlaceRing(*Ring, nullptr, 1.f);
    }
}
