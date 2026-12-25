#include "HouseVictoryStage.h"
#include "Components/SpotLightComponent.h"
#include "HouseCage.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseStageShow.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace HouseVictorySet
{
    using namespace HouseCutscene;

    /** When the gate meets the floor, and when it flies off. The scores have a hit at both. */
    constexpr double Slam = 0.46;
    constexpr double Pop = 0.24;
    constexpr float RunSpeed = 330.f;

    const FVector Sofa(-870, 470, 74);
    const FVector MomSeat(-1225, 735, 0);
    const FVector SlipperRest(-1158, 580, 10);

    const FLinearColor Tears(0.06f, 0.36f, 1.f);

    /** Where the party happens: the sofa first, then the coffee table, then the rug at either end of it. */
    const FVector PartyPlaces[] = {FVector(-985, 478, 74), FVector(-765, 478, 74), FVector(-875, 470, 74), FVector(-965, 180, 73),
        FVector(-805, 196, 73), FVector(-745, 338, 3), FVector(-640, 150, 3)};
}

// ---------------------------------------------------------------------------------------------------------------
// Set
// ---------------------------------------------------------------------------------------------------------------

AHouseVictoryStage::AHouseVictoryStage()
{
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SulkAsset(TEXT("/Game/House/Animation/Stage/A_Stage_KidSulk"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> RattleAsset(TEXT("/Game/House/Animation/Stage/A_Stage_KidRattle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CheerAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Jump/anim_InPlace_Jump_L"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SlumpAsset(TEXT("/Game/House/Animation/Stage/A_Stage_MomSlump"));
    SulkAnim = SulkAsset.Object;
    RattleAnim = RattleAsset.Object;
    CheerAnim = CheerAsset.Object;
    SlumpAnim = SlumpAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> HornAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_PartyHorn"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TwinkleAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_Twinkle"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FartAsset(TEXT("/Game/House/Audio/Farts/SC_Fart"));
    HornSound = HornAsset.Object;
    TwinkleSound = TwinkleAsset.Object;
    TootSound = FartAsset.Object;
}

void AHouseVictoryStage::EndPlay(const EEndPlayReason::Type Reason)
{
    if (AHouseCage* Cage = AHouseCage::FindAny(GetWorld()))
    {
        Cage->PoseGate(nullptr);
    }
    Super::EndPlay(Reason);
}

void AHouseVictoryStage::BuildSet(const FHouseRound& Round, const EHouseMatchMode Mode)
{
    bMomWon = Round.bMomWon;
    bHeist = Mode == EHouseMatchMode::CookieHeist || Mode == EHouseMatchMode::MidnightSnack;
    const AHouseCage* Cage = AHouseCage::FindAny(GetWorld());
    Pen = Cage ? Cage->GetActorTransform() : FTransform(FVector(-1690, 740, 0));
    if (bMomWon) { BuildMomWin(); }
    else { BuildKidsWin(); }
}

void AHouseVictoryStage::BuildMomWin()
{
    using namespace HouseVictorySet;
    AddSpot(InPen(430, -150, 330), InPen(235, 25, 170), FLinearColor(1.f, 0.78f, 0.45f), 700.f, 50.f, true);
    AddSpot(InPen(80, -420, 330), InPen(0, 0, 70), FLinearColor(1.f, 0.72f, 0.45f), 330.f, 56.f, false);
    FaceLight = AddSpot(InPen(610, 190, 330), InPen(240, 20, 235), FLinearColor(1.f, 0.86f, 0.66f), 360.f, 34.f, false);
    AddSpot(InPen(-130, 230, 330), InPen(200, 20, 200), FLinearColor(0.48f, 0.68f, 1.f), 420.f, 56.f, false);

    At(Slam, [this]
    {
        PlayCue(SlamSound, 0.95f);
        PlayCue(TwinkleSound, 0.5f);
        Confetti(InPen(166, 0, 108), 26, 0.62f);
    });
    At(1.15, [this] { PlayCue(SqueakSound, 0.35f, 1.2f); });
    for (int32 Index = 0; Index < 5; ++Index)
    {
        At(HouseVictory::CutTwo + 0.12 + 0.36 * Index, [this, Index]
        {
            if (!Kids.IsEmpty()) { Weep(*Kids[Index * 2 % Kids.Num()]); }
        });
    }
    At(2.35, [this] { PlayCue(SqueakSound, 0.4f); });
    At(3.15, [this] { PlayCue(SqueakSound, 0.4f, 0.85f); });
    At(HouseVictory::CutHero + 0.18, [this]
    {
        AHouseCutsceneDouble& Mom = *Seekers[0];
        // Whatever she recorded for herself first, then the line for a win.
        Mom.Say(!Mom.GetVoice()->HasClip(EHouseVoiceEvent::Mom_Arrives) && Mom.GetVoice()->HasClip(EHouseVoiceEvent::Mom_CatchKid)
            ? EHouseVoiceEvent::Mom_CatchKid : EHouseVoiceEvent::Mom_Arrives);
    });
    At(HouseVictory::CutHero + HouseStageShow::Tosses[0].End - MomWaitFrom, [this]
    {
        PlayCue(CatchSound, 0.35f, 1.5f);
        PlayCue(TwinkleSound, 0.35f, 1.2f);
    });
}

void AHouseVictoryStage::BuildKidsWin()
{
    using namespace HouseVictorySet;
    AddSpot(FVector(-420, -180, 470), FVector(-880, 420, 90), FLinearColor(1.f, 0.74f, 0.42f), 1900.f, 54.f, true);
    AddSpot(FVector(-1330, -60, 330), FVector(-900, 460, 110), FLinearColor(1.f, 0.55f, 0.75f), 700.f, 56.f, false);
    AddSpot(FVector(-1130, 380, 420), MomSeat + FVector(0, 0, 120), FLinearColor(0.50f, 0.70f, 1.f), 900.f, 46.f, false);
    AddSpot(InPen(470, 170, 300), InPen(120, 0, 100), FLinearColor(1.f, 0.80f, 0.50f), 420.f, 54.f, false);

    // Something for Mom to sink down on.
    Pouf = AddMark(*Root, MomSeat);
    AddPart(*this, *Pouf, CylinderMesh, FVector(0, 0, 34), FVector(108, 108, 60), Party[1], 0.03f);
    AddPart(*this, *Pouf, CylinderMesh, FVector(0, 0, 34), FVector(111, 111, 16), FLinearColor(0.85f, 0.72f, 0.52f), 0.03f);
    AddPart(*this, *Pouf, SphereMesh, FVector(0, 0, 62), FVector(106, 106, 26), Party[1], 0.03f);

    // Out of the gate with the kids.
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const FVector Way(Dice.FRandRange(170, 330), Dice.FRandRange(-190, 190), Dice.FRandRange(250, 400));
        BuildPillow(Toss(InPen(120, Dice.FRandRange(-60, 60), 70), Pen.TransformVector(Way), Pop + 0.02 * Index, 10.f, 1.5f), Party[Index]);
    }
    for (int32 Index = 0; Index < 14; ++Index)
    {
        const FVector Way(Dice.FRandRange(90, 420), Dice.FRandRange(-330, 330), Dice.FRandRange(120, 460));
        BuildStar(Toss(InPen(160, Dice.FRandRange(-70, 70), Dice.FRandRange(60, 190)), Pen.TransformVector(Way), Pop, -50.f, 1.3f), Party[Index % UE_ARRAY_COUNT(Party)]);
    }
    // Over the sofa while the dancing goes on.
    for (int32 Index = 0; Index < 16; ++Index)
    {
        const FVector From = PartyPlaces[Index % 5] + FVector(Dice.FRandRange(-30, 30), -20, 95);
        const FVector Way(Dice.FRandRange(-90, 90), Dice.FRandRange(-150, 20), Dice.FRandRange(330, 470));
        USceneComponent& Thrown = Toss(From, Way, HouseVictory::CutTwo + 0.05 + 0.12 * Index, 7.f);
        if (Index % 4 == 3) { BuildPlushie(Thrown, Party[(Index / 4) % UE_ARRAY_COUNT(Party)]); }
        else { BuildBrick(Thrown, Party[Index % UE_ARRAY_COUNT(Party)]); }
    }
    if (bHeist)
    {
        // The haul, stacked up beside the gate. It is still there behind Mom at the end.
        for (const FVector& Seat : {FVector(-36, 0, 0), FVector(36, 0, 0), FVector(0, 0, 62)})
        {
            BuildJar(*AddMark(*Root, InPen(196, 142, 0) + Seat, FRotator(0, Seat.X, 0)));
        }
    }

    At(Pop, [this]
    {
        PlayCue(HornSound, 0.7f);
        PlayCue(PopSound, 0.8f, 0.7f);
        Confetti(InPen(165, 0, 120), 60, 1.15f);
    });
    At(HouseVictory::CutTwo + 0.1, [this]
    {
        // A player with a cheer of their own leads the shouting.
        const int32 Loud = Kids.IndexOfByPredicate([](const AHouseCutsceneDouble* Kid) { return Kid->GetVoice()->HasClip(EHouseVoiceEvent::Kid_Jailbreak); });
        if (!Kids.IsEmpty()) { Kids[FMath::Max(0, Loud)]->Say(EHouseVoiceEvent::Kid_Jailbreak); }
    });
    for (int32 Index = 0; Index < 3; ++Index)
    {
        At(HouseVictory::CutTwo + 0.05 + 0.66 * Index, [this, Index] { PlayCue(BounceSound, 0.32f, 1.f + 0.12f * Index); });
    }
    At(2.75, [this]
    {
        PlayCue(TootSound, 0.7f, 1.1f);
        const FVector From = PartyPlaces[3] + FVector(0, 10, 45);
        Puff(From, FVector(-0.4, 0.9, 0.2), TootGreen, 1.2f);
        Confetti(From + FVector(0, 0, 60), 34, 0.85f);
    });
    At(HouseVictory::Settle, [this]
    {
        PlayCue(HornSound, 0.35f, 1.15f);
        Confetti(Sofa + FVector(-40, 0, 130), 50, 1.f);
    });
}

// ---------------------------------------------------------------------------------------------------------------
// The show
// ---------------------------------------------------------------------------------------------------------------

void AHouseVictoryStage::Perform(const double Time)
{
    if (bMomWon) { PerformMomWin(Time); }
    else { PerformKidsWin(Time); }
    UpdateGate(Time);
    UpdateSlipper();
}

void AHouseVictoryStage::EnterShot()
{
    const EShot Shot = GetShot();
    if (FaceLight) { FaceLight->SetVisibility(Shot == EShot::Hero); }
    if (Pouf) { Pouf->SetVisibility(Shot != EShot::First, true); }
    for (AHouseCutsceneDouble* Kid : Kids) { Kid->SetActorHiddenInGame(false); }
    for (AHouseCutsceneDouble* Seeker : Seekers) { Seeker->SetActorHiddenInGame(Shot != EShot::Hero && (bMomWon || Shot == EShot::First)); }
}

void AHouseVictoryStage::PerformMomWin(const double Time)
{
    const EShot Shot = GetShot();
    using namespace HouseVictorySet;
    UAnimSequence* Tantrum = KidRole->GetEmoteAnim(EHouseEmote::FloorFlop);
    UAnimSequence* const Fits[] = {Tantrum, RattleAnim, SulkAnim, BounceAnim};
    for (int32 Index = 0; Index < Kids.Num(); ++Index)
    {
        AHouseCutsceneDouble& Kid = *Kids[Index];
        const int32 InFront = FMath::Min(Kids.Num(), 4);
        const bool bFront = Index < InFront;
        const int32 Row = bFront ? InFront : Kids.Num() - InFront;
        const double Across = (bFront ? Index : Index - InFront) - (Row - 1) * 0.5;
        if (Shot == EShot::First)
        {
            // From the far end to the bars, all at once and a little too late.
            const double Go = Slam + 0.10 + 0.07 * (Index % 3);
            const FVector From(-95.0 + 20.0 * (Index % 2), Across * 46.0, 3.0), To(bFront ? 112.0 : 62.0, bFront ? Across * 34.0 + FMath::Sign(Across) * 42.0 : Across * 58.0, 3.0);
            const double Alpha = FMath::Clamp((Time - Go) / 0.42, 0.0, 1.0);
            Kid.Stand(Pen.TransformPosition(FMath::Lerp(From, To, Alpha)), static_cast<float>(Pen.Rotator().Yaw + Across * 7.0));
            if (Alpha <= 0.0) { Kid.Perform(SulkAnim, true, 0.f, 0.3 * Index); }
            else if (Alpha < 1.0) { Kid.Perform(RunAnim, true, 0.08f, 0.2 * Index); }
            else { Kid.Perform(RattleAnim, true, 0.1f, 0.13 * Index); }
            continue;
        }
        // Along the rails the camera glides past, and there they stay to sulk behind Mom.
        const FVector Place = InPen(Across * 66.0 + (bFront ? 0.0 : 20.0), bFront ? -42.0 : 40.0, 3.0);
        Kid.Stand(Place, YawTo(Place, Shot == EShot::Second ? InPen(Place.X - Pen.GetLocation().X, -400, 0) : InPen(420, 60, 0)));
        UAnimSequence* Fit = Fits[Index % UE_ARRAY_COUNT(Fits)];
        if (Shot == EShot::Hero) { Kid.UpdateEmote((Index % 2) ? RattleAnim : SulkAnim); }
        else { Kid.Perform(Fit, true, 0.f, 0.4 * Index); }
    }
    if (Shot != EShot::Hero)
    {
        return;
    }
    const double Since = Time - HouseVictory::CutHero;
    const FVector Camera = InPen(685, 421, 0);
    for (int32 Index = 0; Index < Seekers.Num(); ++Index)
    {
        AHouseCutsceneDouble& Seeker = *Seekers[Index];
        const FVector Place = Index == 0 ? InPen(235, 25, 3) : InPen(235 + 72 * Index, 25 - 86 * Index, 3);
        Seeker.Stand(Place, YawTo(Place, Camera) + (Index == 0 ? 14.f : -6.f));
        if (Index == 0)
        {
            // The smug nod, as the slipper lands back in her hand.
            const double Nod = Since - (HouseStageShow::Tosses[0].End - MomWaitFrom);
            Seeker.Gesture.Pitch = Nod > 0.0 && Nod < 0.9 ? static_cast<float>(-13.0 * FMath::Square(FMath::Sin(UE_DOUBLE_TWO_PI * Nod / 0.9))) : 0.f;
            if (!Seeker.GetPuppet().Anim.IsValid() || !Seeker.GetPuppet().Anim->GetPlaying())
            {
                Seeker.Perform(MomWaitAnim, true, 0.f, MomWaitFrom + Since);
            }
        }
        Seeker.UpdateEmote(Seeker.IsMom() ? MomWaitAnim.Get() : KidRole->GetEmoteAnim(EHouseEmote::PointAndLaugh));
    }
}

void AHouseVictoryStage::PerformKidsWin(const double Time)
{
    const EShot Shot = GetShot();
    using namespace HouseVictorySet;
    UAnimSequence* const Moves[] = {BounceAnim, KidRole->GetEmoteAnim(EHouseEmote::VictoryDance), KidRole->GetEmoteAnim(EHouseEmote::SpinTPose),
        KidRole->GetEmoteAnim(EHouseEmote::VictoryDance), CheerAnim, BounceAnim, KidRole->GetEmoteAnim(EHouseEmote::SpinTPose)};
    const FVector Lobby(-700, -500, 0);
    for (int32 Index = 0; Index < Kids.Num(); ++Index)
    {
        AHouseCutsceneDouble& Kid = *Kids[Index];
        if (Shot == EShot::First)
        {
            const double Lane = (Index % 4 - 1.5) * 44.0;
            const double Run = FMath::Max(0.0, Time - Pop - 0.08 - 0.13 * Index) * RunSpeed;
            const double X = 60.0 - 55.0 * (Index / 4) + Run;
            // Straight through the gate, then to either side of the camera.
            const double Y = Lane + FMath::Sign(Lane) * FMath::Max(0.0, X - 190.0) * 0.42;
            Kid.Stand(InPen(X, Y, 3), static_cast<float>(Pen.Rotator().Yaw + (X > 190.0 ? FMath::Sign(Lane) * 20.0 : 0.0)));
            Kid.Perform(Run > 0.0 ? RunAnim.Get() : BounceAnim.Get(), true, 0.08f, 0.17 * Index);
            continue;
        }
        const int32 Spot = Index % UE_ARRAY_COUNT(PartyPlaces);
        FVector Place = PartyPlaces[Spot];
        const float Yaw = YawTo(Place, Lobby) + (Spot - 3) * 6.f;
        if (Spot < 3)
        {
            // Sofa springs.
            Place.Z += 34.0 * FMath::Abs(FMath::Sin(UE_DOUBLE_PI * (Time * 1.5 + 0.33 * Spot)));
        }
        Kid.Stand(Place, Yaw);
        if (Shot == EShot::Hero) { Kid.UpdateEmote(Moves[Spot]); }
        else { Kid.Perform(Moves[Spot], true, 0.f, 0.45 * Index); }
    }
    for (int32 Index = 0; Index < Seekers.Num(); ++Index)
    {
        AHouseCutsceneDouble& Seeker = *Seekers[Index];
        const FVector Place = MomSeat + FVector(-105.0 * Index, 25.0 * Index, 0.0);
        Seeker.Stand(Place, YawTo(Place, FVector(-1090, 200, 0)));
        // No, no, no.
        Seeker.Gesture = FRotator(-14.f, 16.f * static_cast<float>(FMath::Sin(Time * 3.1 + Index)), 0.f);
        if (Shot == EShot::Hero) { Seeker.UpdateEmote(Seeker.IsMom() ? SlumpAnim : SulkAnim); }
        else { Seeker.Perform(Seeker.IsMom() ? SlumpAnim : SulkAnim, true, 0.f); }
    }
    if (const int32 Beat = FMath::FloorToInt32((Time - HouseVictory::Settle) / 2.4); Beat > PartyBeat)
    {
        // The party goes on for as long as the results are up.
        PartyBeat = Beat;
        Confetti(PartyPlaces[Beat % 5] + FVector(0, 0, 120), 24, 0.85f);
    }
}

void AHouseVictoryStage::Weep(const AHouseCutsceneDouble& Kid)
{
    const FVector Head = Kid.GetHead() + Kid.GetActorForwardVector() * 14.0;
    for (const double Side : {-1.0, 1.0})
    {
        Puff(Head, (Kid.GetActorRightVector() * Side + FVector(0, 0, 0.5)).GetSafeNormal(), HouseVictorySet::Tears, 0.24f);
    }
}

void AHouseVictoryStage::UpdateGate(const double Time) const
{
    using namespace HouseVictorySet;
    AHouseCage* Cage = AHouseCage::FindAny(GetWorld());
    if (!Cage)
    {
        return;
    }
    FTransform Pose;
    if (bMomWon)
    {
        const double After = Time - Slam;
        const double Lift = After < 0.0 ? 1.0 - FMath::Square(Time / Slam) : 0.05 * FMath::Abs(FMath::Sin(After * 21.0)) * FMath::Exp(-After * 7.0);
        Pose.SetLocation(FVector(0, 0, HousePlaypenGeometry::RailTop * Lift));
    }
    else if (Time < Pop)
    {
        // Something in there wants out.
        Pose.SetLocation(FVector(3.0 * FMath::Sin(Time * 95.0), 0, 0));
    }
    else
    {
        const double After = Time - Pop;
        const double Ring = FMath::Exp(-After * 4.5) * FMath::Cos(After * 17.0);
        Pose.SetLocation(FVector(0, 0, HousePlaypenGeometry::RailTop * (1.0 - Ring)));
        Pose.SetRotation(FRotator(0, 0, 9.0 * Ring * FMath::Min(1.0, After * 9.0)).Quaternion());
    }
    Cage->PoseGate(&Pose);
}

void AHouseVictoryStage::UpdateSlipper()
{
    const bool bShown = bMomWon ? GetShot() == EShot::Hero : GetShot() != EShot::First;
    Slipper->SetVisibility(bShown, true);
    if (bShown && bMomWon)
    {
        CarrySlipper(*Seekers[0]);
    }
    else if (bShown)
    {
        // Sole up, where she dropped it.
        Slipper->SetWorldTransform(FTransform(FRotator(0, 118, 180), HouseVictorySet::SlipperRest, FVector(1.35)));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------------------------------------------

AHouseVictoryStage::FView AHouseVictoryStage::GetView(const double Time) const
{
    const EShot Shot = GetShot();
    FView View = bMomWon ? GetMomView(Time) : GetKidsView(Time);
    if (Shot == EShot::Hero)
    {
        // Once it has settled, the hero shot breathes.
        const double Calm = HouseCutscene::Ease(Time, HouseVictory::Settle - 0.6, HouseVictory::Settle + 1.2);
        View.From += FVector(FMath::Sin(Time * 0.42) * 5.0, FMath::Cos(Time * 0.36) * 7.0, FMath::Sin(Time * 0.51) * 3.0) * Calm;
    }
    return View;
}

AHouseVictoryStage::FView AHouseVictoryStage::GetMomView(const double Time) const
{
    const EShot Shot = GetShot();
    using namespace HouseVictorySet;
    FView View;
    if (Shot == EShot::First)
    {
        const double In = Arrive(Time / HouseVictory::CutTwo);
        const double Rattle = Time > Slam ? FMath::Exp(-(Time - Slam) * 8.0) : 0.0;
        const FVector Shake(0, 5.0 * Rattle * FMath::Sin(Time * 71.0), 7.0 * Rattle * FMath::Sin(Time * 93.0));
        View.From = Pen.TransformPosition(FMath::Lerp(FVector(480, -165, 34), FVector(365, -95, 50), In) + Shake);
        View.At = InPen(150, 0, FMath::Lerp(100.0, 84.0, In)) + Shake * 0.5;
        View.Fov = FMath::Lerp(54.f, 50.f, static_cast<float>(In));
        View.Focus = static_cast<float>(FVector::Distance(View.From, InPen(150, 0, 95)));
        View.Fstop = 1.8f;
    }
    else if (Shot == EShot::Second)
    {
        const double Along = (Time - HouseVictory::CutTwo) / (HouseVictory::CutHero - HouseVictory::CutTwo);
        View.From = InPen(FMath::Lerp(-190.0, 190.0, Along), -390, 104);
        View.At = InPen(FMath::Lerp(-95.0, 95.0, Along), 0, 62);
        View.Fov = 50.f;
        View.Focus = static_cast<float>(FVector::Distance(View.From, InPen(0, -42, 60)));
        View.Fstop = 2.4f;
    }
    else
    {
        const double Out = Arrive((Time - HouseVictory::CutHero) / (HouseVictory::Settle - HouseVictory::CutHero));
        View.From = Pen.TransformPosition(FMath::Lerp(FVector(550, 295, 42), FVector(685, 421, 78), Out));
        View.At = Pen.TransformPosition(FMath::Lerp(FVector(205, 55, 222), FVector(150, 121, 180), Out));
        View.Fov = FMath::Lerp(48.f, 56.f, static_cast<float>(Out));
        View.Focus = static_cast<float>(FVector::Distance(View.From, InPen(235, 25, 200)));
        View.Fstop = 1.6f;
    }
    return View;
}

AHouseVictoryStage::FView AHouseVictoryStage::GetKidsView(const double Time) const
{
    const EShot Shot = GetShot();
    using namespace HouseVictorySet;
    FView View;
    if (Shot == EShot::First)
    {
        const double In = Arrive(Time / 0.42);
        const double Rattle = Time > Pop ? FMath::Exp(-(Time - Pop) * 6.0) : 0.0;
        const FVector Shake(0, 6.0 * Rattle * FMath::Sin(Time * 67.0), 8.0 * Rattle * FMath::Sin(Time * 88.0));
        View.From = Pen.TransformPosition(FMath::Lerp(FVector(640, 30, 92), FVector(480, 10, 74), In) + Shake);
        View.At = InPen(120, 0, 112) + Shake * 0.5;
        View.Fov = 62.f;
        View.Focus = static_cast<float>(FVector::Distance(View.From, InPen(190, 0, 90)));
        View.Fstop = 2.8f;
    }
    else if (Shot == EShot::Second)
    {
        const double Along = Ease(Time, HouseVictory::CutTwo - 0.5, HouseVictory::CutHero + 0.5);
        const double Angle = FMath::DegreesToRadians(FMath::Lerp(-128.0, -52.0, Along));
        View.From = FVector(-880, 400, 0) + FVector(FMath::Cos(Angle) * 590.0, FMath::Sin(Angle) * 590.0, FMath::Lerp(178.0, 118.0, Along));
        View.At = FVector(-880, 380, 118);
        View.Fov = 64.f;
        View.Focus = 560.f;
        View.Fstop = 2.8f;
    }
    else
    {
        // Mom, close, for one sad bar of trombone; then back over the carpet until the party fills the frame.
        const double Since = Time - HouseVictory::CutHero;
        const double Out = Ease(Since, 0.75, HouseVictory::Settle - HouseVictory::CutHero);
        const double Rack = Ease(Since, 0.85, 1.45);
        // Round the coffee table and whoever is dancing on it.
        const FVector Close(-1168, 226, 58), Round(-1240, -260, 150), Wide(-655, -440, 176);
        View.From = FMath::Lerp(FMath::Lerp(Close, Round, Out), FMath::Lerp(Round, Wide, Out), Out);
        View.At = FMath::Lerp(FVector(-1212, 720, 106), FVector(-690, 440, 122), Out);
        View.Fov = FMath::Lerp(57.f, 60.f, static_cast<float>(Out));
        View.Focus = FMath::Lerp(static_cast<float>(FVector::Distance(View.From, MomSeat + FVector(0, 0, 100))),
            static_cast<float>(FVector::Distance(View.From, FVector(-900, 330, 110))), static_cast<float>(Rack));
        View.Fstop = FMath::Lerp(1.4f, 2.2f, static_cast<float>(Out));
    }
    return View;
}
