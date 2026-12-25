#include "HouseIntroStage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHudPaint.h"
#include "HouseMatchRules.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseStageShow.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace HouseIntroSet
{
    using namespace HouseCutscene;

    /** The door flies open, the camera whips round, and by then the kids are on their way. The score hits the first. */
    constexpr double Burst = 3.55;
    constexpr double PanFrom = 3.80;
    constexpr double PanTo = 4.06;
    constexpr double Bolt = 3.98;
    constexpr double BoltSpeed = 640.0;

    const FVector Door(1180, -1426, 0);
    /** From the middle of the doorway to either hinge. */
    constexpr double Hinge = 165.0;
    const FVector MomPlace(1180, -1810, 0);
    /** The middle of the living room's west window, and where the headlamps cross the garden behind it. */
    const FVector Window(-1990, -520, 380);
    const FVector LampsFrom(-2480, -180, 452), LampsTo(-2480, -1010, 520);
    const FVector JarPlace(-1310, -120, 3);

    const FLinearColor Beam(1.f, 0.93f, 0.74f);
    const FLinearColor Warm(1.f, 0.66f, 0.32f);
    const FLinearColor Dust(0.86f, 0.80f, 0.70f);

    /** Bouncing, sneaking, two in a pillow fight, dancing, throwing bricks, spinning, and one more on the sofa. */
    enum EPart { Bouncer, Sneaker, PillowLeft, PillowRight, Dancer, Builder, Spinner, SecondBouncer, PartCount };
    const FVector PartyPlaces[PartCount] = {FVector(-985, 478, 74), FVector(-1010, -290, 3), FVector(-930, -110, 3), FVector(-690, 10, 3),
        FVector(-875, 186, 73), FVector(-1230, 190, 3), FVector(-1120, 20, 3), FVector(-765, 478, 74)};
}

