#include "HouseAIController.h"
#include "Components/CapsuleComponent.h"
#include "HouseCharacterMovement.h"
#include "HouseContraptions.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HouseKidBrain.h"
#include "HouseLatchDoor.h"
#include "HouseBed.h"
#include "HouseMidnightSnack.h"
#include "HouseMischief.h"
#include "HouseMomBrain.h"
#include "HouseNavigation.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavMesh/NavMeshPath.h"
#include "TimerManager.h"

namespace
{
    constexpr float WatchSeconds = 1.5f;
    constexpr float LeastProgress = 15.f;
    constexpr int32 TriesBeforeGivingUp = 3;
    constexpr double PathEverySeconds = 0.25;
    /** How far from the start of a trampoline shortcut a bot still jumps for the mat. */
    constexpr double BounceRunUp = 150.0;
}

AHouseAIController::AHouseAIController()
{
    bWantsPlayerState = true;
    bSetControlRotationFromPawnOrientation = false;
}

void AHouseAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    AHouseCharacter* Body = Cast<AHouseCharacter>(InPawn);
    if (!Body)
    {
        return;
    }
    UCharacterMovementComponent& Movement = *Body->GetCharacterMovement();
    // Through the same input as a player's keys, so that running, leaning and climbing look and work alike.
    Movement.GetNavMovementProperties()->bUseAccelerationForPaths = true;
    Movement.UpdateNavAgent(*Body->GetCapsuleComponent());
    AHouseSeeker* Mom = Cast<AHouseSeeker>(Body);
    UsualTurn = Movement.RotationRate;
    bUsuallyFacesView = Body->bUseControllerRotationYaw;
    if (Mom)
    {
        // Turned and moved in one go, which costs half of doing it one after the other.
        Mom->bUseControllerRotationYaw = false;
        Movement.bUseControllerDesiredRotation = true;
        Movement.RotationRate = FRotator(0, -1, 0);
    }
    DefaultNavigationFilterClass = Mom && !Mom->CanCarry() ? UHouseTattletaleNavFilter::StaticClass() : nullptr;

    bHasGoal = false;
    Claim.Reset();
    DeadEnds.Reset();
    Brain = Mom ? TUniquePtr<FHouseBotBrain>(MakeUnique<FHouseMomBrain>(*this)) : TUniquePtr<FHouseBotBrain>(MakeUnique<FHouseKidBrain>(*this));
    GetWorldTimerManager().SetTimer(ThinkTimer, this, &ThisClass::Think, HouseBots::ThinkSeconds, true, FMath::FRandRange(0.01f, HouseBots::ThinkSeconds));
}

void AHouseAIController::OnUnPossess()
{
    GetWorldTimerManager().ClearTimer(ThinkTimer);
    bHasGoal = false;
    Claim.Reset();
    Brain.Reset();
    if (AHouseCharacter* Body = GetBody())
    {
        Body->bUseControllerRotationYaw = bUsuallyFacesView;
        Body->GetCharacterMovement()->bUseControllerDesiredRotation = false;
        Body->GetCharacterMovement()->RotationRate = UsualTurn;
    }
    Super::OnUnPossess();
}

void AHouseAIController::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(ThinkTimer);
    Brain.Reset();
    Super::EndPlay(Reason);
}

AHouseCharacter* AHouseAIController::GetBody() const { return Cast<AHouseCharacter>(GetPawn()); }

const FHouseBotSkill& AHouseAIController::GetSkill() const
{
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    return HouseBots::GetSkill(Game ? Game->BotSkill : EHouseBotSkill::Rowdy);
}

double AHouseAIController::GetNow() const { return HouseMischief::ServerNow(GetWorld()); }

