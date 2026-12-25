#include "HouseMischief.h"
#include "HouseLatchDoor.h"
#include "HouseNannyCam.h"
#include "HouseBots.h"
#include "HouseAchievements.h"
#include "GameFramework/PlayerState.h"
#include "HouseSlapstick.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHighlightCapture.h"
#include "HouseLighting.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName PaintColor(TEXT("Color"));
    const FName PaintGlow(TEXT("Glow"));
    const FLinearColor LegoColors[] = {
        FLinearColor(0.80f, 0.02f, 0.02f), FLinearColor(0.01f, 0.14f, 0.75f), FLinearColor(1.f, 0.62f, 0.01f),
        FLinearColor(0.01f, 0.42f, 0.08f), FLinearColor(0.92f, 0.22f, 0.01f)
    };
    /** One stud's worth of brick, in the house's oversized scale. */
    constexpr float StudPitch = 9.5f;
    constexpr float BrickHeight = 11.f;
    constexpr int32 BrickCount = 60;

    /** Upstairs rooms sit above the slab; see HouseLighting.h for the per-floor lighting channels. */
    bool IsUpstairs(const FVector& Location) { return Location.Z > 660.0; }

    FVector FeetOf(const AHouseCharacter& Character)
    {
        return Character.GetActorLocation() - FVector(0.f, 0.f, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    }

    /** Looks for the floor with the channel feet use, so stairs resolve to their walkable ramp. */
    bool FindFloor(const UWorld& World, const FVector& From, const float Reach, FHitResult& OutHit)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMischiefFloor), false);
        for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(&World)) { Query.AddIgnoredActor(Kid); }
        for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(&World)) { Query.AddIgnoredActor(Mom); }
        return World.LineTraceSingleByChannel(OutHit, From, From - FVector(0.f, 0.f, Reach), ECC_Pawn, Query) &&
            !OutHit.bStartPenetrating && OutHit.ImpactNormal.Z > 0.6f;
    }

    template <typename T>
    void DestroyAll(UWorld& World)
    {
        for (TActorIterator<T> It(&World); It; ++It)
        {
            It->Destroy();
        }
    }
}

double HouseMischief::ServerNow(const UWorld* World)
{
    const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    return State ? State->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

bool HouseMischief::IsFresh(const UWorld* World, const double At)
{
    return FMath::Abs(ServerNow(World) - At) < 2.0;
}

TArray<ATargetPoint*> HouseMischief::PickPoints(UWorld& World, const FName Tag, const int32 Min, const int32 Max)
{
    TArray<ATargetPoint*> Points;
    for (TActorIterator<ATargetPoint> It(&World); It; ++It)
    {
        if (It->ActorHasTag(Tag)) { Points.Add(*It); }
    }
    for (int32 Index = Points.Num() - 1; Index > 0; --Index)
    {
        Points.Swap(Index, FMath::RandRange(0, Index));
    }
    if (Points.Num() > 1)
    {
        const bool bFirstUpstairs = IsUpstairs(Points[0]->GetActorLocation());
        const int32 Other = Points.IndexOfByPredicate([bFirstUpstairs](const ATargetPoint* Point)
        {
            return IsUpstairs(Point->GetActorLocation()) != bFirstUpstairs;
        });
        if (Other != INDEX_NONE) { Points.Swap(1, Other); }
    }
    Points.SetNum(FMath::Min(Points.Num(), FMath::RandRange(Min, Max)));
    return Points;
}

USoundAttenuation* HouseMischief::MakeAttenuation(UObject& Outer, const float Inner, const float Falloff)
{
    USoundAttenuation* Result = NewObject<USoundAttenuation>(&Outer);
    FSoundAttenuationSettings& Settings = Result->Attenuation;
    Settings.bAttenuate = true;
    Settings.bSpatialize = true;
    Settings.AttenuationShape = EAttenuationShape::Sphere;
    Settings.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
    Settings.FalloffDistance = Falloff;
    Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
    Settings.dBAttenuationAtMax = -42.f;
    Settings.bEnableOcclusion = true;
    Settings.OcclusionTraceChannel = ECC_Visibility;
    // Louder through walls than footsteps are: these are meant to be heard from the next floor.
    Settings.OcclusionLowPassFilterFrequency = 2200.f;
    Settings.OcclusionVolumeAttenuation = 0.7f;
    Settings.OcclusionInterpolationTime = 0.15f;
    return Result;
}

void HouseMischief::ClearRound(UWorld& World)
{
    DestroyAll<AHouseLegoBucket>(World);
    DestroyAll<AHouseLegoPatch>(World);
    DestroyAll<AHouseSqueakyToy>(World);
    DestroyAll<AHouseNannyCam>(World);
    AHouseLatchDoor::ResetAll(World);
    if (AHouseGameState* State = World.GetGameState<AHouseGameState>()) { State->ResetRoomLights(); }
    HouseSlapstick::ClearRound(World);
    for (TActorIterator<AHouseAppliance> It(&World); It; ++It)
    {
        It->ResetForNewRound();
    }
}

void HouseMischief::SpawnRound(UWorld& World)
{
    ClearRound(World);
    HouseSlapstick::SpawnRound(World);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const auto OnFloor = [&World](const ATargetPoint& Point)
    {
        FHitResult Floor;
        const FVector Marker = Point.GetActorLocation();
        return FindFloor(World, Marker + FVector(0, 0, 60), 160.f, Floor) ? FVector(Floor.ImpactPoint) : Marker;
    };
    for (const ATargetPoint* Point : PickPoints(World, BucketPointTag, HouseMischiefTuning::MinBuckets, HouseMischiefTuning::MaxBuckets))
    {
        World.SpawnActor<AHouseLegoBucket>(OnFloor(*Point), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params);
    }
    int32 Index = FMath::RandRange(0, 1);
    for (const ATargetPoint* Point : PickPoints(World, ToyPointTag, HouseMischiefTuning::MinToys, HouseMischiefTuning::MaxToys))
    {
        const FTransform At(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), OnFloor(*Point));
        if (AHouseSqueakyToy* Toy = World.SpawnActorDeferred<AHouseSqueakyToy>(AHouseSqueakyToy::StaticClass(), At, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
        {
            // Two ducks for every cushion.
            Toy->Kind = Index++ % 3 == 2 ? EHouseToyKind::WhoopeeCushion : EHouseToyKind::RubberDucky;
            Toy->FinishSpawning(At);
        }
    }
}

AHouseMischiefActor::AHouseMischiefActor()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetNetUpdateFrequency(10.f);
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Game/House/Materials/M_Mischief"));
    CubeMesh = Cube.Object;
    CylinderMesh = Cylinder.Object;
    SphereMesh = Sphere.Object;
    Paint = PaintAsset.Object;
}

void AHouseMischiefActor::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        BuildLook();
        HouseLighting::ReceiveAllFloors(*this);
    }
}