AHouseIntroStage::AHouseIntroStage()
{
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SneakAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Fwd_Loop"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> StartleAsset(TEXT("/Game/House/Animation/Stage/A_Stage_Startle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SlapAsset(TEXT("/Game/House/Animation/Stage/A_Stage_MomSlap"));
    SneakAnim = SneakAsset.Object;
    StartleAnim = StartleAsset.Object;
    SlapAnim = SlapAsset.Object;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DoorAsset(TEXT("/Game/House/Furniture/Crafted/SM_FrontDoor"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FrameAsset(TEXT("/Game/House/Furniture/Crafted/SM_FrontDoorFrame"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> LeafAsset(TEXT("/Game/House/Furniture/Crafted/SM_FrontDoorLeaf"));
    DoorMesh = DoorAsset.Object;
    FrameMesh = FrameAsset.Object;
    LeafMesh = LeafAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> ScreechAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_TireScreech"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ChirpAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_CarChirp"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CarDoorAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_CarDoor"));
    static ConstructorHelpers::FObjectFinder<USoundBase> KeysAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_Keys"));
    static ConstructorHelpers::FObjectFinder<USoundBase> GaspAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_KidsGasp"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BurstAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_DoorBurst"));
    ScreechSound = ScreechAsset.Object;
    ChirpSound = ChirpAsset.Object;
    CarDoorSound = CarDoorAsset.Object;
    KeysSound = KeysAsset.Object;
    GaspSound = GaspAsset.Object;
    BurstSound = BurstAsset.Object;
}

// ---------------------------------------------------------------------------------------------------------------
// Set
// ---------------------------------------------------------------------------------------------------------------

void AHouseIntroStage::BuildSet(const FHouseRound&, EHouseMatchMode)
{
    BuildParty();
    BuildDoor();
    BuildPorch();
}

void AHouseIntroStage::BuildParty()
{
    using namespace HouseIntroSet;
    Indoors.Add(AddSpot(FVector(-300, -420, 470), FVector(-900, 200, 80), FLinearColor(1.f, 0.74f, 0.42f), 850.f, 58.f, true));
    Indoors.Add(AddSpot(FVector(-1380, -420, 330), FVector(-950, 260, 90), FLinearColor(1.f, 0.55f, 0.75f), 140.f, 58.f, false));

    Jar = AddMark(*Root, JarPlace);
    BuildJar(*Jar);
    Indoors.Add(Jar);

    // Pillows between the two who are fighting, and whatever else is not nailed down.
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const bool bLeft = Index % 2 == 0;
        const FVector From = PartyPlaces[bLeft ? PillowLeft : PillowRight] + FVector(0, 0, 95), To = PartyPlaces[bLeft ? PillowRight : PillowLeft] + FVector(0, 0, 60);
        const double Flight = 0.62;
        USceneComponent& Pillow = Toss(From, (To - From) / Flight + FVector(0, 0, 0.5 * 620.0 * Flight), 0.02 + 0.42 * Index, 12.f, static_cast<float>(HouseIntro::CutDoor));
        BuildPillow(Pillow, Party[Index % UE_ARRAY_COUNT(Party)]);
        Indoors.Add(&Pillow);
    }
    for (int32 Index = 0; Index < 9; ++Index)
    {
        const FVector From = Index % 3 == 0 ? FVector(-900, 440, 170) : PartyPlaces[Builder] + FVector(20, -10, 90);
        USceneComponent& Thrown = Toss(From, FVector(Dice.FRandRange(-60, 210), Dice.FRandRange(-210, 20), Dice.FRandRange(260, 420)), 0.03 + 0.13 * Index, 7.f, 2.4f);
        if (Index % 4 == 2) { BuildPlushie(Thrown, Party[Index % UE_ARRAY_COUNT(Party)]); }
        else { BuildBrick(Thrown, Party[Index % UE_ARRAY_COUNT(Party)]); }
        Indoors.Add(&Thrown);
    }
    for (int32 Index = 0; Index < Kids.Num(); ++Index)
    {
        // A comic-book exclamation mark for everybody.
        USceneComponent* Alarm = AddMark(*Root, FVector::ZeroVector);
        AddPart(*this, *Alarm, CylinderMesh, FVector(0, 0, 34), FVector(13, 13, 34), HouseHud::Coral, 1.4f);
        AddPart(*this, *Alarm, SphereMesh, FVector(0, 0, 51), FVector(17), HouseHud::Coral, 1.4f);
        AddPart(*this, *Alarm, SphereMesh, FVector(0, 0, 6), FVector(14), HouseHud::Coral, 1.4f);
        Alarm->SetVisibility(false, true);
        Alarms.Add(Alarm);
    }

    // Two headlamps slide past outside, and what comes in through the glass rakes the room as she swings into the drive.
    Headlamps = AddMark(*Root, LampsFrom);
    for (const double Side : {-48.0, 48.0})
    {
        AddLoosePart(*this, *Headlamps, SphereMesh, FVector(0, Side, 0), FVector(8, 58, 58), Beam, 14.f)->SetCastShadow(false);
    }
    Headlight = AddSpot(LampsFrom, Window, Beam, 0.f, 34.f, true);
    Headlight->SetSourceRadius(6.f);
    Headlight->SetAttenuationRadius(3600.f);
    Indoors.Add(Headlight);
    Headlamps->SetVisibility(false, true);
    Indoors.Add(Headlamps);

    At(0.10, [this] { PlayCue(BounceSound, 0.32f); });
    At(0.42, [this] { PlayCue(SqueakSound, 0.35f, 1.1f); });
    At(0.72, [this] { PlayCue(BounceSound, 0.32f, 1.15f); });
    At(HouseIntro::Headlights, [this] { PlayCue(ScreechSound, 0.85f); });
    At(HouseIntro::Gasp, [this]
    {
        PlayCue(GaspSound, 0.9f);
        PlayCue(PopSound, 0.7f, 1.25f);
    });
    At(1.24, [this] { PlayCue(ChirpSound, 0.6f); });
    At(1.52, [this] { PlayCue(CarDoorSound, 0.9f); });
}

void AHouseIntroStage::BuildDoor()
{
    using namespace HouseIntroSet;
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (It->GetStaticMeshComponent()->GetStaticMesh() == DoorMesh) { RealDoor = *It; }
    }
    if (RealDoor.IsValid()) { RealDoor->SetActorHiddenInGame(true); }

    USceneComponent* Doorway = AddMark(*Root, Door);
    Indoors.Add(Doorway);
    const auto Hang = [this](USceneComponent& Parent, UStaticMesh* Mesh)
    {
        UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(&Parent);
        Part->SetStaticMesh(Mesh);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->RegisterComponent();
        return Part;
    };
    Hang(*Doorway, FrameMesh);
    for (const double Side : {-1.0, 1.0})
    {
        // One mesh, hinged at its own origin and mirrored for the other side.
        USceneComponent* Leaf = AddMark(*Doorway, FVector(Side * Hinge, 0, 0));
        Hang(*Leaf, LeafMesh)->SetRelativeScale3D(FVector(Side, 1, 1));
        Leaves.Add(Leaf);
    }

    // Porch light under the door, and the two shoes that stand in it.
    Threshold = AddMark(*Doorway, FVector(0, 14, 0));
    UStaticMeshComponent* Glow = AddLoosePart(*this, *Threshold, CubeMesh, FVector(0, 0, 3), FVector(322, 4, 7), Warm, 9.f);
    Glow->SetCastShadow(false);
    for (const double Side : {-26.0, 26.0})
    {
        AddPart(*this, *Threshold, CubeMesh, FVector(Side, 3, 4), FVector(30, 4, 9), FLinearColor(0.01f, 0.006f, 0.004f));
    }
    ThresholdLight = AddSpot(Door + FVector(0, 6, 26), Door + FVector(0, 260, -10), Warm, 900.f, 76.f, false);
    BackLight = AddSpot(Door + FVector(120, -520, 330), Door + FVector(-260, 420, 40), Beam, 5500.f, 52.f, true);
    BackLight->SetAttenuationRadius(3200.f);
    Indoors.Add(ThresholdLight);
    Indoors.Add(BackLight);

    At(HouseIntro::CutDoor + 0.04, [this] { PlayCue(KeysSound, 0.95f); });
    At(Burst, [this]
    {
        PlayCue(BurstSound, 1.f);
        for (const double Side : {-120.0, 0.0, 120.0}) { Puff(Door + FVector(Side, 40, 30), FVector(Side * 0.004, 1.0, 0.3).GetSafeNormal(), Dust, 1.7f); }
    });
    At(Burst + 0.08, [this] { Seekers[0]->Say(EHouseVoiceEvent::Mom_Arrives); });
    for (int32 Index = 0; Index < Kids.Num(); ++Index)
    {
        At(Bolt + 0.03 * (Index % 4), [this, Index]
        {
            for (const double Side : {-1.0, 1.0}) { Puff(GetBoltPlace(Index) + FVector(14 * Side, 0, 6), FVector(Side, -0.5, 0.2).GetSafeNormal(), Dust, 0.55f); }
            if (Index < 3) { PlayCue(SqueakSound, 0.4f, 1.f + 0.15f * Index); }
        });
    }
}