FVector AHouseAIController::GetFeet() const
{
    const AHouseCharacter* Body = GetBody();
    return Body ? Body->GetActorLocation() - FVector(0, 0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : FVector::ZeroVector;
}

const TCHAR* AHouseAIController::GetPlanName() const { return Brain ? Brain->GetPlanName() : TEXT("NOTHING"); }

void AHouseAIController::Hear(const FHouseNoise& Noise)
{
    if (Brain) { Brain->Hear(Noise, GetNow()); }
}

void AHouseAIController::NotifyDetention() { Halt(); }

void AHouseAIController::Think()
{
    const HouseBots::FCost Cost;
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (Brain && GetBody() && Game && (Game->Round.Phase == EHousePhase::Chaos || Game->Round.Phase == EHousePhase::Hunt))
    {
        Brain->Think(GetNow());
    }
}

void AHouseAIController::Tick(const float DeltaSeconds)
{
    const HouseBots::FCost Cost;
    Super::Tick(DeltaSeconds);
    AHouseCharacter* Body = GetBody();
    const AHouseGameState* Game = GetWorld()->GetGameState<AHouseGameState>();
    if (!Body || !Brain || !Game)
    {
        return;
    }
    if (Game->Round.Phase != EHousePhase::Chaos && Game->Round.Phase != EHousePhase::Hunt)
    {
        if (bHasGoal) { Halt(); }
        return;
    }
    Brain->Steer(GetNow());

    const bool bBusy = !Body->CanMoveNow();
    if (bBusy != bWasBusy)
    {
        // A roll, a climb or a slide goes its own way. The path is found anew from where it ends.
        bWasBusy = bBusy;
        WatchedSeconds = 0.f;
        if (bBusy) { StopMovement(); }
    }
    if (bBusy || !bHasGoal)
    {
        return;
    }
    if (IsNear(Goal, GoalRadius))
    {
        Halt();
        return;
    }
    if (BounceOff())
    {
        return;
    }
    const bool bIdle = GetPathFollowingComponent()->GetStatus() == EPathFollowingStatus::Idle;
    // Paths start on the floor.
    if ((bIdle || bOnOldPath) && GetNow() >= NextPathAt && Body->GetCharacterMovement()->IsMovingOnGround())
    {
        RequestPath();
        return;
    }
    if (bIdle)
    {
        return;
    }
    if (PickLatch())
    {
        WatchedSeconds = 0.f;
        return;
    }
    FollowShortcut();
    if (GetNow() < SideStepUntil) { Body->AddMovementInput(SideStepDirection, 1.6f); }
    WatchProgress(DeltaSeconds);
}

bool AHouseAIController::IsNear(const FVector& Where, const float Radius) const
{
    const FVector Feet = GetFeet();
    return FVector::DistSquared2D(Feet, Where) <= FMath::Square(Radius) && FMath::Abs(Feet.Z - Where.Z) < 130.0;
}

bool AHouseAIController::Go(const FVector& Where, const float Radius)
{
    if (bHasGoal && FVector::DistSquared(Goal, Where) < FMath::Square(30.0))
    {
        GoalRadius = Radius;
        return true;
    }
    if (IsNear(Where, Radius))
    {
        Halt();
        return true;
    }
    if (HasGivenUpOn(Where))
    {
        return false;
    }
    Goal = Where;
    GoalRadius = Radius;
    bHasGoal = true;
    FailedPaths = 0;
    bOnOldPath = true;
    const AHouseCharacter* Body = GetBody();
    return !Body || !Body->CanMoveNow() || !Body->GetCharacterMovement()->IsMovingOnGround() || GetNow() < NextPathAt || RequestPath();
}

bool AHouseAIController::RequestPath()
{
    NextPathAt = GetNow() + PathEverySeconds;
    bOnOldPath = false;
    BounceTo.Reset();
    // The feet have to end up inside GoalRadius, so the path goes nearly all the way.
    if (MoveToLocation(Goal, GoalRadius * 0.4f, false, true, true, true, {}, false) != EPathFollowingRequestResult::Failed)
    {
        FailedPaths = 0;
        Stranded = 0;
        return true;
    }
    if (++FailedPaths < TriesBeforeGivingUp)
    {
        // From good ground there may be a way the next time. From anywhere else there will not.
        FVector Floor;
        if (Stranded > 0 || !FindFloor(GetFeet(), FVector(20, 20, 60), Floor)) { StepOff(); }
        return true;
    }
    ++Stranded;
    UE_LOG(LogTemp, Verbose, TEXT("%s gave up on %s, no way there from %s"), *GetNameSafe(this), *Goal.ToCompactString(), *GetFeet().ToCompactString());
    GiveUpOn(Goal);
    ++GoalsGivenUp;
    Halt();
    return false;
}

bool AHouseAIController::StepOff()
{
    const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    const ANavigationData* Mesh = Navigation ? Navigation->GetNavDataForProps(GetNavAgentPropertiesRef(), GetNavAgentLocation()) : nullptr;
    const double Start = FMath::FRandRange(0.0, 360.0);
    for (const double Away : {120.0, 230.0, 340.0})
    {
        for (int32 Side = 0; Mesh && Side < 8; ++Side)
        {
            FVector Floor;
            if (FindFloor(GetFeet() + FRotator(0, Start + Side * 45.0, 0).Vector() * Away, FVector(45, 45, 260), Floor) &&
                Navigation->TestPathSync(FPathFindingQuery(this, *Mesh, Floor, Goal)))
            {
                MoveToLocation(Floor, 15.f, false, false, false);
                return true;
            }
        }
    }
    return false;
}

void AHouseAIController::Halt()
{
    bHasGoal = false;
    BounceTo.Reset();
    WatchedSeconds = 0.f;
    TimesStuck = 0;
    if (GetPawn()) { StopMovement(); }
}

void AHouseAIController::GiveUpOn(const FVector& Where, const float Seconds)
{
    const double Now = GetNow();
    DeadEnds.RemoveAllSwap([Now](const FDeadEnd& Each) { return Each.Until <= Now; });
    DeadEnds.Add({Where, Now + Seconds});
}

bool AHouseAIController::HasGivenUpOn(const FVector& Where) const
{
    const double Now = GetNow();
    return DeadEnds.ContainsByPredicate([&](const FDeadEnd& Each) { return Each.Until > Now && FVector::DistSquared(Each.Where, Where) < FMath::Square(90.0); });
}

bool AHouseAIController::FindFloor(const FVector& Near, const FVector& Extent, FVector& OutFloor) const
{
    const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    const ANavigationData* Mesh = Navigation ? Navigation->GetNavDataForProps(GetNavAgentPropertiesRef(), GetNavAgentLocation()) : nullptr;
    FNavLocation Found;
    if (!Mesh || !Navigation->ProjectPointToNavigation(Near, Found, Extent, Mesh))
    {
        return false;
    }
    OutFloor = Found.Location;
    return true;
}

bool AHouseAIController::FindRandomFloor(const FVector& Around, const float Radius, FVector& OutFloor) const
{
    const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    ANavigationData* Mesh = Navigation ? Navigation->GetNavDataForProps(GetNavAgentPropertiesRef(), GetNavAgentLocation()) : nullptr;
    FVector Middle;
    FNavLocation Found;
    if (!Mesh || !FindFloor(Around, FVector(Radius, Radius, 260.f), Middle) || !Navigation->GetRandomReachablePointInRadius(Middle, Radius, Found, Mesh))
    {
        return false;
    }
    OutFloor = Found.Location;
    return true;
}

bool AHouseAIController::FindStand(const FVector& Point, const AActor& Target, const float Range, FVector& OutFloor) const
{
    const AHouseCharacter* Body = GetBody();
    if (!Body)
    {
        return false;
    }
    const FVector Middle(0, 0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector Here = GetFeet();
    const double StartYaw = (Here - Point).Rotation().Yaw;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBotStand), false, Body);
    Query.AddIgnoredActor(&Target);
    // As AHouseMidnightSnack::IsInReach and AHouseSeeker::CanReachSpot: an edge is not in the way of what is on top.
    const AHouseBed* Bed = Cast<AHouseBed>(&Target);
    const double LeastZ = Bed || Target.IsA<AHouseMidnightSnack>() ? Point.Z : -UE_DOUBLE_BIG_NUMBER;
    // Beside a bed, not on the mattress.
    const double HighestFloor = Bed ? Bed->GetExitLocation().Z + 40.0 : UE_DOUBLE_BIG_NUMBER;
    const int32 Sides = Bed ? 16 : 8;
    double Nearest = UE_DOUBLE_BIG_NUMBER;
    for (const double Away : {0.35, 0.75})
    {
        for (int32 Side = 0; Side < Sides; ++Side)
        {
            const FVector Around = Point + FRotator(0, StartYaw + Side * 360.0 / Sides, 0).Vector() * Range * Away;
            FVector Floor;
            if (!FindFloor(Around, FVector(35, 35, 260), Floor) || Floor.Z > HighestFloor || FVector::DistSquared(Floor + Middle, Point) > FMath::Square(Range - 15.0))
            {
                continue;
            }
            const double Walk = FVector::DistSquared(Here, Floor);
            const FVector Hand(Floor.X, Floor.Y, FMath::Max(Floor.Z + Middle.Z, LeastZ));
            if (Walk < Nearest && !HasGivenUpOn(Floor) && !GetWorld()->LineTraceTestByChannel(Hand, Point, ECC_Visibility, Query))
            {
                Nearest = Walk;
                OutFloor = Floor;
            }
        }
    }
    return Nearest < UE_DOUBLE_BIG_NUMBER;
}

