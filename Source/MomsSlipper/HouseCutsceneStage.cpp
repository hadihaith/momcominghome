#include "HouseCutsceneStage.h"
#include "Algo/Count.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseLighting.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseStageShow.h"
#include "HouseTalker.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

// ---------------------------------------------------------------------------------------------------------------
// Doubles
// ---------------------------------------------------------------------------------------------------------------

AHouseCutsceneDouble::AHouseCutsceneDouble()
{
    PrimaryActorTick.bCanEverTick = true;
    Feet = CreateDefaultSubobject<USceneComponent>(TEXT("Feet"));
    SetRootComponent(Feet);
    Mark = CreateDefaultSubobject<USceneComponent>(TEXT("Mark"));
    Mark->SetupAttachment(Feet);
    Mark->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
    Voice = CreateDefaultSubobject<UHouseVoiceComponent>(TEXT("Voice"));
    Voice->SetSpeaker(*this);
}

void AHouseCutsceneDouble::Dress(const AHouseStageBase& Stage, const bool bMomBody, const int32 InColor, APlayerState* InPlayer)
{
    bMom = bMomBody;
    Color = InColor;
    Player = InPlayer;
    Role = &Stage.GetRole(bMom);
    Puppet = Stage.BuildPuppet(*this, *Mark, bMom, Color);
    HouseLighting::ReceiveAllFloors(*this);
    if (USkeletalMeshComponent* Body = Puppet.Body.Get())
    {
        HeadBobHandle = Body->RegisterOnBoneTransformsFinalizedDelegate(
            FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::ApplyHeadBob));
    }
    if (const AHousePlayerState* State = Cast<AHousePlayerState>(InPlayer))
    {
        SeenEmote = State->EmoteEvent.Sequence;
    }
}

void AHouseCutsceneDouble::EndPlay(const EEndPlayReason::Type Reason)
{
    if (USkeletalMeshComponent* Body = Puppet.Body.Get(); Body && HeadBobHandle.IsValid())
    {
        Body->UnregisterOnBoneTransformsFinalizedDelegate(HeadBobHandle);
        HeadBobHandle.Reset();
    }
    Super::EndPlay(Reason);
}

void AHouseCutsceneDouble::Stand(const FVector& Place, const float Yaw)
{
    SetActorLocationAndRotation(Place, FRotator(0.f, Yaw, 0.f));
}

void AHouseCutsceneDouble::Perform(UAnimSequence* Anim, const bool bLoop, const float BlendSeconds, const double StartTime)
{
    UHouseStageAnim* Acting = Puppet.Anim.Get();
    if (Acting && Anim && Acting->GetPlaying() != Anim)
    {
        Acting->Play(Anim, bLoop, BlendSeconds, StartTime);
    }
}

void AHouseCutsceneDouble::UpdateEmote(UAnimSequence* Idle)
{
    const AHousePlayerState* State = Cast<AHousePlayerState>(Player.Get());
    if (State && State->EmoteEvent.Sequence != SeenEmote)
    {
        SeenEmote = State->EmoteEvent.Sequence;
        UAnimSequence* Emote = State->HasFreshEmote() && Role.IsValid() ? Role->GetEmoteAnim(State->EmoteEvent.Emote) : nullptr;
        if (Emote && Puppet.Anim.IsValid())
        {
            Puppet.Anim->Play(Emote, false);
            bEmoting = true;
        }
    }
    if (bEmoting && Puppet.Anim.IsValid() && Puppet.Anim->IsFinished())
    {
        bEmoting = false;
    }
    if (!bEmoting)
    {
        Perform(Idle);
    }
}

void AHouseCutsceneDouble::Say(const EHouseVoiceEvent Event)
{
    Voice->Speak(Event, static_cast<uint8>(FMath::RandHelper(256)));
}

FVector AHouseCutsceneDouble::GetHead() const
{
    static const FName Head(TEXT("head"));
    const USkeletalMeshComponent* Body = Puppet.Body.Get();
    return Body && Body->DoesSocketExist(Head) ? Body->GetSocketLocation(Head) : GetActorLocation() + FVector(0, 0, GetMouthHeight());
}

bool AHouseCutsceneDouble::IsLocalSpeaker() const
{
    const APlayerController* Person = Player.IsValid() ? Player->GetPlayerController() : nullptr;
    return Person && Person->IsLocalController();
}