void AHouseIntroStage::BuildPorch()
{
    using namespace HouseIntroSet;
    BuildCar(*AddMark(*Root, FVector(1545, -2110, -6), FRotator(0, 124, 0)));
    AddSpot(FVector(1020, -1560, 330), MomPlace + FVector(0, 0, 170), FLinearColor(1.f, 0.80f, 0.52f), 130.f, 46.f, true);
    AddSpot(FVector(1500, -2120, 260), MomPlace + FVector(0, 0, 190), FLinearColor(0.62f, 0.76f, 1.f), 260.f, 44.f, false);
    for (int32 Slap = 0; Slap < 2; ++Slap)
    {
        At(HouseIntro::CutReveal + HouseStageShow::SlapAt + HouseStageShow::SlapEvery * Slap, [this, Slap] { PlayCue(CatchSound, 0.6f, 1.25f + 0.1f * Slap); });
    }
}

void AHouseIntroStage::BuildCar(USceneComponent& Mark)
{
    // The family runabout, nose along +X.
    const FLinearColor Body(0.62f, 0.05f, 0.05f), Glass(0.05f, 0.09f, 0.14f), Tyre(0.012f, 0.012f, 0.014f), Chrome(0.72f, 0.70f, 0.66f);
    AddPart(*this, Mark, CubeMesh, FVector(0, 0, 58), FVector(390, 168, 52), Body, 0.03f);
    AddPart(*this, Mark, CylinderMesh, FVector(195, 0, 58), FVector(52, 52, 168), Body, 0.03f, FRotator(0, 0, 90));
    AddPart(*this, Mark, SphereMesh, FVector(120, 0, 80), FVector(230, 164, 42), Body, 0.03f);
    AddPart(*this, Mark, SphereMesh, FVector(-30, 0, 88), FVector(270, 156, 130), Glass, 0.02f);
    AddPart(*this, Mark, SphereMesh, FVector(-34, 0, 112), FVector(236, 146, 96), Body, 0.03f);
    AddPart(*this, Mark, CubeMesh, FVector(214, 0, 42), FVector(16, 172, 16), Chrome, 0.05f);
    for (const double Side : {-1.0, 1.0})
    {
        for (const double Axle : {-122.0, 124.0})
        {
            AddPart(*this, Mark, CylinderMesh, FVector(Axle, Side * 78, 35), FVector(70, 70, 26), Tyre, 0.f, FRotator(0, 0, 90));
            AddPart(*this, Mark, CylinderMesh, FVector(Axle, Side * 80, 35), FVector(38, 38, 28), Chrome, 0.05f, FRotator(0, 0, 90));
        }
        UStaticMeshComponent* Lamp = AddLoosePart(*this, Mark, SphereMesh, FVector(212, Side * 56, 68), FVector(16, 34, 34), HouseIntroSet::Beam, 10.f);
        Lamp->SetCastShadow(false);
    }
}

