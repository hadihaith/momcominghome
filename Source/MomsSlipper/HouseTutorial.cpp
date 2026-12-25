#include "HouseTutorial.h"
#include "HouseBindings.h"
#include "HouseAchievements.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseHudPaint.h"
#include "HousePlayerState.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSlipper.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "HouseWorldRegistry.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace HouseBootCamp
{
    // Places in the living room of L_House, on the floor.
    const FVector KidStart(-420, -330, 0);
    const FVector SofaFront(-680, 350, 0);
    const FVector SofaSeat(-870, 500, 74);
    const FVector SofaBehind(-870, 690, 0);
    const FBox SofaTop(FVector(-1110, 415, 50), FVector(-630, 615, 260));
    const FBox BehindSofa(FVector(-1200, 600, -20), FVector(-560, 800, 110));
    const FVector MomPost(-230, 850, 0);
    const FVector OpenFloor(-560, 680, 0);
    const FVector CouchSpot(-1050, 390, 57);
    const FVector OttomanSpot(-1648, 143, 58);
    const FVector MomStart(-330, -480, 0);
    const FVector RunFrom(-600, 40, 0);
    const FVector RunTo(-110, 40, 0);
    const FBox LivingRoom(FVector(-1940, -700, -20), FVector(60, 1420, 260));

    constexpr float CheerSeconds = 1.35f;
    constexpr float WindupSeconds = 1.8f;
    /** Well under half of a real throw, and slower still up close, so there is always time to see it coming. */
    constexpr float FastestThrow = 780.f;
    constexpr float SlowestThrow = 440.f;
    constexpr float FlightSeconds = 1.1f;
    /** Shows the prompt this long before the slipper lands: time to react, and then the roll is at its safest. */
    constexpr float RollNowSeconds = 0.6f;
    constexpr float DownSeconds = 1.3f;
    constexpr float SneezeSeconds = 6.f;
    constexpr float RattleSeconds = 2.6f;
    constexpr float CrySeconds = 3.6f;

    FVector FeetOf(const ACharacter& Body)
    {
        return Body.GetActorLocation() - FVector(0, 0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    }

    /** The floor in front of a hiding spot. */
    FVector DoorstepOf(const AHouseSpot& Spot) { return FVector(FVector2D(Spot.GetExitLocation()), 0.0); }

    bool HasTurned(const FRotator& From, const FRotator& To, const float Degrees)
    {
        return FVector::DotProduct(From.Vector(), To.Vector()) < FMath::Cos(FMath::DegreesToRadians(Degrees));
    }

    template <typename ActorType>
    ActorType* FindNearest(const UWorld* World, const FVector& To, const FBox& Within)
    {
        ActorType* Best = nullptr;
        for (ActorType* Actor : UHouseWorldRegistry::Get<ActorType>(World))
        {
            const FVector Place = Actor->GetActorLocation();
            if (Within.IsInside(Place) && (!Best || FVector::DistSquared(Place, To) < FVector::DistSquared(Best->GetActorLocation(), To))) { Best = Actor; }
        }
        return Best;
    }

    void Face(AHouseCharacter& Dummy, const FVector& At)
    {
        const FRotator Look = (At - Dummy.GetActorLocation()).Rotation();
        Dummy.SetActorRotation(FRotator(0.f, Look.Yaw, 0.f));
        if (AController* Puppet = Dummy.GetController()) { Puppet->SetControlRotation(Look); }
    }

    void Walk(AHouseCharacter& Dummy, const FVector& To, const double StopAt, const float Pace)
    {
        const FVector Way = To - Dummy.GetActorLocation();
        if (Way.Size2D() > StopAt) { Dummy.AddMovementInput(Way.GetSafeNormal2D(), Pace); }
    }

    /** Nothing but air between two bodies on the same floor, from the knees up. */
    bool IsWayClear(const AHouseCharacter& From, const AHouseCharacter& To)
    {
        constexpr float KneeHeight = 75.f;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTutorialWay), false, &From);
        Query.AddIgnoredActor(&To);
        return !From.GetWorld()->SweepTestByChannel(FeetOf(From) + FVector(0, 0, KneeHeight), FeetOf(To) + FVector(0, 0, KneeHeight), FQuat::Identity,
            ECC_Pawn, FCollisionShape::MakeSphere(30.f), Query);
    }

    void Remove(AHouseCharacter* Dummy)
    {
        if (IsValid(Dummy))
        {
            AController* Puppet = Dummy->GetController();
            Dummy->Destroy();
            if (Puppet) { Puppet->Destroy(); }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The beacon
// ---------------------------------------------------------------------------------------------------------------

AHouseTutorialBeacon::AHouseTutorialBeacon()
{
    bReplicates = false;
}

void AHouseTutorialBeacon::BuildLook()
{
    constexpr int32 Dashes = 16;
    constexpr float Glow = 2.2f;
    Halo = NewObject<USceneComponent>(this, TEXT("Halo"));
    Halo->SetupAttachment(Root);
    Halo->RegisterComponent();
    for (int32 Index = 0; Index < Dashes; ++Index)
    {
        const FRotator Turn(0.f, 360.f * Index / Dashes, 0.f);
        AddPart(*this, *Halo, CubeMesh, Turn.RotateVector(FVector(62, 0, 3)), FVector(5, 15, 3), HouseHud::Gold, Glow, Turn);
    }
    Diamond = AddLoosePart(*this, *Root, CubeMesh, FVector(0, 0, Height), FVector(17), HouseHud::Gold, Glow);
    ForEachComponent<UPrimitiveComponent>(false, [](UPrimitiveComponent* Part) { Part->SetCastShadow(false); });
}

void AHouseTutorialBeacon::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Halo || IsHidden())
    {
        return;
    }
    const float Time = static_cast<float>(GetWorld()->GetTimeSeconds());
    const float Beat = FMath::Sin(Time * 3.4f);
    Halo->SetRelativeRotation(FRotator(0.f, Time * 40.f, 0.f));
    Halo->SetRelativeScale3D(FVector(1.f + 0.07f * Beat, 1.f + 0.07f * Beat, 1.f));
    // A cube standing on its corner, turning about the vertical.
    const FQuat Corner(FRotator(45.f, 0.f, 35.26f));
    Diamond->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Height + 9.f * Beat), FQuat(FRotator(0.f, Time * 90.f, 0.f)) * Corner);
}

