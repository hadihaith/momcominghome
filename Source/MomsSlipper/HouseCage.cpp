#include "HouseCage.h"
#include "HouseSenses.h"
#include "HouseBots.h"
#include "HouseAchievements.h"
#include "HouseWorldRegistry.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHighlightCapture.h"
#include "HouseMischief.h"
#include "HousePlayerState.h"
#include "HousePlaypenToy.h"
#include "HouseRulesConfig.h"
#include "HouseSeeker.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FVector LockPosition(160, 0, 93);
    const TCHAR* const NoteLabels[] = { TEXT("1  MOON"), TEXT("2  STAR"), TEXT("3  CLOUD") };
    const FLinearColor NoteColors[] = {
        { 0.48f, 0.56f, 1.00f },
        { 1.00f, 0.80f, 0.25f },
        { 0.32f, 0.86f, 0.98f }
    };
    const FLinearColor WrongFlashColor(1.0f, 0.14f, 0.18f);
    const FLinearColor GoldFlashColor(1.0f, 0.84f, 0.28f);
    const FVector SeatFloors[] = {
        { -100, -64, 0 }, { -100, 64, 0 }, { 0, -64, 0 }, { 0, 64, 0 },
        { 100, -64, 0 }, { 100, 64, 0 }, { -50, 0, 0 }
    };
    constexpr int32 BurstParticleCount = 12;
    constexpr float BurstDurationSeconds = 1.35f;
    constexpr float MomAlertDurationSeconds = 3.2f;
}

