#include "HouseFootprints.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "HouseHider.h"
#include "HouseWorldRegistry.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    /** How far a decal reaches into the floor and up from it. Not as high as a shin. */
    constexpr float InkDepth = 9.f;
}

const FLinearColor& UHouseFootprints::GetTint(const EHouseSpillKind Kind)
{
    static const FLinearColor Flour(0.93f, 0.91f, 0.86f), Water(0.24f, 0.42f, 0.55f), Mud(0.11f, 0.055f, 0.02f), Paint(0.05f, 0.33f, 0.62f);
    switch (Kind)
    {
    case EHouseSpillKind::Flour: return Flour;
    case EHouseSpillKind::Mud: return Mud;
    case EHouseSpillKind::Paint: return Paint;
    default: return Water;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Spills
// ---------------------------------------------------------------------------------------------------------------

AHouseSpill::AHouseSpill()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.1f;
    Stain = CreateDefaultSubobject<UDecalComponent>(TEXT("Stain"));
    SetRootComponent(Stain);
    Stain->SetFadeScreenSize(0.004f);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlourAsset(TEXT("/Game/House/Materials/Finishes/MI_SpillFlour"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> WaterAsset(TEXT("/Game/House/Materials/Finishes/MI_SpillWater"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MudAsset(TEXT("/Game/House/Materials/Finishes/MI_SpillMud"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Game/House/Materials/Finishes/MI_SpillPaint"));
    StainMaterials[static_cast<int32>(EHouseSpillKind::Flour)] = FlourAsset.Object;
    StainMaterials[static_cast<int32>(EHouseSpillKind::Water)] = WaterAsset.Object;
    StainMaterials[static_cast<int32>(EHouseSpillKind::Mud)] = MudAsset.Object;
    StainMaterials[static_cast<int32>(EHouseSpillKind::Paint)] = PaintAsset.Object;
}

void AHouseSpill::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Stain->SetDecalMaterial(StainMaterials[static_cast<int32>(Kind)]);
    Stain->DecalSize = FVector(InkDepth, Reach.X, Reach.Y);
}

bool AHouseSpill::Contains(const FVector& Foot) const
{
    // It looks along X into the floor, so Y and Z lie flat.
    const FVector Local = GetActorTransform().InverseTransformPosition(Foot);
    return FMath::Abs(Local.X) < 30.0 && FMath::Square(Local.Y / Reach.X) + FMath::Square(Local.Z / Reach.Y) < 0.85;
}

void AHouseSpill::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        // The server decides whose feet are dirty.
        if (Kid->HasAuthority() && Kid->IsInPlay() && Kid->IsFreeOnFoot() && !Kid->GetMovementComponent()->IsFalling() &&
            Contains(Kid->GetActorLocation() - FVector(0, 0, Kid->GetSimpleCollisionHalfHeight()))) { Kid->CoatSoles(Kind); }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Prints
// ---------------------------------------------------------------------------------------------------------------

UHouseFootprints::UHouseFootprints()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PrintAsset(TEXT("/Game/House/Materials/M_Footprint"));
    PrintMaterial = PrintAsset.Object;
}

void UHouseFootprints::Deinitialize()
{
    Decals.Reset();
    Inks.Reset();
    Owner = nullptr;
    Super::Deinitialize();
}

void UHouseFootprints::MakeDecals()
{
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Owner = GetWorld()->SpawnActor<AActor>(Params);
    USceneComponent* Root = NewObject<USceneComponent>(Owner, TEXT("Root"));
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    for (int32 Index = 0; Index < HouseFootprintTuning::MaxDecals; ++Index)
    {
        UDecalComponent* Decal = NewObject<UDecalComponent>(Owner);
        Decal->SetupAttachment(Root);
        Decal->SetUsingAbsoluteLocation(true);
        Decal->SetUsingAbsoluteRotation(true);
        Decal->DecalSize = FVector(InkDepth, HouseFootprintTuning::HalfLength, HouseFootprintTuning::HalfWidth);
        Decal->SetFadeScreenSize(0.002f);
        UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(PrintMaterial, this);
        Decal->SetDecalMaterial(Ink);
        Decal->SetVisibility(false);
        Decal->RegisterComponent();
        Decals.Add(Decal);
        Inks.Add(Ink);
    }
}

void UHouseFootprints::Stamp(const FVector& Floor, const FVector& Forward, const bool bLeft, const float Strength, const EHouseSpillKind Kind)
{
    using namespace HouseFootprintTuning;
    const FVector Way = Forward.GetSafeNormal2D();
    if (Way.IsZero())
    {
        return;
    }
    const FVector Right(-Way.Y, Way.X, 0.0);
    const int32 Slot = Next;
    Next = (Next + 1) % MaxDecals;
    ++Stamped;
    FHouseFootprint& Print = Prints[Slot];
    Print = {Floor + Right * (bLeft ? -FootApart : FootApart), Way, GetWorld()->GetTimeSeconds(), Strength, Kind, bLeft};
    if (GetWorld()->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (Decals.IsEmpty()) { MakeDecals(); }
    UDecalComponent* Decal = Decals[Slot];
    Decal->SetWorldLocationAndRotation(Print.Place, FRotationMatrix::MakeFromXY(FVector::DownVector, Way).Rotator());
    UMaterialInstanceDynamic* Ink = Inks[Slot];
    Ink->SetVectorParameterValue(TEXT("Tint"), GetTint(Kind));
    Ink->SetScalarParameterValue(TEXT("BornAt"), static_cast<float>(Print.At));
    Ink->SetScalarParameterValue(TEXT("Strength"), Strength);
    Ink->SetScalarParameterValue(TEXT("Left"), bLeft ? 1.f : 0.f);
    Ink->SetScalarParameterValue(TEXT("Wet"), Kind == EHouseSpillKind::Flour ? 0.f : 1.f);
    Decal->SetVisibility(true);
    FTimerManager& Timers = GetWorld()->GetTimerManager();
    if (!Timers.IsTimerActive(FadeTimer)) { Timers.SetTimer(FadeTimer, this, &ThisClass::HideFaded, 0.5f, true); }
}

void UHouseFootprints::HideFaded()
{
    const double Now = GetWorld()->GetTimeSeconds();
    bool bAnyLeft = false;
    for (int32 Slot = 0; Slot < Decals.Num(); ++Slot)
    {
        const bool bThere = Now - Prints[Slot].At < HouseFootprintTuning::FadeSeconds;
        bAnyLeft |= bThere;
        if (!bThere && Decals[Slot]->GetVisibleFlag()) { Decals[Slot]->SetVisibility(false); }
    }
    if (!bAnyLeft) { GetWorld()->GetTimerManager().ClearTimer(FadeTimer); }
}

int32 UHouseFootprints::CountVisible() const
{
    const double Now = GetWorld()->GetTimeSeconds();
    int32 Count = 0;
    for (const FHouseFootprint& Print : Prints) { Count += Now - Print.At < HouseFootprintTuning::FadeSeconds ? 1 : 0; }
    return Count;
}

const FHouseFootprint* UHouseFootprints::FindFreshest(const double NewerThan, const TFunctionRef<bool(const FVector& Place)> CanSee) const
{
    // The last second of a print is too faint to follow.
    const double Oldest = FMath::Max(NewerThan, GetWorld()->GetTimeSeconds() - HouseFootprintTuning::FadeSeconds + 1.0);
    const FHouseFootprint* Best = nullptr;
    for (const FHouseFootprint& Print : Prints)
    {
        if (Print.At > Oldest && (!Best || Print.At > Best->At) && CanSee(Print.Place)) { Best = &Print; }
    }
    return Best;
}