bool AHouseCutsceneDouble::WantsBabyVoice() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return !bMom && State && State->bBabyVoicePitch;
}

void AHouseCutsceneDouble::UpdateMicrophone()
{
    APlayerState* Who = Player.Get();
    if (!Who || !Who->GetUniqueId().IsValid())
    {
        return;
    }
    if (!Talker)
    {
        Talker = NewObject<UHouseTalker>(this);
        Talker->RegisterComponent();
        Talker->Configure(Feet, EHouseVoice::Open);
        // Everybody is in the same shot, however far the camera stands off.
        Talker->Settings.AttenuationSettings->Attenuation.AttenuationShapeExtents = FVector(2500, 0, 0);
    }
    // On a client the real body may outlast the start of the cutscene by a moment, and takes the voice along as it goes.
    if (UVOIPStatics::GetVOIPTalkerForPlayer(Who->GetUniqueId()) != Talker)
    {
        Talker->RegisterWithPlayerState(Who);
    }
}

void AHouseCutsceneDouble::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateMicrophone();
    float Level = 0.f;
    if (Talker)
    {
        if (Talker->IsBabyVoice() != WantsBabyVoice())
        {
            Talker->SetBabyVoice(WantsBabyVoice());
        }
        Level = Talker->UpdateLevel(Player.Get(), IsLocalSpeaker());
    }
    Voice->Update();
    HeadBob.Update(Level, Voice->GetLevel(), DeltaSeconds);
    Mark->SetRelativeLocation(FVector(0, 0, HeadBob.GetLift()));
}

