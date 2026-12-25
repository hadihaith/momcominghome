#include "HouseContraptions.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "HouseAchievements.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseLighting.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float MatHeight = 75.f;
    constexpr float MatRadius = 205.f;
    const FLinearColor YardSteel(0.42f, 0.45f, 0.5f);
    const FLinearColor LampGreen(0.05f, 1.f, 0.12f), LampRed(1.f, 0.03f, 0.01f);
}

// ---------------------------------------------------------------------------------------------------------------
// Trampoline
// ---------------------------------------------------------------------------------------------------------------

AHouseTrampoline::AHouseTrampoline()
{
    PrimaryActorTick.bStartWithTickEnabled = false;
    Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
    Frame->SetupAttachment(Root);
    Frame->SetStaticMesh(CylinderMesh);
    Frame->SetRelativeLocation(FVector(0, 0, MatHeight * 0.5f));
    Frame->SetRelativeScale3D(FVector(MatRadius * 2.3f, MatRadius * 2.3f, MatHeight) / 100.f);
    Frame->SetCollisionProfileName(TEXT("BlockAll"));
    Frame->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Frame->SetGenerateOverlapEvents(false);
    Frame->SetVisibility(false);
    Frame->SetHiddenInGame(true);
    // Nobody walks across the mat, so bots go round it or, for a bounce, up onto it.
    CreateDefaultSubobject<UNavModifierComponent>(TEXT("NoWalkingHere"))->SetAreaClass(UNavArea_Null::StaticClass());

    Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
    Trigger->SetupAttachment(Root);
    Trigger->SetRelativeLocation(FVector(0, 0, MatHeight + 10.f));
    Trigger->SetBoxExtent(FVector(MatRadius * 0.72f, MatRadius * 0.72f, 12.f));
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    static ConstructorHelpers::FObjectFinder<USoundBase> BoingAsset(TEXT("/Game/House/Audio/Yard/SC_Boing"));
    BoingSound = BoingAsset.Object;
}

void AHouseTrampoline::BeginPlay()
{
    Super::BeginPlay();
    Trigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnMatTouched);
}

void AHouseTrampoline::BuildLook()
{
    const FLinearColor Pad(0.03f, 0.22f, 0.75f), Net(0.015f, 0.015f, 0.02f), Yellow(1.f, 0.62f, 0.01f);
    Mat = AddLoosePart(*this, *Root, CylinderMesh, FVector(0, 0, MatHeight - 3.f), FVector(MatRadius * 2.f, MatRadius * 2.f, 5.f), Net);
    constexpr int32 Sides = 20;
    for (int32 Side = 0; Side < Sides; ++Side)
    {
        const float Angle = 360.f * Side / Sides;
        const FVector Out = FRotator(0, Angle, 0).Vector();
        const float Length = UE_TWO_PI * MatRadius * 1.08f / Sides + 8.f;
        AddPart(*this, *Root, CubeMesh, Out * MatRadius * 1.07f + FVector(0, 0, MatHeight - 5.f), FVector(34, Length, 10), (Side % 4) ? Pad : Yellow, 0.f, FRotator(0, Angle, 0));
        if (Side % 4 == 0)
        {
            AddPart(*this, *Root, CylinderMesh, Out * MatRadius * 1.07f + FVector(0, 0, MatHeight * 0.45f), FVector(9, 9, MatHeight * 0.9f), YardSteel);
        }
    }
}

int32 AHouseTrampoline::FindLanding(const AHouseCharacter& Who) const
{
    // What the player asks for, as both the server and their own machine see it in this very move.
    FVector Wish = Who.GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
    if (Wish.IsNearlyZero() && Who.GetVelocity().SizeSquared2D() > FMath::Square(60.0))
    {
        Wish = Who.GetVelocity().GetSafeNormal2D();
    }
    int32 Best = INDEX_NONE;
    double BestFacing = HouseYardTuning::AimFacing;
    for (int32 Index = 0; Index < Landings.Num(); ++Index)
    {
        const FVector Way = (GetActorTransform().TransformPosition(Landings[Index]) - Who.GetActorLocation()).GetSafeNormal2D();
        if (const double Facing = FVector::DotProduct(Way, Wish); Facing > BestFacing)
        {
            Best = Index;
            BestFacing = Facing;
        }
    }
    return Best;
}

