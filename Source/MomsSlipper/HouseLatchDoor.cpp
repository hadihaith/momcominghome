#include "HouseLatchDoor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HouseBots.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float LeafThickness = 7.f;
    /** Out of a crawling kid's reach, and high for one on tiptoe. */
    constexpr float LatchHeight = 212.f;
}

AHouseLatchDoor::AHouseLatchDoor()
{
    Solid = CreateDefaultSubobject<UBoxComponent>(TEXT("Solid"));
    Solid->SetupAttachment(GetRootComponent());
    Solid->SetCollisionObjectType(ECC_WorldDynamic);
    Solid->SetCollisionResponseToAllChannels(ECR_Block);
    Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Solid->SetGenerateOverlapEvents(false);
    Solid->SetCanEverAffectNavigation(false);
    Solid->CanCharacterStepUpOn = ECB_No;
    Leaf = CreateDefaultSubobject<USceneComponent>(TEXT("Leaf"));
    Leaf->SetupAttachment(GetRootComponent());
    for (int32 Side = 0; Side < UE_ARRAY_COUNT(Flips); ++Side)
    {
        Flips[Side] = CreateDefaultSubobject<USceneComponent>(Side ? TEXT("FlipBack") : TEXT("FlipFront"));
        Flips[Side]->SetupAttachment(GetRootComponent());
    }
    static ConstructorHelpers::FObjectFinder<USoundBase> LatchAsset(TEXT("/Game/House/Audio/Detective/SC_LatchClick"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SlideAsset(TEXT("/Game/House/Audio/Detective/SC_DoorSlide"));
    LatchSound = LatchAsset.Object;
    SlideSound = SlideAsset.Object;
}

void AHouseLatchDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseLatchDoor, bLatched);
    DOREPLIFETIME(AHouseLatchDoor, LatchedAt);
}

void AHouseLatchDoor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Solid->SetBoxExtent(FVector(0.5f * LeafThickness + 3.f, 0.5f * Width, 0.5f * Height));
    Solid->SetRelativeLocation(FVector(Track, 0, 0.5f * Height));
}

void AHouseLatchDoor::BeginPlay()
{
    Super::BeginPlay();
    SetShut(ShouldBeShut());
    Closed = bShut ? 1.f : 0.f;
    Flipped = bLatched ? 1.f : 0.f;
}

FVector AHouseLatchDoor::GetInteractPoint() const { return GetActorTransform().TransformPosition(FVector(0, 0.5f * Width - 14.f, LatchHeight)); }

TArray<AHouseLatchDoor*, TInlineAllocator<4>> AHouseLatchDoor::GetAll(const UWorld* World)
{
    TArray<AHouseLatchDoor*, TInlineAllocator<4>> Doors;
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(World))
    {
        if (AHouseLatchDoor* Door = Cast<AHouseLatchDoor>(Pickup)) { Doors.Add(Door); }
    }
    return Doors;
}

void AHouseLatchDoor::ResetAll(const UWorld& World)
{
    for (AHouseLatchDoor* Door : GetAll(&World))
    {
        Door->StopHolding();
        Door->SetLatched(false);
    }
}

bool AHouseLatchDoor::IsInDoorway(const FVector& Point, const float Margin) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(Point);
    return FMath::Abs(Local.X - Track) < 50.f + Margin && FMath::Abs(Local.Y) < 0.5f * Width + Margin && Local.Z > -60.f && Local.Z < Height;
}

bool AHouseLatchDoor::IsInTheWay(const FVector& Here, const FVector& There) const
{
    constexpr double Close = 150.0;
    const FVector From = GetActorTransform().InverseTransformPosition(Here), To = GetActorTransform().InverseTransformPosition(There);
    const double Before = From.X - Track, After = To.X - Track;
    if (!bShut || Before * After >= 0.0 || FMath::Abs(Before) > Close || From.Z < -100.0 || From.Z > Height)
    {
        return false;
    }
    return FMath::Abs(FMath::Lerp(From.Y, To.Y, Before / (Before - After))) < 0.5 * Width + 50.0;
}

const TCHAR* AHouseLatchDoor::GetMomPrompt(const AHouseSeeker& Mom) const
{
    if (HouseMischief::ServerNow(GetWorld()) < LatchedAt + HouseLatchTuning::CooldownSeconds)
    {
        return nullptr;
    }
    return bLatched ? TEXT("Unlatch") : TEXT("Latch");
}