void AHouseTutorialBeacon::Point(const FVector& Floor, const float Top)
{
    SetActorHiddenInGame(false);
    SetActorLocation(Floor);
    Height = Top + 40.f;
}

// ---------------------------------------------------------------------------------------------------------------
// The mode
// ---------------------------------------------------------------------------------------------------------------

AHouseTutorialMode::AHouseTutorialMode()
{
    Director = CreateDefaultSubobject<UHouseTutorialDirector>(TEXT("Director"));
    // A lesson cannot go on without its pupil.
    bSqueezeIn = true;
}

void AHouseTutorialMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    // Not in the constructor: loaded while the engine is still starting, these bodies lose their own camera boom in every mode.
    HiderClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    SeekerClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    Super::InitGame(MapName, Options, ErrorMessage);
}

void AHouseTutorialMode::InitGameState()
{
    Super::InitGameState();
    // Never in the lobby phase, not even for a frame: that would put the home screen up.
    SetPracticePhase(EHousePhase::Chaos);
}

void AHouseTutorialMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    if (AHousePlayerState* State = NewPlayer->GetPlayerState<AHousePlayerState>())
    {
        State->HouseRole = EHouseRole::Hider;
    }
    GetGameState<AHouseGameState>()->ClearNews();
}

void AHouseTutorialMode::Logout(AController* Exiting)
{
    // Dummies come and go all the time. A real round would end here.
    AGameModeBase::Logout(Exiting);
}

void AHouseTutorialMode::SetPracticePhase(const EHousePhase Phase)
{
    GetGameState<AHouseGameState>()->Round.Phase = Phase;
}

// ---------------------------------------------------------------------------------------------------------------
// The director
// ---------------------------------------------------------------------------------------------------------------