FVector AHouseTrampoline::GetBounceVelocity(const AHouseCharacter& Who, const int32 Landing) const
{
    const double Gravity = -Who.GetCharacterMovement()->GetGravityZ();
    if (!Landings.IsValidIndex(Landing))
    {
        return FVector(0, 0, FMath::Sqrt(2.0 * Gravity * HouseYardTuning::HopHeight));
    }
    const FVector Feet = Who.GetActorLocation() - FVector(0, 0, Who.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector Trip = GetActorTransform().TransformPosition(Landings[Landing]) - Feet;
    const double Pace = Who.GetClass()->GetDefaultObject<AHouseCharacter>()->GetCharacterMovement()->MaxWalkSpeed * 0.9 * Who.GetHouseMovement().GetRulesScale();
    // Higher arcs take longer, so a far landing is reached by flying higher rather than faster than anyone runs.
    double Seconds = 0.0, Rise = 0.0;
    for (double Above = HouseYardTuning::MinArc; Above <= HouseYardTuning::MaxArc; Above += 20.0)
    {
        const double Apex = FMath::Max(Trip.Z, 0.0) + Above;
        Rise = FMath::Sqrt(2.0 * Gravity * Apex);
        Seconds = Rise / Gravity + FMath::Sqrt(2.0 * (Apex - Trip.Z) / Gravity);
        if (Trip.Size2D() <= Pace * Seconds)
        {
            break;
        }
    }
    return FVector(Trip.X / Seconds, Trip.Y / Seconds, Rise);
}

void AHouseTrampoline::OnMatTouched(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent* OtherBody, int32, bool, const FHitResult&)
{
    AHouseCharacter* Who = Cast<AHouseCharacter>(Other);
    // The server and the player's own machine both launch, so a remote player flies without waiting for the server.
    if (!Who || OtherBody != Who->GetCapsuleComponent() || Who->GetVelocity().Z > 60.0 || !(HasAuthority() || Who->IsLocallyControlled()))
    {
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    double& Last = LastBounces.FindOrAdd(Who, -100.0);
    if (Now - Last < HouseYardTuning::RepeatSeconds)
    {
        return;
    }
    Last = Now;
    Throw(*Who, FindLanding(*Who));
}

void AHouseTrampoline::Throw(AHouseCharacter& Who, const int32 Landing)
{
    Who.Bounce(GetBounceVelocity(Who, Landing), Landing != INDEX_NONE);
    if (HasAuthority())
    {
        MulticastBounced(&Who);
        if (Who.IsA<AHouseHider>())
        {
            HouseAchievements::Award(Who.GetPlayerState(), EHouseAchievement::ChuteTrampoline);
        }
    }
    else
    {
        ShowBounce(Who.IsA<AHouseSeeker>() ? 1.5f : 1.f);
    }
}

void AHouseTrampoline::MulticastBounced_Implementation(AHouseCharacter* Who)
{
    // Remote players have already seen their own.
    if (GetNetMode() != NM_DedicatedServer && Who && (HasAuthority() || !Who->IsLocallyControlled()))
    {
        ShowBounce(Who->IsA<AHouseSeeker>() ? 1.5f : 1.f);
    }
}

void AHouseTrampoline::ShowBounce(const float Weight)
{
    ++BouncesShown;
    BouncedAt = GetWorld()->GetTimeSeconds();
    BounceWeight = Weight;
    SetActorTickEnabled(true);
    UGameplayStatics::PlaySoundAtLocation(this, BoingSound, GetActorLocation() + FVector(0, 0, MatHeight), 1.f, Weight > 1.f ? 0.78f : 1.f, 0.f,
        HouseMischief::MakeAttenuation(*this, 500.f, 3800.f));
}

void AHouseTrampoline::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - BouncedAt);
    if (!Mat || Age > 1.6f)
    {
        SetActorTickEnabled(false);
    }
    if (Mat)
    {
        const float Sag = Age > 1.6f ? 0.f : -30.f * BounceWeight * FMath::Exp(-Age * 3.4f) * FMath::Cos(Age * 21.f);
        Mat->SetRelativeLocation(FVector(0, 0, MatHeight - 3.f + Sag));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Laundry chute
// ---------------------------------------------------------------------------------------------------------------

AHouseLaundryChute::AHouseLaundryChute()
{
    PrimaryActorTick.bStartWithTickEnabled = false;
    // Hinged along the top edge.
    Flap = CreateDefaultSubobject<USceneComponent>(TEXT("Flap"));
    Flap->SetupAttachment(Root);
    Flap->SetRelativeLocation(FVector(9, 0, 62));
    static ConstructorHelpers::FObjectFinder<USoundBase> SlideAsset(TEXT("/Game/House/Audio/Yard/SC_ChuteSlide"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RattleAsset(TEXT("/Game/House/Audio/Yard/SC_ChuteRattle"));
    SlideSound = SlideAsset.Object;
    RattleSound = RattleAsset.Object;
}

void AHouseLaundryChute::BuildLook()
{
    const FLinearColor Dark(0.01f, 0.01f, 0.012f), Mint(0.12f, 0.5f, 0.42f), Cream(0.85f, 0.78f, 0.62f);
    // A dark hole with a steel rim. The flap faces +X, into the room.
    AddPart(*this, *Root, CubeMesh, FVector(2, 0, 0), FVector(6, 116, 124), Dark);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, *Root, CubeMesh, FVector(5, Side * 65.f, 0), FVector(12, 14, 152), YardSteel);
        AddPart(*this, *Root, CubeMesh, FVector(5, 0, Side * 69.f), FVector(12, 144, 14), YardSteel);
    }
    AddPart(*this, *Flap, CubeMesh, FVector(0, 0, -62), FVector(6, 114, 122), Mint);
    AddPart(*this, *Flap, CubeMesh, FVector(6, 0, -108), FVector(8, 52, 10), YardSteel);
    // A shirt on the flap says what it is for.
    AddPart(*this, *Flap, CubeMesh, FVector(4, 0, -50), FVector(3, 34, 42), Cream);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, *Flap, CubeMesh, FVector(4, Side * 23.f, -38), FVector(3, 24, 14), Cream, 0.f, FRotator(0, 0, Side * 28.f));
    }
}