const UClass* AHouseAIController::GetShortcut() const
{
    const FNavPathSharedPtr Path = GetPathFollowingComponent()->GetPath();
    const int32 From = GetPathFollowingComponent()->GetCurrentPathIndex();
    const ANavigationData* Mesh = Path.IsValid() ? Path->GetNavigationDataUsed() : nullptr;
    if (!Mesh || !Path->GetPathPoints().IsValidIndex(From))
    {
        return nullptr;
    }
    const FNavMeshNodeFlags Flags(Path->GetPathPoints()[From].Flags);
    return Flags.IsNavLink() ? Mesh->GetAreaClass(Flags.Area) : nullptr;
}

void AHouseAIController::FollowShortcut()
{
    AHouseHider* Kid = Cast<AHouseHider>(GetPawn());
    const UClass* Area = Kid ? GetShortcut() : nullptr;
    if (!Area || GetNow() < NextClimbAt)
    {
        return;
    }
    NextClimbAt = GetNow() + 0.06;
    if (Area == UHouseNavAreaClimb::StaticClass())
    {
        Kid->TryMantle();
    }
    else if (Area == UHouseNavAreaBounce::StaticClass())
    {
        // Up onto the mat, which takes the bot the rest of the way.
        const TArray<FNavPathPoint>& Points = GetPathFollowingComponent()->GetPath()->GetPathPoints();
        const int32 From = GetPathFollowingComponent()->GetCurrentPathIndex();
        if (!Kid->GetCharacterMovement()->IsMovingOnGround() || !Points.IsValidIndex(From + 1))
        {
            return;
        }
        BounceTo = Points[From + 1].Location;
        if (Kid->TryMantle())
        {
            return;
        }
        if (FVector::DistSquared2D(GetFeet(), Points[From].Location) < FMath::Square(BounceRunUp))
        {
            Kid->Jump();
        }
        else
        {
            // Beside the mat or past it. Hopping there leads nowhere, so back to where the run-up starts.
            StopMovement();
        }
    }
    else if (Area == UHouseNavAreaChute::StaticClass())
    {
        for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(GetWorld()))
        {
            if (Pickup->IsA<AHouseLaundryChute>() && Kid->UseMischief(Pickup)) { return; }
        }
    }
}