AHouseCage::AHouseCage()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetDormancy(DORM_DormantAll);
    SetNetUpdateFrequency(20.f);
    SetMinNetUpdateFrequency(2.f);
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickInterval = 0.f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    GateVisual = CreateDefaultSubobject<USceneComponent>(TEXT("Gate"));
    GateVisual->SetupAttachment(RootComponent);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mint(TEXT("/Game/House/Materials/Finishes/MI_MintWood"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wood(TEXT("/Game/House/Materials/Finishes/MI_TurnedWood"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ink(TEXT("/Game/House/Materials/Finishes/MI_Slate"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pink(TEXT("/Game/House/Materials/Finishes/MI_Felt"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ButtonMaterial(TEXT("/Game/House/Materials/M_SkinSolid"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Chime(TEXT("/Game/Free_Sounds_Pack/cue/Interface_3-3_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Wrong(TEXT("/Game/Free_Sounds_Pack/cue/Cash_Register_1-2_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Unlock(TEXT("/Game/Free_Sounds_Pack/cue/Magical_Interface_5-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Celebrate(TEXT("/Game/Free_Sounds_Pack/cue/Special_Collectible_26-1_Cue"));
    NoteSound = Chime.Object;
    WrongSound = Wrong.Object;
    UnlockSound = Unlock.Object;
    CelebrationSound = Celebrate.Object;

    auto Piece = [this](FName Name, USceneComponent* Parent, UStaticMesh* Shape, UMaterialInterface* Material,
        const FVector& Center, const FVector& Size)
    {
        UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Component->SetupAttachment(Parent);
        Component->SetStaticMesh(Shape);
        Component->SetMaterial(0, Material);
        Component->SetRelativeLocation(Center);
        Component->SetRelativeScale3D(Size / 100.0);
        Component->SetCollisionProfileName(TEXT("NoCollision"));
        return Component;
    };
    auto Barrier = [this](FName Name, const FVector& Center, const FVector& Extent)
    {
        UBoxComponent* Component = CreateDefaultSubobject<UBoxComponent>(Name);
        Component->SetupAttachment(RootComponent);
        Component->SetRelativeLocation(Center);
        Component->InitBoxExtent(Extent);
        Component->SetCollisionProfileName(TEXT("BlockAll"));
        Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        Component->SetGenerateOverlapEvents(false);
    };

    Piece(TEXT("Mat"), RootComponent, Cube.Object, Wood.Object, {0, 0, -2}, {300, 236, 8});
    Piece(TEXT("PlayMat"), RootComponent, Cube.Object, Pink.Object, {0, 0, 0}, {261, 202, 4});
    constexpr double Top = HousePlaypenGeometry::RailTop;
    Barrier(TEXT("FrontBarrier"), {150, 0, Top / 2}, {5, 118, Top / 2});
    Barrier(TEXT("BackBarrier"), {-150, 0, Top / 2}, {5, 118, Top / 2});
    Barrier(TEXT("LeftBarrier"), {0, -112, Top / 2}, {150, 5, Top / 2});
    Barrier(TEXT("RightBarrier"), {0, 112, Top / 2}, {150, 5, Top / 2});
    Barrier(TEXT("LidBarrier"), {0, 0, Top + 5}, {155, 117, 5});

    for (int32 Side : {-1, 1})
    {
        const float Y = Side * 112.f;
        for (int32 Height : {9, 156})
        {
            Piece(FName(*FString::Printf(TEXT("SideRail%d_%d"), Side, Height)), RootComponent, Cube.Object,
                Mint.Object, {0, Y, Height == 9 ? 9.0 : Top - 12}, {312, 12, 14});
        }
        for (int32 Index = -5; Index <= 5; ++Index)
        {
            Piece(FName(*FString::Printf(TEXT("SideSpindle%d_%d"), Side, Index)), RootComponent, Cylinder.Object,
                Wood.Object, {Index * 29.0, Y, Top / 2}, {7, 7, Top - 20});
        }
    }
    for (int32 Side : {-1, 1})
    {
        USceneComponent* Parent = Side > 0 ? GateVisual.Get() : RootComponent.Get();
        for (int32 Height : {9, 156})
        {
            Piece(FName(*FString::Printf(TEXT("EndRail%d_%d"), Side, Height)), Parent, Cube.Object,
                Mint.Object, {Side * 150.0, 0, Height == 9 ? 9.0 : Top - 12}, {12, 230, 14});
        }
        for (int32 Index = -4; Index <= 4; ++Index)
        {
            Piece(FName(*FString::Printf(TEXT("EndSpindle%d_%d"), Side, Index)), Parent, Cylinder.Object,
                Wood.Object, {Side * 150.0, Index * 27.0, Top / 2}, {7, 7, Top - 20});
        }
        Piece(FName(*FString::Printf(TEXT("TopSlat%d"), Side)), RootComponent, Cube.Object, Mint.Object,
            {0, Side * 112.0, Top - 4}, {312, 10, 8});
    }
    Piece(TEXT("LockPlate"), GateVisual, Cube.Object, Ink.Object, {155, 0, 95}, {8, 99, 54});
    NoteButtons.Add(Piece(TEXT("MoonButton"), GateVisual, Cube.Object, ButtonMaterial.Object, {161, -31, 92}, {7, 20, 15}));
    NoteButtons.Add(Piece(TEXT("StarButton"), GateVisual, Cube.Object, ButtonMaterial.Object, {161, 0, 92}, {7, 20, 15}));
    NoteButtons.Add(Piece(TEXT("CloudButton"), GateVisual, Cube.Object, ButtonMaterial.Object, {161, 31, 92}, {7, 20, 15}));

    for (int32 Index = 0; Index < HousePlaypenTiming::MaxCues; ++Index)
    {
        UStaticMeshComponent* Pip = Piece(FName(*FString::Printf(TEXT("ProgressPip%d"), Index)), GateVisual,
            Cube.Object, ButtonMaterial.Object, {160, 0, 75}, {5, 9, 4});
        Pip->SetCastShadow(false);
        ProgressPips.Add(Pip);
    }

    for (int32 Index = 0; Index < BurstParticleCount; ++Index)
    {
        UStaticMeshComponent* Particle = Piece(FName(*FString::Printf(TEXT("BurstParticle%d"), Index)), RootComponent,
            (Index % 2 == 0) ? Cube.Object : Sphere.Object, ButtonMaterial.Object, LockPosition, {5, 5, 5});
        Particle->SetCastShadow(false);
        Particle->SetVisibility(false);
        BurstParticles.Add(Particle);
    }
}

void AHouseCage::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    if (GetNetMode() != NM_DedicatedServer)
    {
        for (UStaticMeshComponent* Button : NoteButtons)
        {
            NoteMaterials.Add(Button->CreateDynamicMaterialInstance(0));
        }
        for (UStaticMeshComponent* Pip : ProgressPips)
        {
            PipMaterials.Add(Pip->CreateDynamicMaterialInstance(0));
        }
        for (int32 Index = 0; Index < BurstParticles.Num(); ++Index)
        {
            if (UMaterialInstanceDynamic* Mat = BurstParticles[Index]->CreateDynamicMaterialInstance(0))
            {
                const FLinearColor Palette[] = { NoteColors[0], NoteColors[1], NoteColors[2], FLinearColor(1.f, .44f, .66f) };
                Mat->SetVectorParameterValue(TEXT("Color"), Palette[Index % UE_ARRAY_COUNT(Palette)]);
                Mat->SetScalarParameterValue(TEXT("Roughness"), 0.35f);
            }
        }
        if (!LockAttenuation)
        {
            LockAttenuation = NewObject<USoundAttenuation>(this);
            LockAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
            LockAttenuation->Attenuation.AttenuationShapeExtents = FVector(180.f, 0.f, 0.f);
            LockAttenuation->Attenuation.FalloffDistance = 1800.f;
        }
        if (!AlarmAttenuation)
        {
            AlarmAttenuation = NewObject<USoundAttenuation>(this);
            AlarmAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
            AlarmAttenuation->Attenuation.AttenuationShapeExtents = FVector(320.f, 0.f, 0.f);
            AlarmAttenuation->Attenuation.FalloffDistance = 3000.f;
        }
    }
    ApplyLockState();
}

void AHouseCage::EndPlay(EEndPlayReason::Type Reason)
{
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

double AHouseCage::ServerNow() const
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

double AHouseCage::ClientLocalNow() const
{
    return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

FVector AHouseCage::GetLockWorldLocation() const
{
    return GetActorTransform().TransformPosition(LockPosition);
}

bool AHouseCage::CanReach(const AActor& Player, bool bMaintaining) const
{
    const FTransform Transform = GetActorTransform();
    const FVector Local = Transform.InverseTransformPosition(Player.GetActorLocation());
    if (Local.X < 155.0 && FMath::Abs(Local.Y) < 116.0)
    {
        return false;
    }
    const double MinX = bMaintaining ? 80.0 : 115.0;
    const double MaxDist2D = bMaintaining ? 340.0 : 265.0;
    if (Local.X < MinX || FMath::Abs(Local.Z - 50.0) > 150.0)
    {
        return false;
    }
    if (FVector2D::DistSquared(FVector2D(Local.X, Local.Y), FVector2D(LockPosition.X, LockPosition.Y)) > FMath::Square(MaxDist2D))
    {
        return false;
    }
    const FVector Eye = Player.GetActorLocation() + FVector(0.0, 0.0, 25.0);
    const FVector Lock = GetLockWorldLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCageReach), false, &Player);
    Query.AddIgnoredActor(this);
    // Only the house is in the way. A friend or a toy passing by takes nobody's hand off the lock, and kids cannot crowd Mom out.
    FCollisionResponseParams House;
    House.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    House.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
    House.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Ignore);
    return !GetWorld()->LineTraceTestByChannel(Eye, Lock, ECC_WorldStatic, Query, House);
}

AHouseCage* AHouseCage::FindReachable(const AActor& Player)
{
    if (!Player.GetWorld())
    {
        return nullptr;
    }
    for (AHouseCage* Cage : UHouseWorldRegistry::Get<AHouseCage>(Player.GetWorld()))
    {
        if (Cage->CanReach(Player, false))
        {
            return Cage;
        }
    }
    return nullptr;
}

AHouseCage* AHouseCage::FindActiveFor(const AHouseHider& Kid)
{
    if (!Kid.GetWorld())
    {
        return nullptr;
    }
    for (AHouseCage* Cage : UHouseWorldRegistry::Get<AHouseCage>(Kid.GetWorld()))
    {
        if (Cage->IsRescuer(Kid) &&
            (Cage->LockData.State == EPlaypenLockState::ShowingCues ||
             Cage->LockData.State == EPlaypenLockState::AwaitingInput ||
             Cage->LockData.State == EPlaypenLockState::CooldownPenalty))
        {
            return Cage;
        }
    }
    return nullptr;
}

AHouseCage* AHouseCage::FindAny(const UWorld* World)
{
    if (!World)
    {
        return nullptr;
    }
    const THouseActorList<AHouseCage> Cages = UHouseWorldRegistry::Get<AHouseCage>(World);
    return Cages.IsEmpty() ? nullptr : Cages[0];
}

int32 AHouseCage::GetPrisonerCount() const
{
    int32 Count = 0;
    if (!GetWorld())
    {
        return 0;
    }
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (Kid->Detention == EHouseDetention::Caged)
        {
            ++Count;
        }
    }
    return Count;
}

bool AHouseCage::HasPrisoner() const
{
    return GetPrisonerCount() > 0;
}

bool AHouseCage::IsRescuer(const AHouseHider& Kid) const
{
    return LockData.ActiveRescuerPlayerState && LockData.ActiveRescuerPlayerState == Kid.GetPlayerState();
}

AHouseHider* AHouseCage::GetActiveRescuer() const
{
    return LockData.ActiveRescuerPlayerState ? Cast<AHouseHider>(LockData.ActiveRescuerPlayerState->GetPawn()) : nullptr;
}

int8 AHouseCage::GetHighlightIndex() const
{
    if (LockData.State != EPlaypenLockState::ShowingCues || LockData.Sequence.IsEmpty())
    {
        return INDEX_NONE;
    }
    const double Elapsed = FMath::Max(0.0, ServerNow() - LockData.PhaseStartedAt);
    const int32 Index = FMath::FloorToInt32(Elapsed / HousePlaypenTiming::CueStepSeconds);
    return Index < LockData.Sequence.Num() && Elapsed - Index * HousePlaypenTiming::CueStepSeconds < HousePlaypenTiming::CueOnSeconds
        ? static_cast<int8>(Index) : INDEX_NONE;
}

void AHouseCage::PredictNote(const AHouseHider& Kid, const uint8 Note)
{
    const int32 Index = LockData.CurrentStepIndex + UnansweredPresses;
    if (HasAuthority() || !IsRescuer(Kid) || LockData.State != EPlaypenLockState::AwaitingInput || !LockData.Sequence.IsValidIndex(Index) || bLocalPressWrong)
    {
        return;
    }
    ++UnansweredPresses;
    LocalPressAt = ClientLocalNow();
    LocalPressNote = Note;
    bLocalPressWrong = Note != LockData.Sequence[Index];
    PlaySpatialChime(Note, true, bLocalPressWrong);
    UpdateTickState();
}

bool AHouseCage::IsSolver(const AHouseHider& Kid) const
{
    return IsRescuer(Kid) && LockData.State != EPlaypenLockState::Idle;
}

void AHouseCage::PoseGate(const FTransform* Pose)
{
    bGatePosed = Pose != nullptr;
    GateVisual->SetRelativeTransform(Pose ? *Pose : FTransform::Identity);
}

bool AHouseCage::HasActiveMomAlert(double LocalTime) const
{
    return LocalAlertAt > -50.0 && (LocalTime - LocalAlertAt) >= 0.0 && (LocalTime - LocalAlertAt) < MomAlertDurationSeconds;
}

bool AHouseCage::Deposit(AHouseSeeker& Mom)
{
    if (!HasAuthority() || !CanReach(Mom, false) || !IsValid(Mom.CarriedKid))
    {
        return false;
    }
    AHouseHider& Kid = *Mom.CarriedKid;
    const auto PutDown = [&](const FVector& Seat, const bool bShare)
    {
        const FVector SeatWorld = GetActorTransform().TransformPosition(Seat);
        if (!Kid.EnterCage(SeatWorld, GetActorTransform(), bShare))
        {
            return false;
        }
        Mom.AnimateSetDown(SeatWorld);
        HouseNews::Post(GetWorld(), EHouseNews::Caged, Kid.GetPlayerState());
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>()) { Mode->NotifyKidCaged(Kid); }
        return true;
    };
    for (const FVector& Seat : SeatFloors)
    {
        if (PutDown(Seat, false)) { return true; }
    }
    // Three kids in a row stand in the way of every seat. They have to budge up.
    return PutDown(FindRoomiestSeat(), true);
}

FVector AHouseCage::FindRoomiestSeat() const
{
    FVector Best = SeatFloors[0];
    double MostRoom = -1.0;
    for (const FVector& Seat : SeatFloors)
    {
        double Room = TNumericLimits<double>::Max();
        for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
        {
            if (Kid->Detention == EHouseDetention::Caged)
            {
                Room = FMath::Min(Room, FVector::DistSquared2D(GetActorTransform().InverseTransformPosition(Kid->GetActorLocation()), Seat));
            }
        }
        if (Room > MostRoom)
        {
            MostRoom = Room;
            Best = Seat;
        }
    }
    return Best;
}

void AHouseCage::StartNewSequence(double Time)
{
    const int32 Count = FMath::Min((GetPrisonerCount() >= 2 ? 4 : 3) + HouseRules::Get(GetWorld()).GetExtraCues(), HousePlaypenTiming::MaxCues);
    LockData.Sequence.SetNum(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        LockData.Sequence[Index] = static_cast<uint8>(FMath::RandRange(1, 3));
    }
    ++LockData.SequenceGenerationId;
    LockData.State = EPlaypenLockState::ShowingCues;
    LockData.CurrentStepIndex = 0;
    LockData.CurrentHighlightIndex = 0;
    LockData.PhaseStartedAt = Time;
    LockData.LockoutEndTime = 0.0;
    HouseBots::MakeNoise(*this, GetLockWorldLocation(), EHouseNoise::LockChime);
}

bool AHouseCage::StartPuzzle(AHouseHider& Kid)
{
    if (!HasAuthority() || !Kid.GetPlayerState() || !Kid.CanSolveCage() || !CanReach(Kid, false) || !HasPrisoner())
    {
        return false;
    }
    if (LockData.State == EPlaypenLockState::CooldownPenalty || LockData.State == EPlaypenLockState::UnlockedBurst)
    {
        return false;
    }
    if (LockData.State == EPlaypenLockState::ShowingCues || LockData.State == EPlaypenLockState::AwaitingInput)
    {
        return IsRescuer(Kid);
    }

    LockData.ActiveRescuerPlayerState = Kid.GetPlayerState();
    StartNewSequence(ServerNow());
    Kid.PlayLockPress();
    CommitLockState();
    return true;
}

bool AHouseCage::SubmitNote(AHouseHider& Kid, uint8 Note)
{
    if (!HasAuthority() || !IsRescuer(Kid))
    {
        return false;
    }
    if (!Kid.CanSolveCage() || !CanReach(Kid, true) || !HasPrisoner())
    {
        ResetPuzzle();
        return true;
    }
    if (Note < 1 || Note > 3)
    {
        return true;
    }

    const double Time = ServerNow();
    if (LockData.State == EPlaypenLockState::ShowingCues)
    {
        const double FinalCueOff = (LockData.Sequence.Num() - 1) * HousePlaypenTiming::CueStepSeconds +
            HousePlaypenTiming::CueOnSeconds;
        if (Time - LockData.PhaseStartedAt >= FinalCueOff)
        {
            LockData.State = EPlaypenLockState::AwaitingInput;
            LockData.CurrentHighlightIndex = INDEX_NONE;
            LockData.PhaseStartedAt = Time;
        }
        else
        {
            return true;
        }
    }

    if (LockData.State != EPlaypenLockState::AwaitingInput || !LockData.Sequence.IsValidIndex(LockData.CurrentStepIndex))
    {
        return true;
    }

    LockData.LastPressedNote = Note;
    LockData.PressedAt = Time;
    ++LockData.PressEventId;
    Kid.PlayLockPress();

    if (Note == LockData.Sequence[LockData.CurrentStepIndex])
    {
        LockData.LastPressResult = 1;
        ++LockData.CurrentStepIndex;
        if (LockData.CurrentStepIndex >= LockData.Sequence.Num())
        {
            ReleasePrisoners(&Kid);
        }
        else
        {
            CommitLockState();
        }
    }
    else
    {
        LockData.LastPressResult = 2;
        LockData.State = EPlaypenLockState::CooldownPenalty;
        LockData.CurrentStepIndex = 0;
        LockData.CurrentHighlightIndex = INDEX_NONE;
        LockData.PhaseStartedAt = Time;
        LockData.LockoutEndTime = Time + HousePlaypenTiming::WrongCooldownSeconds;
        LockData.AlertedAt = Time;
        ++LockData.AlertEventId;
        HouseBots::MakeNoise(*this, GetLockWorldLocation(), EHouseNoise::LockAlarm);
        CommitLockState();
    }
    return true;
}

void AHouseCage::CancelPuzzle(AHouseHider* ExpectedSolver)
{
    if (!HasAuthority())
    {
        return;
    }
    if (ExpectedSolver && !IsRescuer(*ExpectedSolver))
    {
        return;
    }
    if (LockData.State == EPlaypenLockState::CooldownPenalty)
    {
        LockData.ActiveRescuerPlayerState = nullptr;
        CommitLockState();
    }
    else if (LockData.State == EPlaypenLockState::ShowingCues || LockData.State == EPlaypenLockState::AwaitingInput)
    {
        ResetPuzzle();
    }
}

void AHouseCage::ResetForNewRound()
{
    if (!HasAuthority())
    {
        return;
    }
    GateOpenedAt = 0.0;
    ResetPuzzle();
    for (AHousePlaypenToyProjectile* Toy : Toys)
    {
        if (IsValid(Toy)) { Toy->PutAway(); }
    }
}

void AHouseCage::TossToy(AHouseHider& Kid, const FVector& Way, const uint8 TossId, const double ThrownAt)
{
    if (!HasAuthority())
    {
        return;
    }
    Toys.SetNum(HousePlaypenToyTuning::MaxActiveToys);
    TObjectPtr<AHousePlaypenToyProjectile>& Toy = Toys[NextToy];
    if (!IsValid(Toy))
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Toy = GetWorld()->SpawnActor<AHousePlaypenToyProjectile>(Kid.GetActorLocation(), FRotator::ZeroRotator, Spawn);
    }
    if (Toy)
    {
        NextToy = (NextToy + 1) % Toys.Num();
        Toy->Toss(Kid, Way, TossId, ThrownAt);
    }
}

void AHouseCage::ForceSequenceForTest(const TArray<uint8>& CustomSequence)
{
    if (!HasAuthority() || CustomSequence.IsEmpty())
    {
        return;
    }
    LockData.Sequence = CustomSequence;
    ++LockData.SequenceGenerationId;
    LockData.State = EPlaypenLockState::ShowingCues;
    LockData.CurrentStepIndex = 0;
    LockData.CurrentHighlightIndex = 0;
    LockData.PhaseStartedAt = ServerNow();
    LockData.LockoutEndTime = 0.0;
    CommitLockState();
}

void AHouseCage::ReleasePrisoners(AHouseHider* Rescuer)
{
    TArray<FVector> Candidates;
    for (int32 Row = 0; Row < 5; ++Row)
    {
        for (int32 Seat : { 0, -1, 1, -2, 2 })
        {
            Candidates.Emplace(225.0 + Row * 58.0, Seat * 58.0, 0.0);
        }
    }
    for (double SideSign : { -1.0, 1.0 })
    {
        Candidates.Emplace(185.0, SideSign * 160.0, 0.0);
        Candidates.Emplace(120.0, SideSign * 165.0, 0.0);
    }

    auto TryFreeKid = [this](AHouseHider* Kid, const TArray<FVector>& LocalPoints, bool bIgnorePawns)
    {
        FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(HouseCageExitFloor), false, this);
        FloorQuery.AddIgnoredActor(Kid);
        for (const FVector& LocalPt : LocalPoints)
        {
            FVector Floor = GetActorTransform().TransformPosition(LocalPt);
            FHitResult Surface;
            if (GetWorld()->LineTraceSingleByChannel(Surface, Floor + FVector(0, 0, 32), Floor - FVector(0, 0, 48),
                    ECC_WorldStatic, FloorQuery) && !Surface.bStartPenetrating && Surface.ImpactNormal.Z >= .65)
            {
                Floor.Z = Surface.ImpactPoint.Z;
            }
            if (Kid->LeaveCage(Floor, bIgnorePawns))
            {
                return true;
            }
        }
        return false;
    };

    TArray<FVector> FallbackCandidates;
    for (int32 Seat : { 0, -1, 1, -2, 2 })
    {
        FallbackCandidates.Emplace(230.0, Seat * 58.0, 0.0);
    }

    int32 Released = 0;
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (Kid->Detention != EHouseDetention::Caged)
        {
            continue;
        }
        if (TryFreeKid(Kid, Candidates, false) || TryFreeKid(Kid, FallbackCandidates, true))
        {
            ++Released;
        }
    }

    const double Time = ServerNow();
    LockData.State = EPlaypenLockState::UnlockedBurst;
    LockData.ActiveRescuerPlayerState = nullptr;
    LockData.CurrentHighlightIndex = INDEX_NONE;
    LockData.PhaseStartedAt = Time;
    LockData.LockoutEndTime = 0.0;
    ++LockData.UnlockEventId;
    GateOpenedAt = Time;

    if (Released > 0)
    {
        const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
        const bool bRescuerLeft = Rescuer && FVector::DotProduct(Rescuer->GetActorLocation() - GetActorLocation(), GetActorRightVector()) > 0.0;
        const bool bBuzzer = Game && Game->Round.Phase == EHousePhase::Hunt && Game->Round.PhaseEndServerTime > 0.0 &&
            Game->Round.PhaseEndServerTime - Game->GetServerWorldTimeSeconds() <= HouseAchievements::BuzzerSeconds;
        // The open gate and the kids running out of it, from the side their rescuer does not stand on.
        UHouseHighlightCaptureSubsystem::Report(GetWorld(), bBuzzer ? EHouseHighlight::BuzzerJailbreak : EHouseHighlight::Jailbreak, Rescuer, nullptr,
            GetActorTransform().TransformPosition(FVector(150.0, 0.0, 70.0)), GetActorForwardVector().RotateAngleAxis(bRescuerLeft ? -40.0 : 40.0, FVector::UpVector));
        if (AHousePlayerState* RescuerPS = Rescuer ? Rescuer->GetPlayerState<AHousePlayerState>() : nullptr)
        {
            RescuerPS->KidsRescued += Released;
            RescuerPS->ForceNetUpdate();
            if (Released >= 2)
            {
                HouseAchievements::Award(RescuerPS, EHouseAchievement::ClutchRescue);
            }
            if (bBuzzer)
            {
                HouseAchievements::Award(RescuerPS, EHouseAchievement::BuzzerSave);
            }
        }
        HouseNews::Post(GetWorld(), EHouseNews::Jailbreak, Rescuer ? Rescuer->GetPlayerState() : nullptr, Released);
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            Mode->UpdateCageScore();
        }
    }
    CommitLockState();
}

void AHouseCage::ResetPuzzle()
{
    LockData.State = EPlaypenLockState::Idle;
    LockData.ActiveRescuerPlayerState = nullptr;
    LockData.Sequence.Reset();
    LockData.CurrentStepIndex = 0;
    LockData.CurrentHighlightIndex = INDEX_NONE;
    LockData.PhaseStartedAt = -1.0;
    LockData.LockoutEndTime = 0.0;
    CommitLockState();
}

FString AHouseCage::PuzzlePrompt(const AHouseHider& Kid, double) const
{
    const double LocalTime = ClientLocalNow();
    if (LockData.State == EPlaypenLockState::Idle)
    {
        return TEXT("E  Pick Lullaby Lock");
    }
    if (LockData.State == EPlaypenLockState::CooldownPenalty)
    {
        const float Left = FMath::Max(0.f, HousePlaypenTiming::WrongCooldownSeconds - static_cast<float>(LocalTime - LocalPhaseAt));
        return FString::Printf(TEXT("Lock jammed!  %.1fs"), Left);
    }
    if (LockData.State == EPlaypenLockState::UnlockedBurst)
    {
        return TEXT("JAILBREAK!");
    }
    if (!IsRescuer(Kid))
    {
        return TEXT("Another baby is picking the lock");
    }
    if (LockData.State == EPlaypenLockState::ShowingCues)
    {
        if (const int8 Lit = GetHighlightIndex(); Lit != INDEX_NONE)
        {
            const uint8 Note = LockData.Sequence[Lit];
            return FString::Printf(TEXT("Watch %d/%d     %s"), Lit + 1, LockData.Sequence.Num(), NoteLabels[Note - 1]);
        }
        return TEXT("Watch carefully...");
    }
    const float Left = FMath::Max(0.f, HousePlaypenTiming::InputWindowSeconds - static_cast<float>(LocalTime - LocalPhaseAt));
    return FString::Printf(TEXT("Repeat now!  %d/%d   %ds"), LockData.CurrentStepIndex, LockData.Sequence.Num(), FMath::CeilToInt32(Left));
}

const FLinearColor& AHouseCage::NoteColor(int32 Index)
{
    return NoteColors[FMath::Clamp(Index, 0, UE_ARRAY_COUNT(NoteColors) - 1)];
}

FHouseLockVisual AHouseCage::LockVisual(double LocalTime) const
{
    FHouseLockVisual Visual;
    Visual.State = LockData.State;
    Visual.Progress = LockData.CurrentStepIndex;
    Visual.SequenceLength = static_cast<uint8>(FMath::Max(3, LockData.Sequence.Num()));
    const int8 Lit = GetHighlightIndex();
    Visual.CurrentHighlightIndex = Lit;

    const double PhaseAge = FMath::Max(0.0, LocalTime - LocalPhaseAt);
    if (LockData.State == EPlaypenLockState::AwaitingInput)
    {
        Visual.TimeRemaining = FMath::Max(0.f, HousePlaypenTiming::InputWindowSeconds - static_cast<float>(PhaseAge));
        Visual.TimeRatio = FMath::Clamp(Visual.TimeRemaining / HousePlaypenTiming::InputWindowSeconds, 0.f, 1.f);
    }
    else if (LockData.State == EPlaypenLockState::CooldownPenalty)
    {
        Visual.TimeRemaining = FMath::Max(0.f, HousePlaypenTiming::WrongCooldownSeconds - static_cast<float>(PhaseAge));
        Visual.TimeRatio = FMath::Clamp(Visual.TimeRemaining / HousePlaypenTiming::WrongCooldownSeconds, 0.f, 1.f);
        Visual.bWrong = true;
    }
    else if (LockData.State == EPlaypenLockState::ShowingCues)
    {
        const float TotalCue = static_cast<float>(Visual.SequenceLength) * HousePlaypenTiming::CueStepSeconds;
        Visual.TimeRemaining = FMath::Max(0.f, TotalCue - static_cast<float>(PhaseAge));
        Visual.TimeRatio = TotalCue > 0.f ? FMath::Clamp(static_cast<float>(PhaseAge) / TotalCue, 0.f, 1.f) : 0.f;
    }

    const double PressAge = LocalTime - LocalPressAt;
    const double PressDuration = bLocalPressWrong ? 0.55 : 0.32;
    if (LocalPressNote != 0 && PressAge >= 0.0 && PressAge < PressDuration)
    {
        Visual.ActiveNote = LocalPressNote;
        Visual.Pulse = 1.f - FMath::SmoothStep(0.f, 1.f, static_cast<float>(PressAge / PressDuration));
        Visual.bWrong = bLocalPressWrong || LockData.State == EPlaypenLockState::CooldownPenalty;
        if (bLocalPressWrong)
        {
            Visual.ShakeOffset = FMath::Sin(static_cast<float>(PressAge) * 48.f) * Visual.Pulse;
        }
        return Visual;
    }

    if (Lit != INDEX_NONE)
    {
        Visual.ActiveNote = LockData.Sequence[Lit];
        Visual.bShowingCue = true;
        const double CueAge = FMath::Max(0.0, LocalTime - LocalCueAt);
        Visual.Pulse = static_cast<float>(FMath::SmoothStep(0.0, 0.05, CueAge) *
            (1.0 - FMath::SmoothStep(static_cast<double>(HousePlaypenTiming::CueOnSeconds - 0.13f),
                static_cast<double>(HousePlaypenTiming::CueOnSeconds), CueAge)));
    }
    return Visual;
}

void AHouseCage::PlaySpatialChime(uint8 Note, bool bLocalSolver, bool bWrong) const
{
    if (GetNetMode() == NM_DedicatedServer || !GetWorld())
    {
        return;
    }
    static constexpr float Pitches[] = { 0.78f, 1.05f, 1.35f };
    if (bWrong)
    {
        const FVector LockLoc = GetLockWorldLocation();
        if (WrongSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, WrongSound, LockLoc, 1.0f, 0.72f, 0.f, AlarmAttenuation);
            FHouseSoundCues::Report(*this, EHouseSoundCue::Chime, LockLoc, 1.f, AlarmAttenuation);
        }
        if (NoteSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, NoteSound, LockLoc, 0.6f, 0.52f, 0.f, AlarmAttenuation);
        }
        return;
    }
    if (!NoteSound || Note < 1 || Note > 3)
    {
        return;
    }
    const float Pitch = Pitches[Note - 1];
    if (bLocalSolver)
    {
        UGameplayStatics::PlaySound2D(this, NoteSound, 0.62f, Pitch);
    }
    else
    {
        constexpr float Volume = 0.42f;
        UGameplayStatics::PlaySoundAtLocation(this, NoteSound, GetLockWorldLocation(), Volume, Pitch, 0.f, LockAttenuation);
        FHouseSoundCues::Report(*this, EHouseSoundCue::Chime, GetLockWorldLocation(), Volume, LockAttenuation);
    }
}

void AHouseCage::OnRep_LockData()
{
    ApplyLockState();
}

void AHouseCage::CommitLockState()
{
    LockData.CurrentHighlightIndex = GetHighlightIndex();
    const int32 Prompted = LockData.State == EPlaypenLockState::ShowingCues ? LockData.CurrentHighlightIndex
        : LockData.State == EPlaypenLockState::AwaitingInput ? LockData.CurrentStepIndex : INDEX_NONE;
    LockData.CurrentPromptKey = LockData.Sequence.IsValidIndex(Prompted) ? LockData.Sequence[Prompted] : 0;
    ApplyLockState();
    FlushCageNet();
}

void AHouseCage::UpdateCue()
{
    const int8 Lit = GetHighlightIndex();
    if (Lit == SeenHighlightIndex)
    {
        return;
    }
    SeenHighlightIndex = Lit;
    if (Lit != INDEX_NONE)
    {
        const AHouseHider* Rescuer = GetActiveRescuer();
        LocalCueAt = LocalPhaseAt + Lit * HousePlaypenTiming::CueStepSeconds;
        PlaySpatialChime(LockData.Sequence[Lit], Rescuer && Rescuer->IsPlayedHere(), false);
    }
}

void AHouseCage::ApplyLockState()
{
    const double LocalNow = ClientLocalNow();
    const AHouseHider* Rescuer = GetActiveRescuer();
    const bool bLocalSolver = Rescuer && Rescuer->IsPlayedHere();

    if (LockData.State != SeenState || LockData.SequenceGenerationId != SeenGenerationId)
    {
        SeenState = LockData.State;
        SeenGenerationId = LockData.SequenceGenerationId;
        // From when the server began it, not from when this machine heard.
        LocalPhaseAt = LocalNow - (LockData.PhaseStartedAt > 0.0 ? FMath::Clamp(ServerNow() - LockData.PhaseStartedAt, 0.0, 30.0) : 0.0);
        SeenHighlightIndex = INDEX_NONE;
        if (LockData.State == EPlaypenLockState::AwaitingInput)
        {
            bLocalPressWrong = false;
        }
        else if (LockData.PressEventId == SeenPressEventId)
        {
            UnansweredPresses = 0;
        }
    }
    UpdateCue();

    if (LockData.PressEventId != SeenPressEventId)
    {
        const int32 Pressed = LockData.PressEventId - SeenPressEventId;
        SeenPressEventId = LockData.PressEventId;
        const bool bShownAlready = bLocalSolver && UnansweredPresses >= Pressed;
        UnansweredPresses = FMath::Max(0, UnansweredPresses - Pressed);
        if (bShownAlready)
        {
            bLocalPressWrong = LockData.LastPressResult == 2;
        }
        else if (HouseMischief::IsFresh(GetWorld(), LockData.PressedAt))
        {
            LocalPressAt = LocalNow;
            LocalPressNote = LockData.LastPressedNote;
            bLocalPressWrong = (LockData.LastPressResult == 2);
            PlaySpatialChime(LocalPressNote, bLocalSolver, bLocalPressWrong);
        }
    }

    if (LockData.AlertEventId != SeenAlertEventId)
    {
        SeenAlertEventId = LockData.AlertEventId;
        if (HouseMischief::IsFresh(GetWorld(), LockData.AlertedAt))
        {
            LocalAlertAt = LocalNow;
        }
    }

    if (LockData.UnlockEventId != SeenUnlockEventId)
    {
        SeenUnlockEventId = LockData.UnlockEventId;
        if (HouseMischief::IsFresh(GetWorld(), GateOpenedAt))
        {
            LocalUnlockAt = LocalNow;
            if (GetNetMode() != NM_DedicatedServer)
            {
                const FVector LockLoc = GetLockWorldLocation();
                if (UnlockSound)
                {
                    UGameplayStatics::PlaySoundAtLocation(this, UnlockSound, LockLoc, 0.85f, 1.0f, 0.f, AlarmAttenuation);
                }
                if (CelebrationSound)
                {
                    UGameplayStatics::PlaySoundAtLocation(this, CelebrationSound, LockLoc, 0.78f, 1.05f, 0.f, AlarmAttenuation);
                }
            }
        }
    }

    UpdateTickState();
}

void AHouseCage::FlushCageNet()
{
    FlushNetDormancy();
    ForceNetUpdate();
}

void AHouseCage::UpdateTickState()
{
    const double LocalNow = ClientLocalNow();
    const bool bGateAnim = GetNetMode() != NM_DedicatedServer && LocalUnlockAt > -50.0 && (LocalNow - LocalUnlockAt) >= 0.0 && (LocalNow - LocalUnlockAt) < 2.35;
    const bool bPressAnim = GetNetMode() != NM_DedicatedServer && LocalPressNote != 0 && (LocalNow - LocalPressAt) >= 0.0 && (LocalNow - LocalPressAt) < 0.65;
    SetActorTickEnabled(LockData.State != EPlaypenLockState::Idle || bGateAnim || bPressAnim);
}

void AHouseCage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Time = ServerNow();
    UpdateCue();

    if (HasAuthority())
    {
        const AHouseHider* Rescuer = GetActiveRescuer();
        switch (LockData.State)
        {
        case EPlaypenLockState::ShowingCues:
        case EPlaypenLockState::AwaitingInput:
            if (!Rescuer || !Rescuer->CanSolveCage() || !CanReach(*Rescuer, true) || !HasPrisoner())
            {
                ResetPuzzle();
                break;
            }
            if (LockData.State == EPlaypenLockState::ShowingCues)
            {
                const double Elapsed = Time - LockData.PhaseStartedAt;
                const double TotalCue = LockData.Sequence.Num() * HousePlaypenTiming::CueStepSeconds;
                if (Elapsed >= TotalCue)
                {
                    LockData.State = EPlaypenLockState::AwaitingInput;
                    LockData.CurrentHighlightIndex = INDEX_NONE;
                    LockData.PhaseStartedAt = Time;
                    CommitLockState();
                }
                else
                {
                    if (GetHighlightIndex() != LockData.CurrentHighlightIndex)
                    {
                        CommitLockState();
                    }
                }
            }
            else if (Time - LockData.PhaseStartedAt > HousePlaypenTiming::InputWindowSeconds + Rescuer->GetGraceSeconds())
            {
                ResetPuzzle();
            }
            break;

        case EPlaypenLockState::CooldownPenalty:
            if (Rescuer && (!Rescuer->CanSolveCage() || !CanReach(*Rescuer, true)))
            {
                LockData.ActiveRescuerPlayerState = nullptr;
                CommitLockState();
            }
            if (!HasPrisoner())
            {
                ResetPuzzle();
            }
            else if (Time >= LockData.LockoutEndTime)
            {
                if (Rescuer && Rescuer->CanSolveCage() && CanReach(*Rescuer, true))
                {
                    StartNewSequence(Time);
                    CommitLockState();
                }
                else
                {
                    ResetPuzzle();
                }
            }
            break;

        case EPlaypenLockState::UnlockedBurst:
            if (Time - LockData.PhaseStartedAt >= HousePlaypenTiming::UnlockBurstSeconds)
            {
                ResetPuzzle();
            }
            break;

        default:
            break;
        }
    }

    if (GetNetMode() == NM_DedicatedServer)
    {
        UpdateTickState();
        return;
    }

    const double LocalNow = ClientLocalNow();
    const double OpenTime = LocalUnlockAt > -50.0 ? LocalNow - LocalUnlockAt : 5.0;
    const double GateLift = (OpenTime >= 0.0 && OpenTime < 2.25)
        ? FMath::SmoothStep(0.0, static_cast<double>(HousePlaypenTiming::GateRise), OpenTime) *
          (1.0 - FMath::SmoothStep(1.55, 2.18, OpenTime))
        : 0.0;
    if (!bGatePosed) { GateVisual->SetRelativeLocation({0, 0, HousePlaypenGeometry::RailTop * GateLift}); }

    const FHouseLockVisual Visual = LockVisual(LocalNow);
    const double LockShake = Visual.ShakeOffset * 2.4;
    for (int32 Index = 0; Index < NoteMaterials.Num(); ++Index)
    {
        UStaticMeshComponent* Button = NoteButtons[Index];
        const float Pulse = Visual.ActiveNote == Index + 1 ? Visual.Pulse : 0.f;
        Button->SetRelativeLocation({161 - 3.8 * Pulse, (Index - 1) * 31.0 + LockShake, 92});
        Button->SetRelativeScale3D({.07, .20 + .035 * Pulse, .15 + .030 * Pulse});
        if (UMaterialInstanceDynamic* Material = NoteMaterials[Index])
        {
            const FLinearColor& Color = NoteColor(Index);
            const FLinearColor Flash = Visual.bWrong ? WrongFlashColor : (Color * 2.2f);
            Material->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Color * .42f, Flash, Pulse));
            Material->SetScalarParameterValue(TEXT("Roughness"), Pulse > 0.2f ? .25f : .58f);
        }
    }

    const int32 ActivePipCount = Visual.SequenceLength;
    for (int32 Index = 0; Index < ProgressPips.Num(); ++Index)
    {
        UStaticMeshComponent* Pip = ProgressPips[Index];
        const bool bPipVisible = Index < ActivePipCount;
        if (Pip->IsVisible() != bPipVisible)
        {
            Pip->SetVisibility(bPipVisible);
        }
        if (!bPipVisible)
        {
            continue;
        }
        const double SpreadY = (Index - (ActivePipCount - 1) * 0.5) * 15.0;
        Pip->SetRelativeLocation({160, SpreadY + LockShake, 75});
        if (UMaterialInstanceDynamic* Mat = PipMaterials[Index])
        {
            FLinearColor PipColor(0.14f, 0.16f, 0.22f);
            if (Visual.State == EPlaypenLockState::UnlockedBurst)
            {
                PipColor = GoldFlashColor * 1.8f;
            }
            else if (Visual.State == EPlaypenLockState::CooldownPenalty)
            {
                PipColor = WrongFlashColor * 1.4f;
            }
            else if (Visual.State == EPlaypenLockState::ShowingCues && Index == Visual.CurrentHighlightIndex)
            {
                const int32 NoteIdx = LockData.Sequence.IsValidIndex(Index) ? (LockData.Sequence[Index] - 1) : 0;
                PipColor = NoteColor(NoteIdx) * 1.9f;
            }
            else if (Index < Visual.Progress)
            {
                PipColor = GoldFlashColor * 1.6f;
            }
            Mat->SetVectorParameterValue(TEXT("Color"), PipColor);
            Mat->SetScalarParameterValue(TEXT("Roughness"), .38f);
        }
    }

    const bool bShowBurst = OpenTime >= 0.0 && OpenTime < BurstDurationSeconds;
    for (int32 Index = 0; Index < BurstParticles.Num(); ++Index)
    {
        UStaticMeshComponent* Particle = BurstParticles[Index];
        if (Particle->IsVisible() != bShowBurst)
        {
            Particle->SetVisibility(bShowBurst);
        }
        if (bShowBurst)
        {
            const float T = static_cast<float>(OpenTime);
            const float Fraction = T / BurstDurationSeconds;
            const float Angle = (Index / static_cast<float>(BurstParticleCount)) * 2.f * PI + 0.3f * (Index % 3);
            const float ForwardSpeed = 95.f + (Index % 4) * 38.f;
            const float SideSpeed = FMath::Sin(Angle) * (85.f + (Index % 3) * 28.f);
            const float UpSpeed = 165.f + (Index % 5) * 32.f;
            const FVector LocalOffset(
                ForwardSpeed * T * 0.65f + FMath::Cos(Angle) * 35.f * T,
                SideSpeed * T,
                UpSpeed * T - 240.f * T * T);
            const float Scale = FMath::Max(0.01f, 0.065f * (1.f - Fraction * Fraction));
            Particle->SetRelativeLocation(LockPosition + LocalOffset);
            Particle->SetRelativeRotation(FRotator(T * 260.f + Index * 35.f, T * 310.f, T * 190.f));
            Particle->SetRelativeScale3D(FVector(Scale));
        }
    }

    UpdateTickState();
}

void AHouseCage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseCage, LockData);
    DOREPLIFETIME(AHouseCage, GateOpenedAt);
}
