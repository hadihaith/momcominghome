#include "HouseStageBase.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

// ---------------------------------------------------------------------------------------------------------------
// Animation
// ---------------------------------------------------------------------------------------------------------------

struct FHouseStageAnimProxy final : public FAnimInstanceProxy
{
    using FAnimInstanceProxy::FAnimInstanceProxy;

    virtual void PreUpdate(UAnimInstance* Instance, const float DeltaSeconds) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
        const UHouseStageAnim* Stage = CastChecked<UHouseStageAnim>(Instance);
        From = Stage->From;
        To = Stage->To;
        Blend = Stage->Blend;
    }

    virtual bool Evaluate(FPoseContext& Output) override
    {
        if (Blend >= 1.f || !From.Anim.IsValid())
        {
            Sample(To, Output);
            return true;
        }
        FPoseContext Old(this);
        FPoseContext New(this);
        Sample(From, Old);
        Sample(To, New);
        const FAnimationPoseData OldData(Old);
        const FAnimationPoseData NewData(New);
        FAnimationPoseData Result(Output);
        FAnimationRuntime::BlendTwoPosesTogether(OldData, NewData, 1.f - FMath::SmoothStep(0.f, 1.f, Blend), Result);
        return true;
    }

private:
    static void Sample(const UHouseStageAnim::FTrack& Track, FPoseContext& Output)
    {
        const UAnimSequence* Anim = Track.Anim.Get();
        if (!Anim)
        {
            Output.ResetToRefPose();
            return;
        }
        FAnimationPoseData Data(Output);
        Anim->GetAnimationPose(Data, FAnimExtractContext(Track.Time, false, {}, Track.bLoop));
    }

    UHouseStageAnim::FTrack From;
    UHouseStageAnim::FTrack To;
    float Blend = 1.f;
};

FAnimInstanceProxy* UHouseStageAnim::CreateAnimInstanceProxy()
{
    return new FHouseStageAnimProxy(this);
}

void UHouseStageAnim::Play(UAnimSequence* Anim, const bool bLoop, const float BlendSeconds, const double StartTime)
{
    From = To;
    To.Anim = Anim;
    To.Time = StartTime;
    To.bLoop = bLoop;
    Blend = From.Anim.IsValid() && BlendSeconds > 0.f ? 0.f : 1.f;
    BlendRate = BlendSeconds > 0.f ? 1.f / BlendSeconds : 0.f;
}

bool UHouseStageAnim::IsFinished() const
{
    return !To.bLoop && To.Anim.IsValid() && To.Time >= To.Anim->GetPlayLength() - UE_KINDA_SMALL_NUMBER;
}

void UHouseStageAnim::NativeUpdateAnimation(const float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    for (FTrack* Track : {&From, &To})
    {
        if (const UAnimSequence* Anim = Track->Anim.Get())
        {
            const double Length = FMath::Max(0.01, static_cast<double>(Anim->GetPlayLength()));
            Track->Time += DeltaSeconds;
            Track->Time = Track->bLoop ? FMath::Fmod(Track->Time, Length) : FMath::Min(Track->Time, Length);
        }
    }
    Blend = FMath::Min(1.f, Blend + DeltaSeconds * BlendRate);
}

// ---------------------------------------------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------------------------------------------

namespace HouseStageColors
{
    const FLinearColor Toot(0.36f, 0.75f, 0.10f);
    const FLinearColor Gold(0.92f, 0.48f, 0.03f);
    const FLinearColor Coral(0.88f, 0.08f, 0.04f);
    const FLinearColor Cream(0.78f, 0.62f, 0.42f);
}