void AHouseCutsceneDouble::ApplyHeadBob()
{
    if (USkeletalMeshComponent* Body = Puppet.Body.Get())
    {
        HeadBob.Apply(*Body, GetActorRightVector(), GetActorForwardVector(), Gesture);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Set and cast
// ---------------------------------------------------------------------------------------------------------------

AHouseCutsceneStage::AHouseCutsceneStage()
{
    PrimaryActorTick.bStartWithTickEnabled = false;
    Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
    Lens->SetupAttachment(Root);
    Lens->SetUsingAbsoluteLocation(true);
    Lens->SetUsingAbsoluteRotation(true);
    Lens->bConstrainAspectRatio = false;
    Lens->bOverrideAspectRatioAxisConstraint = true;
    Lens->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);

    static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAsset(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> BounceAsset(TEXT("/Game/House/Animation/Stage/A_Stage_KidBounce"));
    RunAnim = RunAsset.Object;
    BounceAnim = BounceAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> SlamAsset(TEXT("/Game/House/Audio/Cutscene/S_Cin_GateSlam"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SqueakAsset(TEXT("/Game/House/Audio/Mischief/SC_Squeak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BoingAsset(TEXT("/Game/House/Audio/Yard/SC_Boing"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CatchAsset(TEXT("/Game/Free_Sounds_Pack/cue/Punch_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PopAsset(TEXT("/Game/House/Audio/Interface/SC_UiPop"));
    SlamSound = SlamAsset.Object;
    SqueakSound = SqueakAsset.Object;
    BounceSound = BoingAsset.Object;
    CatchSound = CatchAsset.Object;
    PopSound = PopAsset.Object;
}

AHouseCutsceneStage* AHouseCutsceneStage::Open(const TSubclassOf<AHouseCutsceneStage> Kind, UWorld& World, const FHouseRound& Round, const EHouseMatchMode Mode)
{
    const AGameStateBase* Game = World.GetGameState();
    const AHouseGameMode* Rules = Game ? Game->GetDefaultGameMode<AHouseGameMode>() : nullptr;
    const AHouseSeeker* Mom = Rules ? Cast<AHouseSeeker>(Rules->SeekerClass.GetDefaultObject()) : nullptr;
    const AHouseHider* Kid = Rules ? Cast<AHouseHider>(Rules->HiderClass.GetDefaultObject()) : nullptr;
    AHouseCutsceneStage* Stage = Mom && Kid ? World.SpawnActorDeferred<AHouseCutsceneStage>(Kind, FTransform::Identity, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
    if (!Stage)
    {
        return nullptr;
    }
    Stage->SetFlags(RF_Transient);
    Stage->MomRole = Mom;
    Stage->KidRole = Kid;
    Stage->Dice.Initialize(Round.RoundNumber * 7919 + 17);
    Stage->FinishSpawning(FTransform::Identity);
    Stage->CastRoster(Round);
    Stage->BuildSet(Round, Mode);
    Stage->Cues.StableSort([](const FCue& A, const FCue& B) { return A.At < B.At; });
    return Stage;
}

void AHouseCutsceneStage::CastRoster(const FHouseRound& Round)
{
    // By player id, so everybody gets the same place on every machine.
    TArray<FHousePlayerSummary> Roster = Round.RosterSummary;
    Roster.Sort([](const FHousePlayerSummary& A, const FHousePlayerSummary& B) { return A.PlayerId < B.PlayerId; });
    for (const FHousePlayerSummary& Row : Roster)
    {
        if (Row.Role == EHouseRole::Seeker && !Row.bTattletale) { Seekers.Add(&AddDouble(true, INDEX_NONE, Row.PlayerId)); }
        else if (Row.Role == EHouseRole::Hider) { Kids.Add(&AddDouble(false, Row.ColorIndex, Row.PlayerId)); }
    }
    if (Seekers.IsEmpty())
    {
        // She has left, but there is no cutscene without a Mom.
        Seekers.Add(&AddDouble(true, INDEX_NONE, INDEX_NONE));
    }
    for (const FHousePlayerSummary& Row : Roster)
    {
        if (Row.bTattletale) { Seekers.Add(&AddDouble(false, Row.ColorIndex, Row.PlayerId)); }
    }
}

AHouseCutsceneDouble& AHouseCutsceneStage::AddDouble(const bool bMomBody, const int32 Color, const int32 PlayerId)
{
    APlayerState* Who = nullptr;
    for (APlayerState* Each : GetWorld()->GetGameState()->PlayerArray)
    {
        if (Each && Each->GetPlayerId() == PlayerId) { Who = Each; }
    }
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.ObjectFlags |= RF_Transient;
    AHouseCutsceneDouble* Double = GetWorld()->SpawnActor<AHouseCutsceneDouble>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
    Double->Dress(*this, bMomBody, Color, Who);
    Double->SetActorScale3D(FVector(bMomBody ? 1.f : KidSize));
    Double->SetActorHiddenInGame(true);
    return *Double;
}

void AHouseCutsceneStage::EndPlay(const EEndPlayReason::Type Reason)
{
    for (const TArray<TObjectPtr<AHouseCutsceneDouble>>& Side : {Kids, Seekers})
    {
        for (AHouseCutsceneDouble* Double : Side)
        {
            if (IsValid(Double)) { Double->Destroy(); }
        }
    }
    Kids.Reset();
    Seekers.Reset();
    Super::EndPlay(Reason);
}

int32 AHouseCutsceneStage::CountEmoting() const
{
    const auto IsEmoting = [](const AHouseCutsceneDouble* Double) { return Double->IsEmoting(); };
    return Algo::CountIf(Kids, IsEmoting) + Algo::CountIf(Seekers, IsEmoting);
}

void AHouseCutsceneStage::BuildLook()
{
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("LobbyCamera")))
        {
            // The same golden evening as the lobby.
            Lens->PostProcessSettings = It->GetCameraComponent()->PostProcessSettings;
            break;
        }
    }
    Lens->PostProcessBlendWeight = 1.f;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
    Lens->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
    FillPools(56, 120);
    BuildSlipper();
}

USceneComponent& AHouseCutsceneStage::Toss(const FVector& From, const FVector& Velocity, const double Start, const float Floor, const float Life)
{
    FToy& Toy = Toys.AddDefaulted_GetRef();
    USceneComponent* Handle = AddMark(*Root, From);
    Toy.Mark = Handle;
    Toy.From = From;
    Toy.Velocity = Velocity;
    Toy.Spin = FRotator(Dice.FRandRange(-420, 420), Dice.FRandRange(-420, 420), Dice.FRandRange(-420, 420));
    Toy.Start = Start;
    Toy.Floor = Floor;
    Toy.Life = Life;
    return *Handle;
}

void AHouseCutsceneStage::BuildPillow(USceneComponent& Mark, const FLinearColor& Color)
{
    const FLinearColor Piping(0.85f, 0.72f, 0.52f);
    AddPart(*this, Mark, SphereMesh, FVector::ZeroVector, FVector(66, 66, 26), Color, 0.05f);
    AddPart(*this, Mark, CubeMesh, FVector::ZeroVector, FVector(54, 54, 14), Color, 0.05f);
    for (const FVector2D& Corner : {FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1)})
    {
        AddPart(*this, Mark, SphereMesh, FVector(Corner.X * 28, Corner.Y * 28, 0), FVector(10), Piping, 0.05f);
    }
}

void AHouseCutsceneStage::BuildStar(USceneComponent& Mark, const FLinearColor& Color)
{
    for (int32 Point = 0; Point < 5; ++Point)
    {
        const FRotator Turn(0.f, 72.f * Point, 0.f);
        AddPart(*this, Mark, CubeMesh, Turn.RotateVector(FVector(6, 0, 0)), FVector(17, 7, 4), Color, 1.2f, Turn);
    }
    AddPart(*this, Mark, SphereMesh, FVector::ZeroVector, FVector(12, 12, 6), Color, 1.2f);
}

void AHouseCutsceneStage::BuildBrick(USceneComponent& Mark, const FLinearColor& Color)
{
    AddPart(*this, Mark, CubeMesh, FVector::ZeroVector, FVector(28, 15, 11), Color, 0.12f);
    for (const FVector2D& Stud : {FVector2D(-9, -3.6), FVector2D(0, -3.6), FVector2D(9, -3.6), FVector2D(-9, 3.6), FVector2D(0, 3.6), FVector2D(9, 3.6)})
    {
        AddPart(*this, Mark, CylinderMesh, FVector(Stud.X, Stud.Y, 6.5f), FVector(5, 5, 3), Color, 0.12f);
    }
}

void AHouseCutsceneStage::BuildPlushie(USceneComponent& Mark, const FLinearColor& Color)
{
    const FLinearColor Belly(0.85f, 0.72f, 0.52f), Ink(0.012f, 0.006f, 0.016f);
    AddPart(*this, Mark, SphereMesh, FVector(0, 0, -8), FVector(26, 24, 30), Color, 0.06f);
    AddPart(*this, Mark, SphereMesh, FVector(9, 0, -9), FVector(13, 15, 18), Belly, 0.06f);
    AddPart(*this, Mark, SphereMesh, FVector(2, 0, 15), FVector(24), Color, 0.06f);
    for (const float Side : {-1.f, 1.f})
    {
        AddPart(*this, Mark, SphereMesh, FVector(1, Side * 9, 26), FVector(9), Color, 0.06f);
        AddPart(*this, Mark, SphereMesh, FVector(12, Side * 5, 18), FVector(4), Ink);
        AddPart(*this, Mark, SphereMesh, FVector(3, Side * 14, -4), FVector(9, 14, 9), Color, 0.06f);
        AddPart(*this, Mark, SphereMesh, FVector(6, Side * 8, -22), FVector(14, 10, 10), Color, 0.06f);
    }
}

void AHouseCutsceneStage::BuildJar(USceneComponent& Mark)
{
    const FLinearColor Gold(1.f, 0.55f, 0.04f), Pale(1.f, 0.82f, 0.36f), Dough(0.45f, 0.18f, 0.04f);
    AddPart(*this, Mark, CylinderMesh, FVector(0, 0, 3), FVector(46, 46, 6), Gold, 0.35f);
    AddPart(*this, Mark, SphereMesh, FVector(0, 0, 29), FVector(62, 62, 56), Gold, 0.35f);
    AddPart(*this, Mark, CylinderMesh, FVector(0, 0, 53), FVector(44, 44, 8), Pale, 0.4f);
    AddPart(*this, Mark, SphereMesh, FVector(0, 0, 60), FVector(17), Pale, 0.4f);
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const FRotator Face(90.f, 90.f * Side, 0.f);
        AddPart(*this, Mark, CylinderMesh, FRotator(0.f, 90.f * Side, 0.f).RotateVector(FVector(30, 0, 29)), FVector(28, 28, 4), Dough, 0.2f, Face);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The show
// ---------------------------------------------------------------------------------------------------------------

void AHouseCutsceneStage::Advance(const double Time, const float DeltaSeconds)
{
    if (const int32 Next = FindShot(Time); Next != ShotIndex)
    {
        ShotIndex = Next;
        TossIndex = INDEX_NONE;
        if (const APlayerController* Local = GEngine->GetFirstLocalPlayerController(GetWorld()); Local && Local->PlayerCameraManager)
        {
            // No motion blur or ghosting from the last shot.
            Local->PlayerCameraManager->SetGameCameraCutThisFrame();
        }
        EnterShot();
    }
    while (Cues.IsValidIndex(NextCue) && Cues[NextCue].At <= Time)
    {
        // Late arrivals and skips jump over cues; only what has just come up is performed.
        const FCue& Cue = Cues[NextCue++];
        if (Time - Cue.At < 0.3) { Cue.Do(); }
    }
    Perform(Time);
    UpdateToys(Time);
    UpdateBits(DeltaSeconds);
    PointLens(GetView(Time));
}

float HouseCutscene::Widen(const UWorld& World, const float FieldOfView)
{
    FVector2D Screen(16.0, 9.0);
    if (const UGameViewportClient* Viewport = World.GetGameViewport()) { Viewport->GetViewportSize(Screen); }
    const double Wider = FMath::Max(1.0, Screen.X * 9.0 / FMath::Max(1.0, Screen.Y * 16.0));
    return static_cast<float>(2.0 * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5)) * Wider)));
}