FVector AHouseLaundryChute::GetRidePoint(const float Alpha) const
{
    if (Slide.IsEmpty())
    {
        return GetActorLocation();
    }
    double Length = 0.0;
    for (int32 Index = 1; Index < Slide.Num(); ++Index)
    {
        Length += FVector::Distance(Slide[Index - 1], Slide[Index]);
    }
    double Along = Length * FMath::Pow(FMath::Clamp(Alpha, 0.f, 1.f), 1.5f);
    FVector Point = Slide.Last();
    for (int32 Index = 1; Index < Slide.Num(); ++Index)
    {
        const double Leg = FVector::Distance(Slide[Index - 1], Slide[Index]);
        if (Along <= Leg && Leg > 0.0)
        {
            Point = FMath::Lerp(Slide[Index - 1], Slide[Index], Along / Leg);
            break;
        }
        Along -= Leg;
    }
    return GetActorTransform().TransformPosition(Point);
}

bool AHouseLaundryChute::UseByKid(AHouseHider& Kid)
{
    if (!HasAuthority() || !IsAvailable() || !Kid.RideChute(*this))
    {
        return false;
    }
    HouseAchievements::Award(Kid.GetPlayerState(), EHouseAchievement::ChuteTrampoline);
    return true;
}

void AHouseLaundryChute::ShowUse(const bool bRide)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    SwungAt = GetWorld()->GetTimeSeconds();
    SwingDegrees = bRide ? 80.f : 14.f;
    SetActorTickEnabled(true);
    USoundAttenuation* Attenuation = HouseMischief::MakeAttenuation(*this, 350.f, 2600.f);
    if (!bRide)
    {
        UGameplayStatics::PlaySoundAtLocation(this, RattleSound, GetActorLocation(), 1.f, 1.f, 0.f, Attenuation);
        return;
    }
    // Heard upstairs and down, like everything that goes down a chute.
    UGameplayStatics::PlaySoundAtLocation(this, SlideSound, GetActorLocation(), 0.9f, 1.f, 0.f, Attenuation);
    UGameplayStatics::PlaySoundAtLocation(this, SlideSound, GetRidePoint(1.f), 0.9f, 1.f, 0.f, Attenuation);
}