AHouseStageBase::AHouseStageBase()
{
    // Every machine stages its own show.
    bReplicates = false;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MomAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> KidAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAsset(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> WaitAsset(TEXT("/Game/House/Animation/Stage/A_Stage_MomWait"));
    MomMesh = MomAsset.Object;
    KidMesh = KidAsset.Object;
    IdleAnim = IdleAsset.Object;
    MomWaitAnim = WaitAsset.Object;
}

const AHouseCharacter& AHouseStageBase::GetRole(const bool bMom) const
{
    return bMom ? static_cast<const AHouseCharacter&>(*MomRole) : static_cast<const AHouseCharacter&>(*KidRole);
}

FHousePuppet AHouseStageBase::BuildPuppet(AActor& Wearer, USceneComponent& Mark, const bool bMom, const int32 Color) const
{
    const AHouseCharacter& Part = GetRole(bMom);
    USkeletalMeshComponent* Pose = NewObject<USkeletalMeshComponent>(&Wearer);
    Pose->SetupAttachment(&Mark);
    Pose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pose->SetSkeletalMeshAsset(bMom ? MomMesh : KidMesh);
    Pose->SetAnimInstanceClass(UHouseStageAnim::StaticClass());
    Pose->SetRelativeScale3D(Part.GetMesh()->GetRelativeScale3D());
    Pose->RegisterComponent();
    USkeletalMeshComponent* Body = Pose;
    if (Part.HasRetargetedBody())
    {
        Body = NewObject<USkeletalMeshComponent>(&Wearer);
        Body->SetupAttachment(Pose);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Body->PrimaryComponentTick.TickGroup = TG_PostPhysics;
        Body->RegisterComponent();
        Part.InitializeRetargetedBody(*Pose, *Body);
    }
    if (!bMom)
    {
        KidRole->DressBody(*Body, Color);
    }
    return {Pose, Body, Cast<UHouseStageAnim>(Pose->GetAnimInstance())};
}

void AHouseStageBase::FillPools(const int32 PuffCount, const int32 ScrapCount)
{
    using namespace HouseStageColors;
    const FLinearColor Party[] = {Gold, Coral, FLinearColor(0.05f, 0.65f, 1.f), FLinearColor(0.15f, 0.9f, 0.3f), FLinearColor(1.f, 0.15f, 0.6f)};
    const auto Fill = [this](TArray<FBit>& Pool, UStaticMesh* Mesh, const FLinearColor& Color, const float Glow)
    {
        UStaticMeshComponent* Part = AddLoosePart(*this, *Root, Mesh, FVector::ZeroVector, FVector(6), Color, Glow);
        Part->SetCastShadow(false);
        Part->SetVisibility(false);
        Pool.AddDefaulted_GetRef().Part = Part;
    };
    for (int32 Index = 0; Index < PuffCount; ++Index) { Fill(Puffs, SphereMesh, Toot, 0.25f); }
    for (int32 Index = 0; Index < ScrapCount; ++Index) { Fill(Scraps, (Index % 4) ? CubeMesh : SphereMesh, Party[Index % UE_ARRAY_COUNT(Party)], 0.9f); }
}

USceneComponent* AHouseStageBase::AddMark(USceneComponent& Parent, const FVector& Place, const FRotator& Rotation, const float Size)
{
    USceneComponent* Mark = NewObject<USceneComponent>(this);
    Mark->SetupAttachment(&Parent);
    Mark->SetRelativeLocationAndRotation(Place, Rotation);
    Mark->SetRelativeScale3D(FVector(Size));
    Mark->RegisterComponent();
    return Mark;
}

USpotLightComponent* AHouseStageBase::AddSpot(const FVector& From, const FVector& At, const FLinearColor& Color, const float Lumens, const float Cone, const bool bShadows)
{
    USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
    Spot->SetupAttachment(Root);
    Spot->SetRelativeLocationAndRotation(From, (At - From).Rotation());
    Spot->SetIntensityUnits(ELightUnits::Lumens);
    Spot->SetIntensity(Lumens);
    Spot->SetLightColor(Color, false);
    Spot->SetAttenuationRadius(2000.f);
    Spot->SetInnerConeAngle(Cone * 0.45f);
    Spot->SetOuterConeAngle(Cone);
    Spot->SetSourceRadius(22.f);
    Spot->SetCastShadows(bShadows);
    Spot->RegisterComponent();
    return Spot;
}

void AHouseStageBase::BuildSlipper()
{
    // Toe along +X, strap on +Z, held by the heel.
    Slipper = AddMark(*Root, FVector::ZeroVector);
    // Overlapping discs make the sole, wide at the toes and narrow at the arch, with a cream insole on top.
    static constexpr float Widths[] = {23.f, 26.f, 26.f, 25.f, 25.f, 27.f, 30.f, 33.f, 35.f, 35.f, 32.f};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Widths); ++Index)
    {
        const float Along = 4.f + Index * 4.3f;
        AddPart(*this, *Slipper, CylinderMesh, FVector(Along, 0, 0), FVector(Widths[Index], Widths[Index], 6), HouseStageColors::Gold, 0.02f);
        AddPart(*this, *Slipper, CylinderMesh, FVector(Along, 0, 1.2f), FVector(Widths[Index] - 6.f, Widths[Index] - 6.f, 5), HouseStageColors::Cream, 0.02f);
    }
    constexpr int32 Segments = 14;
    const auto Arch = [](const float Degrees)
    {
        // The strap, arched over the toes from one edge of the sole to the other.
        const float Radians = FMath::DegreesToRadians(Degrees);
        return FVector(39, FMath::Sin(Radians) * 18.f, FMath::Cos(Radians) * 13.f);
    };
    for (int32 Index = 0; Index < Segments; ++Index)
    {
        const FVector From = Arch(-95.f + 190.f * Index / Segments), To = Arch(-95.f + 190.f * (Index + 1) / Segments);
        const FVector Run = To - From;
        AddPart(*this, *Slipper, CubeMesh, (From + To) * 0.5, FVector(17, Run.Size() + 0.9, 2.4f), HouseStageColors::Coral, 0.03f,
            FRotator(0, 0, -FMath::RadiansToDegrees(FMath::Atan2(Run.Z, Run.Y))));
    }
    Slipper->SetVisibility(false, true);
}