bool AHouseAIController::BounceOff()
{
    AHouseCharacter* Body = GetBody();
    if (!BounceTo.IsSet() || !Body->GetCharacterMovement()->IsMovingOnGround())
    {
        return false;
    }
    AHouseTrampoline* Trampoline = Cast<AHouseTrampoline>(Body->GetCharacterMovement()->CurrentFloor.HitResult.GetActor());
    if (!Trampoline)
    {
        return false;
    }
    int32 Nearest = INDEX_NONE;
    double Least = UE_DOUBLE_BIG_NUMBER;
    for (int32 Index = 0; Index < Trampoline->Landings.Num(); ++Index)
    {
        const double Away = FVector::DistSquared(Trampoline->GetActorTransform().TransformPosition(Trampoline->Landings[Index]), BounceTo.GetValue());
        if (Away < Least)
        {
            Least = Away;
            Nearest = Index;
        }
    }
    BounceTo.Reset();
    Trampoline->Throw(*Body, Nearest);
    return true;
}

bool AHouseAIController::PickLatch()
{
    AHouseHider* Kid = Cast<AHouseHider>(GetPawn());
    if (!Kid)
    {
        return false;
    }
    if (AHouseHeldPickup::FindHeldBy(*Kid))
    {
        return true;
    }
    const FVector Next = GetPathFollowingComponent()->GetCurrentTargetLocation();
    for (AHouseLatchDoor* Door : AHouseLatchDoor::GetAll(GetWorld()))
    {
        if (!Door->IsInTheWay(GetFeet(), Next) || !Door->IsUsableBy(*Kid))
        {
            continue;
        }
        double Distance = 0.0;
        if (Door->IsInReach(*Kid, 0.f, Distance)) { return Kid->UseMischief(Door); }
        Kid->AddMovementInput((Door->GetInteractPoint() - Kid->GetActorLocation()).GetSafeNormal2D(), 1.6f);
        return true;
    }
    return false;
}

void AHouseAIController::WatchProgress(const float DeltaSeconds)
{
    if (WatchedSeconds <= 0.f) { Progress = GetFeet(); }
    WatchedSeconds += DeltaSeconds;
    if (WatchedSeconds < WatchSeconds)
    {
        return;
    }
    WatchedSeconds = 0.f;
    if (FVector::DistSquared(GetFeet(), Progress) >= FMath::Square(LeastProgress))
    {
        TimesStuck = 0;
        return;
    }
    ++Recoveries;
    FreeYourself();
}