void AHouseMischiefActor::SetUpPart(UStaticMeshComponent& Part, USceneComponent& Parent, UStaticMesh* Mesh, const FLinearColor& Color, const float Glow) const
{
    Part.SetupAttachment(&Parent);
    Part.SetStaticMesh(Mesh);
    Part.SetCollisionProfileName(TEXT("NoCollision"));
    Part.SetGenerateOverlapEvents(false);
    Part.SetCanEverAffectNavigation(false);
    Part.SetLightingChannels(true, true, true);
    if (UMaterialInstanceDynamic* Material = Part.CreateDynamicMaterialInstance(0, Paint))
    {
        Material->SetVectorParameterValue(PaintColor, Color);
        Material->SetScalarParameterValue(PaintGlow, Glow);
    }
}

void AHouseMischiefActor::AddPart(AActor& Wearer, USceneComponent& Parent, UStaticMesh* Mesh, const FTransform& Place,
    const FLinearColor& Color, const float Glow) const
{
    UInstancedStaticMeshComponent* Batch = nullptr;
    for (USceneComponent* Child : Parent.GetAttachChildren())
    {
        UInstancedStaticMeshComponent* Candidate = Cast<UInstancedStaticMeshComponent>(Child);
        UMaterialInstanceDynamic* Material = Candidate && Candidate->GetStaticMesh() == Mesh && Candidate->GetOwner() == &Wearer
            ? Cast<UMaterialInstanceDynamic>(Candidate->GetMaterial(0)) : nullptr;
        if (Material && Material->K2_GetVectorParameterValue(PaintColor).Equals(Color) &&
            FMath::IsNearlyEqual(Material->K2_GetScalarParameterValue(PaintGlow), Glow))
        {
            Batch = Candidate;
            break;
        }
    }
    if (!Batch)
    {
        Batch = NewObject<UInstancedStaticMeshComponent>(&Wearer);
        SetUpPart(*Batch, Parent, Mesh, Color, Glow);
        Batch->RegisterComponent();
    }
    Batch->AddInstance(Place);
}

void AHouseMischiefActor::AddPart(AActor& Wearer, USceneComponent& Parent, UStaticMesh* Mesh, const FVector& Location,
    const FVector& Size, const FLinearColor& Color, const float Glow, const FRotator& Rotation) const
{
    AddPart(Wearer, Parent, Mesh, FTransform(Rotation, Location, Size / 100.0), Color, Glow);
}

UStaticMeshComponent* AHouseMischiefActor::AddLoosePart(AActor& Wearer, USceneComponent& Parent, UStaticMesh* Mesh, const FVector& Location,
    const FVector& Size, const FLinearColor& Color, const float Glow, const FRotator& Rotation) const
{
    UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Wearer);
    SetUpPart(*Part, Parent, Mesh, Color, Glow);
    Part->SetRelativeLocationAndRotation(Location, Rotation);
    Part->SetRelativeScale3D(Size / 100.f);
    Part->RegisterComponent();
    return Part;
}

UStaticMeshComponent* AHouseMischiefActor::MakeSparkle(AActor& Wearer, const FLinearColor& Color) const
{
    UStaticMeshComponent* Sparkle = AddLoosePart(Wearer, *Wearer.GetRootComponent(), CubeMesh, FVector::ZeroVector, FVector(6), Color, 1.6f);
    Sparkle->SetUsingAbsoluteLocation(true);
    Sparkle->SetUsingAbsoluteRotation(true);
    Sparkle->SetUsingAbsoluteScale(true);
    Sparkle->SetCastShadow(false);
    Sparkle->SetVisibility(false);
    return Sparkle;
}

// ---------------------------------------------------------------------------------------------------------------
// Lego bucket
// ---------------------------------------------------------------------------------------------------------------

AHouseLegoBucket::AHouseLegoBucket()
{
    Tub = CreateDefaultSubobject<USceneComponent>(TEXT("Tub"));
    Tub->SetupAttachment(Root);
}

void AHouseLegoBucket::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
}

void AHouseLegoBucket::EndPlay(const EEndPlayReason::Type Reason)
{
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

void AHouseLegoBucket::BuildLook()
{
    BuildTub(*this, *Tub);
}

void AHouseLegoBucket::BuildTub(AActor& Wearer, USceneComponent& Parent) const
{
    const FLinearColor Yellow = LegoColors[2];
    const FLinearColor Red = LegoColors[0];
    AddPart(Wearer, Parent, CylinderMesh, FVector(0, 0, 18), FVector(44, 44, 36), Yellow, 0.12f);
    AddPart(Wearer, Parent, CylinderMesh, FVector(0, 0, 3), FVector(47, 47, 6), Red, 0.12f);
    AddPart(Wearer, Parent, CylinderMesh, FVector(0, 0, 35), FVector(49, 49, 5), Red, 0.12f);
    // A heap of bricks poking out of the top.
    const struct { FVector Location; FRotator Rotation; int32 Color; } Heap[] = {
        {{-9, -8, 41}, {14, 25, 8}, 1}, {{10, -6, 42}, {-18, 70, 10}, 3}, {{2, 11, 41}, {10, -40, -20}, 0},
        {{-11, 7, 42}, {-8, 110, 16}, 4}, {{3, -1, 49}, {20, 15, -12}, 1}};
    for (const auto& Brick : Heap)
    {
        const FTransform Place(Brick.Rotation, Brick.Location, FVector(0.19, 0.14, 0.10));
        AddPart(Wearer, Parent, CubeMesh, Place, LegoColors[Brick.Color], 0.15f);
        for (const float Side : {-1.f, 1.f})
        {
            // Stud sizes undo the brick's own scale.
            AddPart(Wearer, Parent, CylinderMesh, FTransform(FQuat::Identity, FVector(Side * 25.f, 0, 62), FVector(0.38, 0.52, 0.26)) * Place, LegoColors[Brick.Color], 0.15f);
        }
    }
}

void AHouseLegoBucket::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() != NM_DedicatedServer)
    {
        // A slow spin and bob marks it as something to pick up.
        const float Time = GetWorld()->GetTimeSeconds() + GetUniqueID() % 7;
        Tub->SetRelativeLocationAndRotation(FVector(0, 0, 5.f + 4.f * FMath::Sin(Time * 2.4f)), FRotator(0, Time * 38.f, 0));
    }
}