void AHouseIntroStage::ReturnDoor()
{
    if (RealDoor.IsValid()) { RealDoor->SetActorHiddenInGame(false); }
    RealDoor.Reset();
}

void AHouseIntroStage::Strike()
{
    bStruck = true;
    ReturnDoor();
    for (AHouseCutsceneDouble* Kid : Kids) { Kid->Destroy(); }
    Kids.Reset();
    for (USceneComponent* Piece : Indoors) { Piece->SetVisibility(false, true); }
    for (USceneComponent* Alarm : Alarms) { Alarm->SetVisibility(false, true); }
    // Off the porch, all that is left of her is the end of her line.
    for (AHouseCutsceneDouble* Seeker : Seekers) { Seeker->SetActorHiddenInGame(!bOnPorch); }
    if (!bOnPorch)
    {
        TInlineComponentArray<UPrimitiveComponent*> Parts(this);
        for (UPrimitiveComponent* Part : Parts) { Part->SetVisibility(false); }
        TInlineComponentArray<ULightComponent*> Lights(this);
        for (ULightComponent* Light : Lights) { Light->SetVisibility(false); }
    }
}

void AHouseIntroStage::EndPlay(const EEndPlayReason::Type Reason)
{
    ReturnDoor();
    Super::EndPlay(Reason);
}

bool AHouseIntroStage::IsMomSpeaking() const
{
    return !Seekers.IsEmpty() && Seekers[0]->GetVoice()->IsSpeaking();
}

// ---------------------------------------------------------------------------------------------------------------
// The show
// ---------------------------------------------------------------------------------------------------------------