void AHouseLatchDoor::UseByMom(AHouseSeeker& Mom) { SetLatched(!bLatched); }

void AHouseLatchDoor::FinishHold(AHouseHider& Kid)
{
    if (SetLatched(false)) { HouseBots::MakeNoise(Kid, GetInteractPoint(), EHouseNoise::Latch); }
}

bool AHouseLatchDoor::SetLatched(const bool bLatch)
{
    if (!HasAuthority() || bLatched == bLatch)
    {
        return false;
    }
    if (bLatch)
    {
        for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
        {
            if (IsInDoorway(Kid->GetActorLocation(), 30.f)) { return false; }
        }
        AHouseLatchDoor* First = nullptr;
        int32 Count = 0;
        for (AHouseLatchDoor* Door : GetAll(GetWorld()))
        {
            if (!Door->bLatched) { continue; }
            ++Count;
            if (!First || Door->LatchedAt < First->LatchedAt) { First = Door; }
        }
        if (Count >= HouseLatchTuning::MaxLatched) { First->SetLatched(false); }
    }
    bLatched = bLatch;
    LatchedAt = HouseMischief::ServerNow(GetWorld());
    StopHolding();
    ApplyLatch();
    ForceNetUpdate();
    return true;
}

void AHouseLatchDoor::OnRep_Latched() { ApplyLatch(); }

void AHouseLatchDoor::ApplyLatch()
{
    SetShut(ShouldBeShut());
    if (HasActorBegunPlay() && GetNetMode() != NM_DedicatedServer && HouseMischief::IsFresh(GetWorld(), LatchedAt))
    {
        UGameplayStatics::PlaySoundAtLocation(this, LatchSound, GetInteractPoint(), 0.7f, bLatched ? 1.f : 1.12f, 0.f, HouseMischief::MakeAttenuation(*this, 200.f, 1000.f));
    }
}

bool AHouseLatchDoor::ShouldBeShut() const
{
    if (!bLatched)
    {
        return false;
    }
    // Every machine works this out for itself, so Mom never runs into her own door while word of it is under way.
    for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
    {
        const FVector Away = Mom->GetActorLocation() - GetActorLocation();
        if (Away.SizeSquared2D() < FMath::Square(HouseLatchTuning::MomOpensRange + 0.5f * Width) && FMath::Abs(Away.Z) < Height &&
            IsInDoorway(Mom->GetActorLocation(), HouseLatchTuning::MomOpensRange)) { return false; }
    }
    // Never on anybody's toes.
    if (!bShut)
    {
        for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
        {
            if (Kid->IsFreeOnFoot() && IsInDoorway(Kid->GetActorLocation(), 10.f)) { return false; }
        }
    }
    return true;
}