bool AHouseLegoBucket::Claim(AHouseHider& Kid)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || Kid.bHasLegos)
    {
        return false;
    }
    Kid.SetHasLegos(true);
    Destroy();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Lego patch
// ---------------------------------------------------------------------------------------------------------------

AHouseLegoPatch::AHouseLegoPatch()
{
    static ConstructorHelpers::FObjectFinder<USoundBase> SpillAsset(TEXT("/Game/House/Audio/Mischief/SC_LegoSpill"));
    SpillSound = SpillAsset.Object;
}

void AHouseLegoPatch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AHouseLegoPatch, Seed, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHouseLegoPatch, SpilledAt, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHouseLegoPatch, Lifetime, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHouseLegoPatch, bGlowing, COND_InitialOnly);
    DOREPLIFETIME(AHouseLegoPatch, ScatterDirection);
    DOREPLIFETIME(AHouseLegoPatch, bScattered);
}

AHouseLegoPatch* AHouseLegoPatch::Spill(AHouseHider& Kid)
{
    AHouseLegoPatch* Patch = Kid.GetWorld() && Kid.HasAuthority()
        ? SpillAt(*Kid.GetWorld(), Kid.GetActorLocation(), Kid.GetActorRotation(), HouseMischiefTuning::LegoSeconds, false) : nullptr;
    if (Patch)
    {
        Patch->Prankster = Kid.GetPlayerState();
    }
    return Patch;
}

AHouseLegoPatch* AHouseLegoPatch::SpillAt(UWorld& World, const FVector& Above, const FRotator& Facing, const float Seconds, const bool bGlows)
{
    FHitResult Floor;
    if (!FindFloor(World, Above, 320.f, Floor))
    {
        return nullptr;
    }
    const FTransform At(FRotationMatrix::MakeFromZX(Floor.ImpactNormal, Facing.Vector()).ToQuat(), Floor.ImpactPoint);
    AHouseLegoPatch* Patch = World.SpawnActorDeferred<AHouseLegoPatch>(StaticClass(), At, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Patch)
    {
        Patch->Seed = FMath::Rand();
        Patch->Lifetime = Seconds;
        Patch->bGlowing = bGlows;
        Patch->SpilledAt = HouseMischief::ServerNow(&World);
        Patch->FinishSpawning(At);
    }
    return Patch;
}

void AHouseLegoPatch::BuildLook()
{
    for (const FLinearColor& Color : LegoColors)
    {
        for (int32 Part = 0; Part < 2; ++Part)
        {
            UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
            Mesh->SetupAttachment(Root);
            Mesh->SetStaticMesh(Part == 0 ? CubeMesh : CylinderMesh);
            Mesh->SetCollisionProfileName(TEXT("NoCollision"));
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            // Studs are too small for their shadows to read.
            Mesh->SetCastShadow(Part == 0);
            if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0, Paint))
            {
                Material->SetVectorParameterValue(PaintColor, Color);
                Material->SetScalarParameterValue(PaintGlow, bGlowing ? 0.9f : 0.14f);
            }
            Mesh->RegisterComponent();
            (Part == 0 ? BrickMeshes : StudMeshes).Add(Mesh);
        }
    }

    if (bGlowing)
    {
        Glow = NewObject<UPointLightComponent>(this);
        Glow->SetupAttachment(Root);
        Glow->SetRelativeLocation(FVector(0, 0, 70));
        Glow->SetIntensityUnits(ELightUnits::Lumens);
        Glow->SetIntensity(0.f);
        Glow->SetLightColor(FLinearColor(1.f, 0.72f, 0.25f));
        Glow->SetAttenuationRadius(360.f);
        Glow->SetCastShadows(false);
        Glow->MaxDrawDistance = HouseLamps::DrawDistance;
        Glow->MaxDistanceFadeRange = HouseLamps::FadeRange;
        Glow->RegisterComponent();
    }

    // The same seed lays the same bricks on every machine. Each one drops to whatever is really under it: a step,
    // a rug or the floor. Bricks that would end up inside furniture or through a wall are left out.
    FRandomStream Random(Seed);
    const FTransform& Here = GetActorTransform();
    const FVector Heart = Here.TransformPosition(FVector(0, 0, 25));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseLegoSettle), false, this);
    const FIntPoint Shapes[] = {{2, 2}, {2, 2}, {2, 3}, {2, 4}, {2, 4}, {1, 2}, {1, 4}};
    for (int32 Index = 0; Index < BrickCount; ++Index)
    {
        FBrick Brick;
        const float Angle = Random.FRandRange(0.f, UE_TWO_PI);
        const float Reach = (HouseMischiefTuning::LegoRadius - 12.f) * FMath::Sqrt(Random.FRand());
        const float Yaw = Random.FRandRange(0.f, 360.f);
        const bool bTipped = Random.FRand() < 0.3f;
        const FRotator Tilt(bTipped ? Random.FRandRange(-75.f, 75.f) : 0.f, Yaw, bTipped ? Random.FRandRange(-40.f, 40.f) : Random.FRand() < 0.15f ? 180.f : 0.f);
        Brick.Studs = Shapes[Random.RandRange(0, UE_ARRAY_COUNT(Shapes) - 1)];
        Brick.Color = Random.RandRange(0, UE_ARRAY_COUNT(LegoColors) - 1);
        Brick.Size = FVector(Brick.Studs.X * StudPitch, Brick.Studs.Y * StudPitch, BrickHeight);
        Brick.Spin = Random.GetUnitVector();
        Brick.Launch = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Random.FRandRange(180.f, 420.f) + FVector(0, 0, Random.FRandRange(220.f, 480.f));

        const FVector Above = Here.TransformPosition(FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, 25.f));
        FHitResult Floor, Wall;
        FVector Location = Above - Here.GetUnitAxis(EAxis::Z) * 25.f;
        FVector Normal = Here.GetUnitAxis(EAxis::Z);
        if (GetWorld()->LineTraceSingleByChannel(Wall, Heart, Above, ECC_Visibility, Query))
        {
            continue;
        }
        if (GetWorld()->LineTraceSingleByChannel(Floor, Above, Above - FVector(0, 0, 110), ECC_Visibility, Query))
        {
            Location = Floor.ImpactPoint;
            Normal = Floor.ImpactNormal.Z > 0.6 ? FVector(Floor.ImpactNormal) : FVector::UpVector;
        }
        const FQuat World = FQuat::FindBetweenNormals(FVector::UpVector, Normal) * Tilt.Quaternion();
        const float Rise = BrickHeight * 0.5f + (bTipped ? 5.f : 0.f);
        Brick.Location = Here.InverseTransformPosition(Location + Normal * Rise);
        Brick.Rotation = Here.InverseTransformRotation(World);
        BrickMeshes[Brick.Color]->AddInstance(FTransform::Identity);
        for (int32 Stud = 0; Stud < Brick.Studs.X * Brick.Studs.Y; ++Stud)
        {
            StudMeshes[Brick.Color]->AddInstance(FTransform::Identity);
        }
        Bricks.Add(Brick);
    }
    UpdateBricks(HouseMischief::ServerNow(GetWorld()) - SpilledAt);
    if (SpillSound && HouseMischief::ServerNow(GetWorld()) - SpilledAt < 1.5)
    {
        UGameplayStatics::PlaySoundAtLocation(this, SpillSound, GetActorLocation(), 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 250.f, 1600.f));
    }
}

