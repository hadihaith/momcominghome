#include "HouseLobbyStage.h"
#include "Algo/Count.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "HouseHider.h"
#include "HouseLighting.h"
#include "HousePlayerState.h"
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
// Stage
// ---------------------------------------------------------------------------------------------------------------

namespace
{
    /** Bigger than in a round, so their antics read from across the room. */
    constexpr float StageKidSize = 1.25f;
    const FVector StageMomPlace(-1165, 165, 3);

    /** The title's troupe, in the order they are added. */
    enum ETitlePart { TitleMom, TitlePeeker, TitleLamp, TitlePrisoner };

    /** When the kid behind the sofa is up, and where. He is down again before Mom's head has turned. */
    struct FPeekTurn
    {
        double Up;
        double Down;
        float X;
        bool bLaughs;
    };
    constexpr FPeekTurn PeekTurns[] = {{0.3, 3.0, -800.f, false}, {6.1, 8.2, -1010.f, true}, {9.2, 12.75, -860.f, false}, {15.0, 15.8, -960.f, false}};
    constexpr double SofaLead = 0.45;
    constexpr double SofaTail = 0.80;
    constexpr double PlaypenLead = 0.40;
    constexpr double PlaypenTail = 0.60;

    enum class EDoorGag : uint8 { Squeak, Sneeze, Toot, Count };
    /** The cupboard creaks open, something happens, and it claps shut before Mom looks that way. */
    struct FDoorTurn
    {
        double Open;
        double Gag;
        double Shut;
    };
    constexpr FDoorTurn DoorTurns[] = {{0.9, 1.9, 2.7}, {5.8, 7.2, 8.05}, {10.9, 12.2, 12.95}};
    constexpr float DoorDegrees = 38.f;

    const FLinearColor TootGreen(0.36f, 0.75f, 0.10f);
    const FLinearColor SneezeMist(0.85f, 0.92f, 1.0f);
    const FLinearColor StageGold(0.92f, 0.48f, 0.03f);
    const FLinearColor StageCoral(0.88f, 0.08f, 0.04f);
    const FLinearColor StageCream(0.78f, 0.62f, 0.42f);
    const FLinearColor StageInk(0.012f, 0.006f, 0.016f);
}

void AHouseLobbyStage::FSpring::Update(const float Target, const float Stiffness, const float Damping, const float DeltaSeconds)
{
    // Small steps keep a stiff spring stable through a hitch.
    float Left = FMath::Min(DeltaSeconds, 0.1f);
    while (Left > 0.f)
    {
        const float Step = FMath::Min(Left, 1.f / 120.f);
        Speed += ((Target - Value) * Stiffness - Speed * Damping) * Step;
        Value += Speed * Step;
        Left -= Step;
    }
}