void AHouseIntroStage::EnterShot()
{
    const EShot Shot = GetShot();
    const bool bIndoors = Shot == EShot::Party || Shot == EShot::Scatter;
    for (AHouseCutsceneDouble* Kid : Kids) { Kid->SetActorHiddenInGame(!bIndoors); }
    for (AHouseCutsceneDouble* Seeker : Seekers) { Seeker->SetActorHiddenInGame(Shot != EShot::Reveal && Shot != EShot::Scatter); }
    for (USceneComponent* Alarm : Alarms) { Alarm->SetVisibility(false, true); }
    Threshold->SetVisibility(Shot == EShot::Door, true);
    ThresholdLight->SetVisibility(Shot == EShot::Door);
    BackLight->SetVisibility(Shot == EShot::Scatter);
}

void AHouseIntroStage::Perform(const double Time)
{
    if (Time >= HouseIntro::HandOff)
    {
        const APlayerController* Local = GEngine->GetFirstLocalPlayerController(GetWorld());
        const AHousePlayerState* Me = Local ? Local->GetPlayerState<AHousePlayerState>() : nullptr;
        // On a school night there is no porch to wait on: she has dozed off indoors.
        bOnPorch = Me && Me->HouseRole == EHouseRole::Seeker && !Local->GetPawn() && !HouseMatch::IsMode(GetWorld(), EHouseMatchMode::MidnightSnack);
    }
    if (Time >= HouseIntro::End && !bStruck)
    {
        Strike();
    }
    PerformMom(Time);
    if (!bStruck)
    {
        if (GetShot() == EShot::Party) { PerformParty(Time); }
        else if (GetShot() == EShot::Scatter) { PerformScatter(Time); }
        UpdateHeadlights(Time);
        UpdateDoor(Time);
    }
    // The lens is part of the show: its evening light fades with the last shot.
    Lens->PostProcessBlendWeight = bOnPorch ? 1.f : 1.f - static_cast<float>(HouseCutscene::Ease(Time, HouseIntro::HandOff, HouseIntro::End));
}

void AHouseIntroStage::PerformParty(const double Time)
{
    using namespace HouseIntroSet;
    UAnimSequence* const Dance = KidRole->GetEmoteAnim(EHouseEmote::VictoryDance);
    UAnimSequence* const Acts[PartCount] = {BounceAnim, SneakAnim, BounceAnim, KidRole->GetEmoteAnim(EHouseEmote::PointAndLaugh), Dance, BounceAnim,
        KidRole->GetEmoteAnim(EHouseEmote::SpinTPose), BounceAnim};
    const double Caught = HouseIntro::Headlights + 0.10;
    const double Acting = FMath::Min(Time, Caught);
    for (int32 Index = 0; Index < Kids.Num(); ++Index)
    {
        AHouseCutsceneDouble& Kid = *Kids[Index];
        const int32 Part = Index % PartCount;
        FVector Place = PartyPlaces[Part];
        float Yaw = YawTo(Place, FVector(-150, -500, 0));
        if (Part == Bouncer || Part == SecondBouncer)
        {
            // Sofa springs; the last bounce is the one the fright cuts short.
            Place.Z += 46.0 * FMath::Abs(FMath::Sin(UE_DOUBLE_PI * (Acting * 1.7 + 0.4 * Part))) * (1.0 - Ease(Time, Caught + 0.3, Caught + 0.5));
        }
        else if (Part == Sneaker)
        {
            Yaw = YawTo(Place, JarPlace);
            Place = FMath::Lerp(Place, JarPlace, 0.62 * Acting / Caught);
        }
        else if (Part == PillowLeft || Part == PillowRight)
        {
            Yaw = YawTo(Place, PartyPlaces[Part == PillowLeft ? PillowRight : PillowLeft]);
        }
        const double Fright = HouseIntro::Gasp + 0.015 * (Index % 3);
        const double Turn = Ease(Time, Caught, Fright);
        Kid.Stand(Place, Yaw + static_cast<float>(Turn) * FMath::FindDeltaAngleDegrees(Yaw, YawTo(Place, Window)));
        if (Time < Fright) { Kid.Perform(Acts[Part], true, 0.f, 0.3 * Index); }
        else { Kid.Perform(StartleAnim, false, 0.05f); }

        const float Pop = static_cast<float>((Time - Fright) / 0.18);
        USceneComponent& Alarm = *Alarms[Index];
        Alarm.SetVisibility(Pop > 0.f, true);
        if (Pop > 0.f)
        {
            Alarm.SetWorldLocation(Kid.GetHead() + FVector(0, 0, 30));
            Alarm.SetWorldScale3D(FVector(FMath::Max(0.01f, HouseHud::EaseOutBack(Pop))));
        }
    }
}