void AHouseLegoPatch::UpdateBricks(const double Age)
{
    const double Left = Lifetime - Age;
    const double Flight = bScattered ? GetWorld()->GetTimeSeconds() - ScatteredAt : 0.0;
    const bool bStill = !bScattered && Age > 0.55 && Left > 0.6;
    if (bStill && bSettled)
    {
        return;
    }
    bSettled = bStill;
    TArray<TArray<FTransform>> BrickPoses, StudPoses;
    BrickPoses.SetNum(BrickMeshes.Num());
    StudPoses.SetNum(StudMeshes.Num());
    const FVector Kick = GetActorTransform().InverseTransformVector(ScatterDirection);
    for (int32 Index = 0; Index < Bricks.Num(); ++Index)
    {
        const FBrick& Brick = Bricks[Index];
        FVector Location = Brick.Location;
        FQuat Rotation = Brick.Rotation;
        float Scale = 1.f;
        if (bScattered)
        {
            const FVector Velocity = Brick.Launch + Kick * 260.f;
            Location += Velocity * Flight + FVector(0, 0, -490.0 * Flight * Flight);
            Location.Z = FMath::Max(Location.Z, 4.0);
            Rotation = FQuat(Brick.Spin, 14.0 * Flight) * Rotation;
            Scale = 1.f - FMath::SmoothStep(0.45f, 1.f, static_cast<float>(Flight / HouseMischiefTuning::LegoScatterSeconds));
        }
        else if (Age < 0.55)
        {
            // Pour out of the bucket: each brick arcs from the middle to its place, a moment after the last.
            const float Delay = 0.15f * Index / Bricks.Num();
            const float Alpha = FMath::Clamp((static_cast<float>(Age) - Delay) / 0.38f, 0.f, 1.f);
            Location = FMath::Lerp(FVector(0, 0, 55), Location, Alpha) + FVector(0, 0, 34.f * FMath::Sin(Alpha * UE_PI));
            Rotation = FQuat(Brick.Spin, 7.f * (1.f - Alpha)) * Rotation;
        }
        else
        {
            Scale = FMath::Clamp(static_cast<float>(Left / 0.6), 0.f, 1.f);
        }
        // Zero-scale instances upset the renderer's bounds; a speck does not.
        Scale = FMath::Max(Scale, 0.01f);
        const FTransform Pose(Rotation, Location);
        BrickPoses[Brick.Color].Add(FTransform(Rotation, Location, Brick.Size * Scale / 100.f));
        for (int32 Stud = 0; Stud < Brick.Studs.X * Brick.Studs.Y; ++Stud)
        {
            const FVector Offset(
                (Stud % Brick.Studs.X - (Brick.Studs.X - 1) * 0.5f) * StudPitch,
                (Stud / Brick.Studs.X - (Brick.Studs.Y - 1) * 0.5f) * StudPitch,
                BrickHeight * 0.5f + 1.2f);
            StudPoses[Brick.Color].Add(FTransform(Rotation, Pose.TransformPosition(Offset * Scale), FVector(5.8f, 5.8f, 2.8f) * Scale / 100.f));
        }
    }
    for (int32 Color = 0; Color < BrickMeshes.Num(); ++Color)
    {
        if (!BrickPoses[Color].IsEmpty())
        {
            BrickMeshes[Color]->BatchUpdateInstancesTransforms(0, BrickPoses[Color], false, true, true);
            StudMeshes[Color]->BatchUpdateInstancesTransforms(0, StudPoses[Color], false, true, true);
        }
    }
}

bool AHouseLegoPatch::IsUnderfoot(const AHouseCharacter& Character) const
{
    const FVector Feet = GetActorTransform().InverseTransformPosition(FeetOf(Character));
    return Character.GetCharacterMovement()->IsMovingOnGround() &&
        Feet.SizeSquared2D() <= FMath::Square(HouseMischiefTuning::LegoRadius) && FMath::Abs(Feet.Z) < 60.0;
}

void AHouseLegoPatch::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Age = HouseMischief::ServerNow(GetWorld()) - SpilledAt;
    if (HasAuthority() && !bScattered)
    {
        if (Age >= Lifetime)
        {
            Destroy();
            return;
        }
        if (Age >= HouseMischiefTuning::LegoArmSeconds)
        {
            for (AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
            {
                if (IsUnderfoot(*Mom) && Mom->StepOnLego())
                {
                    const FVector Stride = Mom->GetVelocity().GetSafeNormal2D();
                    Scatter(Stride.IsNearlyZero() ? Mom->GetActorForwardVector() : Stride, *Mom);
                    break;
                }
            }
        }
    }
    if (GetNetMode() != NM_DedicatedServer)
    {
        UpdateBricks(Age);
        if (Glow)
        {
            const float Fade = bScattered ? 0.f : FMath::Clamp(static_cast<float>(FMath::Min(Age / 0.5, (Lifetime - Age) / 0.6)), 0.f, 1.f);
            Glow->SetIntensity(Fade * (260.f + 90.f * FMath::Sin(static_cast<float>(Age) * 5.f)));
        }
    }
}