FTransform AHouseStageBase::GetSlipperGrip(const USkeletalMeshComponent& Body, const FVector& Facing, const float Size)
{
    const bool bRetargeted = Body.DoesSocketExist(TEXT("WeaponR"));
    FTransform Hand(Body.GetSocketLocation(bRetargeted ? TEXT("WeaponR") : TEXT("hand_r")));
    // Brandished like a paddle: it carries on from the forearm, tipped up, with the strap towards whoever is watching.
    const FVector Forearm = (Hand.GetLocation() - Body.GetSocketLocation(bRetargeted ? TEXT("RightForeArm") : TEXT("lowerarm_r"))).GetSafeNormal();
    Hand.SetRotation(FRotationMatrix::MakeFromXZ(Forearm * 0.45 + FVector(0, 0, 0.9) - FVector::CrossProduct(FVector::UpVector, Facing) * 0.25, Facing + FVector(0, 0, 0.3)).ToQuat());
    Hand.SetScale3D(FVector(Size));
    return Hand;
}

FTransform AHouseStageBase::GetSlipperToss(const FTransform& From, const FTransform& To, const double Alpha, const double Seconds, const double Turns)
{
    FTransform Flying = To;
    Flying.SetLocation(FMath::Lerp(From.GetLocation(), To.GetLocation(), Alpha) + FVector(0, 0, 300.0 * Seconds * Seconds * Alpha * (1.0 - Alpha)));
    Flying.SetRotation(FQuat::Slerp(From.GetRotation(), To.GetRotation(), Alpha) * FQuat(FVector::RightVector, UE_DOUBLE_TWO_PI * Turns * Alpha));
    return Flying;
}

// ---------------------------------------------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------------------------------------------

void AHouseStageBase::Puff(const FVector& From, const FVector& Along, const FLinearColor& Color, const float Scale)
{
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Along).GetSafeNormal();
    for (int32 Index = 0; Index < 7; ++Index)
    {
        FBit& Bit = Puffs[NextPuff++ % Puffs.Num()];
        UStaticMeshComponent* Part = Bit.Part.Get();
        if (!Part)
        {
            continue;
        }
        Bit.Age = 0.f;
        Bit.Life = FMath::FRandRange(0.8f, 1.35f);
        Bit.Size = FVector(FMath::FRandRange(20.f, 34.f) * Scale);
        Bit.Velocity = (Along * FMath::FRandRange(40.f, 130.f) + Side * FMath::FRandRange(-45.f, 45.f) + FVector(0, 0, FMath::FRandRange(15.f, 60.f))) * Scale;
        Part->SetWorldLocation(From + Along * 4.f);
        Part->SetVisibility(true);
        if (UMaterialInstanceDynamic* Dye = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)))
        {
            Dye->SetVectorParameterValue(TEXT("Color"), Color);
        }
    }
}

void AHouseStageBase::Confetti(const FVector& From, const int32 Count, const float Power)
{
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FBit& Bit = Scraps[NextScrap++ % Scraps.Num()];
        UStaticMeshComponent* Part = Bit.Part.Get();
        if (!Part)
        {
            continue;
        }
        const float Angle = FMath::FRandRange(0.f, UE_TWO_PI);
        Bit.Age = 0.f;
        Bit.Life = FMath::FRandRange(0.9f, 1.6f);
        Bit.Size = FVector(FMath::FRandRange(5.f, 10.f), FMath::FRandRange(5.f, 9.f), 1.6f);
        Bit.Velocity = (FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * FMath::FRandRange(40.f, 260.f) + FVector(0, 0, FMath::FRandRange(220.f, 520.f))) * Power;
        Bit.Spin = FRotator(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f));
        Part->SetWorldLocation(From);
        Part->SetVisibility(true);
    }
}

void AHouseStageBase::UpdateBits(const float DeltaSeconds)
{
    const auto Advance = [DeltaSeconds](TArray<FBit>& Pool, const bool bGas)
    {
        for (FBit& Bit : Pool)
        {
            UStaticMeshComponent* Part = Bit.Part.Get();
            if (Bit.Life <= 0.f || !Part)
            {
                continue;
            }
            Bit.Age += DeltaSeconds;
            if (Bit.Age >= Bit.Life)
            {
                Bit.Life = 0.f;
                Part->SetVisibility(false);
                continue;
            }
            const float Alpha = Bit.Age / Bit.Life;
            Bit.Velocity *= FMath::Exp(-DeltaSeconds * (bGas ? 2.6f : 1.5f));
            Bit.Velocity.Z += (bGas ? 26.f : -520.f) * DeltaSeconds;
            const float Size = bGas ? FMath::SmoothStep(0.f, 0.22f, Alpha) * (1.f - FMath::SmoothStep(0.55f, 1.f, Alpha))
                : 1.f - FMath::SmoothStep(0.75f, 1.f, Alpha);
            Part->AddWorldOffset(Bit.Velocity * DeltaSeconds);
            Part->AddLocalRotation(Bit.Spin * DeltaSeconds);
            Part->SetRelativeScale3D(Bit.Size * FMath::Max(0.01f, Size) / 100.f);
        }
    };
    Advance(Puffs, true);
    Advance(Scraps, false);
}

void AHouseStageBase::PlayCue(USoundBase* Sound, const float Volume, const float Pitch) const
{
    if (Sound)
    {
        UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
    }
}