void AHouseIntroStage::PerformMom(const double Time)
{
    using namespace HouseIntroSet;
    const bool bBurst = GetShot() == EShot::Scatter && !bStruck && !bOnPorch;
    const int32 Crowd = Seekers.Num();
    for (int32 Index = 0; Index < Crowd; ++Index)
    {
        // Side by side, the second a step behind.
        const FVector Beside(150.0 * (Index - 0.5 * (Crowd - 1)), -30.0 * Index, 0.0);
        AHouseCutsceneDouble& Seeker = *Seekers[Index];
        const FVector Place = (bBurst ? Door + FVector(0, 24, 0) : MomPlace) + Beside;
        Seeker.Stand(Place, bBurst ? 104.f : 96.f - 9.f * Index);
        Seeker.Perform(bOnPorch || Index % 2 == 1 ? MomWaitAnim : SlapAnim, true, bOnPorch ? 0.3f : 0.f, bOnPorch || Index % 2 == 1 ? MomWaitFrom : 0.0);
    }
    const bool bShown = bOnPorch || GetShot() == EShot::Reveal || (GetShot() == EShot::Scatter && !bStruck);
    Slipper->SetVisibility(bShown, true);
    if (bShown && bOnPorch) { CarrySlipper(*Seekers[0]); }
    else if (bShown) { SlapSlipper(*Seekers[0]); }
}

void AHouseIntroStage::SlapSlipper(const AHouseCutsceneDouble& Mom)
{
    const FHousePuppet& Puppet = Mom.GetPuppet();
    if (!Puppet.Body.IsValid() || !Puppet.Pose.IsValid() || !Puppet.Anim.IsValid())
    {
        return;
    }
    FTransform Grip = GetSlipperGrip(*Puppet.Body, Mom.GetActorForwardVector(), 1.f);
    // Its toe leaves her shoulder for the open palm and comes back.
    const FVector Palm = Puppet.Pose->GetSocketLocation(TEXT("middle_01_l"));
    const FQuat Struck = FRotationMatrix::MakeFromXZ(Palm - Grip.GetLocation(), FVector::UpVector + Mom.GetActorForwardVector() * 0.6).ToQuat();
    Grip.SetRotation(FQuat::Slerp(Grip.GetRotation(), Struck, HouseStageShow::GetSlap(Puppet.Anim->GetTime())));
    Slipper->SetWorldTransform(Grip);
}

FVector AHouseIntroStage::GetBoltPlace(const int32 Index) const
{
    return FVector(-810.0 + 130.0 * (Index - 0.5 * (Kids.Num() - 1)), -20.0 + 62.0 * (Index % 2), 3.0);
}