void AHouseCutsceneStage::PointLens(const FView& View)
{
    Lens->SetWorldLocationAndRotation(View.From, (View.At - View.From).Rotation());
    Lens->SetFieldOfView(HouseCutscene::Widen(*GetWorld(), View.Fov));
    Lens->PostProcessSettings.DepthOfFieldFstop = View.Fstop;
    Lens->PostProcessSettings.DepthOfFieldFocalDistance = FMath::Max(60.f, View.Focus);
}

void AHouseCutsceneStage::CarrySlipper(const AHouseCutsceneDouble& Mom)
{
    const FHousePuppet& Puppet = Mom.GetPuppet();
    if (!Puppet.Body.IsValid() || !Puppet.Anim.IsValid())
    {
        return;
    }
    const FTransform Hand = GetSlipperGrip(*Puppet.Body, Mom.GetActorForwardVector(), 1.f);
    const double Acting = Puppet.Anim->GetPlaying() == MomWaitAnim ? Puppet.Anim->GetTime() : -1.0;
    int32 InAir = INDEX_NONE;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(HouseStageShow::Tosses); ++Index)
    {
        if (Acting >= HouseStageShow::Tosses[Index].Start && Acting < HouseStageShow::Tosses[Index].End) { InAir = Index; }
    }
    if (InAir != TossIndex)
    {
        TossIndex = InAir;
        TossFrom = Hand;
    }
    if (InAir == INDEX_NONE)
    {
        Slipper->SetWorldTransform(Hand);
        return;
    }
    const HouseStageShow::FWindow& Window = HouseStageShow::Tosses[InAir];
    const double Seconds = Window.End - Window.Start;
    Slipper->SetWorldTransform(GetSlipperToss(TossFrom, Hand, (Acting - Window.Start) / Seconds, Seconds, 2.0));
}