void AHouseLaundryChute::MulticastRattle_Implementation() { ShowUse(false); }

void AHouseLaundryChute::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - SwungAt);
    const bool bDone = Age > 1.8f;
    // Kicked inwards, then swinging itself to rest.
    Flap->SetRelativeRotation(FRotator(bDone ? 0.f : -SwingDegrees * FMath::Exp(-Age * 2.8f) * FMath::Abs(FMath::Cos(Age * 7.f)), 0, 0));
    if (bDone)
    {
        SetActorTickEnabled(false);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Fuse box
// ---------------------------------------------------------------------------------------------------------------

AHouseBreakerBox::AHouseBreakerBox()
{
    // Every machine works it out from the replicated chaos event.
    bReplicates = false;
    PrimaryActorTick.TickInterval = 0.05f;
    Door = CreateDefaultSubobject<USceneComponent>(TEXT("Door"));
    Door->SetupAttachment(Root);
    Door->SetRelativeLocation(FVector(26, -52, 0));
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Root);
    Glow->SetRelativeLocation(FVector(70, 0, 20));
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetIntensityUnits(ELightUnits::Lumens);
    Glow->SetIntensity(0.f);
    Glow->SetAttenuationRadius(520.f);
    Glow->SetCastShadows(false);
    Glow->MaxDrawDistance = HouseLamps::DrawDistance;
    Glow->MaxDistanceFadeRange = HouseLamps::FadeRange;
    Hum = CreateDefaultSubobject<UAudioComponent>(TEXT("Hum"));
    Hum->SetupAttachment(Root);
    Hum->bAutoActivate = false;
    static ConstructorHelpers::FObjectFinder<USoundBase> BuzzAsset(TEXT("/Game/House/Audio/Yard/S_Loop_FuseBox"));
    BuzzSound = BuzzAsset.Object;
}

void AHouseBreakerBox::BeginPlay()
{
    Super::BeginPlay();
    Hum->SetSound(BuzzSound);
    Hum->AttenuationSettings = HouseMischief::MakeAttenuation(*this, 200.f, 1500.f);
    HouseLighting::LightFloorOf(*Glow, GetActorLocation());
}