AHouseLobbyStage::AHouseLobbyStage()
{
    // Every machine stages its own show.
    bReplicates = false;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    Cupboard = CreateDefaultSubobject<USceneComponent>(TEXT("Cupboard"));
    Cupboard->SetupAttachment(Root);

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MomAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> KidAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAsset(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> WaitAsset(TEXT("/Game/House/Animation/Stage/A_Stage_MomWait"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> PeekAsset(TEXT("/Game/House/Animation/Stage/A_Stage_KidPeek"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> InnocentAsset(TEXT("/Game/House/Animation/Stage/A_Stage_KidInnocent"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> BounceAsset(TEXT("/Game/House/Animation/Stage/A_Stage_KidBounce"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> TootAsset(TEXT("/Game/House/Animation/Stage/A_Stage_Toot"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> StartleAsset(TEXT("/Game/House/Animation/Stage/A_Stage_Startle"));
    MomMesh = MomAsset.Object;
    KidMesh = KidAsset.Object;
    IdleAnim = IdleAsset.Object;
    MomWaitAnim = WaitAsset.Object;
    PeekAnim = PeekAsset.Object;
    InnocentAnim = InnocentAsset.Object;
    BounceAnim = BounceAsset.Object;
    TootAnim = TootAsset.Object;
    StartleAnim = StartleAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> SqueakAsset(TEXT("/Game/House/Audio/Mischief/SC_Squeak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SneezeAsset(TEXT("/Game/House/Audio/S_Sneeze"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CreakAsset(TEXT("/Game/House/Audio/Interface/SC_UiCreak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ShutAsset(TEXT("/Game/Free_Sounds_Pack/cue/Shield_Wood_Impact_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PopAsset(TEXT("/Game/House/Audio/Interface/SC_UiPop"));
    SqueakSound = SqueakAsset.Object;
    SneezeSound = SneezeAsset.Object;
    CreakSound = CreakAsset.Object;
    ShutSound = ShutAsset.Object;
    PopSound = PopAsset.Object;
}

AHouseLobbyStage* AHouseLobbyStage::Open(UWorld& World, AActor& Owner, const AHouseSeeker& Mom, const AHouseHider& Kid, const bool bInParty)
{
    AHouseLobbyStage* Stage = World.SpawnActorDeferred<AHouseLobbyStage>(StaticClass(), FTransform::Identity, &Owner, nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Stage)
    {
        return nullptr;
    }
    Stage->SetFlags(RF_Transient);
    Stage->MomRole = &Mom;
    Stage->KidRole = &Kid;
    Stage->bParty = bInParty;
    Stage->FinishSpawning(FTransform::Identity);
    return Stage;
}

// ---------------------------------------------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------------------------------------------

void AHouseLobbyStage::BuildLook()
{
    View = FTransform(FRotator(0.f, 96.f, 0.f), FVector(-700, -620, 215));
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("LobbyCamera")))
        {
            View = FTransform(FRotator(0.f, It->GetActorRotation().Yaw, 0.f), It->GetActorLocation());
            ViewWidth = 2.f * FMath::Tan(FMath::DegreesToRadians(It->GetCameraComponent()->FieldOfView * 0.5f));
            break;
        }
    }
    BuildProps();
    BuildCupboard();
    BuildSlipper();
    BuildLights();

    const FLinearColor Party[] = {StageGold, StageCoral, FLinearColor(0.05f, 0.65f, 1.f), FLinearColor(0.15f, 0.9f, 0.3f), FLinearColor(1.f, 0.15f, 0.6f)};
    const auto Fill = [this](TArray<FBit>& Pool, UStaticMesh* Mesh, const FLinearColor& Color, const float Glow)
    {
        UStaticMeshComponent* Part = AddLoosePart(*this, *Root, Mesh, FVector::ZeroVector, FVector(6), Color, Glow);
        Part->SetCastShadow(false);
        Part->SetVisibility(false);
        Pool.AddDefaulted_GetRef().Part = Part;
    };
    for (int32 Index = 0; Index < 24; ++Index) { Fill(Puffs, SphereMesh, TootGreen, 0.25f); }
    for (int32 Index = 0; Index < 72; ++Index) { Fill(Scraps, Index % 4 ? CubeMesh : SphereMesh, Party[Index % UE_ARRAY_COUNT(Party)], 0.9f); }

    if (!bParty)
    {
        BuildShade();
        AddMember(true, INDEX_NONE, StageMomPlace, MomWaitAnim);
        // Yellow against the blue sofa, blue on the pale table, pink behind the wooden bars.
        AddMember(false, 2, FVector(PeekTurns[0].X, 652, 0), PeekAnim);
        AddMember(false, 0, FVector(-905, 178, 73), KidRole->GetEmoteAnim(EHouseEmote::VictoryDance));
        AddMember(false, 6, FVector(-1600, 655, 8), BounceAnim);
    }
}

USceneComponent* AHouseLobbyStage::AddMark(USceneComponent& Parent, const FVector& Place, const FRotator& Rotation, const float Size)
{
    USceneComponent* Mark = NewObject<USceneComponent>(this);
    Mark->SetupAttachment(&Parent);
    Mark->SetRelativeLocationAndRotation(Place, Rotation);
    Mark->SetRelativeScale3D(FVector(Size));
    Mark->RegisterComponent();
    return Mark;
}

FVector AHouseLobbyStage::OnScreen(const float Across, const float Depth, const float Height) const
{
    FVector Place = View.TransformPosition(FVector(Depth, (Across - 0.5f) * ViewWidth * Depth, 0.f));
    Place.Z = Height;
    return Place;
}

void AHouseLobbyStage::BuildProps()
{
    const float ToCamera = View.Rotator().Yaw + 180.f;
    GetDefault<AHouseSqueakyToy>()->BuildDucky(*this, *AddMark(*Root, OnScreen(0.49f, 520, 2), FRotator(0, ToCamera + 38.f, 0), 1.45f));

    // A striped throw pillow that lost a fight, propped on a toy block. Its face is +Z.
    USceneComponent& Pillow = *AddMark(*Root, OnScreen(0.925f, 575, 29), FRotator(-62, ToCamera + 14.f, 0));
    for (int32 Stripe = -2; Stripe <= 2; ++Stripe)
    {
        const float Plump = 17.f - 2.6f * FMath::Square(Stripe);
        AddPart(*this, Pillow, CubeMesh, FVector(0, Stripe * 12.f, 0), FVector(60.f - 1.5f * FMath::Abs(Stripe), 12.1f, Plump), Stripe % 2 ? StageCream : FLinearColor(0.34f, 0.015f, 0.11f), 0.02f);
    }
    for (const FVector2D& Corner : {FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1)})
    {
        AddPart(*this, Pillow, SphereMesh, FVector(Corner.X * 31, Corner.Y * 31, 0), FVector(11), StageGold, 0.03f);
    }
    AddPart(*this, *AddMark(*Root, OnScreen(0.94f, 615, 15), FRotator(0, 25, 0)), CubeMesh, FVector::ZeroVector, FVector(30), FLinearColor(0.03f, 0.30f, 0.50f), 0.02f);

    struct FLego
    {
        float Across;
        float Depth;
        float Yaw;
        bool bOnEnd;
        FIntPoint Studs;
        FLinearColor Color;
    };
    const FLinearColor Red(0.90f, 0.03f, 0.02f), Blue(0.02f, 0.22f, 0.85f), Yellow(1.f, 0.60f, 0.01f), Green(0.03f, 0.55f, 0.10f);
    const FLego Legos[] = {
        {0.585f, 505.f, 20.f, false, {4, 2}, Red}, {0.632f, 540.f, -35.f, false, {2, 2}, Blue}, {0.665f, 500.f, 62.f, true, {3, 2}, Yellow},
        {0.710f, 535.f, 8.f, false, {2, 2}, Green}, {0.755f, 505.f, -14.f, false, {4, 2}, Blue}, {0.545f, 548.f, 75.f, false, {2, 2}, Yellow},
        {0.800f, 548.f, 40.f, true, {2, 2}, Red}, {0.840f, 512.f, -50.f, false, {3, 2}, Green},
    };
    for (const FLego& Lego : Legos)
    {
        constexpr float Pitch = 8.f;
        const FVector Size(Lego.Studs.X * Pitch, Lego.Studs.Y * Pitch, 9.6f);
        const FTransform Brick(FRotator(Lego.bOnEnd ? 90.f : 0.f, Lego.Yaw, 0.f),
            OnScreen(Lego.Across, Lego.Depth, Lego.bOnEnd ? Size.X * 0.58f + 1.2f : 6.8f), FVector(1.15));
        AddPart(*this, *Root, CubeMesh, FTransform(FQuat::Identity, FVector::ZeroVector, Size / 100.0) * Brick, Lego.Color, 0.08f);
        for (int32 X = 0; X < Lego.Studs.X; ++X)
        {
            for (int32 Y = 0; Y < Lego.Studs.Y; ++Y)
            {
                const FVector Place((X - (Lego.Studs.X - 1) * 0.5f) * Pitch, (Y - (Lego.Studs.Y - 1) * 0.5f) * Pitch, 5.8f);
                AddPart(*this, *Root, CylinderMesh, FTransform(FQuat::Identity, Place, FVector(0.05, 0.05, 0.026)) * Brick, Lego.Color, 0.08f);
            }
        }
    }
}

void AHouseLobbyStage::BuildCupboard()
{
    // Its front faces +X. The inside is a solid dark block, with the doors and the eyes just in front of it.
    Cupboard->SetRelativeLocationAndRotation(FVector(-1300, 742, 2), FRotator(0.f, -78.f, 0.f));
    const FLinearColor Wood(0.05f, 0.36f, 0.40f);
    AddPart(*this, *Cupboard, CubeMesh, FVector(-4, 0, 96), FVector(54, 124, 168), StageInk);
    AddPart(*this, *Cupboard, CubeMesh, FVector(-34, 0, 96), FVector(4, 130, 176), Wood);
    AddPart(*this, *Cupboard, CubeMesh, FVector(0, 0, 184), FVector(76, 146, 9), StageCream, 0.03f);
    AddPart(*this, *Cupboard, CubeMesh, FVector(0, 0, 12), FVector(72, 140, 9), StageCream, 0.03f);
    AddPart(*this, *Cupboard, SphereMesh, FVector(0, 0, 196), FVector(26), StageCoral, 0.05f);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, *Cupboard, CubeMesh, FVector(-2, Side * 64, 96), FVector(64, 7, 176), Wood, 0.03f);
        AddPart(*this, *Cupboard, SphereMesh, FVector(0, Side * 34, 193), FVector(18), StageGold, 0.05f);
        AddPart(*this, *Cupboard, SphereMesh, FVector(-24, Side * 56, 6), FVector(15), StageGold, 0.05f);
        AddPart(*this, *Cupboard, SphereMesh, FVector(22, Side * 56, 6), FVector(15), StageGold, 0.05f);
    }

    // Two doors with a heart on each. Across is the way from the hinge to the knob.
    const auto Leaf = [this, &Wood](USceneComponent& Hinge, const float Across)
    {
        AddPart(*this, Hinge, CubeMesh, FVector(0, Across * 30, 0), FVector(5, 59, 160), Wood, 0.03f);
        AddPart(*this, Hinge, CubeMesh, FVector(3, Across * 30, 38), FVector(2, 42, 62), StageCream, 0.03f);
        AddPart(*this, Hinge, CubeMesh, FVector(3, Across * 30, -38), FVector(2, 42, 62), StageCream, 0.03f);
        AddPart(*this, Hinge, CubeMesh, FVector(4.2f, Across * 30, 36.5f), FVector(2.4f, 11.5f, 11.5f), StageCoral, 0.15f, FRotator(0, 0, 45));
        for (const float Side : {-1.f, 1.f})
        {
            AddPart(*this, Hinge, SphereMesh, FVector(4.2f, Across * 30 + Side * 4.2f, 41), FVector(3, 12, 12), StageCoral, 0.15f);
        }
        AddPart(*this, Hinge, SphereMesh, FVector(6.5f, Across * 53, 0), FVector(9), StageGold, 0.2f);
    };
    Leaf(*AddMark(*Cupboard, FVector(31, 60.5f, 97)), -1.f);
    DoorHinge = AddMark(*Cupboard, FVector(31, -60.5f, 97));
    Leaf(*DoorHinge, 1.f);

    Eyes = AddMark(*Cupboard, FVector(24.5f, -16, 96));
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, *Eyes, SphereMesh, FVector(0, Side * 10, 0), FVector(5, 17, 21), FLinearColor(1.f, 0.97f, 0.9f), 1.1f);
        AddPart(*this, *Eyes, SphereMesh, FVector(2.2f, Side * 9, -1), FVector(3, 8, 10), StageInk);
    }
}

void AHouseLobbyStage::BuildSlipper()
{
    // Toe along +X, strap on +Z, held by the heel.
    Slipper = AddMark(*Root, FVector::ZeroVector);
    // Overlapping discs make the sole, wide at the toes and narrow at the arch, with a cream insole on top.
    static constexpr float Widths[] = {23.f, 26.f, 26.f, 25.f, 25.f, 27.f, 30.f, 33.f, 35.f, 35.f, 32.f};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Widths); ++Index)
    {
        const float Along = 4.f + Index * 4.3f;
        AddPart(*this, *Slipper, CylinderMesh, FVector(Along, 0, 0), FVector(Widths[Index], Widths[Index], 6), StageGold, 0.02f);
        AddPart(*this, *Slipper, CylinderMesh, FVector(Along, 0, 1.2f), FVector(Widths[Index] - 6.f, Widths[Index] - 6.f, 5), StageCream, 0.02f);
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
        AddPart(*this, *Slipper, CubeMesh, (From + To) * 0.5, FVector(17, Run.Size() + 0.9, 2.4f), StageCoral, 0.03f,
            FRotator(0, 0, -FMath::RadiansToDegrees(FMath::Atan2(Run.Z, Run.Y))));
    }
    Slipper->SetVisibility(false, true);
}

void AHouseLobbyStage::BuildShade()
{
    Shade = AddMark(*Root, FVector::ZeroVector);
    constexpr int32 Panels = 14;
    for (int32 Index = 0; Index < Panels; ++Index)
    {
        const float Angle = 360.f * Index / Panels;
        AddPart(*this, *Shade, CubeMesh, FRotator(0.f, Angle, 0.f).RotateVector(FVector(25, 0, 0)), FVector(1.6f, 12.4f, 36),
            Index % 2 ? StageCream : StageGold, 0.5f, FRotator(17, Angle, 0));
    }
    AddPart(*this, *Shade, CylinderMesh, FVector(0, 0, 17), FVector(40, 40, 1.5f), StageCream, 0.4f);
    AddPart(*this, *Shade, SphereMesh, FVector(0, 0, 21), FVector(8), StageCoral, 0.3f);
}

void AHouseLobbyStage::BuildLights()
{
    const auto Light = [this](const FVector& From, const FVector& At, const FLinearColor& Color, const float Lumens, const float Cone, const bool bShadows)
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
    };
    // Late sun over the shoulder, a coral rim on Mom, a soft lavender fill, and a warm wash so the far wall never goes murky.
    Light(FVector(-330, -330, 470), FVector(-1050, 360, 70), FLinearColor(1.f, 0.68f, 0.38f), 1500.f, 52.f, true);
    Light(FVector(-1560, 560, 400), FVector(-1150, 170, 190), FLinearColor(1.f, 0.36f, 0.24f), 700.f, 44.f, false);
    Light(FVector(-900, -560, 260), FVector(-1150, 500, 90), FLinearColor(0.72f, 0.62f, 1.f), 420.f, 60.f, false);
    Light(FVector(-1250, 620, 330), FVector(-1380, 1420, 190), FLinearColor(1.f, 0.60f, 0.32f), 1700.f, 74.f, false);
}

// ---------------------------------------------------------------------------------------------------------------
// The troupe
// ---------------------------------------------------------------------------------------------------------------

float AHouseLobbyStage::FacingCamera(const FVector& Place, const bool bMom) const
{
    // The mannequin faces +Y. Mom stands a little side-on.
    return (View.GetLocation() - Place).Rotation().Yaw - 90.f + (bMom ? 16.f : 0.f);
}

AHouseLobbyStage::FMember& AHouseLobbyStage::AddMember(const bool bMom, const int32 Color, const FVector& Place, UAnimSequence* Idle)
{
    const AHouseCharacter& Part = bMom ? static_cast<const AHouseCharacter&>(*MomRole) : static_cast<const AHouseCharacter&>(*KidRole);
    USceneComponent* Mark = AddMark(*Root, Place);

    // As on a real player: a hidden mannequin acts, and the visible body is retargeted from it.
    USkeletalMeshComponent* Pose = NewObject<USkeletalMeshComponent>(this);
    Pose->SetupAttachment(Mark);
    Pose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pose->SetSkeletalMeshAsset(bMom ? MomMesh : KidMesh);
    Pose->SetAnimInstanceClass(UHouseStageAnim::StaticClass());
    Pose->SetRelativeScale3D(Part.GetMesh()->GetRelativeScale3D());
    Pose->RegisterComponent();
    USkeletalMeshComponent* Body = Pose;
    if (Part.HasRetargetedBody())
    {
        Body = NewObject<USkeletalMeshComponent>(this);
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

    FMember& Member = Troupe.AddDefaulted_GetRef();
    Member.Mark = Mark;
    Member.Pose = Pose;
    Member.Body = Body;
    Member.Anim = Cast<UHouseStageAnim>(Pose->GetAnimInstance());
    Member.Idle = Idle;
    Member.Place = Place;
    Member.Yaw = FacingCamera(Place, bMom);
    Member.Size = bMom ? 1.f : StageKidSize;
    Member.Color = Color;
    Member.bMom = bMom;
    Member.NextFidget = Clock + 3.0 + 1.7 * Troupe.Num();
    if (Member.Anim.IsValid() && Idle)
    {
        // Out of step with each other, like real children.
        Member.Anim->Play(Idle, true, 0.f, bMom ? ShowTime : FMath::Fmod(0.83 * Troupe.Num(), static_cast<double>(Idle->GetPlayLength())));
    }
    HouseLighting::ReceiveAllFloors(*this);
    PlaceMember(Member);
    return Member;
}

void AHouseLobbyStage::RemoveMember(const int32 Index)
{
    const FMember Member = Troupe[Index];
    Troupe.RemoveAt(Index);
    Confetti(Member.Place + FVector(0, 0, Member.bMom ? 150 : 60), 10, 0.6f);
    // Children first. Without a retargeted body the pose is the body.
    for (USceneComponent* Part : {static_cast<USceneComponent*>(Member.Body.Get()), static_cast<USceneComponent*>(Member.Pose.Get()), Member.Mark.Get()})
    {
        if (Part && !Part->IsBeingDestroyed()) { Part->DestroyComponent(); }
    }
}

void AHouseLobbyStage::PlaceMember(FMember& Member) const
{
    if (USceneComponent* Mark = Member.Mark.Get())
    {
        // Pops up from nothing, overshoots and settles.
        const float Pop = 1.f - FMath::Exp(-6.5f * Member.PopAge) * FMath::Cos(15.f * Member.PopAge);
        const float Wide = FMath::Lerp(1.f, 2.f - Pop, 0.45f) * FMath::Min(1.f, Pop * 4.f);
        Mark->SetRelativeLocationAndRotation(Member.Place, FRotator(0.f, Member.Yaw + Member.Turn.Value, 0.f));
        Mark->SetRelativeScale3D(FVector::Max(FVector(Wide, Wide, Pop) * Member.Size, FVector(0.02f)));
    }
}

void AHouseLobbyStage::PlayOneShot(FMember& Member, UAnimSequence* Anim) const
{
    if (Member.Anim.IsValid() && Anim)
    {
        Member.Anim->Play(Anim, false, HouseEmoteTuning::BlendInSeconds);
    }
}

void AHouseLobbyStage::Jump(FMember& Member) const
{
    if (!Member.bMom && Member.TootStep == ETootStep::None)
    {
        Member.bEmoting = false;
        Member.bStartled = true;
        PlayOneShot(Member, StartleAnim);
    }
}

void AHouseLobbyStage::LetGo(FMember& Member)
{
    Member.TootStep = ETootStep::LetGo;
    const FVector Behind = FRotator(0.f, Member.Yaw + Member.Turn.Value, 0.f).RotateVector(FVector(0, -1, 0));
    Puff(Member.Place + Behind * (Member.bMom ? 34.f : 18.f) + FVector(0, 0, Member.bMom ? 135.f : 34.f * StageKidSize), Behind, TootGreen, Member.bMom ? 1.8f : 1.f);
    if (KidRole->FartVariants.Num() > 0)
    {
        PlayCue(KidRole->FartVariants[Member.TootVariant % KidRole->FartVariants.Num()], 0.75f, Member.bMom ? 0.86f : 1.05f);
    }
    for (FMember& Near : Troupe)
    {
        if (&Near != &Member && !Near.bEmoting && FVector::DistSquared2D(Near.Place, Member.Place) < FMath::Square(150.f)) { Jump(Near); }
    }
}

void AHouseLobbyStage::Startle()
{
    ScaredUntil = Clock + 1.5;
    for (FMember& Member : Troupe) { Jump(Member); }
    ShadeFlight = 0.f;
    Confetti(FVector(-900, 250, 190), 36, 1.f);
    Confetti(StageMomPlace + FVector(0, 0, 240), 12, 0.7f);
}

int32 AHouseLobbyStage::CountActing() const
{
    return Algo::CountIf(Troupe, [](const FMember& Member) { return Member.bEmoting; });
}

int32 AHouseLobbyStage::CountStartled() const
{
    return Algo::CountIf(Troupe, [](const FMember& Member) { return Member.bStartled; });
}

int32 AHouseLobbyStage::CountPuffs() const
{
    return Algo::CountIf(Puffs, [](const FBit& Bit) { return Bit.Life > 0.f; });
}

int32 AHouseLobbyStage::CountConfetti() const
{
    return Algo::CountIf(Scraps, [](const FBit& Bit) { return Bit.Life > 0.f; });
}

int32 AHouseLobbyStage::GetShownColor(const APlayerState* Player) const
{
    const FMember* Member = Troupe.FindByPredicate([Player](const FMember& Candidate) { return Candidate.Player == Player; });
    return Member && !Member->bMom ? Member->Color : INDEX_NONE;
}

bool AHouseLobbyStage::IsMomOnStage(const APlayerState* Player) const
{
    return Troupe.ContainsByPredicate([Player](const FMember& Candidate) { return Candidate.bMom && Candidate.Player == Player; });
}

// ---------------------------------------------------------------------------------------------------------------
// Running
// ---------------------------------------------------------------------------------------------------------------

void AHouseLobbyStage::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Clock += DeltaSeconds;
    ShowTime += DeltaSeconds;
    if (ShowTime >= HouseStageShow::LoopSeconds)
    {
        ShowTime = FMath::Fmod(ShowTime, HouseStageShow::LoopSeconds);
        ++ShowCycle;
    }
    if (bParty) { UpdateParty(); }
    else { UpdateShow(DeltaSeconds); }
    UpdateTroupe(DeltaSeconds);
    UpdateCupboard(DeltaSeconds);
    UpdateSlipper();
    UpdateShade(DeltaSeconds);
    UpdateBits(DeltaSeconds);
}

void AHouseLobbyStage::UpdateTroupe(const float DeltaSeconds)
{
    for (FMember& Member : Troupe)
    {
        Member.PopAge += DeltaSeconds;
        Member.Turn.Update(Member.TootStep == ETootStep::None ? 0.f : 78.f, 190.f, 17.f, DeltaSeconds);
        PlaceMember(Member);
        UHouseStageAnim* Anim = Member.Anim.Get();
        if (!Anim)
        {
            continue;
        }
        if (Member.TootStep == ETootStep::WindingUp && Anim->GetTime() >= HouseStageShow::TootAt)
        {
            LetGo(Member);
        }
        if (Anim->IsFinished())
        {
            Member.bEmoting = false;
            Member.bStartled = false;
            Member.TootStep = ETootStep::None;
            Anim->Play(Member.Idle.Get(), true, HouseEmoteTuning::BlendOutSeconds);
        }
        if (Member.bMom && Anim->GetPlaying() == MomWaitAnim)
        {
            Anim->SetTime(ShowTime);
        }
    }
}

void AHouseLobbyStage::UpdateShow(const float DeltaSeconds)
{
    FMember& Peeker = Troupe[TitlePeeker];
    const bool bScared = Clock < ScaredUntil;
    const auto Act = [](FMember& Member, UAnimSequence* Anim, const float BlendSeconds)
    {
        Member.Idle = Anim;
        if (!Member.bStartled && Member.Anim.IsValid() && Member.Anim->GetPlaying() != Anim) { Member.Anim->Play(Anim, true, BlendSeconds); }
    };

    // Behind the sofa, where nobody can see that he is standing on a box.
    int32 Turn = INDEX_NONE;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(PeekTurns); ++Index)
    {
        if (ShowTime >= PeekTurns[Index].Up && ShowTime < PeekTurns[Index].Down) { Turn = Index; }
    }
    if (Turn != INDEX_NONE && Turn != PeekIndex && Peek.Value < 0.08f)
    {
        PeekIndex = Turn;
        Peeker.Place.X = PeekTurns[Turn].X;
        Act(Peeker, PeekTurns[Turn].bLaughs ? KidRole->GetEmoteAnim(EHouseEmote::PointAndLaugh) : PeekAnim.Get(), 0.f);
    }
    const bool bUp = Turn != INDEX_NONE && Turn == PeekIndex && !bScared;
    Peek.Update(bUp ? 1.f : 0.f, bUp ? 170.f : 420.f, bUp ? 15.f : 36.f, DeltaSeconds);
    Peeker.Place.Z = FMath::Lerp(28.f, 104.f, Peek.Value);

    // On the coffee table: dancing behind her back, or a perfectly ordinary lamp.
    bLamp = HouseStageShow::Covers(HouseStageShow::SofaLooks, ShowTime, SofaLead, SofaTail);
    const EHouseEmote Dance = ShowCycle % 3 == 2 && ShowTime < 8.0 ? EHouseEmote::SpinTPose
        : ShowTime > 8.5 && ShowTime < 11.5 ? EHouseEmote::PointAndLaugh : EHouseEmote::VictoryDance;
    Act(Troupe[TitleLamp], bLamp ? InnocentAnim.Get() : KidRole->GetEmoteAnim(Dance), bLamp ? 0.08f : 0.2f);

    // In the playpen: bouncing off the walls, or butter wouldn't melt.
    const bool bGood = HouseStageShow::Covers(HouseStageShow::PlaypenLooks, ShowTime, PlaypenLead, PlaypenTail);
    const bool bTantrum = ShowTime > 11.1 && ShowTime < 14.6;
    Act(Troupe[TitlePrisoner], bGood ? InnocentAnim.Get() : bTantrum ? KidRole->GetEmoteAnim(EHouseEmote::FloorFlop) : BounceAnim.Get(), bGood ? 0.08f : 0.18f);
}

void AHouseLobbyStage::UpdateParty()
{
    const AGameStateBase* Game = GetWorld()->GetGameState();
    if (!Game)
    {
        return;
    }
    // Sorted by id, so everyone sees the same line-up.
    TArray<const AHousePlayerState*> Players;
    int32 Kids = 0;
    for (const APlayerState* Player : Game->PlayerArray)
    {
        if (const AHousePlayerState* State = Cast<AHousePlayerState>(Player))
        {
            Players.Add(State);
            Kids += State->HouseRole != EHouseRole::Seeker;
        }
    }
    Players.Sort([](const AHousePlayerState& A, const AHousePlayerState& B) { return A.GetPlayerId() < B.GetPlayerId(); });

    for (int32 Index = Troupe.Num() - 1; Index >= 0; --Index)
    {
        const AHousePlayerState* Player = Cast<AHousePlayerState>(Troupe[Index].Player.Get());
        if (!Player || !Players.Contains(Player) || (Player->HouseRole == EHouseRole::Seeker) != Troupe[Index].bMom)
        {
            RemoveMember(Index);
        }
    }

    // The first few on the rug, the rest up on the coffee table.
    const int32 OnRug = FMath::Min(Kids, Kids > 5 ? 4 : 3);
    int32 Slot = 0;
    for (const AHousePlayerState* Player : Players)
    {
        const bool bMom = Player->HouseRole == EHouseRole::Seeker;
        FVector Place = StageMomPlace;
        if (!bMom)
        {
            const bool bRug = Slot < OnRug;
            const int32 Row = bRug ? OnRug : Kids - OnRug;
            const float Step = (bRug ? Slot : Slot - OnRug) - (Row - 1) * 0.5f;
            Place = bRug ? OnScreen(0.625f + Step * 0.092f, 660.f, 3.f) : OnScreen(0.60f + Step * 0.088f, 805.f, 73.f);
            ++Slot;
        }
        FMember* Member = Troupe.FindByPredicate([Player](const FMember& Candidate) { return Candidate.Player == Player; });
        if (!Member)
        {
            Member = &AddMember(bMom, bMom ? INDEX_NONE : Player->ColorIndex, Place, bMom ? MomWaitAnim : IdleAnim);
            Member->Player = Player;
            // One from before this character came on stage is history, unless it has only just happened.
            Member->SeenEmote = Player->HasFreshEmote() ? Player->EmoteEvent.Sequence - 1 : Player->EmoteEvent.Sequence;
            Confetti(Place + FVector(0, 0, bMom ? 180 : 70), 10, 0.6f);
            PlayCue(PopSound, 0.4f);
        }
        else if (!Member->Place.Equals(Place, 1.0))
        {
            // Pops over to the new place when the line-up changes.
            Member->Place = Place;
            Member->Yaw = FacingCamera(Place, bMom);
            Member->PopAge = FMath::Min(Member->PopAge, 0.05f);
        }
        if (!bMom && Member->Color != Player->ColorIndex)
        {
            Member->Color = Player->ColorIndex;
            KidRole->DressBody(*Member->Body, Member->Color);
        }

        if (Member->SeenEmote != Player->EmoteEvent.Sequence && Player->HasFreshEmote())
        {
            const EHouseEmote Emote = Player->EmoteEvent.Emote;
            Member->SeenEmote = Player->EmoteEvent.Sequence;
            Member->TootVariant = Player->EmoteEvent.Sequence;
            Member->TootStep = Emote == EHouseEmote::Toot ? ETootStep::WindingUp : ETootStep::None;
            Member->bStartled = false;
            Member->bEmoting = true;
            PlayOneShot(*Member, Emote == EHouseEmote::Toot ? TootAnim.Get()
                : bMom ? MomRole->GetEmoteAnim(Emote) : KidRole->GetEmoteAnim(Emote));
        }
        else if (!bMom && Clock >= Member->NextFidget)
        {
            // Nobody stands still for long in this family.
            Member->NextFidget = Clock + 7.0 + 2.3 * (Slot % 4);
            if (!Member->bEmoting && !Member->bStartled)
            {
                PlayOneShot(*Member, (Slot + ShowCycle) % 3 == 0 ? InnocentAnim : PeekAnim);
            }
        }
    }
}

void AHouseLobbyStage::UpdateCupboard(const float DeltaSeconds)
{
    int32 Turn = INDEX_NONE;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(DoorTurns) && Clock >= ScaredUntil; ++Index)
    {
        if (ShowTime >= DoorTurns[Index].Open && ShowTime < DoorTurns[Index].Shut) { Turn = Index; }
    }
    if (Turn != DoorIndex)
    {
        DoorIndex = Turn;
        bDoorGagDone = Turn == INDEX_NONE || ShowTime >= DoorTurns[Turn].Gag;
        if (Turn != INDEX_NONE) { PlayCue(CreakSound, 0.16f); }
        else { PlayCue(ShutSound, 0.14f, 1.35f); }
    }
    const bool bOpen = DoorIndex != INDEX_NONE;
    // A slow creak out, a quick clap back.
    const float Ajar = bOpen ? FMath::Clamp(static_cast<float>((ShowTime - DoorTurns[DoorIndex].Open) / 0.8), 0.15f, 1.f) : 0.f;
    Door.Update(DoorDegrees * Ajar, bOpen ? 90.f : 620.f, bOpen ? 9.f : 30.f, DeltaSeconds);
    if (Door.Value < 0.f)
    {
        Door.Value = 0.f;
        Door.Speed = FMath::Abs(Door.Speed) * 0.35f;
    }
    if (!bDoorGagDone && ShowTime >= DoorTurns[DoorIndex].Gag)
    {
        bDoorGagDone = true;
        const EDoorGag Gag = static_cast<EDoorGag>((DoorIndex + ShowCycle) % static_cast<int32>(EDoorGag::Count));
        const FVector Out = Cupboard->GetForwardVector();
        const FVector Mouth = Cupboard->GetComponentTransform().TransformPosition(FVector(36, -2, Gag == EDoorGag::Toot ? 55 : 88));
        Door.Speed += 230.f;
        if (Gag == EDoorGag::Squeak)
        {
            PlayCue(SqueakSound, 0.30f, 1.1f);
        }
        else if (Gag == EDoorGag::Sneeze)
        {
            PlayCue(SneezeSound, 0.34f, 1.25f);
            Puff(Mouth, Out, SneezeMist, 0.8f);
        }
        else
        {
            if (KidRole->FartVariants.Num() > 0) { PlayCue(KidRole->FartVariants[ShowCycle % KidRole->FartVariants.Num()], 0.30f, 1.25f); }
            Puff(Mouth, Out, TootGreen, 0.85f);
        }
    }
    DoorHinge->SetRelativeRotation(FRotator(0.f, -Door.Value, 0.f));
    // Something in there is looking back. It blinks, and screws up its eyes for the gag.
    const bool bBlink = FMath::Fmod(ShowTime, 1.7) < 0.11 || (bOpen && FMath::Abs(ShowTime - DoorTurns[DoorIndex].Gag) < 0.16);
    Eyes->SetVisibility(Door.Value > 6.f, true);
    Eyes->SetRelativeScale3D(FVector(1.f, 1.f, bBlink ? 0.12f : 1.f));
}

void AHouseLobbyStage::UpdateSlipper()
{
    const FMember* Mom = Troupe.FindByPredicate([](const FMember& Member) { return Member.bMom; });
    const USkeletalMeshComponent* Body = Mom ? Mom->Body.Get() : nullptr;
    Slipper->SetVisibility(Body != nullptr, true);
    if (!Body)
    {
        TossIndex = INDEX_NONE;
        return;
    }
    const bool bRetargeted = Body->DoesSocketExist(TEXT("WeaponR"));
    FTransform Hand(Body->GetSocketLocation(bRetargeted ? TEXT("WeaponR") : TEXT("hand_r")));
    // Brandished like a paddle: it carries on from the forearm, tipped up, with the strap towards whoever is watching.
    const FVector Forearm = (Hand.GetLocation() - Body->GetSocketLocation(bRetargeted ? TEXT("RightForeArm") : TEXT("lowerarm_r"))).GetSafeNormal();
    const FVector Facing = Mom->Mark->GetRightVector();
    Hand.SetRotation(FRotationMatrix::MakeFromXZ(Forearm * 0.45 + FVector(0, 0, 0.9) - FVector::CrossProduct(FVector::UpVector, Facing) * 0.25, Facing + FVector(0, 0, 0.3)).ToQuat());
    Hand.SetScale3D(FVector(Mom->Mark->GetRelativeScale3D().Z));
    int32 Toss = INDEX_NONE;
    if (Mom->Anim.IsValid() && Mom->Anim->GetPlaying() == MomWaitAnim)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(HouseStageShow::Tosses); ++Index)
        {
            if (ShowTime >= HouseStageShow::Tosses[Index].Start && ShowTime < HouseStageShow::Tosses[Index].End) { Toss = Index; }
        }
    }
    if (Toss != TossIndex)
    {
        TossIndex = Toss;
        TossFrom = Hand;
    }
    if (TossIndex != INDEX_NONE)
    {
        // Up out of one hand position and down into the next, however the arm moved meanwhile.
        const HouseStageShow::FWindow& Window = HouseStageShow::Tosses[TossIndex];
        const double Seconds = Window.End - Window.Start;
        const double Alpha = (ShowTime - Window.Start) / Seconds;
        Hand.SetLocation(FMath::Lerp(TossFrom.GetLocation(), Hand.GetLocation(), Alpha) + FVector(0, 0, 300.0 * Seconds * Seconds * Alpha * (1.0 - Alpha)));
        const FQuat Twirl(FVector::RightVector, UE_DOUBLE_TWO_PI * (TossIndex == 2 ? 3.0 : 2.0) * Alpha);
        Hand.SetRotation(FQuat::Slerp(TossFrom.GetRotation(), Hand.GetRotation(), Alpha) * Twirl);
    }
    Slipper->SetWorldTransform(Hand);
}