void AHouseCutsceneStage::UpdateToys(const double Time)
{
    constexpr double Gravity = 620.0;
    for (const FToy& Toy : Toys)
    {
        USceneComponent* Handle = Toy.Mark.Get();
        const double Age = Time - Toy.Start;
        const bool bShown = Handle && Age >= 0.0 && Age < Toy.Life;
        if (!Handle)
        {
            continue;
        }
        Handle->SetVisibility(bShown, true);
        if (!bShown)
        {
            continue;
        }
        // Down to the floor, and there it lies.
        const double Rise = Toy.Velocity.Z, Drop = Toy.From.Z - Toy.Floor;
        const double Landed = (Rise + FMath::Sqrt(FMath::Max(0.0, Rise * Rise + 2.0 * Gravity * Drop))) / Gravity;
        const double Flight = FMath::Min(Age, Landed);
        const FVector Place = Toy.From + Toy.Velocity * Flight - FVector(0, 0, 0.5 * Gravity * Flight * Flight);
        const float Size = static_cast<float>(FMath::Min(1.0, Age * 9.0) * (Toy.Life < 5.f ? FMath::Min(1.0, (Toy.Life - Age) * 4.0) : 1.0));
        Handle->SetWorldLocationAndRotation(Place, Age < Landed ? Toy.Spin * static_cast<float>(Flight) : FRotator(0.f, Toy.Spin.Yaw * static_cast<float>(Landed), 0.f));
        Handle->SetWorldScale3D(FVector(FMath::Max(0.01f, Size)));
    }
}