UHouseTutorialDirector::UHouseTutorialDirector()
{
    PrimaryComponentTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<USoundBase> TaskAsset(TEXT("/Game/Free_Sounds_Pack/cue/Coins_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepAsset(TEXT("/Game/Free_Sounds_Pack/cue/Special_Collectible_26-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SplashAsset(TEXT("/Game/Free_Sounds_Pack/cue/Punch_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FinishAsset(TEXT("/Game/Free_Sounds_Pack/cue/Magical_Interface_8-1_Cue"));
    TaskSound = TaskAsset.Object;
    StepSound = StepAsset.Object;
    SplashSound = SplashAsset.Object;
    FinishSound = FinishAsset.Object;
}

UHouseTutorialDirector* UHouseTutorialDirector::Get(const UWorld* World)
{
    const AHouseTutorialMode* Mode = World ? World->GetAuthGameMode<AHouseTutorialMode>() : nullptr;
    return Mode ? Mode->GetDirector() : nullptr;
}

const TCHAR* UHouseTutorialDirector::GetTitle(const EHouseTutorialStep Which)
{
    switch (Which)
    {
    case EHouseTutorialStep::Scramble: return TEXT("SCRAMBLE!");
    case EHouseTutorialStep::Dodge: return TEXT("DODGE THE SLIPPER!");
    case EHouseTutorialStep::Hide: return TEXT("HIDE, DON'T SNEEZE!");
    case EHouseTutorialStep::Pranks: return TEXT("PRANK MOM!");
    case EHouseTutorialStep::Jailbreak: return TEXT("JAILBREAK!");
    case EHouseTutorialStep::Snipe: return TEXT("SLIPPER SNIPE!");
    case EHouseTutorialStep::Flush: return TEXT("WHO SNEEZED?!");
    case EHouseTutorialStep::Deposit: return TEXT("TIME-OUT!");
    default: return TEXT("");
    }
}

AHouseTutorialMode& UHouseTutorialDirector::GetMode() const { return *CastChecked<AHouseTutorialMode>(GetOwner()); }

AHouseController* UHouseTutorialDirector::GetPlayer() const { return Cast<AHouseController>(GetWorld()->GetFirstPlayerController()); }

AHouseHider* UHouseTutorialDirector::GetKid() const
{
    const AHouseController* Player = GetPlayer();
    return Player ? Cast<AHouseHider>(Player->GetPawn()) : nullptr;
}

AHouseSeeker* UHouseTutorialDirector::GetMom() const
{
    const AHouseController* Player = GetPlayer();
    return Player ? Cast<AHouseSeeker>(Player->GetPawn()) : nullptr;
}

int32 UHouseTutorialDirector::CountLeftovers() const
{
    int32 Count = IsValid(Beacon) ? 1 : 0;
    for (TActorIterator<AHouseTutorialPuppet> It(GetWorld()); It; ++It)
    {
        Count += 1 + (It->GetPawn() ? 1 : 0) + (It->PlayerState ? 1 : 0);
    }
    return Count;
}

void UHouseTutorialDirector::EndPlay(const EEndPlayReason::Type Reason)
{
    FHouseBindings::Get().OnChanged.RemoveAll(this);
    Super::EndPlay(Reason);
}

void UHouseTutorialDirector::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    AHouseController* Player = GetPlayer();
    if (!Player || bLeaving)
    {
        return;
    }
    if (!Keys)
    {
        // The home screen had the mouse.
        Player->SetShowMouseCursor(false);
        Player->SetInputMode(FInputModeGameOnly());
        BindKeys(*Player);
        BeginSplash(TEXT("YOU'RE A KID!"), TEXT("Mom is still outside. Cause some mischief."), EHouseIcon::Kid, false, EHouseTutorialStep::Scramble);
        Splash.Age = FHouseTutorialSplash::CoverSeconds;
    }
    if (Splash.IsOn())
    {
        Splash.Age += DeltaTime;
        if (AfterSplash != EHouseTutorialStep::Waiting && Splash.Age >= FHouseTutorialSplash::CoverSeconds)
        {
            BeginStep(AfterSplash);
            AfterSplash = EHouseTutorialStep::Waiting;
        }
        if (Splash.Age >= FHouseTutorialSplash::TotalSeconds) { Splash = FHouseTutorialSplash(); }
    }
    if (Step == EHouseTutorialStep::Waiting || Step == EHouseTutorialStep::Done)
    {
        return;
    }
    ActAge += DeltaTime;
    MoveDummies(DeltaTime);
    if (CheerLeft > 0.f)
    {
        CheerLeft -= DeltaTime;
        if (CheerLeft <= 0.f) { Advance(); }
    }
    else if (AfterSplash == EHouseTutorialStep::Waiting)
    {
        RunStep();
    }
    UpdateMarker();
}

void UHouseTutorialDirector::RunStep()
{
    if (AHouseHider* Kid = GetKid())
    {
        switch (Step)
        {
        case EHouseTutorialStep::Scramble: RunScramble(*Kid); break;
        case EHouseTutorialStep::Dodge: RunDodge(*Kid); break;
        case EHouseTutorialStep::Hide: RunHide(*Kid); break;
        case EHouseTutorialStep::Pranks: RunPranks(*Kid); break;
        case EHouseTutorialStep::Jailbreak: RunJailbreak(*Kid); break;
        default: break;
        }
    }
    else if (const AHouseSeeker* Mom = GetMom())
    {
        switch (Step)
        {
        case EHouseTutorialStep::Snipe: if (Timmy && Timmy->Detention != EHouseDetention::Free) { Finish(0); } break;
        case EHouseTutorialStep::Flush: RunFlush(); break;
        case EHouseTutorialStep::Deposit: RunDeposit(*Mom); break;
        default: break;
        }
    }
}

void UHouseTutorialDirector::BindKeys(AHouseController& Player)
{
    Keys = NewObject<UInputComponent>(&Player, TEXT("TutorialKeys"));
    Keys->RegisterComponent();
    BindActions();
    FHouseBindings::Get().OnChanged.AddUObject(this, &ThisClass::BindActions);
    Player.PushInputComponent(Keys);
}

void UHouseTutorialDirector::BindActions()
{
    if (!Keys)
    {
        return;
    }
    Keys->KeyBindings.Reset();
    FHouseBindings::Get().Bind(*Keys, EHouseAction::SkipStep, IE_Pressed, this, &ThisClass::SkipStep);
    // These mean something to the body as well, until the lesson is over.
    for (const FKey& Key : {FHouseBindings::Get().GetKey(EHouseAction::Confirm), FHouseBindings::GetInfo(EHouseAction::Confirm).Pad})
    {
        Keys->BindKey(Key, IE_Pressed, this, &ThisClass::ConfirmExit).bConsumeInput = false;
    }
    for (const FKey& Key : {FHouseBindings::Get().GetKey(EHouseAction::Restart), FHouseBindings::GetInfo(EHouseAction::Restart).Pad})
    {
        Keys->BindKey(Key, IE_Pressed, this, &ThisClass::ConfirmRestart).bConsumeInput = false;
    }
}

void UHouseTutorialDirector::ConfirmExit()
{
    if (Step == EHouseTutorialStep::Done) { Exit(); }
}

void UHouseTutorialDirector::ConfirmRestart()
{
    if (Step == EHouseTutorialStep::Done) { Restart(); }
}

void UHouseTutorialDirector::BeginSplash(const TCHAR* Title, const TCHAR* Subtitle, const EHouseIcon Icon, const bool bMom, const EHouseTutorialStep Next)
{
    Splash = {Title, Subtitle, Icon, bMom, 0.f};
    AfterSplash = Next;
    UGameplayStatics::PlaySound2D(this, SplashSound, 0.6f, 0.8f, 0.f, nullptr, nullptr, true);
}

void UHouseTutorialDirector::SkipStep()
{
    if (Splash.IsOn())
    {
        // Out of the way, once the next lesson stands behind it.
        if (AfterSplash == EHouseTutorialStep::Waiting) { Splash.Age = FMath::Max(Splash.Age, FHouseTutorialSplash::LeaveAt); }
    }
    else if (Step != EHouseTutorialStep::Waiting && Step != EHouseTutorialStep::Done)
    {
        Advance();
    }
}

void UHouseTutorialDirector::Advance()
{
    const EHouseTutorialStep Next = static_cast<EHouseTutorialStep>(static_cast<uint8>(Step) + 1);
    if (Next == EHouseTutorialStep::Snipe)
    {
        BeginSplash(TEXT("NOW YOU'RE MOM!"), TEXT("Bonk them. Scoop them up. Lock them in."), EHouseIcon::Slipper, true, Next);
    }
    else
    {
        BeginStep(Next);
    }
}

void UHouseTutorialDirector::BeginStep(const EHouseTutorialStep Next)
{
    using namespace HouseBootCamp;
    Step = Next;
    ActAge = 0.f;
    CheerLeft = 0.f;
    Hint.Reset();
    Tasks.Reset();
    Throw = EThrow::Ready;
    bRollNow = false;
    bSneezeSent = false;
    bRunBack = false;
    ++Revision;
    switch (Next)
    {
    case EHouseTutorialStep::Scramble:
        GetMode().SetPracticePhase(EHousePhase::Chaos);
        PlayAs(EHouseRole::Hider, KidStart, 105.f);
        Tasks = {{{EHouseAction::MoveForward, EHouseAction::MoveLeft, EHouseAction::MoveBack, EHouseAction::MoveRight}, TEXT("Run to the sofa")}, {{EHouseAction::Jump}, TEXT("Climb on it")}, {{EHouseAction::Crouch}, TEXT("Sneak behind it")}};
        break;
    case EHouseTutorialStep::Dodge:
        GetMode().SetPracticePhase(EHousePhase::Hunt);
        EnsureKid(SofaBehind, 0.f);
        SpawnMom(MomPost, 195.f);
        Tasks = {{{EHouseAction::Roll}, TEXT("Roll as it flies at you")}};
        break;
    case EHouseTutorialStep::Hide:
        DismissMom();
        EnsureKid(SofaBehind, 0.f);
        Tasks = {{{EHouseAction::Interact}, TEXT("Hop under the couch")}, {{EHouseAction::Look}, TEXT("Peek around")},
            {{EHouseAction::Sneeze1, EHouseAction::Sneeze2, EHouseAction::Sneeze3}, TEXT("Press the lit key to hold it in")}, {{EHouseAction::Interact}, TEXT("Hop back out")}};
        break;
    case EHouseTutorialStep::Pranks:
        // Yeeting is for the minute before Mom walks in, here as in a real round.
        GetMode().SetPracticePhase(EHousePhase::Chaos);
        EnsureKid(SofaFront, 110.f);
        if (AHouseHider* Kid = GetKid()) { Kid->bUsedSabotage = false; }
        SetHint(TEXT("Only works before Mom gets home!"));
        Tasks = {{{EHouseAction::Yeet}, TEXT("Yeet something")}, {{EHouseAction::Fart, EHouseAction::None, EHouseAction::Lego}, TEXT("Fart or spill Legos at Mom's feet")}};
        break;
    case EHouseTutorialStep::Jailbreak:
        GetMode().SetPracticePhase(EHousePhase::Hunt);
        EnsureKid(OpenFloor, 180.f);
        if (AHouseHider* Kid = GetKid()) { Kid->SetHasLegos(false); }
        DismissMom();
        if (AHouseCage* Cage = AHouseCage::FindAny(GetWorld()))
        {
            // Mom locks Timmy up for real, then leaves.
            const FVector Gate = Cage->GetActorTransform().TransformPosition(FVector(265, 0, 0));
            Cage->ResetForNewRound();
            SpawnMom(Gate, 180.f);
            SpawnTimmy(Gate + FVector(0, 90, 0), 180.f);
            if (MomDummy && Timmy && Timmy->KnockDown() && Timmy->PickUp(*MomDummy))
            {
                MomDummy->CarriedKid = Timmy;
                Cage->Deposit(*MomDummy);
            }
            DismissMom();
        }
        NoiseIn = 0.8f;
        Tasks = {{{EHouseAction::Interact}, TEXT("Start the Lullaby Lock")}, {{EHouseAction::Note1, EHouseAction::Note2, EHouseAction::Note3}, TEXT("Repeat the tune")}};
        break;
    case EHouseTutorialStep::Snipe:
        // Mom is not to trip over what the kid spilled.
        HouseMischief::ClearRound(*GetWorld());
        PlayAs(EHouseRole::Seeker, MomStart, 92.f);
        SpawnTimmy(RunFrom, 0.f);
        SetHint(*FString::Printf(TEXT("Hold %s for a faster throw."), *HouseKeys::Name(EHouseAction::Aim)));
        Tasks = {{{EHouseAction::Throw}, TEXT("Bonk the runaway")}};
        break;
    case EHouseTutorialStep::Flush:
        if (AHouseSpot* Spot = FindNearest<AHouseSpot>(GetWorld(), OttomanSpot, LivingRoom))
        {
            Spot->ResetForNewRound();
            SpawnTimmy(DoorstepOf(*Spot), 0.f);
            if (Timmy) { Timmy->HandleHideInteractRequest(Spot); }
        }
        NoiseIn = 1.f;
        Tasks = {{{EHouseAction::Interact, EHouseAction::None, EHouseAction::Throw}, TEXT("Check the rattling ottoman, or slipper it")}};
        break;
    case EHouseTutorialStep::Deposit:
        SetHint(TEXT("Before the 20 seconds run out!"));
        Tasks = {{{EHouseAction::Interact}, TEXT("Scoop the kid up")}, {{EHouseAction::Interact}, TEXT("Drop them in the playpen")}};
        break;
    case EHouseTutorialStep::Done:
        bMarker = false;
        if (Beacon) { Beacon->SetActorHiddenInGame(true); }
        FHouseSocialSettings::Get().bTutorialCompleted = true;
        FHouseSocialSettings::Get().Save();
        if (UHouseAchievementSubsystem* Achievements = UHouseAchievementSubsystem::Get(this))
        {
            Achievements->Unlock(EHouseAchievement::BootCamp);
        }
        UGameplayStatics::PlaySound2D(this, FinishSound, 0.8f, 1.f, 0.f, nullptr, nullptr, true);
        break;
    default:
        break;
    }
}

void UHouseTutorialDirector::Finish(const int32 Task)
{
    if (!Tasks.IsValidIndex(Task) || Tasks[Task].bDone)
    {
        return;
    }
    Tasks[Task].bDone = true;
    Hint.Reset();
    ActAge = 0.f;
    if (Tasks.ContainsByPredicate([](const FHouseTutorialTask& Line) { return !Line.bDone; }))
    {
        UGameplayStatics::PlaySound2D(this, TaskSound, 0.5f, 1.f + 0.08f * Task, 0.f, nullptr, nullptr, true);
        return;
    }
    UGameplayStatics::PlaySound2D(this, StepSound, 0.5f, 1.f, 0.f, nullptr, nullptr, true);
    CheerLeft = HouseBootCamp::CheerSeconds;
}

void UHouseTutorialDirector::SetHint(const TCHAR* Text)
{
    if (Hint != Text) { Hint = Text; }
}

// ---------------------------------------------------------------------------------------------------------------
// The lessons
// ---------------------------------------------------------------------------------------------------------------

void UHouseTutorialDirector::RunScramble(const AHouseHider& Kid)
{
    using namespace HouseBootCamp;
    const FVector Feet = FeetOf(Kid);
    const bool bOnSofa = SofaTop.IsInside(Feet) && Kid.GetCharacterMovement()->IsMovingOnGround();
    if (bOnSofa || FVector::DistSquared2D(Feet, SofaFront) < FMath::Square(190.0)) { Finish(0); }
    if (bOnSofa) { Finish(1); }
    if (IsFinished(1) && Kid.bIsCrouched && BehindSofa.IsInside(Feet)) { Finish(2); }
}

void UHouseTutorialDirector::RunDodge(AHouseHider& Kid)
{
    using namespace HouseBootCamp;
    AHouseSlipper* Slipper = MomDummy ? MomDummy->Slipper.Get() : nullptr;
    if (!Slipper)
    {
        return;
    }
    const auto Become = [this](const EThrow Next)
    {
        Throw = Next;
        ActAge = 0.f;
    };
    switch (Throw)
    {
    case EThrow::Ready:
        Face(*MomDummy, Kid.GetActorLocation());
        if (Kid.IsFreeOnFoot() && MomDummy->IsSlipperReady(HouseMischief::ServerNow(GetWorld())) && CanMomSee(Kid))
        {
            MomDummy->BeginAimCharge();
            Become(EThrow::Windup);
        }
        break;
    case EThrow::Windup:
        Face(*MomDummy, Kid.GetActorLocation());
        if (ActAge < WindupSeconds)
        {
            break;
        }
        if (!CanMomSee(Kid))
        {
            MomDummy->EndAimCharge();
            Become(EThrow::Ready);
            break;
        }
        MomDummy->RequestThrow();
        Become(Slipper->bInFlight ? EThrow::Flying : EThrow::Ready);
        if (Throw == EThrow::Flying)
        {
            // Slower, along exactly the same path.
            const float Away = static_cast<float>(FVector::Distance(Kid.GetActorLocation(), Slipper->GetActorLocation()));
            const float Slow = FMath::Clamp(Away / FlightSeconds, SlowestThrow, FastestThrow) / FMath::Max(1.f, static_cast<float>(Slipper->Projectile->Velocity.Size()));
            Slipper->Projectile->Velocity *= Slow;
            Slipper->Projectile->ProjectileGravityScale *= FMath::Square(Slow);
            bRolled = false;
        }
        break;
    case EThrow::Flying:
    {
        const FVector Gap = Kid.GetActorLocation() - Slipper->GetActorLocation();
        const bool bPassed = FVector::DotProduct(Gap, Slipper->Projectile->Velocity) < 0.0;
        bRolled |= Kid.GetDodgeRollCooldownRemaining() > 0.f;
        bRollNow = !bRolled && Gap.Size() < Slipper->Projectile->Velocity.Size() * RollNowSeconds;
        const bool bHit = Kid.Detention != EHouseDetention::Free;
        if (Slipper->bInFlight && !bPassed && !bHit)
        {
            break;
        }
        Become(EThrow::Recover);
        bRollNow = false;
        if (bHit)
        {
            Kid.KnockdownEndsAt = HouseMischief::ServerNow(GetWorld()) + DownSeconds;
            SetHint(bRolled ? TEXT("Too early! Wait for the sign.") : TEXT("Ouch! Roll when told to."));
        }
        else if (bRolled) { Finish(0); }
        else { SetHint(TEXT("She missed! Now roll through one.")); }
        break;
    }
    case EThrow::Recover:
        if (Kid.Detention == EHouseDetention::Free)
        {
            Become(EThrow::Ready);
        }
        else if (ActAge >= DownSeconds)
        {
            // Only a lesson, so the kid is up again in no time.
            Kid.RecoverFromBonk();
        }
        break;
    }
}

void UHouseTutorialDirector::RunHide(AHouseHider& Kid)
{
    using namespace HouseBootCamp;
    const FRotator Look = GetPlayer()->GetControlRotation();
    const AHousePlayerState* State = Kid.GetPlayerState<AHousePlayerState>();
    if (!State)
    {
        return;
    }
    if (!Kid.IsHiding())
    {
        if (!Kid.HideSpot && IsFinished(2))
        {
            Finish(3);
        }
        else if (!Kid.HideSpot && IsFinished(0))
        {
            SetHint(TEXT("Not yet! Get back in there."));
            bSneezeSent = false;
        }
        ActAge = 0.f;
        return;
    }
    if (!IsFinished(0))
    {
        Finish(0);
    }
    else if (!IsFinished(1))
    {
        // Once the camera has settled at the crack of the door.
        if (ActAge < 0.5f)
        {
            LookedFrom = Look;
        }
        else if (HasTurned(LookedFrom, Look, 9.f) || ActAge > 5.f)
        {
            Finish(1);
            SneezesHeld = State->SneezesSuppressed;
        }
    }
    else if (!IsFinished(2))
    {
        if (State->SneezesSuppressed > SneezesHeld)
        {
            Finish(2);
        }
        else if (Kid.SneezeKey != 0)
        {
            ActAge = 0.f;
        }
        else if (bSneezeSent && ActAge < 1.4f)
        {
            SetHint(TEXT("ACHOO! Here comes another one."));
        }
        else if (ActAge > 0.4f)
        {
            bSneezeSent = true;
            Kid.HideSpot->bDusty = true;
            Kid.DustPercent = 100;
            Kid.SneezeKey = static_cast<uint8>(FMath::RandRange(1, 3));
            Kid.SneezeDeadline = HouseMischief::ServerNow(GetWorld()) + SneezeSeconds;
        }
    }
}

void UHouseTutorialDirector::RunPranks(AHouseHider& Kid)
{
    if (!IsFinished(0))
    {
        if (Kid.bUsedSabotage) { Finish(0); }
    }
    else if (!MomDummy)
    {
        if (ActAge > 1.f)
        {
            GetMode().SetPracticePhase(EHousePhase::Hunt);
            SpawnMom(HouseBootCamp::MomPost, 195.f);
            Kid.SetHasLegos(true);
            SetHint(TEXT("Get right next to her first."));
        }
    }
    else if (MomDummy->IsStinkSlowed() || MomDummy->IsLegoHopping(HouseMischief::ServerNow(GetWorld())))
    {
        Finish(1);
    }
}

void UHouseTutorialDirector::RunJailbreak(const AHouseHider& Kid)
{
    const AHouseCage* Cage = AHouseCage::FindAny(GetWorld());
    if (!Cage || !Timmy)
    {
        return;
    }
    if (Cage->IsSolver(Kid)) { Finish(0); }
    if (Timmy->Detention == EHouseDetention::Free)
    {
        Finish(0);
        Finish(1);
        SetHint(TEXT("Freed kids run faster for a moment!"));
        CheerLeft = 2.3f;
    }
    else if (Cage->GetLockData().State == EPlaypenLockState::CooldownPenalty)
    {
        SetHint(TEXT("Wrong note! Mom hears those."));
    }
}

void UHouseTutorialDirector::RunFlush()
{
    if (!Timmy || (Timmy->Detention == EHouseDetention::Free && !Timmy->HideSpot))
    {
        // Something stood in his way. Try again.
        if (ActAge > 1.f) { BeginStep(EHouseTutorialStep::Flush); }
    }
    else if (Timmy->Detention != EHouseDetention::Free)
    {
        Finish(0);
    }
}

void UHouseTutorialDirector::RunDeposit(const AHouseSeeker& Player)
{
    if (!Timmy)
    {
        SpawnTimmy(FVector(-1450, 400, 0), 0.f);
    }
    else if (Timmy->Detention == EHouseDetention::Caged)
    {
        Finish(0);
        Finish(1);
        CheerLeft = 1.6f;
    }
    else if (Timmy->Detention != EHouseDetention::Free)
    {
        if (Player.CarriedKid == Timmy) { Finish(0); }
        ActAge = 0.f;
    }
    else if (ActAge > 0.8f)
    {
        // Wriggled free, or nobody flushed him out. He trips, so there is no second chase.
        if (IsFinished(0)) { SetHint(TEXT("He wriggled free, and tripped. Quick!")); }
        Timmy->KnockDown();
    }
}

void UHouseTutorialDirector::MoveDummies(const float DeltaSeconds)
{
    using namespace HouseBootCamp;
    if (const AHouseHider* Kid = Step == EHouseTutorialStep::Pranks && CheerLeft <= 0.f ? GetKid() : nullptr; Kid && MomDummy)
    {
        Face(*MomDummy, Kid->GetActorLocation());
        // She has no way round the furniture, so behind a sofa she lets the kid come to her.
        if (IsWayClear(*MomDummy, *Kid)) { Walk(*MomDummy, Kid->GetActorLocation(), 120.0, 0.28f); }
    }
    if (!Timmy)
    {
        return;
    }
    if (Step == EHouseTutorialStep::Snipe && Timmy->Detention == EHouseDetention::Free)
    {
        // Back and forth, turning round early when something is in the way.
        const FVector Goal = bRunBack ? RunFrom : RunTo;
        if (FVector::DistSquared2D(Timmy->GetActorLocation(), Goal) < FMath::Square(60.0) || (ActAge > 0.5f && Timmy->GetVelocity().Size2D() < 5.0))
        {
            bRunBack = !bRunBack;
            ActAge = 0.f;
        }
        Walk(*Timmy, bRunBack ? RunFrom : RunTo, 0.0, 0.75f);
    }
    else if (Step == EHouseTutorialStep::Jailbreak && Timmy->Detention == EHouseDetention::Free)
    {
        Walk(*Timmy, OpenFloor, 80.0, 1.f);
    }
    else if (Step == EHouseTutorialStep::Jailbreak || Step == EHouseTutorialStep::Flush)
    {
        NoiseIn -= DeltaSeconds;
        if (NoiseIn > 0.f)
        {
            return;
        }
        NoiseIn = Step == EHouseTutorialStep::Jailbreak ? CrySeconds : RattleSeconds;
        if (Step == EHouseTutorialStep::Jailbreak)
        {
            Timmy->Bark(EHouseVoiceEvent::Kid_Cry);
        }
        else if (Timmy->HideSpot)
        {
            // Out of time to hold it in: the next tick is a full-blown sneeze.
            Timmy->HideSpot->bDusty = true;
            Timmy->SneezeKey = 1;
            Timmy->SneezeDeadline = HouseMischief::ServerNow(GetWorld());
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Where to go
// ---------------------------------------------------------------------------------------------------------------

void UHouseTutorialDirector::Mark(const FVector& Place, const EHouseIcon Icon, const TCHAR* Label, const float Top)
{
    bMarker = true;
    MarkerPlace = Place + FVector(0, 0, Top + 75.0);
    MarkerIcon = Icon;
    if (MarkerLabel != Label) { MarkerLabel = Label; }
    if (!Beacon)
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags |= RF_Transient;
        Beacon = GetWorld()->SpawnActor<AHouseTutorialBeacon>(Place, FRotator::ZeroRotator, Params);
    }
    if (Beacon) { Beacon->Point(Place, Top); }
}

void UHouseTutorialDirector::UpdateMarker()
{
    using namespace HouseBootCamp;
    const auto FloorUnder = [](const AActor& Body) { return FVector(FVector2D(Body.GetActorLocation()), 0.0); };
    const AHouseHider* Kid = GetKid();
    const AHouseCage* Cage = AHouseCage::FindAny(GetWorld());
    bMarker = false;
    switch (CheerLeft > 0.f || Splash.IsOn() ? EHouseTutorialStep::Waiting : Step)
    {
    case EHouseTutorialStep::Scramble:
        if (!IsFinished(0)) { Mark(SofaFront, EHouseIcon::Star, TEXT("SOFA"), 60.f); }
        else if (!IsFinished(1)) { Mark(SofaSeat, EHouseIcon::Star, TEXT("CLIMB"), 50.f); }
        else { Mark(SofaBehind, EHouseIcon::Eye, TEXT("SNEAK HERE"), 40.f); }
        break;
    case EHouseTutorialStep::Dodge:
        if (Kid && MomDummy && Kid->IsFreeOnFoot() && !CanMomSee(*Kid)) { Mark(OpenFloor, EHouseIcon::Slipper, TEXT("COME OUT"), 60.f); }
        break;
    case EHouseTutorialStep::Hide:
        if (const AHouseSpot* Spot = Kid && !Kid->HideSpot ? FindNearest<AHouseSpot>(GetWorld(), CouchSpot, LivingRoom) : nullptr)
        {
            Mark(DoorstepOf(*Spot), EHouseIcon::Door, TEXT("HIDE"), 70.f);
        }
        break;
    case EHouseTutorialStep::Pranks:
        if (MomDummy)
        {
            Mark(FloorUnder(*MomDummy), EHouseIcon::Stink, TEXT("MOM"), 335.f);
        }
        else if (const AHouseProp* Prop = Kid && !IsFinished(0) ? FindNearest<AHouseProp>(GetWorld(), Kid->GetActorLocation(), LivingRoom) : nullptr)
        {
            Mark(Prop->GetActorLocation(), EHouseIcon::Star, TEXT("YEET"), 35.f);
        }
        break;
    case EHouseTutorialStep::Jailbreak:
        if (Cage && !IsFinished(0)) { Mark(Cage->GetActorTransform().TransformPosition(FVector(235, 0, 2)), EHouseIcon::Lock, TEXT("LULLABY LOCK"), 80.f); }
        break;
    case EHouseTutorialStep::Snipe:
        if (Timmy) { Mark(FloorUnder(*Timmy), EHouseIcon::Kid, TEXT("BONK"), 185.f); }
        break;
    case EHouseTutorialStep::Flush:
        if (const AHouseSpot* Spot = FindNearest<AHouseSpot>(GetWorld(), OttomanSpot, LivingRoom)) { Mark(FloorUnder(*Spot), EHouseIcon::Alert, TEXT("RATTLE"), 110.f); }
        break;
    case EHouseTutorialStep::Deposit:
        if (Cage && Timmy && Timmy->Detention == EHouseDetention::Carried)
        {
            Mark(Cage->GetActorTransform().TransformPosition(FVector(260, 0, 2)), EHouseIcon::Bars, TEXT("PLAYPEN"), 90.f);
        }
        else if (Timmy)
        {
            Mark(FloorUnder(*Timmy), EHouseIcon::Kid, TEXT("PICK UP"), 70.f);
        }
        break;
    default:
        break;
    }
    if (!bMarker && Beacon) { Beacon->SetActorHiddenInGame(true); }
}

// ---------------------------------------------------------------------------------------------------------------
// Bodies
// ---------------------------------------------------------------------------------------------------------------

void UHouseTutorialDirector::PlayAs(const EHouseRole PlayerRole, const FVector& Feet, const float Yaw)
{
    AHouseController& Player = *GetPlayer();
    AHouseTutorialMode& Mode = GetMode();
    if (AHousePlayerState* State = Player.GetPlayerState<AHousePlayerState>())
    {
        State->HouseRole = PlayerRole;
        State->bCaught = false;
    }
    if (APawn* Old = Player.GetPawn())
    {
        Player.UnPossess();
        Old->Destroy();
    }
    const AHouseCharacter* Body = CastChecked<AHouseCharacter>(Mode.GetDefaultPawnClassForController(&Player)->GetDefaultObject());
    Mode.RestartPlayerAtTransform(&Player, FTransform(FRotator(0.f, Yaw, 0.f), Feet + FVector(0, 0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f)));
}

void UHouseTutorialDirector::EnsureKid(const FVector& Feet, const float Yaw)
{
    const AHouseHider* Kid = GetKid();
    if (!Kid || Kid->HideSpot || Kid->bRagdoll || Kid->Detention != EHouseDetention::Free)
    {
        PlayAs(EHouseRole::Hider, Feet, Yaw);
    }
}

AHouseCharacter* UHouseTutorialDirector::SpawnDummy(UClass* Class, const EHouseRole DummyRole, const TCHAR* Name, const FVector& Feet, const float Yaw) const
{
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    const float HalfHeight = CastChecked<AHouseCharacter>(Class->GetDefaultObject())->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    AHouseCharacter* Body = GetWorld()->SpawnActor<AHouseCharacter>(Class, FTransform(FRotator(0.f, Yaw, 0.f), Feet + FVector(0, 0, HalfHeight + 4.f)), Params);
    AHouseTutorialPuppet* Puppet = Body ? GetWorld()->SpawnActor<AHouseTutorialPuppet>(Params) : nullptr;
    if (Puppet)
    {
        Puppet->InitPlayerState();
        if (AHousePlayerState* State = Puppet->GetPlayerState<AHousePlayerState>())
        {
            State->SetPlayerName(Name);
            State->HouseRole = DummyRole;
            State->AssignColor();
        }
        Puppet->Possess(Body);
    }
    return Body;
}

void UHouseTutorialDirector::SpawnMom(const FVector& Feet, const float Yaw)
{
    DismissMom();
    MomDummy = Cast<AHouseSeeker>(SpawnDummy(GetMode().SeekerClass, EHouseRole::Seeker, TEXT("Mom"), Feet, Yaw));
}

void UHouseTutorialDirector::SpawnTimmy(const FVector& Feet, const float Yaw)
{
    DismissTimmy();
    Timmy = Cast<AHouseHider>(SpawnDummy(GetMode().HiderClass, EHouseRole::Hider, TEXT("Little Timmy"), Feet, Yaw));
}

void UHouseTutorialDirector::DismissMom()
{
    HouseBootCamp::Remove(MomDummy);
    MomDummy = nullptr;
}

void UHouseTutorialDirector::DismissTimmy()
{
    HouseBootCamp::Remove(Timmy);
    Timmy = nullptr;
}

bool UHouseTutorialDirector::CanMomSee(const AHouseHider& Kid) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTutorialSight), false, MomDummy);
    Query.AddIgnoredActor(&Kid);
    Query.AddIgnoredActor(MomDummy->Slipper);
    return !GetWorld()->LineTraceTestByChannel(MomDummy->GetActorLocation() + FVector(0, 0, 62), Kid.GetActorLocation(), ECC_Visibility, Query);
}

void UHouseTutorialDirector::CleanUp()
{
    UWorld* World = GetWorld();
    DismissMom();
    DismissTimmy();
    if (IsValid(Beacon)) { Beacon->Destroy(); }
    Beacon = nullptr;
    bMarker = false;
    Tasks.Reset();
    Hint.Reset();
    Splash = FHouseTutorialSplash();
    AfterSplash = EHouseTutorialStep::Waiting;
    Step = EHouseTutorialStep::Waiting;
    Throw = EThrow::Ready;
    bRollNow = false;
    CheerLeft = 0.f;
    ++Revision;
    HouseMischief::ClearRound(*World);
    for (AHouseProp* Prop : UHouseWorldRegistry::Get<AHouseProp>(World)) { Prop->ResetProp(); }
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(World)) { Spot->ResetForNewRound(); }
    for (AHouseCage* Cage : UHouseWorldRegistry::Get<AHouseCage>(World)) { Cage->ResetForNewRound(); }
    GetMode().GetGameState<AHouseGameState>()->ClearNews();
}

void UHouseTutorialDirector::Restart()
{
    CleanUp();
    BeginSplash(TEXT("YOU'RE A KID!"), TEXT("Once more, with feeling."), EHouseIcon::Kid, false, EHouseTutorialStep::Scramble);
}

void UHouseTutorialDirector::Exit()
{
    if (bLeaving)
    {
        return;
    }
    bLeaving = true;
    AHouseController* Player = GetPlayer();
    if (Player && Keys)
    {
        Player->PopInputComponent(Keys);
    }
    if (APawn* Body = Player ? Player->GetPawn() : nullptr)
    {
        Player->UnPossess();
        Body->Destroy();
    }
    CleanUp();
    if (UHouseGameInstance* Instance = GetWorld()->GetGameInstance<UHouseGameInstance>()) { Instance->LeaveTutorial(); }
}