void AHouseLobbyStage::UpdateShade(const float DeltaSeconds)
{
    if (!Shade)
    {
        return;
    }
    // Pushed back like a party hat while he dances, pulled down over his face for the lamp.
    const FMember& Kid = Troupe[TitleLamp];
    const USkeletalMeshComponent* Body = Kid.Body.Get();
    const bool bBones = Body && Body->DoesSocketExist(TEXT("head_end"));
    const FVector Crown = bBones ? Body->GetSocketLocation(TEXT("head_end")) : Kid.Place + FVector(0, 0, 90);
    const FVector Neck = bBones ? Body->GetSocketLocation(TEXT("Head")) : Crown - FVector(0, 0, 25);
    ShadeDrop.Update(bLamp ? 1.f : 0.f, bLamp ? 300.f : 130.f, bLamp ? 19.f : 12.f, DeltaSeconds);
    ShadeFlight = FMath::Min(1.f, ShadeFlight + DeltaSeconds / 1.1f);
    const float Fly = 4.f * ShadeFlight * (1.f - ShadeFlight);
    const FVector Up = (Crown - Neck).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    const FVector Tilt = FMath::Lerp(Up + FVector(0.22, 0.12, 0), FVector::UpVector, FMath::Clamp(ShadeDrop.Value, 0.f, 1.f));
    const FQuat Spin(FVector::UpVector, UE_TWO_PI * ShadeFlight);
    Shade->SetWorldLocationAndRotation(FMath::Lerp(Crown + Up * 17.f, Neck + FVector(0, 0, 13), ShadeDrop.Value) + FVector(0, 0, 95.f * Fly),
        FRotationMatrix::MakeFromZX(Tilt, FVector::ForwardVector).ToQuat() * Spin);
}

// ---------------------------------------------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------------------------------------------

void AHouseLobbyStage::Puff(const FVector& From, const FVector& Along, const FLinearColor& Color, const float Scale)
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

void AHouseLobbyStage::Confetti(const FVector& From, const int32 Count, const float Power)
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

void AHouseLobbyStage::UpdateBits(const float DeltaSeconds)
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

void AHouseLobbyStage::PlayCue(USoundBase* Sound, const float Volume, const float Pitch) const
{
    if (Sound)
    {
        UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
    }
}