void AHouseIntroStage::PerformScatter(const double Time)
{
    using namespace HouseIntroSet;
    for (int32 Index = 0; Index < Kids.Num(); ++Index)
    {
        AHouseCutsceneDouble& Kid = *Kids[Index];
        const FVector From = GetBoltPlace(Index);
        // Whoever stands on the left goes left. Alone, right past the camera.
        const double Way = 2 * Index < Kids.Num() ? -1.0 : 1.0;
        const double Go = Bolt + 0.03 * (Index % 4);
        const double Run = FMath::Max(0.0, Time - Go - 0.10);
        const FVector Along = FVector(Way, Way > 0.0 ? 0.42 : -0.12, 0.0).GetSafeNormal();
        const float Toward = YawTo(From, Door);
        Kid.Stand(From + Along * Run * BoltSpeed, Toward + static_cast<float>(Ease(Time, Go, Go + 0.10)) * FMath::FindDeltaAngleDegrees(Toward, static_cast<float>(Along.Rotation().Yaw)));
        // Legs first, then the rest of them.
        if (Time < Go) { Kid.Perform(StartleAnim, false, 0.f, 0.12); }
        else { Kid.Perform(RunAnim, true, 0.06f, 0.2 * Index); }
        if (Index == Sneaker)
        {
            // One of them got what they came for.
            Jar->SetWorldLocationAndRotation(Kid.GetHead() + FVector(0, 0, 16), FRotator(7.0 * FMath::Sin(Time * 31.0), 0, 9.0 * FMath::Sin(Time * 26.0)));
            Jar->SetWorldScale3D(FVector(0.62));
        }
    }
}

void AHouseIntroStage::UpdateHeadlights(const double Time)
{
    using namespace HouseIntroSet;
    const double Sweep = (Time - HouseIntro::Headlights) / 0.72;
    const bool bOn = GetShot() == EShot::Party && Sweep > 0.0;
    Headlamps->SetVisibility(bOn, true);
    const double Along = Arrive(Sweep);
    const FVector Lamps = FMath::Lerp(LampsFrom, LampsTo, Along);
    Headlamps->SetWorldLocation(Lamps);
    Headlight->SetVisibility(bOn);
    // Near the window to begin with, and across the whole room by the time they reach the party.
    Headlight->SetIntensity(static_cast<float>(FMath::Lerp(1200.0, 18000.0, Along)));
    Headlight->SetWorldLocationAndRotation(Lamps, (Window - Lamps).Rotation());
}

void AHouseIntroStage::UpdateDoor(const double Time)
{
    using namespace HouseIntroSet;
    // Two tries of the key, then the sole of a shoe.
    const double Tried = Time - HouseIntro::CutDoor;
    const double Rattle = Ease(Tried, 0.18, 0.24) * (1.0 - Ease(Tried, 0.36, 0.42)) + Ease(Tried, 0.48, 0.52) * (1.0 - Ease(Tried, 0.66, 0.70));
    const double Open = Time < Burst ? 0.7 * Rattle * FMath::Sin(Time * 105.0) : 104.0 * HouseHud::EaseOutBack(static_cast<float>((Time - Burst) / 0.13));
    Leaves[0]->SetRelativeRotation(FRotator(0.0, Open, 0.0));
    Leaves[1]->SetRelativeRotation(FRotator(0.0, -Open, 0.0));
}

// ---------------------------------------------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------------------------------------------

AHouseCutsceneStage::FView AHouseIntroStage::GetPorchView(const double Time) const
{
    FView View;
    View.From = FVector(1285, -1500, 176) + FVector(FMath::Sin(Time * 0.42) * 5.0, FMath::Cos(Time * 0.36) * 5.0, FMath::Sin(Time * 0.51) * 3.0);
    View.At = FVector(1236, -1900, 172);
    View.Fov = 76.f;
    View.Focus = static_cast<float>(FVector::Distance(View.From, HouseIntroSet::MomPlace + FVector(0, 0, 200)));
    View.Fstop = 2.8f;
    return View;
}