void AHouseAIController::SideStep(const FVector& Ahead, const float Seconds)
{
    const AHouseCharacter* Body = GetBody();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Ahead).GetSafeNormal2D();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBotSideStep), false, Body);
    const auto GetRoom = [&](const FVector& Way)
    {
        FHitResult Hit;
        GetWorld()->LineTraceSingleByChannel(Hit, Body->GetActorLocation(), Body->GetActorLocation() + Way * 200.0, ECC_Visibility, Query);
        return Hit.bBlockingHit ? Hit.Distance : 200.f;
    };
    SideStepDirection = GetRoom(Right) >= GetRoom(-Right) ? Right : -Right;
    SideStepUntil = GetNow() + Seconds;
}

void AHouseAIController::FreeYourself()
{
    AHouseCharacter* Body = GetBody();
    const FVector Ahead = (GetPathFollowingComponent()->GetCurrentTargetLocation() - Body->GetActorLocation()).GetSafeNormal2D();
    if (++TimesStuck == 1)
    {
        // Over it, or around it.
        AHouseHider* Kid = Cast<AHouseHider>(Body);
        if (!Kid || !Kid->TryMantle())
        {
            SideStep(Ahead, 0.4f);
            if (Kid) { Kid->Jump(); }
        }
        return;
    }
    FVector Floor;
    if (TimesStuck == 2 && FindFloor(GetFeet() - Ahead * 90.0, FVector(160, 160, 200), Floor))
    {
        // A step back onto good ground, and the path from there.
        StopMovement();
        MoveToLocation(Floor, 20.f, false, false, false);
        return;
    }
    UE_LOG(LogTemp, Verbose, TEXT("%s gave up on %s, stuck at %s"), *GetNameSafe(this), *Goal.ToCompactString(), *GetFeet().ToCompactString());
    GiveUpOn(Goal, 10.f);
    ++GoalsGivenUp;
    Halt();
}

void AHouseAIController::LookAt(const FVector& Point, const float DegreesPerSecond)
{
    bLooking = true;
    LookPoint = Point;
    TurnRate = DegreesPerSecond;
}

float AHouseAIController::GetLookError() const
{
    const AHouseCharacter* Body = GetBody();
    const FVector Eye = Body ? Body->GetActorLocation() + FVector(0, 0, 62) : FVector::ZeroVector;
    return bLooking && Body ? static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(GetControlRotation().Vector(), (LookPoint - Eye).GetSafeNormal())))) : 0.f;
}

void AHouseAIController::UpdateControlRotation(const float DeltaTime, const bool bUpdatePawn)
{
    AHouseCharacter* Body = GetBody();
    if (!Body || !Body->CanMoveNow())
    {
        return;
    }
    FRotator Wanted = GetControlRotation();
    float Rate = 300.f;
    if (bLooking)
    {
        // From the chest, where the slipper is aimed from.
        Wanted = (LookPoint - Body->GetActorLocation() - FVector(0, 0, 62)).Rotation();
        Rate = TurnRate;
    }
    else if (Body->GetVelocity().SizeSquared2D() > FMath::Square(60.0))
    {
        Wanted = FRotator(0, Body->GetVelocity().Rotation().Yaw, 0);
    }
    SetControlRotation(FMath::RInterpConstantTo(GetControlRotation(), Wanted, DeltaTime, Rate));
}

bool AHouseAIController::HasClearView(const FVector& Point, const AActor* Ignored, const AActor* AlsoIgnored) const
{
    const AHouseCharacter* Body = GetBody();
    if (!Body)
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseBotSight), false, Body);
    if (Ignored) { Query.AddIgnoredActor(Ignored); }
    if (AlsoIgnored) { Query.AddIgnoredActor(AlsoIgnored); }
    return !GetWorld()->LineTraceTestByChannel(Body->GetActorLocation() + FVector(0, 0, Body->BaseEyeHeight), Point, ECC_Visibility, Query);
}

bool AHouseAIController::IsClaimedByAnother(const AActor& Target) const
{
    for (const AController* Player : HouseBots::GetPlayers(*GetWorld(), this))
    {
        const AHouseAIController* Other = Cast<AHouseAIController>(Player);
        if (Other && Other->Claim == &Target) { return true; }
    }
    return false;
}