void AHouseBreakerBox::BuildLook()
{
    const FLinearColor Dark(0.015f, 0.015f, 0.02f), Cream(0.8f, 0.76f, 0.66f), Yellow(1.f, 0.62f, 0.01f);
    AddPart(*this, *Root, CubeMesh, FVector(12, 0, 0), FVector(24, 110, 160), YardSteel);
    AddPart(*this, *Root, CubeMesh, FVector(25, 0, 0), FVector(3, 96, 146), Dark);
    for (int32 Switch = 0; Switch < 10; ++Switch)
    {
        const FVector At(28, (Switch % 2) ? 22 : -22, 50 - (Switch / 2) * 26);
        AddPart(*this, *Root, CubeMesh, At, FVector(6, 34, 18), Cream);
        AddPart(*this, *Root, CubeMesh, At + FVector(5, Switch == 7 ? 8 : -8, 0), FVector(7, 8, 10), Dark);
    }
    // Conduit up the wall.
    AddPart(*this, *Root, CylinderMesh, FVector(10, 0, 150), FVector(12, 12, 150), YardSteel);
    AddPart(*this, *Door, CubeMesh, FVector(2, 52, 0), FVector(4, 104, 154), YardSteel);
    AddPart(*this, *Door, CubeMesh, FVector(5, 52, 18), FVector(2, 50, 50), Yellow, 0.1f, FRotator(0, 0, 45));
    AddPart(*this, *Door, CubeMesh, FVector(7, 55, 26), FVector(2, 9, 26), Dark, 0.f, FRotator(0, 0, -20));
    AddPart(*this, *Door, CubeMesh, FVector(7, 49, 8), FVector(2, 9, 26), Dark, 0.f, FRotator(0, 0, -20));
    UStaticMeshComponent* Lamp = AddLoosePart(*this, *Root, SphereMesh, FVector(20, 0, 92), FVector(20, 20, 20), LampGreen, 2.f);
    LampPaint = Cast<UMaterialInstanceDynamic>(Lamp->GetMaterial(0));
    for (int32 Index = 0; Index < 6; ++Index)
    {
        UStaticMeshComponent* Spark = AddLoosePart(*this, *Root, CubeMesh, FVector(30, 0, 0), FVector(5, 5, 5), FLinearColor(1.f, 0.8f, 0.3f), 6.f);
        Spark->SetCastShadow(false);
        Spark->SetVisibility(false);
        Sparks.Add(Spark);
    }
}

void AHouseBreakerBox::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
    const bool bOut = Chaos && Chaos->GetDarkness() > 0.f;
    if (GetNetMode() == NM_DedicatedServer || (!bOut && !bShowingOutage && DoorSwing == 0.f))
    {
        return;
    }
    const float Time = GetWorld()->GetTimeSeconds();
    if (bOut != bShowingOutage)
    {
        bShowingOutage = bOut;
        if (bOut) { Hum->FadeIn(0.1f); }
        else { Hum->FadeOut(0.4f, 0.f); }
        LampPaint->SetVectorParameterValue(TEXT("Color"), bOut ? LampRed : LampGreen);
    }
    DoorSwing = FMath::FInterpConstantTo(DoorSwing, bOut ? 1.f : 0.f, DeltaSeconds, 2.5f);
    Door->SetRelativeRotation(FRotator(0, -112.f * FMath::SmoothStep(0.f, 1.f, DoorSwing), 0));
    const float Blink = bOut ? 0.5f + 0.5f * FMath::Sin(Time * 7.f) : 1.f;
    LampPaint->SetScalarParameterValue(TEXT("Glow"), bOut ? 1.f + 5.f * Blink : 2.f);
    Glow->SetLightColor(LampRed);
    Glow->SetIntensity(bOut ? 90.f + 420.f * Blink : 0.f);
    for (int32 Index = 0; Index < Sparks.Num(); ++Index)
    {
        // Each spark falls in an arc of its own, and only now and then.
        const float Life = FMath::Frac(Time * 1.7f + Index * 0.37f);
        const float Round = FMath::FloorToFloat(Time * 1.7f + Index * 0.37f);
        const float Way = FMath::Sin(Round * 12.9f + Index * 5.f);
        Sparks[Index]->SetVisibility(bOut && FMath::Frac(FMath::Sin(Round * 7.3f) * 91.f) > 0.45f && Life < 0.6f);
        Sparks[Index]->SetRelativeLocation(FVector(34.f + 130.f * Life, Way * 110.f * Life, 10.f + 90.f * Life - 420.f * Life * Life));
    }
}