void AHouseLegoPatch::Scatter(const FVector& Direction, const AHouseSeeker& Mom)
{
    ScatterDirection = Direction;
    bScattered = true;
    OnRep_Scattered();
    ForceNetUpdate();
    SetLifeSpan(HouseMischiefTuning::LegoScatterSeconds + 0.3f);
    HouseAchievements::Award(Prankster.Get(), EHouseAchievement::LegoTrap);
    UHouseHighlightCaptureSubsystem::Report(GetWorld(), EHouseHighlight::LegoStep, &Mom, nullptr, GetActorLocation() + FVector(0.0, 0.0, 60.0),
        Direction.RotateAngleAxis(30.0, FVector::UpVector));
}

void AHouseLegoPatch::OnRep_Scattered()
{
    if (!bScattered)
    {
        return;
    }
    ScatteredAt = GetWorld()->GetTimeSeconds();
    if (GetNetMode() != NM_DedicatedServer && SpillSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, SpillSound, GetActorLocation(), 0.8f, 1.25f, 0.f, HouseMischief::MakeAttenuation(*this, 250.f, 1600.f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Appliances
// ---------------------------------------------------------------------------------------------------------------

AHouseAppliance::AHouseAppliance()
{
    Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
    Body->SetupAttachment(Root);

    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Root);
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetIntensityUnits(ELightUnits::Lumens);
    Glow->SetIntensity(0.f);
    Glow->SetAttenuationRadius(480.f);
    Glow->SetCastShadows(false);
    Glow->MaxDrawDistance = HouseLamps::DrawDistance;
    Glow->MaxDistanceFadeRange = HouseLamps::FadeRange;
    Glow->SetVisibility(false);

    Noise = CreateDefaultSubobject<UAudioComponent>(TEXT("Noise"));
    Noise->SetupAttachment(Root);
    Noise->bAutoActivate = false;

    static ConstructorHelpers::FObjectFinder<USoundBase> TvAsset(TEXT("/Game/House/Audio/Mischief/S_Loop_TV"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BlenderAsset(TEXT("/Game/House/Audio/Mischief/S_Loop_Blender"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RadioAsset(TEXT("/Game/House/Audio/Mischief/S_Loop_Radio"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FaucetAsset(TEXT("/Game/House/Audio/Mischief/S_Loop_Faucet"));
    static ConstructorHelpers::FObjectFinder<USoundBase> VacuumAsset(TEXT("/Game/House/Audio/Mischief/S_Loop_Vacuum"));
    static ConstructorHelpers::FObjectFinder<USoundBase> WasherAsset(TEXT("/Game/House/Audio/Yard/S_Loop_Washer"));
    Loops = {TvAsset.Object, BlenderAsset.Object, RadioAsset.Object, FaucetAsset.Object, VacuumAsset.Object, WasherAsset.Object};
}

void AHouseAppliance::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseAppliance, bRunning);
    DOREPLIFETIME(AHouseAppliance, ReadyAt);
}

void AHouseAppliance::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    Noise->SetSound(Loops[static_cast<int32>(Kind)]);
    Noise->AttenuationSettings = HouseMischief::MakeAttenuation(*this, 600.f, 4600.f);
    HouseLighting::LightFloorOf(*Glow, GetActorLocation());
    OnRep_Running();
}

void AHouseAppliance::EndPlay(const EEndPlayReason::Type Reason)
{
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

void AHouseAppliance::BuildLook()
{
    const FLinearColor Chrome(0.55f, 0.58f, 0.62f), Dark(0.02f, 0.02f, 0.03f), Teal(0.01f, 0.32f, 0.36f), Red(0.62f, 0.03f, 0.03f),
        Cream(0.85f, 0.78f, 0.62f), Water(0.25f, 0.65f, 1.f), Smoothie(0.95f, 0.12f, 0.35f), Enamel(0.8f, 0.82f, 0.85f);
    const auto Live = [this](UStaticMeshComponent* Part)
    {
        LiveParts.Add(Part);
        LivePaint.Add(Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)));
        LiveHomes.Add(Part->GetRelativeLocation());
        LiveSizes.Add(Part->GetRelativeScale3D());
        Part->SetCastShadow(false);
        Part->SetVisibility(false);
    };
    switch (Kind)
    {
    case EHouseApplianceKind::Television:
        // The actor stands at the middle of the screen, which faces +X: bars of cartoon colour over a lit panel.
        Live(AddLoosePart(*this, *Root, CubeMesh, FVector(0, 0, 0), FVector(2, 248, 120), FLinearColor(0.1f, 0.4f, 1.f), 0.8f));
        for (int32 Bar = 0; Bar < 5; ++Bar)
        {
            Live(AddLoosePart(*this, *Root, SphereMesh, FVector(2, -88 + Bar * 44, ((Bar % 2) ? 18 : -18)), FVector(4, 30, 30), LegoColors[Bar], 1.1f));
        }
        Glow->SetRelativeLocation(FVector(70, 0, 0));
        break;
    case EHouseApplianceKind::Blender:
        AddPart(*this, *Body, CylinderMesh, FVector(0, 0, 9), FVector(30, 30, 18), Red);
        AddPart(*this, *Body, CylinderMesh, FVector(0, 0, 20), FVector(24, 24, 5), Chrome);
        AddPart(*this, *Body, CylinderMesh, FVector(0, 0, 38), FVector(25, 25, 34), FLinearColor(0.55f, 0.75f, 0.8f));
        AddPart(*this, *Body, CubeMesh, FVector(0, 16, 38), FVector(5, 10, 24), Dark);
        AddPart(*this, *Body, CylinderMesh, FVector(0, 0, 57), FVector(27, 27, 5), Dark);
        AddPart(*this, *Body, SphereMesh, FVector(15, 0, 9), FVector(5, 7, 7), Chrome);
        Live(AddLoosePart(*this, *Body, CylinderMesh, FVector(0, 0, 36), FVector(27, 27, 28), Smoothie, 0.35f));
        for (int32 Blob = 0; Blob < 3; ++Blob)
        {
            Live(AddLoosePart(*this, *Body, SphereMesh, FVector(0, 0, 62), FVector(7, 7, 7), Smoothie, 0.35f));
        }
        Glow->SetRelativeLocation(FVector(45, 0, 50));
        break;
    case EHouseApplianceKind::Radio:
        AddPart(*this, *Body, CubeMesh, FVector(0, 0, 20), FVector(20, 76, 40), Teal);
        AddPart(*this, *Body, CubeMesh, FVector(0, 0, 47), FVector(5, 56, 4), Chrome);
        AddPart(*this, *Body, CubeMesh, FVector(0, -27, 43), FVector(5, 4, 8), Chrome);
        AddPart(*this, *Body, CubeMesh, FVector(0, 27, 43), FVector(5, 4, 8), Chrome);
        AddPart(*this, *Body, CubeMesh, FVector(10, 0, 27), FVector(3, 22, 12), Cream, 0.1f);
        AddPart(*this, *Body, CylinderMesh, FVector(-6, 33, 68), FVector(2, 2, 58), Chrome, 0.f, FRotator(0, 0, -18));
        for (const float Side : {-1.f, 1.f})
        {
            AddPart(*this, *Body, CylinderMesh, FVector(10, Side * 25, 19), FVector(28, 28, 3), Dark, 0.f, FRotator(90, 0, 0));
            AddPart(*this, *Body, SphereMesh, FVector(11, Side * 25, 19), FVector(6, 12, 12), Chrome);
            Live(AddLoosePart(*this, *Body, CylinderMesh, FVector(13, Side * 25, 19), FVector(22, 22, 1), FLinearColor(1.f, 0.25f, 0.02f), 0.9f, FRotator(90, 0, 0)));
        }
        Glow->SetRelativeLocation(FVector(60, 0, 30));
        break;
    case EHouseApplianceKind::Faucet:
        // The actor sits at the spout: a stream down to the basin and a ring of splashes.
        Live(AddLoosePart(*this, *Root, CylinderMesh, FVector(0, 0, -17), FVector(5, 5, 34), Water, 0.5f));
        for (int32 Drop = 0; Drop < 5; ++Drop)
        {
            Live(AddLoosePart(*this, *Root, SphereMesh, FVector(0, 0, -32), FVector(4, 4, 4), Water, 0.7f));
        }
        Glow->SetRelativeLocation(FVector(40, 0, 10));
        break;
    case EHouseApplianceKind::Vacuum:
        AddPart(*this, *Body, CubeMesh, FVector(22, 0, 8), FVector(34, 52, 14), Dark);
        AddPart(*this, *Body, CubeMesh, FVector(24, 0, 14), FVector(26, 44, 6), Red);
        AddPart(*this, *Body, CylinderMesh, FVector(-4, 0, 44), FVector(30, 30, 62), Red, 0.f, FRotator(-14, 0, 0));
        AddPart(*this, *Body, SphereMesh, FVector(-12, 0, 76), FVector(31, 31, 22), Dark);
        AddPart(*this, *Body, CylinderMesh, FVector(-24, 0, 116), FVector(5, 5, 88), Chrome, 0.f, FRotator(-14, 0, 0));
        AddPart(*this, *Body, CubeMesh, FVector(-36, 0, 160), FVector(16, 6, 6), Dark);
        Live(AddLoosePart(*this, *Body, CubeMesh, FVector(41, 0, 12), FVector(3, 34, 5), FLinearColor(1.f, 0.75f, 0.3f), 1.8f));
        Glow->SetRelativeLocation(FVector(80, 0, 24));
        break;
    case EHouseApplianceKind::Washer:
        // Stands on the floor with its porthole facing +X.
        AddPart(*this, *Body, CubeMesh, FVector(0, 0, 84), FVector(116, 124, 160), Enamel);
        AddPart(*this, *Body, CubeMesh, FVector(59, 0, 146), FVector(4, 116, 26), Chrome);
        AddPart(*this, *Body, CylinderMesh, FVector(62, 38, 146), FVector(16, 16, 5), Dark, 0.f, FRotator(90, 0, 0));
        AddPart(*this, *Body, CylinderMesh, FVector(59, 0, 72), FVector(98, 98, 8), Chrome, 0.f, FRotator(90, 0, 0));
        AddPart(*this, *Body, CylinderMesh, FVector(61, 0, 72), FVector(76, 76, 8), Dark, 0.f, FRotator(90, 0, 0));
        Live(AddLoosePart(*this, *Body, CylinderMesh, FVector(62, 0, 72), FVector(72, 72, 8), Water, 0.35f, FRotator(90, 0, 0)));
        for (int32 Sock = 0; Sock < 4; ++Sock)
        {
            Live(AddLoosePart(*this, *Body, SphereMesh, FVector(67, 0, 72), FVector(5, 26, 14), LegoColors[Sock], 0.3f));
        }
        Glow->SetRelativeLocation(FVector(110, 0, 80));
        break;
    }
    BodyHome = Body->GetRelativeLocation();
    BodyHomeRotation = Body->GetRelativeRotation();
}

bool AHouseAppliance::CanTurnOn() const
{
    return !bRunning && GetCooldownRemaining() <= 0.f;
}

bool AHouseAppliance::IsShowingRunning() const
{
    return Glow->IsVisible() && !LiveParts.IsEmpty() && LiveParts[0]->IsVisible();
}

float AHouseAppliance::GetCooldownRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(ReadyAt - HouseMischief::ServerNow(GetWorld())));
}

bool AHouseAppliance::TurnOn(const AHouseHider& Kid)
{
    if (!HasAuthority() || !CanTurnOn())
    {
        return false;
    }
    ReadyAt = HouseMischief::ServerNow(GetWorld()) + HouseMischiefTuning::ApplianceCooldownSeconds;
    SetRunning(true);
    GetWorldTimerManager().SetTimer(PowerTimer, this, &ThisClass::PowerDown, HouseMischiefTuning::ApplianceRunSeconds);
    return true;
}

bool AHouseAppliance::TurnOff(AHouseSeeker& Mom)
{
    if (!HasAuthority() || !bRunning)
    {
        return false;
    }
    PowerDown();
    Mom.Mutter();
    return true;
}

void AHouseAppliance::PowerDown()
{
    GetWorldTimerManager().ClearTimer(PowerTimer);
    SetRunning(false);
}

void AHouseAppliance::ResetForNewRound()
{
    if (HasAuthority())
    {
        ReadyAt = 0.0;
        PowerDown();
    }
}

void AHouseAppliance::SetRunning(const bool bOn)
{
    if (bRunning != bOn)
    {
        bRunning = bOn;
        OnRep_Running();
    }
    ForceNetUpdate();
}

void AHouseAppliance::OnRep_Running()
{
    if (GetNetMode() == NM_DedicatedServer || (!HasActorBegunPlay() && !IsActorBeginningPlay()))
    {
        return;
    }
    if (bRunning)
    {
        Noise->FadeIn(0.12f, 1.f);
    }
    else if (Noise->IsPlaying())
    {
        Noise->FadeOut(0.25f, 0.f);
    }
    Glow->SetVisibility(bRunning);
    for (UStaticMeshComponent* Part : LiveParts)
    {
        Part->SetVisibility(bRunning);
    }
    if (bRunning)
    {
        SetActorTickEnabled(true);
    }
}

void AHouseAppliance::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    Wobble = FMath::FInterpTo(Wobble, bRunning ? 1.f : 0.f, DeltaSeconds, 10.f);
    const float Time = GetWorld()->GetTimeSeconds();
    const bool bJumpy = Kind == EHouseApplianceKind::Blender || Kind == EHouseApplianceKind::Vacuum || Kind == EHouseApplianceKind::Washer;
    const float Beat = FMath::Abs(FMath::Sin(Time * 9.4f));
    if (Kind == EHouseApplianceKind::Radio)
    {
        // Bounces in time with the polka.
        Body->SetRelativeLocationAndRotation(BodyHome + FVector(0, 0, 4.f * Beat * Wobble), BodyHomeRotation + FRotator(0, 0, 4.f * FMath::Sin(Time * 9.4f) * Wobble));
    }
    else
    {
        const float Amount = (bJumpy ? 1.4f : 0.4f) * Wobble;
        const FVector Shake(FMath::PerlinNoise1D(Time * 31.f), FMath::PerlinNoise1D(Time * 37.f + 50.f), FMath::Abs(FMath::PerlinNoise1D(Time * 29.f + 90.f)));
        Body->SetRelativeLocationAndRotation(BodyHome + Shake * Amount * 2.f, BodyHomeRotation + FRotator(Shake.X, Shake.Y * (Kind == EHouseApplianceKind::Vacuum ? 9.f : 2.f), Shake.Z) * Amount);
    }
    if (!bRunning)
    {
        if (Wobble < 0.01f)
        {
            Body->SetRelativeLocationAndRotation(BodyHome, BodyHomeRotation);
            SetActorTickEnabled(false);
        }
        return;
    }

    FLinearColor Light(1.f, 0.75f, 0.45f);
    float Lumens = 120.f;
    for (int32 Index = 0; Index < LiveParts.Num(); ++Index)
    {
        FVector Home = LiveHomes[Index];
        FVector Size = LiveSizes[Index];
        switch (Kind)
        {
        case EHouseApplianceKind::Television:
            if (Index == 0)
            {
                // A new scene every few beats, with flicker on top.
                const FLinearColor Scene = FLinearColor::MakeFromHSV8(static_cast<uint8>(FMath::FloorToInt(Time * 2.5f) * 67 % 256), 190, 220);
                Light = Scene;
                Lumens = 300.f * (0.75f + 0.25f * FMath::PerlinNoise1D(Time * 14.f));
                LivePaint[0]->SetVectorParameterValue(PaintColor, Scene);
            }
            else
            {
                Home += FVector(0, 22.f * FMath::Sin(Time * 3.f + Index), 20.f * FMath::Sin(Time * 7.f + Index * 1.7f));
            }
            break;
        case EHouseApplianceKind::Blender:
            if (Index > 0)
            {
                const float Arc = FMath::Frac(Time * 1.6f + Index * 0.33f);
                const float Angle = Index * 2.1f + FMath::FloorToInt(Time * 1.6f + Index * 0.33f);
                Home += FVector(FMath::Cos(Angle) * 34.f * Arc, FMath::Sin(Angle) * 34.f * Arc, 70.f * Arc * (1.f - Arc) * 2.f - 14.f * Arc);
            }
            Light = FLinearColor(1.f, 0.3f, 0.4f);
            break;
        case EHouseApplianceKind::Radio:
            Size *= 0.75f + 0.35f * Beat;
            Light = FLinearColor(1.f, 0.45f, 0.12f);
            Lumens = 60.f + 160.f * Beat;
            break;
        case EHouseApplianceKind::Faucet:
            if (Index == 0)
            {
                Size.X *= 1.f + 0.25f * FMath::PerlinNoise1D(Time * 22.f);
                Size.Y *= 1.f + 0.25f * FMath::PerlinNoise1D(Time * 19.f + 40.f);
            }
            else
            {
                const float Arc = FMath::Frac(Time * 2.6f + Index * 0.2f);
                const float Angle = Index * 1.26f + FMath::FloorToInt(Time * 2.6f + Index * 0.2f) * 0.7f;
                Home += FVector(FMath::Cos(Angle) * 18.f * Arc, FMath::Sin(Angle) * 18.f * Arc, 60.f * Arc * (1.f - Arc));
            }
            Light = FLinearColor(0.45f, 0.75f, 1.f);
            Lumens = 70.f;
            break;
        case EHouseApplianceKind::Vacuum:
            Light = FLinearColor(1.f, 0.85f, 0.5f);
            Lumens = 200.f;
            break;
        case EHouseApplianceKind::Washer:
            if (Index > 0)
            {
                // Socks carried up the side of the drum and dropped over the top.
                const float Angle = Time * 5.5f + Index * UE_HALF_PI;
                Home += FVector(0, FMath::Cos(Angle) * 24.f, FMath::Sin(Angle) * 24.f);
            }
            Light = FLinearColor(0.45f, 0.75f, 1.f);
            break;
        }
        LiveParts[Index]->SetRelativeLocation(Home);
        LiveParts[Index]->SetRelativeScale3D(Size);
    }
    Glow->SetLightColor(Light);
    Glow->SetIntensity(Lumens);
}

// ---------------------------------------------------------------------------------------------------------------
// Squeaky toys
// ---------------------------------------------------------------------------------------------------------------

AHouseSqueakyToy::AHouseSqueakyToy()
{
    // Often enough to feel a foot; every frame only while it wobbles.
    PrimaryActorTick.TickInterval = IdleTickSeconds;
    Toy = CreateDefaultSubobject<USceneComponent>(TEXT("Toy"));
    Toy->SetupAttachment(Root);
    static ConstructorHelpers::FObjectFinder<USoundBase> DuckAsset(TEXT("/Game/House/Audio/Mischief/SC_Squeak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CushionAsset(TEXT("/Game/House/Audio/Mischief/SC_Whoopee"));
    DuckSound = DuckAsset.Object;
    CushionSound = CushionAsset.Object;
}

void AHouseSqueakyToy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AHouseSqueakyToy, Kind, COND_InitialOnly);
    DOREPLIFETIME(AHouseSqueakyToy, SqueakCount);
    DOREPLIFETIME(AHouseSqueakyToy, SqueakedAt);
}

void AHouseSqueakyToy::BeginPlay()
{
    Super::BeginPlay();
    Attenuation = HouseMischief::MakeAttenuation(*this, 500.f, 3800.f);
}

void AHouseSqueakyToy::BuildDucky(AActor& Wearer, USceneComponent& Parent) const
{
    const FLinearColor Yellow(1.f, 0.62f, 0.01f), Orange(1.f, 0.18f, 0.f), Ink(0.01f, 0.01f, 0.01f);
    AddPart(Wearer, Parent, SphereMesh, FVector(0, 0, 8), FVector(27, 21, 17), Yellow, 0.12f);
    AddPart(Wearer, Parent, SphereMesh, FVector(-12, 0, 14), FVector(11, 10, 10), Yellow, 0.12f, FRotator(35, 0, 0));
    AddPart(Wearer, Parent, SphereMesh, FVector(7, 0, 22), FVector(16, 15, 15), Yellow, 0.12f);
    AddPart(Wearer, Parent, SphereMesh, FVector(15, 0, 20), FVector(10, 9, 4), Orange, 0.12f);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(Wearer, Parent, SphereMesh, FVector(12, Side * 4.4f, 25), FVector(3, 3, 3.4f), Ink);
        AddPart(Wearer, Parent, SphereMesh, FVector(-2, Side * 10.f, 10), FVector(14, 5, 9), Yellow, 0.2f);
    }
}

