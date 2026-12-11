#include "HouseCage.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr double CueSeconds = 0.85;
    constexpr int32 NoteCount = 4;
    constexpr double StudySeconds = NoteCount * CueSeconds;
    constexpr double AnswerSeconds = 9.0;
    constexpr double RetryPause = 0.24;
    const FVector LockPosition(160, 0, 93);
    const TCHAR* const NoteLabels[] = { TEXT("1  MOON"), TEXT("2  STAR"), TEXT("3  CLOUD") };
    const FLinearColor NoteColors[] = {{1.f, .78f, .32f}, {1.f, .44f, .66f}, {.35f, .87f, .95f}};
    const FVector SeatFloors[] = {
        { -97, -56, 0 }, { -97, 0, 0 }, { -97, 56, 0 },
        { -17, -56, 0 }, { -17, 0, 0 }, { -17, 56, 0 }, { 63, 0, 0 }
    };
}

AHouseCage::AHouseCage()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.04f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    GateVisual = CreateDefaultSubobject<USceneComponent>(TEXT("Gate"));
    GateVisual->SetupAttachment(RootComponent);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mint(TEXT("/Game/House/Materials/M_Mint"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wood(TEXT("/Game/House/Materials/M_Wood"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ink(TEXT("/Game/House/Materials/M_Ink"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pink(TEXT("/Game/House/Materials/M_Rug"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ButtonMaterial(TEXT("/Game/House/Materials/M_SkinSolid"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Chime(TEXT("/Game/Free_Sounds_Pack/cue/Interface_3-3_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Unlock(TEXT("/Game/Free_Sounds_Pack/cue/Magical_Interface_5-1_Cue"));
    NoteSound = Chime.Object;
    UnlockSound = Unlock.Object;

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
        Component->SetCanEverAffectNavigation(false);
    };

    Piece(TEXT("Mat"), RootComponent, Cube.Object, Wood.Object, {0, 0, -2}, {300, 236, 8});
    Piece(TEXT("PlayMat"), RootComponent, Cube.Object, Pink.Object, {0, 0, 0}, {261, 202, 4});
    Barrier(TEXT("FrontBarrier"), {150, 0, 83}, {5, 118, 83});
    Barrier(TEXT("BackBarrier"), {-150, 0, 83}, {5, 118, 83});
    Barrier(TEXT("LeftBarrier"), {0, -112, 83}, {150, 5, 83});
    Barrier(TEXT("RightBarrier"), {0, 112, 83}, {150, 5, 83});
    Barrier(TEXT("LidBarrier"), {0, 0, 169}, {155, 117, 5});

    for (int32 Side : {-1, 1})
    {
        const float Y = Side * 112.f;
        for (int32 Height : {9, 156})
        {
            Piece(FName(*FString::Printf(TEXT("SideRail%d_%d"), Side, Height)), RootComponent, Cube.Object,
                Mint.Object, {0, Y, static_cast<double>(Height)}, {312, 12, 14});
        }
        for (int32 Index = -5; Index <= 5; ++Index)
        {
            Piece(FName(*FString::Printf(TEXT("SideSpindle%d_%d"), Side, Index)), RootComponent, Cylinder.Object,
                Wood.Object, {Index * 29.0, Y, 82}, {7, 7, 146});
        }
    }
    for (int32 Side : {-1, 1})
    {
        USceneComponent* Parent = Side > 0 ? GateVisual.Get() : RootComponent.Get();
        for (int32 Height : {9, 156})
        {
            Piece(FName(*FString::Printf(TEXT("EndRail%d_%d"), Side, Height)), Parent, Cube.Object,
                Mint.Object, {Side * 150.0, 0, static_cast<double>(Height)}, {12, 230, 14});
        }
        for (int32 Index = -4; Index <= 4; ++Index)
        {
            Piece(FName(*FString::Printf(TEXT("EndSpindle%d_%d"), Side, Index)), Parent, Cylinder.Object,
                Wood.Object, {Side * 150.0, Index * 27.0, 82}, {7, 7, 146});
        }
        Piece(FName(*FString::Printf(TEXT("TopSlat%d"), Side)), RootComponent, Cube.Object, Mint.Object,
            {0, Side * 112.0, 165}, {312, 10, 8});
    }
    Piece(TEXT("LockPlate"), GateVisual, Cube.Object, Ink.Object, {155, 0, 95}, {8, 99, 49});
    NoteButtons.Add(Piece(TEXT("MoonButton"), GateVisual, Cube.Object, ButtonMaterial.Object, {161, -31, 90}, {7, 20, 15}));
    NoteButtons.Add(Piece(TEXT("StarButton"), GateVisual, Cube.Object, ButtonMaterial.Object, {161, 0, 90}, {7, 20, 15}));
    NoteButtons.Add(Piece(TEXT("CloudButton"), GateVisual, Cube.Object, ButtonMaterial.Object, {161, 31, 90}, {7, 20, 15}));

    UTextRenderComponent* Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
    Sign->SetupAttachment(GateVisual);
    Sign->SetRelativeLocation({161, 0, 111});
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(10.f);
    Sign->SetText(FText::FromString(TEXT("LULLABY LOCK")));
}

void AHouseCage::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        for (UStaticMeshComponent* Button : NoteButtons)
        {
            NoteMaterials.Add(Button->CreateDynamicMaterialInstance(0));
        }
    }
}

double AHouseCage::Now() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

bool AHouseCage::CanReach(const AActor& Player) const
{
    const FTransform Transform = GetActorTransform();
    const FVector Local = Transform.InverseTransformPosition(Player.GetActorLocation());
    const FVector Lock = Transform.TransformPosition(LockPosition);
    if (Local.X < 158 || FVector::DistSquared(Player.GetActorLocation(), Lock) > FMath::Square(235.0))
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCageReach), false, &Player);
    Query.AddIgnoredActor(this);
    return !GetWorld()->LineTraceTestByChannel(Player.GetActorLocation(), Lock, ECC_Visibility, Query);
}

AHouseCage* AHouseCage::FindReachable(const AActor& Player)
{
    for (TActorIterator<AHouseCage> It(Player.GetWorld()); It; ++It)
    {
        if (It->CanReach(Player))
        {
            return *It;
        }
    }
    return nullptr;
}

bool AHouseCage::HasPrisoner() const
{
    for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It)
    {
        if (It->Detention == EHouseDetention::Caged)
        {
            return true;
        }
    }
    return false;
}

bool AHouseCage::Deposit(AHouseSeeker& Mom)
{
    if (!HasAuthority() || !CanReach(Mom) || !IsValid(Mom.CarriedKid))
    {
        return false;
    }
    for (const FVector& Seat : SeatFloors)
    {
        const FVector SeatWorld = GetActorTransform().TransformPosition(Seat);
        if (Mom.CarriedKid->EnterCage(SeatWorld, GetActorTransform()))
        {
            Mom.AnimateSetDown(SeatWorld);
            if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
            {
                Mode->PostEvent(TEXT("A BABY IS LOCKED IN THE PLAYPEN!"));
                Mode->UpdateCageScore();
            }
            return true;
        }
    }
    return false;
}

bool AHouseCage::StartPuzzle(AHouseHider& Kid)
{
    if (!HasAuthority() || !Kid.CanSolveCage() || !CanReach(Kid) || !HasPrisoner() ||
        (IsValid(Puzzle.Solver) && Puzzle.Solver != &Kid))
    {
        return false;
    }
    if (!Puzzle.Solver)
    {
        Puzzle.Solver = &Kid;
        Puzzle.MelodySeed = FMath::RandRange(1, MAX_int32 - 1);
        Puzzle.StartedAt = Now();
        Puzzle.Progress = 0;
        Kid.PlayLockPress();
        ForceNetUpdate();
    }
    return true;
}

uint8 AHouseCage::GetNote(int32 Index) const
{
    FRandomStream Melody(Puzzle.MelodySeed);
    int32 Note = Melody.RandRange(0, 2);
    for (int32 Step = 0; Step < Index; ++Step)
    {
        Note = (Note + Melody.RandRange(1, 2)) % 3;
    }
    return Note + 1;
}

bool AHouseCage::SubmitNote(AHouseHider& Kid, uint8 Note)
{
    if (!HasAuthority() || Puzzle.Solver != &Kid)
    {
        return false;
    }
    const double ServerTime = Now();
    const double Elapsed = ServerTime - Puzzle.StartedAt;
    if (!Kid.CanSolveCage() || !CanReach(Kid) || Elapsed > StudySeconds + AnswerSeconds)
    {
        ResetPuzzle();
        return true;
    }
    if (Note >= 1 && Note <= 3 && Elapsed >= StudySeconds)
    {
        LockPress.At = ServerTime;
        LockPress.Note = Note;
        LockPress.bCorrect = Note == GetNote(Puzzle.Progress);
        Kid.PlayLockPress();
        if (!LockPress.bCorrect)
        {
            Puzzle.Progress = 0;
            Puzzle.StartedAt = ServerTime + RetryPause;
        }
        else if (++Puzzle.Progress == NoteCount)
        {
            ReleasePrisoners();
            ResetPuzzle();
        }
        ForceNetUpdate();
    }
    return true;
}

void AHouseCage::ReleasePrisoners()
{
    int32 Released = 0;
    for (TActorIterator<AHouseHider> It(GetWorld()); It; ++It)
    {
        if (It->Detention != EHouseDetention::Caged)
        {
            continue;
        }
        FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(HouseCageExitFloor), false, this);
        FloorQuery.AddIgnoredActor(*It);
        for (int32 Row = 0; Row < 4; ++Row)
        {
            bool bReleased = false;
            for (int32 Seat = -2; Seat <= 2; ++Seat)
            {
                FVector Floor = GetActorTransform().TransformPosition({225.0 + Row * 61.0, Seat * 56.0, 0});
                FHitResult Surface;
                // Sample the house floor at the exit instead of assuming it is level with the playpen origin.
                if (GetWorld()->LineTraceSingleByChannel(Surface, Floor + FVector(0, 0, 28), Floor - FVector(0, 0, 28),
                        ECC_Visibility, FloorQuery) && !Surface.bStartPenetrating && Surface.ImpactNormal.Z >= .65)
                {
                    Floor.Z = Surface.ImpactPoint.Z;
                }
                if (It->LeaveCage(Floor))
                {
                    ++Released;
                    bReleased = true;
                    break;
                }
            }
            if (bReleased)
            {
                break;
            }
        }
    }
    if (Released > 0)
    {
        GateOpenedAt = Now();
        if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
        {
            Mode->PostEvent(TEXT("LULLABY LOCK OPEN! THE PLAYPEN BABIES ARE OUT!"));
            Mode->UpdateCageScore();
        }
    }
    else if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        Mode->PostEvent(TEXT("THE GATE IS BLOCKED. CLEAR THE EXIT AND TRY AGAIN."));
    }
}

void AHouseCage::ResetPuzzle()
{
    Puzzle = FHouseCagePuzzle();
    ForceNetUpdate();
}

FString AHouseCage::PuzzlePrompt(const AHouseHider& Kid, double ServerTime) const
{
    if (!Puzzle.Solver)
    {
        return TEXT("E  Play Lullaby Lock");
    }
    if (Puzzle.Solver != &Kid)
    {
        return TEXT("Another baby is playing the lock");
    }
    const double Elapsed = ServerTime - Puzzle.StartedAt;
    if (Elapsed < 0.0)
    {
        return TEXT("Watch again after the missed note");
    }
    if (Elapsed < StudySeconds)
    {
        const int32 Index = FMath::FloorToInt(Elapsed / CueSeconds);
        return FString::Printf(TEXT("Watch %d/%d     %s"), Index + 1, NoteCount, NoteLabels[GetNote(Index) - 1]);
    }
    return FString::Printf(TEXT("Replay the tune     %ds"),
        FMath::Max(0, FMath::CeilToInt(StudySeconds + AnswerSeconds - Elapsed)));
}

const FLinearColor& AHouseCage::NoteColor(int32 Index)
{
    return NoteColors[Index];
}

FHouseLockVisual AHouseCage::LockVisual(double ServerTime) const
{
    FHouseLockVisual Visual;
    Visual.Progress = Puzzle.Progress;
    const double SincePress = ServerTime - LockPress.At;
    const double PressDuration = LockPress.bCorrect ? .32 : RetryPause;
    if (LockPress.Note && SincePress >= 0.0 && SincePress < PressDuration)
    {
        Visual.Note = LockPress.Note;
        Visual.Pulse = 1.f - FMath::SmoothStep(0.f, 1.f, static_cast<float>(SincePress / PressDuration));
        Visual.bWrong = !LockPress.bCorrect;
        return Visual;
    }
    const double Elapsed = ServerTime - Puzzle.StartedAt;
    if (IsValid(Puzzle.Solver) && Elapsed >= 0.0 && Elapsed < StudySeconds)
    {
        const int32 Index = FMath::FloorToInt(Elapsed / CueSeconds);
        const double CueAge = Elapsed - Index * CueSeconds;
        Visual.Note = GetNote(Index);
        Visual.Pulse = static_cast<float>(FMath::SmoothStep(0.0, .07, CueAge) *
            (1.0 - FMath::SmoothStep(.32, .64, CueAge)));
    }
    return Visual;
}

void AHouseCage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double ServerTime = Now();
    if (HasAuthority() && Puzzle.StartedAt > 0.0 &&
        (!IsValid(Puzzle.Solver) || !Puzzle.Solver->CanSolveCage() || !CanReach(*Puzzle.Solver) ||
            ServerTime > Puzzle.StartedAt + StudySeconds + AnswerSeconds))
    {
        ResetPuzzle();
    }
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const double OpenTime = GateOpenedAt > 0.0 ? ServerTime - GateOpenedAt : 3.0;
    const double GateLift = FMath::SmoothStep(0.0, static_cast<double>(HousePlaypenTiming::GateRise), OpenTime) *
        (1.0 - FMath::SmoothStep(1.55, 2.18, OpenTime));
    GateVisual->SetRelativeLocation({0, 0, 165 * GateLift});

    const FHouseLockVisual Visual = LockVisual(ServerTime);
    for (int32 Index = 0; Index < NoteMaterials.Num(); ++Index)
    {
        UStaticMeshComponent* Button = NoteButtons[Index];
        const float Pulse = Visual.Note == Index + 1 ? Visual.Pulse : 0.f;
        Button->SetRelativeLocation({161 - 3.5 * Pulse, (Index - 1) * 31.0, 90});
        Button->SetRelativeScale3D({.07, .20 + .025 * Pulse, .15 + .023 * Pulse});
        if (UMaterialInstanceDynamic* Material = NoteMaterials[Index])
        {
            const FLinearColor& Color = NoteColor(Index);
            const FLinearColor Flash = Visual.bWrong ? FLinearColor(1.f, .08f, .10f) : Color;
            Material->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Color * .46f, Flash, Pulse));
            Material->SetScalarParameterValue(TEXT("Roughness"), .58f);
        }
    }
    if (UnlockSound && GateOpenedAt > LastHeardUnlock && OpenTime >= 0.0 && OpenTime < .45)
    {
        LastHeardUnlock = GateOpenedAt;
        UGameplayStatics::PlaySoundAtLocation(this, UnlockSound,
            GetActorTransform().TransformPosition(LockPosition), .65f);
    }

    const double Elapsed = ServerTime - Puzzle.StartedAt;
    if (!IsValid(Puzzle.Solver) || !Puzzle.Solver->IsLocallyControlled() || !NoteSound)
    {
        return;
    }
    if (LockPress.At > LastHeardPress && ServerTime - LockPress.At < .32)
    {
        LastHeardPress = LockPress.At;
        const float Pitch = LockPress.bCorrect ? 0.82f + LockPress.Note * 0.18f : .6f;
        UGameplayStatics::PlaySound2D(this, NoteSound, .48f, Pitch);
    }
    if (Elapsed >= 0.0 && Elapsed < StudySeconds)
    {
        const int32 Index = FMath::FloorToInt(Elapsed / CueSeconds);
        if (LastCueStart != Puzzle.StartedAt || LastCueIndex != Index)
        {
            LastCueStart = Puzzle.StartedAt;
            LastCueIndex = Index;
            const float Pitch = 0.82f + GetNote(Index) * 0.18f;
            UGameplayStatics::PlaySound2D(this, NoteSound, 0.65f, Pitch);
        }
    }
}

void AHouseCage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseCage, Puzzle);
    DOREPLIFETIME(AHouseCage, LockPress);
    DOREPLIFETIME(AHouseCage, GateOpenedAt);
}