AHouseCutsceneStage::FView AHouseIntroStage::GetView(const double Time) const
{
    using namespace HouseIntroSet;
    FView View;
    switch (GetShot())
    {
    case EShot::Door:
    {
        const double In = (Time - HouseIntro::CutDoor) / (HouseIntro::CutReveal - HouseIntro::CutDoor);
        const double Knock = 1.6 * FMath::Sin(Time * 60.0) * FMath::Abs(Leaves[0]->GetRelativeRotation().Yaw);
        View.From = Door + FMath::Lerp(FVector(-62, 470, 34), FVector(-34, 330, 46), In);
        View.At = Door + FMath::Lerp(FVector(0, 0, 92), FVector(0, 0, 122), In) + FVector(0, 0, Knock);
        View.Fov = 58.f;
        View.Focus = static_cast<float>(FVector::Distance(View.From, Door + FVector(0, 20, 120)));
        View.Fstop = 1.8f;
        return View;
    }
    case EShot::Reveal:
    {
        const double In = Arrive((Time - HouseIntro::CutReveal) / 0.9);
        const double Wide = Seekers.Num() > 1 ? 1.0 : 0.0;
        View.From = FMath::Lerp(FVector(1078, -1430, 158), FVector(1096, -1476, 166), In);
        View.At = FVector(1190, -1815, FMath::Lerp(196.0, 206.0, In));
        View.Fov = FMath::Lerp(58.f, 53.f, static_cast<float>(In)) + 14.f * static_cast<float>(Wide);
        View.Focus = static_cast<float>(FVector::Distance(View.From, MomPlace + FVector(0, 0, 190)));
        View.Fstop = 2.2f;
        return View;
    }
    case EShot::Scatter:
    {
        const double Pan = Ease(Time, PanFrom, PanTo);
        const double Hit = Time > Burst ? FMath::Exp(-(Time - Burst) * 9.0) : 0.0;
        // From the doorway, round by way of the kitchen, to the rug: the whip hides that the camera travels too.
        const FVector ByDoor(1010, -870, 84), ByRug(-590, -400, 88);
        View.From = FMath::Lerp(ByDoor, ByRug, Pan);
        const double Heading = FMath::Lerp(static_cast<double>(YawTo(ByDoor, Door)), 124.0, Pan);
        View.At = View.From + FRotator(FMath::Lerp(8.5, -3.0, Pan), Heading, 0).Vector() * 500.0 + FVector(0, 0, 9.0 * Hit * FMath::Sin(Time * 90.0));
        View.Fov = FMath::Lerp(58.f, 70.f, static_cast<float>(Pan));
        View.Focus = FMath::Lerp(static_cast<float>(FVector::Distance(ByDoor, Door)), 480.f, static_cast<float>(Pan));
        View.Fstop = 4.f;
        if (bOnPorch)
        {
            // Back out through her own front door, in a bend that keeps clear of the open leaves.
            const FView Porch = GetPorchView(Time);
            const FVector Hall(1250, -900, 120);
            const double Out = FMath::InterpEaseInOut(0.0, 1.0, FMath::Clamp((Time - HouseIntro::HandOff) / HouseIntro::BlendSeconds, 0.0, 1.0), 3.0);
            View.From = FMath::Lerp(FMath::Lerp(View.From, Hall, Out), FMath::Lerp(Hall, Porch.From, Out), Out);
            View.At = FMath::Lerp(View.At, Porch.At, Out);
            View.Fov = FMath::Lerp(View.Fov, Porch.Fov, static_cast<float>(Out));
            View.Focus = FMath::Lerp(View.Focus, Porch.Focus, static_cast<float>(Out));
            View.Fstop = Porch.Fstop;
        }
        return View;
    }
    default:
    {
        // Pushing in on the party, with a flinch as the lights come round.
        const double In = Arrive(Time / HouseIntro::CutDoor);
        const double Flinch = Time > HouseIntro::Gasp ? FMath::Exp(-(Time - HouseIntro::Gasp) * 7.0) : 0.0;
        View.From = FMath::Lerp(FVector(-300, -530, 172), FVector(-410, -440, 146), In) + FVector(0, 0, 6.0 * Flinch * FMath::Sin(Time * 64.0));
        View.At = FMath::Lerp(FVector(-1110, 40, 92), FVector(-1160, 10, 104), In);
        View.Fov = 78.f;
        View.Focus = static_cast<float>(FVector::Distance(View.From, FVector(-900, 60, 100)));
        View.Fstop = 4.f;
        return View;
    }
    }
}