void AHouseSqueakyToy::BuildLook()
{
    if (Kind == EHouseToyKind::RubberDucky)
    {
        BuildDucky(*this, *Toy);
        return;
    }
    const FLinearColor Pink(0.9f, 0.08f, 0.22f), Dark(0.45f, 0.02f, 0.08f);
    AddPart(*this, *Toy, SphereMesh, FVector(0, 0, 5.5f), FVector(34, 34, 12), Pink, 0.12f);
    AddPart(*this, *Toy, CylinderMesh, FVector(0, 0, 5.5f), FVector(35.5f, 35.5f, 1.6f), Dark);
    AddPart(*this, *Toy, CubeMesh, FVector(20, 0, 5), FVector(13, 9, 3), Pink, 0.12f);
    AddPart(*this, *Toy, CubeMesh, FVector(27, 0, 5), FVector(4, 14, 3), Dark);
}

bool AHouseSqueakyToy::IsUnderfoot(const AHouseCharacter& Character) const
{
    const FVector Delta = FeetOf(Character) - GetActorLocation();
    const float Reach = HouseMischiefTuning::ToyRadius + Character.GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.8f;
    return Character.GetCharacterMovement()->IsMovingOnGround() && Delta.SizeSquared2D() <= FMath::Square(Reach) && FMath::Abs(Delta.Z) < 40.0;
}