void AHouseLatchDoor::SetShut(const bool bNowShut)
{
    if (bShut != bNowShut)
    {
        bShut = bNowShut;
        Solid->SetCollisionEnabled(bShut ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        // Glass stops bodies, not looks.
        Solid->SetCollisionResponseToChannel(ECC_Visibility, Glass ? ECR_Ignore : ECR_Block);
        Solid->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        if (HasActorBegunPlay() && GetNetMode() != NM_DedicatedServer)
        {
            UGameplayStatics::PlaySoundAtLocation(this, SlideSound, GetActorLocation() + FVector(0, 0, 150), 0.55f, bShut ? 1.f : 1.08f, 0.f, HouseMischief::MakeAttenuation(*this, 250.f, 1200.f));
        }
    }
}

void AHouseLatchDoor::AddSlab(const FVector& Location, const FVector& Size, UMaterialInterface* Material)
{
    UStaticMeshComponent* Slab = NewObject<UStaticMeshComponent>(this);
    Slab->SetupAttachment(Leaf);
    Slab->SetStaticMesh(CubeMesh);
    Slab->SetMaterial(0, Material);
    Slab->SetCollisionProfileName(TEXT("NoCollision"));
    Slab->SetGenerateOverlapEvents(false);
    Slab->SetCanEverAffectNavigation(false);
    Slab->SetCastShadow(false);
    Slab->SetRelativeLocation(Location);
    Slab->SetRelativeScale3D(Size / 100.0);
    Slab->RegisterComponent();
}

void AHouseLatchDoor::BuildLook()
{
    const float Tall = Height - 3.f, Middle = 0.5f * Tall + 1.f;
    if (Glass)
    {
        constexpr float Stile = 12.f;
        for (const float Side : {-1.f, 1.f})
        {
            AddSlab(FVector(0, Side * 0.5f * (Width - Stile), Middle), FVector(LeafThickness, Stile, Tall), Wood);
            AddSlab(FVector(0, 0, Middle + Side * 0.5f * (Tall - Stile)), FVector(LeafThickness, Width - 2.f * Stile, Stile), Wood);
        }
        AddSlab(FVector(0, 0, Middle), FVector(1.5f, Width - 2.f * Stile, Tall - 2.f * Stile), Glass);
    }
    else
    {
        AddSlab(FVector(0, 0, Middle), FVector(LeafThickness, Width, Tall), Wood);
        // Raised panels with a line around them, and a pull to grab it by, on both faces.
        constexpr float Line = 7.f;
        for (const float Face : {-1.f, 1.f})
        {
            const float Front = Face * 0.5f * LeafThickness;
            for (const float Side : {-1.f, 1.f})
            {
                for (const FVector2D& Panel : {FVector2D(0.28, 0.40), FVector2D(0.74, 0.38)})
                {
                    const FVector Place(Front, Side * 0.25f * (Width - 12.f), Panel.X * Tall);
                    const FVector Size(3, 0.5f * Width - 44.f, Panel.Y * Tall);
                    AddSlab(Place, Size + FVector(-1.6, Line, Line), Inlay);
                    AddSlab(Place, Size, Wood);
                }
            }
            AddSlab(FVector(Front, 0.5f * Width - 13.f, 118), FVector(2, 6, 26), Inlay);
        }
    }
    const FLinearColor Shell(0.90f, 0.89f, 0.84f), Lever(0.95f, 0.36f, 0.08f), Steel(0.42f, 0.44f, 0.47f);
    for (int32 Side = 0; Side < UE_ARRAY_COUNT(Flips); ++Side)
    {
        // On the jamb, just clear of the leaf. Flipped down it bars the leaf's edge; flipped up it is out of the way.
        const float Face = Side ? -1.f : 1.f;
        const FVector Pivot(Track + Face * (0.5f * LeafThickness + 9.f), 0.5f * Width - 2.f, LatchHeight);
        AddPart(*this, *GetRootComponent(), CubeMesh, Pivot + FVector(0, 0.6f, 0), FVector(8, 3, 17), Shell);
        AddPart(*this, *GetRootComponent(), CylinderMesh, Pivot + FVector(0, -1.6f, 0), FVector(5, 5, 3), Steel, 0.f, FRotator(0, 0, 90));
        Flips[Side]->SetRelativeLocation(Pivot + FVector(0, -3.4f, 0));
        AddPart(*this, *Flips[Side], CubeMesh, FVector(0, 0, 7), FVector(4, 2.2f, 17), Lever);
        AddPart(*this, *Flips[Side], SphereMesh, FVector(0, 0, 15.5f), FVector(5.5f, 3, 5.5f), Lever);
    }
}

void AHouseLatchDoor::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    SetShut(ShouldBeShut());
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const float Step = DeltaSeconds / HouseLatchTuning::SlideSeconds;
    Closed = FMath::Clamp(Closed + (bShut ? Step : -Step), 0.f, 1.f);
    Flipped = FMath::Clamp(Flipped + (bLatched ? 2.5f * Step : -2.5f * Step), 0.f, 1.f);
    // Inside the wall there is nothing to see of it.
    Leaf->SetVisibility(Closed > 0.f, true);
    Leaf->SetRelativeLocation(FVector(Track, -(Width + 4.f) * (1.f - FMath::SmoothStep(0.f, 1.f, Closed)), 0));
    const float Jiggle = GetHolder() ? 9.f * FMath::Sin(static_cast<float>(GetWorld()->GetTimeSeconds()) * 31.f) : 0.f;
    for (int32 Side = 0; Side < UE_ARRAY_COUNT(Flips); ++Side)
    {
        // Towards the leaf, which is on the other side for each of them.
        Flips[Side]->SetRelativeRotation(FRotator((Side ? -1.f : 1.f) * (96.f * FMath::SmoothStep(0.f, 1.f, Flipped) + Jiggle), 0, 0));
    }
}