void AHouseSqueakyToy::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HasAuthority())
    {
        TSet<TWeakObjectPtr<const AHouseCharacter>> Now;
        bool bNewStep = false;
        const auto Check = [this, &Now, &bNewStep](const AHouseCharacter& Character)
        {
            if (IsUnderfoot(Character))
            {
                Now.Add(&Character);
                bNewStep |= !Standing.Contains(&Character);
            }
        };
        for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
        {
            if (!Mom->bPassedOut) { Check(*Mom); }
        }
        for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
        {
            if (!Kid->HideSpot && !Kid->bRagdoll && Kid->Detention != EHouseDetention::Carried && Kid->Detention != EHouseDetention::Downed) { Check(*Kid); }
        }
        Standing = MoveTemp(Now);
        if (bNewStep && HouseMischief::ServerNow(GetWorld()) - SqueakedAt >= HouseMischiefTuning::ToyCooldownSeconds)
        {
            Squeak();
        }
    }
    if (GetNetMode() != NM_DedicatedServer && SquashAge < 1.5f)
    {
        // Flattened by the foot, then springs back with a jelly wobble.
        SquashAge += DeltaSeconds;
        Squash = SquashAge < 0.16f ? 1.f : FMath::Exp(-(SquashAge - 0.16f) * 6.f) * FMath::Cos((SquashAge - 0.16f) * 24.f);
        if (SquashAge >= 1.5f)
        {
            Squash = 0.f;
            SetActorTickInterval(IdleTickSeconds);
        }
        Toy->SetRelativeScale3D(FVector(1.f + 0.28f * Squash, 1.f + 0.28f * Squash, 1.f - 0.62f * Squash));
    }
}

void AHouseSqueakyToy::Squeak()
{
    SqueakedAt = HouseMischief::ServerNow(GetWorld());
    ++SqueakCount;
    OnRep_Squeak();
    HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Squeak);
    ForceNetUpdate();
}

void AHouseSqueakyToy::OnRep_Squeak()
{
    if (GetNetMode() == NM_DedicatedServer || HouseMischief::ServerNow(GetWorld()) - SqueakedAt > 1.5)
    {
        return;
    }
    Squash = 1.f;
    SquashAge = 0.f;
    SetActorTickInterval(0.f);
    if (USoundBase* Sound = Kind == EHouseToyKind::RubberDucky ? DuckSound : CushionSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation() + FVector(0, 0, 10), 1.f, 1.f, 0.f, Attenuation);
    }
}
