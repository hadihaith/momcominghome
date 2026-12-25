#include "HouseSeeker.h"
#include "HouseAimAssist.h"
#include "HouseBindings.h"
#include "HouseWorldRegistry.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseCage.h"
#include "HouseChaosEvents.h"
#include "HouseContraptions.h"
#include "HouseController.h"
#include "HouseBankShot.h"
#include "HouseDisguise.h"
#include "HouseFeel.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseMischief.h"
#include "HouseRulesConfig.h"
#include "HouseMomGuard.h"
#include "HouseNannyCam.h"
#include "HouseNannyMonitor.h"
#include "HouseBed.h"
#include "HouseProp.h"
#include "HouseSkins.h"
#include "HouseSlipper.h"
#include "HouseSpot.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName SeekerPelvis(TEXT("pelvis"));
}

AHouseSeeker::AHouseSeeker()
{
    SetBodySize(1.76f, 780.f);
    GetCharacterMovement()->SetCrouchedHalfHeight(112.f);
    GetCharacterMovement()->MaxWalkSpeedCrouched = 300.f;
    CrouchedEyeHeight = 72.f;
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    SlipperClass = AHouseSlipper::StaticClass();
    AimPreview = CreateDefaultSubobject<UHouseBankShotPreview>(TEXT("AimPreview"));
    AimPreview->SetupAttachment(RootComponent);
    Monitor = CreateDefaultSubobject<UHouseNannyMonitor>(TEXT("Monitor"));

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> QuinnAsset(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    if (QuinnAsset.Succeeded())
    {
        GetMesh()->SetSkeletalMeshAsset(QuinnAsset.Object);
    }

    static ConstructorHelpers::FObjectFinder<UAnimSequence> ThrowAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Grappel/AS_Grappel_Throw"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GetUpAnimAsset(TEXT("/Game/FreeAnimationLibrary/Animations/UnarmedProne/anim_Prone_To_Stand"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PassOutSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Hit_Generic_2-1_Cue"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> LiftAsset(TEXT("/Game/FreeSampleAnimationSet/Animations/LiftSet/Mannequin/InPlace/Lightweight/02/R/A_Lift_Light_PickUp_0cm_02_R"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CarryHoldAsset(TEXT("/Game/House/Animation/A_MomCarryUpperBody"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SpotCheckAsset(TEXT("/Game/FreeSampleAnimationSet/Animations/StorageUnitsSet/Mannequin/LockerSingleKnob/Idle/A_LockerSingleKnob_100cm_Open_R"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchBackAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Bwd_Loop"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchLeftAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Left_Loop"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CrouchRightAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Crouch/anim_Crouch_Right_Loop"));
    CrouchBack = CrouchBackAsset.Object;
    CrouchLeft = CrouchLeftAsset.Object;
    CrouchRight = CrouchRightAsset.Object;
    ThrowAnim = ThrowAnimAsset.Object;
    GetUpAnim = GetUpAnimAsset.Object;
    PassOutSound = PassOutSoundAsset.Object;
    LiftAnim = LiftAsset.Object;
    CarryHoldAnim = CarryHoldAsset.Object;
    SpotCheckAnim = SpotCheckAsset.Object;
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> FingerWagAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_FingerWag"));
    EmoteFloorFlop = FingerWagAsset.Get();

    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> LegoHopAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_LegoHop"));
    LegoHopAnim = LegoHopAsset.Get();
    static ConstructorHelpers::FObjectFinder<USoundBase> FlashlightAsset(TEXT("/Game/House/Audio/Chaos/SC_Flashlight"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SonarAsset(TEXT("/Game/House/Audio/Chaos/SC_Sonar"));
    FlashlightSound = FlashlightAsset.Object;
    SonarSound = SonarAsset.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> HitPopAsset(TEXT("/Game/House/Audio/Feel/SC_HitPop"));
    static ConstructorHelpers::FObjectFinder<USoundBase> BankChimeAsset(TEXT("/Game/House/Audio/Feel/SC_BankChime"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CamChimeAsset(TEXT("/Game/House/Audio/Detective/SC_CamChime"));
    static ConstructorHelpers::FObjectFinder<USoundBase> CamPanicAsset(TEXT("/Game/House/Audio/Detective/SC_CamPanic"));
    CamChimeSound = CamChimeAsset.Object;
    CamPanicSound = CamPanicAsset.Object;
    HitPopSound = HitPopAsset.Object;
    BankChimeSound = BankChimeAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> StepWoodAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Wood"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepCarpetAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Carpet"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepTileAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Tile"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepStairsAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Stairs"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepGrassAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Grass"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepConcreteAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Concrete"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepWaterAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Water"));
    StepWoodSound = StepWoodAsset.Object;
    StepCarpetSound = StepCarpetAsset.Object;
    StepTileSound = StepTileAsset.Object;
    StepStairsSound = StepStairsAsset.Object;
    StepGrassSound = StepGrassAsset.Object;
    StepConcreteSound = StepConcreteAsset.Object;
    StepWaterSound = StepWaterAsset.Object;
    StepInnerRadius = HouseFootstepTuning::MomInnerRadius;
    StepFalloff = HouseFootstepTuning::MomFalloff;
    bHeavySteps = true;
}

bool AHouseSeeker::GetStepProfile(const float Speed2D, FHouseStepProfile& OutProfile) const
{
    if (bPassedOut)
    {
        return false;
    }
    // Heavy, deliberate house-slipper stride, loud enough to warn kids through a wall.
    OutProfile.StrideDistance = bIsCrouched ? 110.f : 150.f;
    OutProfile.Volume = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 600.f), FVector2D(0.6f, 1.f), Speed2D) *
        (bIsCrouched ? 0.6f : 1.f);
    OutProfile.Pitch = FMath::FRandRange(0.9f, 1.0f);
    return true;
}

void AHouseSeeker::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    if (HasAuthority() && SlipperClass)
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.Instigator = this;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Slipper = GetWorld()->SpawnActor<AHouseSlipper>(SlipperClass, GetActorTransform(), Params);
    }
}

void AHouseSeeker::EndPlay(EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearAllTimersForObject(this);
    if (HasAuthority() && Reason == EEndPlayReason::Destroyed && IsValid(CarriedKid))
    {
        CarriedKid->RecoverFromBonk();
    }
    if (HasAuthority())
    {
        for (TActorIterator<AHouseSpot> It(GetWorld()); It; ++It)
        {
            It->ClearCheckingSeeker(this);
        }
    }
    if (HasAuthority() && IsValid(Slipper))
    {
        Slipper->Destroy();
    }
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

void AHouseSeeker::PrepareReturn(const FVector& Center)
{
    Super::PrepareReturn(Center);
    if (bPassedOut)
    {
        PassOutOrigin = Center;
        PassOutAnchor = Center;
        GetMesh()->SetAllPhysicsPosition(Center);
        GetMesh()->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
    }
}

void AHouseSeeker::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bPassedOut)
    {
        USkeletalMeshComponent* BodyMesh = GetMesh();
        const FVector PelvisLocation = BodyMesh->GetSocketLocation(SeekerPelvis);
        if (HasAuthority())
        {
            PassOutAnchor = PelvisLocation;
        }
        else
        {
            const FVector Error = FVector(PassOutAnchor) - PelvisLocation;
            if (Error.SizeSquared() > FMath::Square(260.0))
            {
                BodyMesh->SetAllPhysicsPosition(PassOutAnchor);
            }
            else if (Error.SizeSquared() > FMath::Square(18.0))
            {
                const FVector Vel = BodyMesh->GetPhysicsLinearVelocity(SeekerPelvis);
                BodyMesh->AddForce((Error * 42.f - Vel * 4.5f).GetClampedToMaxSize(9000.f), SeekerPelvis, true);
            }
        }
        SetActorLocation(PassOutAnchor, false, nullptr, ETeleportType::TeleportPhysics);
    }
    if (bCrouchKeyHeld)
    {
        // The key can go down before she is able to crouch, and stay down when she no longer is.
        if (CarriedKid) { UnCrouch(); }
        else { Crouch(); }
    }
    UpdateCarryAnimation();
    UpdateCrouchAnimation();
    UpdateAimChargeState(DeltaSeconds);
    UpdateLegoHop(DeltaSeconds);
    ApplySlowdowns();
    AimFlashlight();
}

bool AHouseSeeker::IsStinkSlowed() const
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    return StinkSlowUntil > Now;
}

bool AHouseSeeker::IsStinkFumbling(const double ServerNow) const
{
    return ServerNow < StinkSlowUntil - (HouseFartTuning::MomSlowSeconds - HouseFartTuning::ThrowFumbleSeconds);
}

bool AHouseSeeker::IsStinkImmune(const double ServerNow) const
{
    return StinkSlowUntil > 0.0 && ServerNow < StinkSlowUntil + HouseFartTuning::MomImmunitySeconds;
}

void AHouseSeeker::ApplySlowdowns()
{
    // Runs on the server and on Mom's own machine, which predicts with it.
    const float BaseSpeed = GetClass()->GetDefaultObject<AHouseSeeker>()->GetCharacterMovement()->MaxWalkSpeed;
    const float Stink = IsStinkSlowed() ? HouseFartTuning::MomSlowMultiplier : 1.f;
    const float Lego = IsLegoHopping(HouseMischief::ServerNow(GetWorld())) ? HouseMischiefTuning::LegoSlowMultiplier : 1.f;
    const float Peek = bPeeking ? HouseMonitorTuning::WalkScale : 1.f;
    const float Tiptoe = IsTiptoeing(HouseMischief::ServerNow(GetWorld())) ? HouseBedtimeTuning::TiptoeScale : 1.f;
    const float Wanted = BaseSpeed * FMath::Min(FMath::Min3(Stink, Lego, Peek), Tiptoe);
    GetHouseMovement().SetWalkSpeed(Wanted);
}

void AHouseSeeker::Restart()
{
    if (!bStarted)
    {
        bStarted = true;
        Super::Restart();
    }
}

void AHouseSeeker::FumbleCharge()
{
    bIsChargingSlipper = false;
    ServerChargeStartedAt = -1.0;
}

void AHouseSeeker::DropLocalCharge()
{
    if (bLocalCharging)
    {
        bLocalCharging = false;
        LocalChargeStartedAt = -1.0;
        AimPreview->Hide();
        CameraFovBoost = 0.f;
    }
}

bool AHouseSeeker::IsLegoFumbling(const double ServerNow) const
{
    return ServerNow < LegoHopUntil - (HouseMischiefTuning::LegoHopSeconds - HouseMischiefTuning::LegoFumbleSeconds);
}

bool AHouseSeeker::IsLegoImmune(const double ServerNow) const
{
    return LegoHopUntil > 0.0 && ServerNow < LegoHopUntil + HouseMischiefTuning::LegoImmunitySeconds;
}

bool AHouseSeeker::StepOnLego()
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    if (!HasAuthority() || bPassedOut || GetRoundPhase() != EHousePhase::Hunt || IsLegoImmune(Now))
    {
        return false;
    }
    LegoHopUntil = Now + HouseMischiefTuning::LegoHopSeconds;
    FumbleCharge();
    ApplySlowdowns();
    OnRep_LegoHop();
    Bark(EHouseVoiceEvent::Mom_LegoStep);
    ForceNetUpdate();
    return true;
}

void AHouseSeeker::OnRep_LegoHop()
{
    if (GetNetMode() == NM_DedicatedServer || !IsLegoHopping(HouseMischief::ServerNow(GetWorld())))
    {
        return;
    }
    UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    if (Anim && LegoHopAnim && !CarriedKid)
    {
        StopEmoteSlot(0.05f);
        Anim->PlaySlotAnimationAsDynamicMontage(LegoHopAnim, TEXT("DefaultSlot"), 0.07f, 0.25f);
    }
    if (IsLocallyControlled())
    {
        DropLocalCharge();
        if (APlayerController* PC = Cast<APlayerController>(GetController()))
        {
            PC->AddPitchInput(-1.1f);
        }
    }
}

void AHouseSeeker::UpdateLegoHop(const float DeltaSeconds)
{
    const double Left = LegoHopUntil - HouseMischief::ServerNow(GetWorld());
    if (Left <= 0.0 || Left > HouseMischiefTuning::LegoHopSeconds || bPassedOut)
    {
        ExtraCameraOffsetZ = FMath::FInterpTo(ExtraCameraOffsetZ, 0.f, DeltaSeconds, 12.f);
        ExtraCameraRollDeg = FMath::FInterpTo(ExtraCameraRollDeg, 0.f, DeltaSeconds, 12.f);
        return;
    }
    const float Elapsed = HouseMischiefTuning::LegoHopSeconds - static_cast<float>(Left);
    const float Phase = UE_PI * HouseMischiefTuning::LegoHopsPerSecond * Elapsed;
    const float Hop = FMath::Abs(FMath::Sin(Phase));
    ExtraCameraOffsetZ = 26.f * Hop;
    ExtraCameraRollDeg = 4.5f * FMath::Sin(Phase);
    if (CarriedKid)
    {
        // Her arms are full, so instead of the foot-clutching animation she just bounces, baby and all.
        GetMesh()->AddRelativeLocation(FVector(0.f, 0.f, 22.f * Hop));
    }
}

void AHouseSeeker::Mutter()
{
    Bark(EHouseVoiceEvent::Mom_Mutter);
}

AHouseAppliance* AHouseSeeker::FindNoisyAppliance() const
{
    AHouseAppliance* Best = nullptr;
    double BestDistance = UE_DOUBLE_BIG_NUMBER;
    for (AHouseAppliance* Appliance : UHouseWorldRegistry::Get<AHouseAppliance>(GetWorld()))
    {
        double Distance = 0.0;
        if (Appliance->IsRunning() && CanReachPoint(Appliance->GetInteractPoint(), *Appliance, 0.f, Distance) && Distance < BestDistance)
        {
            Best = Appliance;
            BestDistance = Distance;
        }
    }
    return Best;
}

bool AHouseSeeker::CanReachPoint(const FVector& Point, const AActor& Target, const float Slack, double& OutDistanceSq) const
{
    OutDistanceSq = FVector::DistSquared2D(GetActorLocation(), Point);
    if (OutDistanceSq >= FMath::Square(HouseMischiefTuning::ApplianceRange + Slack) || FMath::Abs(Point.Z - GetActorLocation().Z) > 190.0)
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMomReach), false, this);
    Query.AddIgnoredActor(&Target);
    return !GetWorld()->LineTraceTestByChannel(GetActorLocation(), Point, ECC_Visibility, Query);
}

AHouseEventPhone* AHouseSeeker::FindRingingPhone() const
{
    double Distance = 0.0;
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(GetWorld()))
    {
        AHouseEventPhone* Phone = Cast<AHouseEventPhone>(Pickup);
        if (Phone && Phone->IsAvailable() && CanReachPoint(Phone->GetInteractPoint(), *Phone, 0.f, Distance))
        {
            return Phone;
        }
    }
    return nullptr;
}

AHouseLaundryChute* AHouseSeeker::FindChute() const
{
    double Distance = 0.0;
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(GetWorld()))
    {
        AHouseLaundryChute* Chute = Cast<AHouseLaundryChute>(Pickup);
        if (Chute && CanReachPoint(Chute->GetInteractPoint(), *Chute, 0.f, Distance))
        {
            return Chute;
        }
    }
    return nullptr;
}

void AHouseSeeker::ServerTryChute_Implementation(AHouseLaundryChute* Chute)
{
    double Distance = 0.0;
    const double Now = GetWorld()->GetTimeSeconds();
    if (IsValid(Chute) && !bPassedOut && !CarriedKid && AllowsMovementInput() && Now >= NextChuteTryAt &&
        CanReachPoint(Chute->GetInteractPoint(), *Chute, HouseMischiefTuning::ServerRangeSlack, Distance))
    {
        NextChuteTryAt = Now + 1.5;
        Chute->MulticastRattle();
        Mutter();
    }
}

bool AHouseSeeker::AnswerPhone(AHouseEventPhone* Phone)
{
    double Distance = 0.0;
    return HasAuthority() && IsValid(Phone) && !bPassedOut && !CarriedKid && AllowsMovementInput() &&
        CanReachPoint(Phone->GetInteractPoint(), *Phone, HouseMischiefTuning::ServerRangeSlack, Distance) && Phone->AnswerAsMom(*this);
}

void AHouseSeeker::ServerAnswerPhone_Implementation(AHouseEventPhone* Phone) { AnswerPhone(Phone); }

void AHouseSeeker::ChangeHands()
{
    FumbleCharge();
    DropLocalCharge();
    StopCrouch();
    SetVoiceTransmitting(false);
    Monitor->Close();
}

// ---------------------------------------------------------------------------------------------------------------
// Nanny cams, switches and latches
// ---------------------------------------------------------------------------------------------------------------

bool AHouseSeeker::FindCamPoint(FVector& OutPoint) const
{
    const APlayerController* Player = Cast<APlayerController>(GetController());
    if (!Player || !HasHandsFree())
    {
        return false;
    }
    FVector Eye;
    FRotator Look;
    Player->GetPlayerViewPoint(Eye, Look);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCamAim), false, this);
    TArray<AActor*> Held;
    GetAttachedActors(Held, true, true);
    Query.AddIgnoredActors(Held);
    const FVector Aim = Look.Vector();
    const double Reach = FVector::Distance(Eye, GetPawnViewLocation()) + HouseNannyCamTuning::PlaceRange;
    FHitResult Hit;
    FHouseCamMount Mount;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Aim * Reach, ECC_Visibility, Query) ||
        !AHouseNannyCam::FindMount(*this, Hit.ImpactPoint, Aim, 0.f, Mount))
    {
        return false;
    }
    OutPoint = Hit.ImpactPoint;
    return true;
}

void AHouseSeeker::UseCamKey()
{
    FVector Point;
    if (Monitor->IsOpen())
    {
        Monitor->Cycle();
    }
    else if (FindCamPoint(Point))
    {
        ServerPlaceCam(Point, GetControlRotation().Vector());
    }
}

void AHouseSeeker::ServerPlaceCam_Implementation(const FVector_NetQuantize10 Point, const FVector_NetQuantizeNormal Aim)
{
    UHouseMomGuard::NoteInput(GetController());
    FHouseCamMount Mount;
    const double Now = GetWorld()->GetTimeSeconds();
    if (HasHandsFree() && Now >= NextCamAt && AHouseNannyCam::FindMount(*this, Point, Aim, HouseMischiefTuning::ServerRangeSlack, Mount))
    {
        NextCamAt = Now + HouseNannyCamTuning::PlaceEverySeconds;
        AHouseNannyCam::Place(*this, Mount);
    }
}

void AHouseSeeker::ClientCamAlert_Implementation(const uint8 Cam, const EHouseCamAlert Kind, const FString& Room, const FVector_NetQuantize Center)
{
    if (Cam < 1 || Cam > UE_ARRAY_COUNT(CamPings))
    {
        return;
    }
    FHouseCamPing& Ping = CamPings[Cam - 1];
    Ping.Label = FString::Printf(TEXT("CAM %d · %s"), Cam, *Room);
    Ping.Center = Center;
    Ping.Until = GetWorld()->GetTimeSeconds() + HouseNannyCamTuning::PingSeconds;
    Ping.bPanic = Kind == EHouseCamAlert::Panic;
    ++Ping.Heard;
    if (IsPlayedHere()) { UGameplayStatics::PlaySound2D(this, Ping.bPanic ? CamPanicSound : CamChimeSound); }
}

void AHouseSeeker::MonitorPressed() { Monitor->Press(); }

void AHouseSeeker::MonitorReleased() { Monitor->Release(); }

void AHouseSeeker::SetPeeking(const bool bPeek)
{
    bPeeking = bPeek;
    ApplySlowdowns();
    if (!HasAuthority()) { ServerSetPeeking(bPeek); }
}

void AHouseSeeker::ServerSetPeeking_Implementation(const bool bPeek)
{
    UHouseMomGuard::NoteInput(GetController());
    bPeeking = bPeek;
    ApplySlowdowns();
}

AHouseFixture* AHouseSeeker::FindFixture() const
{
    double Aim = 0.0;
    AHouseFixture* Fixture = HasHandsFree() ? AHouseFixture::FindLookedAt(*this, Aim) : nullptr;
    const AHouseSpot* Rival = Fixture ? FindNearbySpot() : nullptr;
    return Rival && AHouseFixture::GetAim(*this, Rival->GetActorLocation()) > Aim ? nullptr : Fixture;
}

bool AHouseSeeker::UseFixture(AHouseFixture* Fixture)
{
    double Distance = 0.0;
    if (!HasAuthority() || !IsValid(Fixture) || !HasHandsFree() || !Fixture->GetMomPrompt(*this) ||
        !Fixture->IsInReach(*this, HouseMischiefTuning::ServerRangeSlack, Distance))
    {
        return false;
    }
    Fixture->UseByMom(*this);
    return true;
}

void AHouseSeeker::ServerUseFixture_Implementation(AHouseFixture* Fixture)
{
    UHouseMomGuard::NoteInput(GetController());
    UseFixture(Fixture);
}

void AHouseSeeker::ClientSonarPing_Implementation(const FString& Room, const FVector_NetQuantize Center)
{
    SonarRoom = Room;
    SonarCenter = Center;
    SonarUntil = GetWorld()->GetTimeSeconds() + HouseChaosTuning::SonarSeconds;
    if (IsPlayedHere()) { UGameplayStatics::PlaySound2D(this, SonarSound); }
}

void AHouseSeeker::ClientBamboozled_Implementation(const FVector_NetQuantize Where)
{
    BamboozledLine = TEXT("BAMBOOZLED!");
    BamboozledAt = Where;
    BamboozledUntil = GetWorld()->GetTimeSeconds() + HouseSlapstickTuning::BamboozledSeconds;
}

void AHouseSeeker::ClientJustAProp_Implementation(const FString& PropName, const FVector_NetQuantize Where)
{
    BamboozledLine = FString::Printf(TEXT("JUST %s!"), *HouseProps::WithArticle(PropName).ToUpper());
    BamboozledAt = Where;
    BamboozledUntil = GetWorld()->GetTimeSeconds() + HouseSlapstickTuning::BamboozledSeconds;
    if (APlayerController* Player = Cast<APlayerController>(GetController()))
    {
        Player->AddPitchInput(-1.6f);
        Player->AddYawInput(FMath::FRandRange(-1.f, 1.f));
    }
}

void AHouseSeeker::FinishBedCheck(const EHouseBedTell Tell, const FVector& Where)
{
    if (Tell == EHouseBedTell::None)
    {
        BeginSpotCheckRecovery(0.f);
        TiptoeUntil = HouseMischief::ServerNow(GetWorld()) + HouseBedtimeTuning::TiptoeSeconds;
        ApplySlowdowns();
        ForceNetUpdate();
    }
    ClientBedCheck(Tell, Where);
}

void AHouseSeeker::ClientBedCheck_Implementation(const EHouseBedTell Tell, const FVector_NetQuantize Where)
{
    static const TCHAR* const Lines[] = {TEXT("Aww... fast asleep."), TEXT("AHA! CHOCOLATE ON YOUR FACE!"), TEXT("AHA! WHAT'S THAT IN YOUR HAND?"), TEXT("AHA! OUT OF BREATH?"),
        TEXT("AHA! NICE SOCK!"), TEXT("AHA! I HEARD THAT TUMMY!")};
    BamboozledLine = Lines[FMath::Min(static_cast<int32>(Tell), static_cast<int32>(UE_ARRAY_COUNT(Lines)) - 1)];
    BamboozledAt = Where;
    BamboozledUntil = GetWorld()->GetTimeSeconds() + HouseSlapstickTuning::BamboozledSeconds;
}

void AHouseSeeker::ClientWhoIsAwake_Implementation()
{
    BamboozledLine = TEXT("WHO'S AWAKE?!");
    BamboozledAt = GetActorLocation() + GetActorForwardVector() * 420.0 + FVector(0, 0, 60);
    BamboozledUntil = GetWorld()->GetTimeSeconds() + HouseSlapstickTuning::BamboozledSeconds;
}

void AHouseSeeker::Recoil(const FString& PropName, const FVector& Where)
{
    if (!HasAuthority() || bPassedOut)
    {
        return;
    }
    FumbleCharge();
    StartSlipperCooldown(HouseDisguiseTuning::RecoilSeconds);
    ClientJustAProp(PropName, Where);
}

bool AHouseSeeker::IsFlashlightOn() const { return Flashlight && Flashlight->IsVisible(); }

void AHouseSeeker::SetFlashlight(const bool bOn)
{
    const bool bShine = bOn && !bPassedOut;
    if (bShine == IsFlashlightOn())
    {
        return;
    }
    if (!Flashlight)
    {
        Flashlight = NewObject<USpotLightComponent>(this, TEXT("Flashlight"));
        Flashlight->SetupAttachment(GetRootComponent());
        Flashlight->SetUsingAbsoluteRotation(true);
        Flashlight->SetMobility(EComponentMobility::Movable);
        Flashlight->SetIntensityUnits(ELightUnits::Candelas);
        Flashlight->SetIntensity(HouseChaosTuning::FlashlightCandelas);
        Flashlight->SetLightColor(FLinearColor(1.f, 0.93f, 0.78f));
        Flashlight->SetAttenuationRadius(2600.f);
        Flashlight->SetInnerConeAngle(11.f);
        Flashlight->SetOuterConeAngle(25.f);
        Flashlight->SetSourceRadius(3.f);
        Flashlight->SetCastShadows(true);
        Flashlight->SetLightingChannels(true, true, true);
        Flashlight->RegisterComponent();
    }
    Flashlight->SetVisibility(bShine);
    AimFlashlight();
    if (bShine)
    {
        UGameplayStatics::SpawnSoundAttached(FlashlightSound, GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
            true, 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 400.f, 1800.f));
    }
}

void AHouseSeeker::AimFlashlight()
{
    if (IsFlashlightOn())
    {
        // Held out in front of her at eye height, so she never shadows her own beam.
        const FRotator Aim = GetBaseAimRotation();
        const FVector Eyes = GetActorLocation() + FVector(0, 0, BaseEyeHeight);
        Flashlight->SetWorldLocationAndRotation(Eyes + FRotator(0.f, Aim.Yaw, 0.f).RotateVector(FVector(62, 18, -22)), Aim);
    }
}

bool AHouseSeeker::SilenceAppliance(AHouseAppliance* Appliance)
{
    double Distance = 0.0;
    return HasAuthority() && IsValid(Appliance) && !bPassedOut && !CarriedKid && AllowsMovementInput() &&
        CanReachPoint(Appliance->GetInteractPoint(), *Appliance, HouseMischiefTuning::ServerRangeSlack, Distance) && Appliance->TurnOff(*this);
}

void AHouseSeeker::ServerSilenceAppliance_Implementation(AHouseAppliance* Appliance) { SilenceAppliance(Appliance); }

bool AHouseSeeker::ReactToStink()
{
    if (!HasAuthority() || bPassedOut || GetRoundPhase() != EHousePhase::Hunt)
    {
        return false;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    if (IsStinkImmune(Now))
    {
        return false;
    }
    // "Stink Stagger": slowed, gagging, and the slipper fumbled out of a charge.
    StinkSlowUntil = Now + HouseFartTuning::MomSlowSeconds;
    FumbleCharge();
    ApplySlowdowns();
    MulticastStinkReaction();
    Bark(EHouseVoiceEvent::Mom_Stink);
    ForceNetUpdate();
    return true;
}

void AHouseSeeker::MulticastStinkReaction_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (IsLocallyControlled())
    {
        DropLocalCharge();
        if (APlayerController* PC = Cast<APlayerController>(GetController()))
        {
            // A small recoil, like turning away from the smell.
            PC->AddPitchInput(-0.6f);
            PC->AddYawInput(FMath::FRandRange(-0.9f, 0.9f));
        }
    }
}

bool AHouseSeeker::CanCrouch() const
{
    return AllowsMovementInput() && !CarriedKid && GetCharacterMovement()->IsMovingOnGround() && Super::CanCrouch();
}

UAnimSequence* AHouseSeeker::GetCrouchWalk() const
{
    const double Angle = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, GetVelocity().Rotation().Yaw);
    return FMath::Abs(Angle) < 50.0 ? CrouchWalk : FMath::Abs(Angle) > 130.0 ? CrouchBack : Angle < 0.0 ? CrouchLeft : CrouchRight;
}

void AHouseSeeker::BindKeys(UInputComponent& Input)
{
    Super::BindKeys(Input);
    const FHouseBindings& Keys = FHouseBindings::Get();
    Keys.Bind(Input, EHouseAction::Throw, IE_Pressed, this, &ThisClass::RequestThrow);
    Keys.Bind(Input, EHouseAction::Aim, IE_Pressed, this, &ThisClass::BeginAimCharge);
    Keys.Bind(Input, EHouseAction::Aim, IE_Released, this, &ThisClass::EndAimCharge);
    Keys.Bind(Input, EHouseAction::Interact, IE_Pressed, this, &ThisClass::InteractWithKid);
    Keys.Bind(Input, EHouseAction::NannyCam, IE_Pressed, this, &ThisClass::UseCamKey);
    // The pad's button is shared with an emote: see AHouseController::PadUp.
    Keys.Bind(Input, EHouseAction::Monitor, IE_Pressed, this, &ThisClass::MonitorPressed, false);
    Keys.Bind(Input, EHouseAction::Monitor, IE_Released, this, &ThisClass::MonitorReleased, false);
}

FVector2D AHouseSeeker::AssistAim(const FVector2D& Look, const float DeltaSeconds)
{
    APlayerController* Player = GetController<APlayerController>();
    if (!bLocalCharging || !Player)
    {
        return Look;
    }
    FVector Eye;
    FRotator View;
    Player->GetPlayerViewPoint(Eye, View);
    const AHouseHider* Nearest = nullptr;
    FVector2D Best(HouseAimAssist::ConeDegrees, 0.0);
    for (const AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (Kid->Detention != EHouseDetention::Free || Kid->HideSpot || Kid->GetDisguise()->IsDisguised() ||
            FVector::DistSquared(Kid->GetActorLocation(), GetActorLocation()) > FMath::Square(HouseAimAssist::Reach))
        {
            continue;
        }
        const FRotator Off = ((Kid->GetActorLocation() - Eye).Rotation() - View).GetNormalized();
        if (const FVector2D ToKid(Off.Yaw, Off.Pitch); ToKid.SizeSquared() < Best.SizeSquared())
        {
            Best = ToKid;
            Nearest = Kid;
        }
    }
    if (!Nearest)
    {
        return Look;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseAimAssist), false, this);
    Query.AddIgnoredActor(Nearest);
    Query.AddIgnoredActor(Slipper);
    if (GetWorld()->LineTraceTestByChannel(Eye, Nearest->GetActorLocation(), ECC_Visibility, Query))
    {
        return Look;
    }
    if (!Player->IsLookInputIgnored())
    {
        Player->RotationInput.Yaw += HouseAimAssist::Lean(Look, Best, DeltaSeconds);
    }
    return HouseAimAssist::Slow(Look, Best);
}

bool AHouseSeeker::AllowsMovementInput() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    return State && State->Round.Phase == EHousePhase::Hunt && Now >= StunnedUntil && Now >= CheckBusyUntil && Now >= PredictedCheckUntil;
}

bool AHouseSeeker::CanEmote() const
{
    const bool bBusy = bPassedOut || IsLegoHopping(HouseMischief::ServerNow(GetWorld())) || CarriedKid || bIsChargingSlipper || bLocalCharging ||
        (GetRoundPhase() == EHousePhase::Hunt && !AllowsMovementInput());
    return !bBusy && Super::CanEmote();
}

bool AHouseSeeker::DetentionCheckAllowed() const
{
    return !bPassedOut && !CarriedKid && (!Slipper || !Slipper->bInFlight) && AllowsMovementInput();
}

void AHouseSeeker::RefreshSkin()
{
    if (GetNetMode() != NM_DedicatedServer && !HasRetargetedBody())
    {
        HouseSkins::ApplyMomSkin(GetMesh(), SkinSolidMaterial, SkinCosmetics);
    }
}

float AHouseSeeker::GetSlipperCooldownRemaining(double ServerNow) const
{
    double Remaining = 0.0;
    if (StunnedUntil > ServerNow)
    {
        Remaining = FMath::Max(Remaining, StunnedUntil - ServerNow);
    }
    if (SlipperCooldownUntil > ServerNow)
    {
        Remaining = FMath::Max(Remaining, SlipperCooldownUntil - ServerNow);
    }
    return FMath::Max(0.f, static_cast<float>(Remaining));
}

float AHouseSeeker::GetSlipperCooldownRatio(double ServerNow) const
{
    const float Remaining = GetSlipperCooldownRemaining(ServerNow);
    if (Remaining <= 0.f)
    {
        return 0.f;
    }
    const float Total = (StunnedUntil > ServerNow) ? GetStunSeconds() : FMath::Max(0.25f, SlipperCooldownDuration);
    return FMath::Clamp(Remaining / Total, 0.f, 1.f);
}

float AHouseSeeker::GetChargeAlpha() const
{
    const bool bCharging = IsLocallyControlled() ? bLocalCharging : bIsChargingSlipper;
    if (!bCharging || !GetWorld())
    {
        return 0.f;
    }
    const double StartAt = IsLocallyControlled() ? LocalChargeStartedAt : ServerChargeStartedAt;
    if (StartAt < 0.0)
    {
        return 0.f;
    }
    const float Held = FMath::Max(0.f, static_cast<float>(GetWorld()->GetTimeSeconds() - StartAt));
    return FMath::Clamp(Held / HouseSlipperTuning::MaxChargeSeconds, 0.f, 1.f);
}

bool AHouseSeeker::IsSlipperReady(double ServerNow) const
{
    return AllowsMovementInput() && !CarriedKid && Slipper && !Slipper->bInFlight &&
        GetSlipperCooldownRemaining(ServerNow) <= 0.f && !IsStinkFumbling(ServerNow) && !IsLegoFumbling(ServerNow);
}

void AHouseSeeker::BeginAimCharge()
{
    if (!IsLocallyControlled())
    {
        return;
    }
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double ServerNow = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    if (!IsSlipperReady(ServerNow))
    {
        return;
    }
    bLocalCharging = true;
    LocalChargeStartedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
    ServerSetCharging(true);
}

void AHouseSeeker::EndAimCharge()
{
    if (!IsLocallyControlled())
    {
        return;
    }
    if (bLocalCharging)
    {
        bLocalCharging = false;
        LocalChargeStartedAt = -1.0;
        AimPreview->Hide();
        ServerSetCharging(false);
    }
}

void AHouseSeeker::OnRep_ChargingSlipper()
{
    if (bIsChargingSlipper && !IsLocallyControlled() && GetWorld())
    {
        ServerChargeStartedAt = GetWorld()->GetTimeSeconds();
    }
    else if (!bIsChargingSlipper)
    {
        ServerChargeStartedAt = -1.0;
    }
}

void AHouseSeeker::ServerSetCharging_Implementation(bool bCharging)
{
    UHouseMomGuard::NoteInput(GetController());
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    if (bCharging && IsSlipperReady(Now))
    {
        bIsChargingSlipper = true;
        ServerChargeStartedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    }
    else
    {
        bIsChargingSlipper = false;
        ServerChargeStartedAt = -1.0;
    }
    ForceNetUpdate();
}

void AHouseSeeker::RequestThrow()
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double ServerNow = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    const float ChargeAlpha = GetChargeAlpha();
    if (bLocalCharging)
    {
        bLocalCharging = false;
        LocalChargeStartedAt = -1.0;
        AimPreview->Hide();
    }
    const bool bReady = IsLocallyControlled() && IsSlipperReady(ServerNow);
    if (bReady)
    {
        if (const APlayerController* PC = Cast<APlayerController>(GetController()))
        {
            if (AHouseHUD* HUD = Cast<AHouseHUD>(PC->GetHUD()))
            {
                HUD->NotifySlipperThrown(ChargeAlpha);
            }
        }
    }
    FVector Spawn = FVector::ZeroVector, Velocity = FVector::ForwardVector;
    uint8 ThrowId = 0;
    if (bReady)
    {
        float GravityScale = 0.f;
        ComputeThrowTrajectory(ChargeAlpha, Spawn, Velocity, GravityScale);
        if (!HasAuthority())
        {
            PlayThrowAnim(ChargeAlpha);
            ThrowId = Slipper->PredictThrow(Velocity, ChargeAlpha, Spawn);
        }
    }
    ServerThrow(ChargeAlpha, Spawn, Velocity.GetSafeNormal(), ServerNow, ThrowId);
}

bool AHouseSeeker::IsThrowPlausible(const FVector& Spawn) const
{
    constexpr double Reach = 190.0;
    const FVector Chest = GetActorLocation() + FVector(0.0, 0.0, 62.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSlipperSpawnCheck), false, this);
    Query.AddIgnoredActor(Slipper);
    return !Spawn.ContainsNaN() && FVector::DistSquared(Spawn, Chest) <= FMath::Square(Reach) &&
        !GetWorld()->LineTraceTestByChannel(Chest, Spawn, ECC_WorldStatic, Query);
}

void AHouseSeeker::ClientRefuseThrow_Implementation(const uint8 ThrowId)
{
    if (Slipper)
    {
        Slipper->RefuseThrow(ThrowId);
    }
}

void AHouseSeeker::ServerThrow_Implementation(const float ClientChargeAlpha, const FVector_NetQuantize10 Spawn, const FVector_NetQuantizeNormal Direction,
    const double ThrownAt, const uint8 ThrowId)
{
    UHouseMomGuard::NoteInput(GetController());
    // The press that began the charge may have been held up on its way more than the one that ends it.
    const float ChargeSlack = IsPlayedRemotely() ? 0.2f : 0.08f;
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    float VerifiedCharge = 0.f;
    if (bIsChargingSlipper && GetWorld() && ServerChargeStartedAt >= 0.0)
    {
        const float ServerHeld = FMath::Max(0.f, static_cast<float>(GetWorld()->GetTimeSeconds() - ServerChargeStartedAt)) + ChargeSlack;
        const float MaxAllowed = FMath::Clamp(ServerHeld / HouseSlipperTuning::MaxChargeSeconds, 0.f, 1.f);
        VerifiedCharge = FMath::Clamp(ClientChargeAlpha, 0.f, MaxAllowed);
    }

    // The client has let go of the charge either way, so a refused throw must not leave Mom winding up.
    bIsChargingSlipper = false;
    ServerChargeStartedAt = -1.0;
    ForceNetUpdate();
    // A remote Mom's own machine may have seen the last cooldown out a touch sooner.
    if (!IsSlipperReady(ThrowId != 0 ? Now + HouseSlipperTuning::MaxGraceSeconds * 0.5 : Now))
    {
        if (ThrowId != 0) { ClientRefuseThrow(ThrowId); }
        return;
    }

    FVector SpawnLoc, LaunchVel;
    float GravityScale = HouseSlipperTuning::BaseGravityScale;
    ComputeThrowTrajectory(VerifiedCharge, SpawnLoc, LaunchVel, GravityScale);

    MulticastPlayThrowAnim(VerifiedCharge);
    if (ThrowId != 0 && IsThrowPlausible(Spawn) && !Direction.IsNearlyZero())
    {
        SpawnLoc = Spawn;
        LaunchVel = Direction;
    }
    Slipper->Throw(LaunchVel.GetSafeNormal(), VerifiedCharge, &SpawnLoc, ThrowId != 0 ? ThrownAt : 0.0, ThrowId);
}

void AHouseSeeker::NotifySlipperOutcome(const EHouseSlipperImpact Impact, const bool bBanked)
{
    if (!HasAuthority())
    {
        return;
    }
    if (Impact == EHouseSlipperImpact::KidBonk || Impact == EHouseSlipperImpact::SpotFlush)
    {
        const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
        StartSlipperCooldown(GetHitCooldownSeconds() * (Chaos && Chaos->IsOverdrive() ? HouseChaosTuning::OverdriveSlipperCooldown : 1.f));
    }
    ClientNotifySlipperFeedback(Impact, bBanked);
}

float AHouseSeeker::GetStunSeconds() const { return GetUsualStunSeconds() * HouseRules::Get(GetWorld()).CooldownScale; }

void AHouseSeeker::StartSlipperCooldown(const float UsualSeconds)
{
    const float Seconds = UsualSeconds * HouseRules::Get(GetWorld()).CooldownScale;
    SlipperCooldownDuration = Seconds;
    SlipperCooldownUntil = HouseMischief::ServerNow(GetWorld()) + Seconds;
    GetWorldTimerManager().SetTimer(SlipperReadyTimer, this, &ThisClass::RevealSlipperInHand, Seconds, false);
    ForceNetUpdate();
}

void AHouseSeeker::RevealSlipperInHand()
{
    if (HasAuthority() && IsValid(Slipper))
    {
        Slipper->SetHandHidden(false);
    }
}

void AHouseSeeker::ClientNotifySlipperFeedback_Implementation(const EHouseSlipperImpact Impact, const bool bBanked)
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController())
    {
        return;
    }
    if (Impact == EHouseSlipperImpact::KidBonk || Impact == EHouseSlipperImpact::SpotFlush)
    {
        PC->AddPitchInput(-0.85f);
        PC->AddYawInput(FMath::FRandRange(-0.55f, 0.55f));
        // A harder throw pops higher, and one off a wall rings as well.
        const float Charge = Slipper ? Slipper->GetFlight().ChargeAlpha : 0.f;
        UGameplayStatics::PlaySound2D(this, HitPopSound, 0.8f, FMath::Lerp(0.94f, 1.16f, Charge) * (bBanked ? 1.12f : 1.f));
        if (bBanked) { UGameplayStatics::PlaySound2D(this, BankChimeSound, 0.7f); }
    }
    if (AHouseHUD* HUD = Cast<AHouseHUD>(PC->GetHUD()))
    {
        HUD->NotifySlipperHitmarker(Impact);
    }
}

void AHouseSeeker::UpdateAimChargeState(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const bool bChargingVisual = IsLocallyControlled() ? bLocalCharging : bIsChargingSlipper;
    const float TargetWindup = (bChargingVisual && !bPassedOut && !CarriedKid) ? (0.35f + 0.65f * GetChargeAlpha()) : 0.f;
    ChargeWindupAlpha = FMath::FInterpTo(ChargeWindupAlpha, TargetWindup, DeltaSeconds, 16.f);

    if (ChargeWindupAlpha > 0.01f)
    {
        FRotator MeshRot = GetMesh()->GetRelativeRotation();
        MeshRot.Yaw += ChargeWindupAlpha * 24.f;
        MeshRot.Roll -= ChargeWindupAlpha * 8.f;
        GetMesh()->SetRelativeRotation(MeshRot);
    }

    if (!IsLocallyControlled())
    {
        return;
    }

    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double ServerNow = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    if (!bLocalCharging || !IsSlipperReady(ServerNow))
    {
        if (bLocalCharging && !IsSlipperReady(ServerNow))
        {
            bLocalCharging = false;
            LocalChargeStartedAt = -1.0;
            ServerSetCharging(false);
        }
        AimPreview->Hide();
        CameraFovBoost = 0.f;
        return;
    }
    if (!IsPlayedHere())
    {
        return;
    }
    CameraFovBoost = HouseFeel::SniperZoom;

    const float ChargeAlpha = GetChargeAlpha();
    FVector SimPos, SimVel;
    float GravityScale = HouseSlipperTuning::BaseGravityScale;
    ComputeThrowTrajectory(ChargeAlpha, SimPos, SimVel, GravityScale);

    AimPreview->Show(*Slipper, SimPos, SimVel, GravityScale, ChargeAlpha);
}

void AHouseSeeker::InteractWithKid()
{
    if (!CarriedKid && !FindDownedKid())
    {
        if (AHouseEventPhone* Phone = FindRingingPhone())
        {
            ServerAnswerPhone(Phone);
            return;
        }
        if (AHouseAppliance* Appliance = FindNoisyAppliance())
        {
            ServerSilenceAppliance(Appliance);
            return;
        }
        if (AHouseFixture* Fixture = FindFixture())
        {
            ServerUseFixture(Fixture);
            return;
        }
        if (AHouseSpot* Spot = FindNearbySpot())
        {
            if (AHouseController* PC = Cast<AHouseController>(GetController()))
            {
                PC->RequestInteract(Spot);
                return;
            }
        }
        if (AHouseLaundryChute* Chute = FindChute())
        {
            ServerTryChute(Chute);
            return;
        }
    }
    ServerInteractWithKid();
}

void AHouseSeeker::ServerInteractWithKid_Implementation()
{
    UHouseMomGuard::NoteInput(GetController());
    HandleCarryInteraction();
}

void AHouseSeeker::HandleCarryInteraction()
{
    if (!HasAuthority() || !AllowsMovementInput() || (Slipper && Slipper->bInFlight))
    {
        return;
    }
    if (CarriedKid)
    {
        if (AHouseCage* Cage = AHouseCage::FindReachable(*this))
        {
            Cage->Deposit(*this);
        }
        return;
    }
    if (AHouseHider* Kid = FindDownedKid())
    {
        const FVector Pickup = Kid->GetActorLocation();
        if (Kid->PickUp(*this))
        {
            CarriedKid = Kid;
            SetCarryGesture(false, Pickup);
            Bark(EHouseVoiceEvent::Mom_CatchKid);
        }
        return;
    }
    if (AHouseSpot* Spot = FindNearbySpot())
    {
        HandleCheckSpotRequest(Spot);
    }
}

bool AHouseSeeker::HandleCheckSpotRequest(AHouseSpot* Spot)
{
    double Distance = 0.0;
    return HasAuthority() && IsValid(Spot) && CanReachSpot(*Spot, HouseMischiefTuning::ServerRangeSlack, Distance) && Spot->BeginManualCheck(*this);
}

bool AHouseSeeker::HandleInteractRequest(AActor* Target, const double PressedAt)
{
    return HandleCheckSpotRequest(Cast<AHouseSpot>(Target));
}

void AHouseSeeker::PredictInteract(AActor& Target)
{
    PredictedCheckUntil = HouseMischief::ServerNow(GetWorld()) + HouseHidingTiming::MomCheckWindup;
    PlayCheckAnim(static_cast<float>((Target.GetActorLocation() - GetActorLocation()).Rotation().Yaw));
}

void AHouseSeeker::RollBackInteract()
{
    PredictedCheckUntil = 0.0;
    if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
    {
        Anim->StopSlotAnimation(0.1f, TEXT("DefaultSlot"));
    }
}

void AHouseSeeker::BeginSpotCheck(const AHouseSpot& Spot, float WindupSeconds)
{
    if (!HasAuthority())
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    CheckBusyUntil = Now + WindupSeconds;
    if (!IsPlayedRemotely())
    {
        // A remote Mom has let go of the keys herself, and brakes the same way in both places.
        GetCharacterMovement()->StopMovementImmediately();
    }
    const float FacingYaw = (Spot.GetActorLocation() - GetActorLocation()).Rotation().Yaw;
    MulticastPlayCheckAnim(FacingYaw);
    ForceNetUpdate();
}

void AHouseSeeker::BeginSpotCheckRecovery(float RecoverySeconds)
{
    if (!HasAuthority())
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    CheckBusyUntil = FMath::Max(CheckBusyUntil, Now + RecoverySeconds);
    ForceNetUpdate();
}

AHouseSpot* AHouseSeeker::FindNearbySpot() const
{
    if (!GetWorld())
    {
        return nullptr;
    }
    AHouseSpot* Best = nullptr;
    double BestDistance = UE_DOUBLE_BIG_NUMBER;
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(GetWorld()))
    {
        double Distance = 0.0;
        if (CanReachSpot(*Spot, 0.f, Distance) && Distance < BestDistance)
        {
            Best = Spot;
            BestDistance = Distance;
        }
    }
    return Best;
}

bool AHouseSeeker::CanReachSpot(const AHouseSpot& Spot, const float Slack, double& OutDistanceSq) const
{
    const FVector Hold = Spot.GetHoldPoint(GetActorLocation());
    OutDistanceSq = FVector::DistSquared(GetActorLocation(), Hold);
    if (OutDistanceSq >= FMath::Square(265.0 + Slack) || !Spot.CanManualCheck(*this))
    {
        return false;
    }
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMomSpotCheck), false, this);
    const FVector Entrance = Spot.IsBed() ? Hold : Spot.GetExitLocation() + FVector(0, 0, 45.f);
    // She bends over a bed instead of feeling for it through the footboard.
    const FVector From(FVector2D(GetActorLocation()), Spot.IsBed() ? FMath::Max(GetActorLocation().Z, Hold.Z) : GetActorLocation().Z);
    return !GetWorld()->LineTraceSingleByChannel(Hit, From, Entrance, ECC_Visibility, Query) || Hit.GetActor() == &Spot;
}

void AHouseSeeker::AnimateSetDown(const FVector& Seat)
{
    SetCarryGesture(true, Seat);
}

void AHouseSeeker::SetCarryGesture(bool bSetDown, const FVector& Target)
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    CarryGesture.StartedAt = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    CarryGesture.bSetDown = bSetDown;
    CarryGesture.FacingYaw = (Target - GetActorLocation()).Rotation().Yaw;
    ForceNetUpdate();
}

void AHouseSeeker::UpdateCarryAnimation()
{
    UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    if (GetNetMode() == NM_DedicatedServer || !Anim)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const float Duration = CarryGesture.bSetDown ? HousePlaypenTiming::Place : HousePlaypenTiming::Lift;
    const double Elapsed = FMath::Max(0.0, Now - CarryGesture.StartedAt);
    const bool bGesturing = !bPassedOut && CarryGesture.StartedAt >= 0.0 && Elapsed < Duration;
    if ((bGesturing || !CarriedKid || bPassedOut) && CarryHoldMontage)
    {
        Anim->Montage_Stop(.13f, CarryHoldMontage);
        CarryHoldMontage = nullptr;
    }
    if (bGesturing)
    {
        const float MotionFraction = static_cast<float>(Elapsed / Duration);
        if (PlayedCarryGestureAt != CarryGesture.StartedAt && LiftAnim && !LiftAnim->HasRootMotion())
        {
            PlayedCarryGestureAt = CarryGesture.StartedAt;
            const float Length = LiftAnim->GetPlayLength();
            const float Position = Length * (CarryGesture.bSetDown ? 1.f - MotionFraction : MotionFraction);
            const float Rate = Length / Duration * (CarryGesture.bSetDown ? -1.f : 1.f);
            Anim->PlaySlotAnimationAsDynamicMontage(LiftAnim, TEXT("DefaultSlot"), .10f, .14f, Rate, 1,
                -1.f, FMath::Clamp(Position, 0.f, Length - UE_KINDA_SMALL_NUMBER));
        }
        FRotator MeshRotation = GetMesh()->GetRelativeRotation();
        const float FaceWeight = FMath::Sin(PI * MotionFraction);
        MeshRotation.Yaw += FaceWeight * FMath::Clamp(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,
            static_cast<double>(CarryGesture.FacingYaw)), -65.0, 65.0);
        GetMesh()->SetRelativeRotation(MeshRotation);
    }
    else if (CarriedKid && !bPassedOut && CarryHoldAnim &&
        (!CarryHoldMontage || !Anim->Montage_IsActive(CarryHoldMontage)))
    {
        CarryHoldMontage = Anim->PlaySlotAnimationAsDynamicMontage(CarryHoldAnim, TEXT("DefaultSlot"), .18f, .16f,
            1.f, 1, -1.f, CarryHoldAnim->GetPlayLength() * .5f);
        if (CarryHoldMontage)
        {
            Anim->Montage_Pause(CarryHoldMontage);
        }
    }
}

AHouseHider* AHouseSeeker::FindDownedKid() const
{
    if (!CanCarry())
    {
        return nullptr;
    }
    const FVector Origin = GetActorLocation();
    AHouseHider* Closest = nullptr;
    double DistanceLimit = FMath::Square(IsPlayedRemotely() ? 180.0 + HouseMischiefTuning::ServerRangeSlack : 180.0);
    for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(GetWorld()))
    {
        if (Kid->Detention != EHouseDetention::Downed)
        {
            continue;
        }
        const FVector Target = Kid->GetActorLocation() + FVector(0, 0, 15);
        const double Distance = FVector::DistSquared(Origin, Target);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseCarryReach), false, this);
        Query.AddIgnoredActor(Kid);
        if (Distance < DistanceLimit && !GetWorld()->LineTraceTestByChannel(Origin, Target, ECC_Visibility, Query))
        {
            Closest = Kid;
            DistanceLimit = Distance;
        }
    }
    return Closest;
}

void AHouseSeeker::ClearCarriedKid(const AHouseHider& Kid)
{
    if (CarriedKid == &Kid)
    {
        CarriedKid = nullptr;
        ForceNetUpdate();
    }
}

bool AHouseSeeker::ComputeThrowTrajectory(float ChargeAlpha, FVector& OutSpawn, FVector& OutVelocity, float& OutGravityScale) const
{
    const float ClampedCharge = FMath::Clamp(ChargeAlpha, 0.f, 1.f);
    const float Speed = IsValid(Slipper) ? Slipper->GetLaunchSpeed(ClampedCharge)
        : FMath::Lerp(HouseSlipperTuning::BaseThrowSpeed, HouseSlipperTuning::ChargedThrowSpeed, ClampedCharge);
    OutGravityScale = IsValid(Slipper) ? Slipper->GetLaunchGravityScale(ClampedCharge)
        : FMath::Lerp(HouseSlipperTuning::BaseGravityScale, HouseSlipperTuning::ChargedGravityScale, ClampedCharge);

    const FVector ChestOrigin = GetActorLocation() + FVector(0.f, 0.f, 62.f) + GetActorRightVector() * 14.f;
    const FVector RawHand = IsValid(Slipper) ? Slipper->GetActorLocation() : (ChestOrigin + GetActorRightVector() * 34.f);
    OutSpawn = RawHand;

    const FVector Aim = GetControlRotation().Vector();
    const APlayerController* Player = Cast<APlayerController>(GetController());
    FVector ViewOrigin = ChestOrigin;
    FRotator ViewRotation = GetControlRotation();
    if (Player)
    {
        Player->GetPlayerViewPoint(ViewOrigin, ViewRotation);
    }

    if (const UWorld* World = GetWorld())
    {
        FCollisionQueryParams SweepQuery(SCENE_QUERY_STAT(HouseSlipperSpawnSweep), false, this);
        if (IsValid(Slipper))
        {
            SweepQuery.AddIgnoredActor(Slipper);
        }
        FHitResult HandSweep;
        if (World->SweepSingleByChannel(HandSweep, ChestOrigin, RawHand, FQuat::Identity,
            ECC_WorldStatic, FCollisionShape::MakeSphere(17.f), SweepQuery))
        {
            const FVector BackDir = (ChestOrigin - RawHand).GetSafeNormal();
            OutSpawn = HandSweep.Location + BackDir * 4.f;
        }

        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSlipperAim), false, this);
        if (IsValid(Slipper))
        {
            Query.AddIgnoredActor(Slipper);
        }
        FHitResult Center;
        const FVector Far = ViewOrigin + Aim * 8500.f;
        World->LineTraceSingleByChannel(Center, ViewOrigin, Far, ECC_Visibility, Query);
        FVector AimPoint = Center.bBlockingHit ? FVector(Center.ImpactPoint) : Far;

        const double ForwardDist = FVector::DotProduct(AimPoint - ViewOrigin, Aim);
        if (ForwardDist < 160.0)
        {
            AimPoint = ViewOrigin + Aim * 650.0;
        }

        const double TravelDist = FVector::Distance(OutSpawn, AimPoint);
        const double TimeEst = FMath::Clamp(TravelDist / Speed, 0.0, 0.55);
        const double GravZ = FMath::Abs(World->GetGravityZ());
        AimPoint.Z += 0.5 * GravZ * OutGravityScale * TimeEst * TimeEst;

        FVector Direction = (AimPoint - OutSpawn).GetSafeNormal();
        if (FVector::DotProduct(Aim, Direction) < 0.25)
        {
            Direction = Aim;
        }

        const FVector Intended = Direction;
        double BestDot = FMath::Cos(FMath::DegreesToRadians(3.5));
        for (AHouseHider* Kid : UHouseWorldRegistry::Get<AHouseHider>(World))
        {
            if (Kid->Detention != EHouseDetention::Free || Kid->HideSpot || Kid->HasJailbreakGrace() ||
                Kid->HasDodgeRollInvulnerability() || Kid->GetDisguise()->IsDisguised() || Kid->IsActorBeingDestroyed())
            {
                continue;
            }
            const FVector ToHider = Kid->GetActorLocation() - OutSpawn;
            const double Dot = FVector::DotProduct(ToHider.GetSafeNormal(), Intended);
            if (Dot <= BestDot || ToHider.SizeSquared() > FMath::Square(1700.f))
            {
                continue;
            }
            FHitResult Cover;
            if (!World->LineTraceSingleByChannel(Cover, OutSpawn, Kid->GetActorLocation(), ECC_Visibility, Query) || Cover.GetActor() == Kid)
            {
                BestDot = Dot;
                FVector MagAim = Kid->GetActorLocation();
                const double MagTime = FMath::Clamp(ToHider.Size() / Speed, 0.0, 0.55);
                MagAim.Z += 0.5 * GravZ * OutGravityScale * MagTime * MagTime;
                Direction = (MagAim - OutSpawn).GetSafeNormal();
            }
        }

        OutVelocity = Direction * Speed;
        return true;
    }

    OutVelocity = Aim * Speed;
    return false;
}

void AHouseSeeker::Stun()
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || bPassedOut || !GetMesh()->GetPhysicsAsset())
    {
        return;
    }
    bIsChargingSlipper = false;
    ServerChargeStartedAt = -1.0;

    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const float Seconds = GetStunSeconds();
    StunnedUntil = Now + Seconds;

    StandUp();
    PassOutOrigin = GetActorLocation();
    PassOutAnchor = PassOutOrigin;
    PassOutImpulse = -GetActorForwardVector() * 115.f + FVector(0.f, 0.f, 45.f);
    bPassedOut = true;
    OnRep_PassedOut();
    ForceNetUpdate();

    GetWorldTimerManager().SetTimer(GetUpTimer, this, &ThisClass::BeginGetUpFromPassOut, Seconds * 0.65f);
    GetWorldTimerManager().SetTimer(StunTimer, this, &ThisClass::EndStun, Seconds);
}

void AHouseSeeker::OnRep_PassedOut()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (bPassedOut)
    {
        // Whether somebody crouches goes out to every machine but their own.
        if (GetLocalRole() == ROLE_AutonomousProxy) { StandUp(); }
        bLocalCharging = false;
        AimPreview->Hide();
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BodyMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
        BodyMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
        BodyMesh->SetLinearDamping(0.45f);
        BodyMesh->SetAngularDamping(0.85f);
        BodyMesh->SetSimulatePhysics(true);
        BodyMesh->WakeAllRigidBodies();
        BodyMesh->SetAllPhysicsLinearVelocity(PassOutImpulse);
        BodyMesh->AddAngularImpulseInDegrees(FVector(0.f, -240.f, FMath::FRandRange(-80.f, 80.f)), SeekerPelvis, true);
        if (GetNetMode() != NM_DedicatedServer && PassOutSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, PassOutSound, GetActorLocation(), 1.0f, FMath::FRandRange(0.92f, 1.05f));
        }
        bApplyPassOut = true;
        return;
    }

    if (bApplyPassOut)
    {
        BodyMesh->SetSimulatePhysics(false);
        BodyMesh->SetCollisionProfileName(TEXT("CharacterMesh"));
        SetActorLocation(PassOutAnchor, false, nullptr, ETeleportType::TeleportPhysics);
        BodyMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        RestMesh();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        if (Movement->MovementMode == MOVE_None)
        {
            Movement->SetMovementMode(MOVE_Falling);
        }
        bApplyPassOut = false;
    }
}

void AHouseSeeker::BeginGetUpFromPassOut()
{
    if (!HasAuthority() || !bPassedOut)
    {
        return;
    }

    UCapsuleComponent* Capsule = GetCapsuleComponent();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMomStand), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    const FVector RawPelvis = GetMesh()->GetSocketLocation(SeekerPelvis);
    const FVector Offset2D = (RawPelvis - PassOutOrigin).GetClampedToMaxSize2D(120.f);
    const FVector ClampedPelvis(PassOutOrigin.X + Offset2D.X, PassOutOrigin.Y + Offset2D.Y, RawPelvis.Z);
    const FVector Up(0.f, 0.f, 1.f);

    FHitResult Ground;
    FVector StandLocation = PassOutOrigin;
    if (GetWorld()->LineTraceSingleByChannel(Ground, ClampedPelvis + 45.f * Up, ClampedPelvis - 145.f * Up, ECC_Visibility, Query) &&
        Ground.ImpactNormal.Z >= 0.65f)
    {
        StandLocation = Ground.ImpactPoint + Up * (Capsule->GetScaledCapsuleHalfHeight() + 4.f);
    }

    if (GetWorld()->OverlapBlockingTestByProfile(StandLocation, FQuat::Identity, TEXT("Pawn"), Shape, Query))
    {
        StandLocation = PassOutOrigin;
    }

    PassOutAnchor = StandLocation;
    SetActorLocation(StandLocation, false, nullptr, ETeleportType::TeleportPhysics);
    bPassedOut = false;
    OnRep_PassedOut();
    MulticastPlayGetUpAnim();
    ForceNetUpdate();
}

void AHouseSeeker::EndStun()
{
    if (bPassedOut)
    {
        BeginGetUpFromPassOut();
    }
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

void AHouseSeeker::MulticastPlayGetUpAnim_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer || !GetUpAnim)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(GetUpAnim, TEXT("DefaultSlot"), 0.08f, 0.25f, 2.35f, 1);
    }
}

void AHouseSeeker::MulticastPlayThrowAnim_Implementation(const float ChargeAlpha)
{
    // A remote Mom's own machine played it as she let go.
    if (HasAuthority() || !IsLocallyControlled())
    {
        PlayThrowAnim(ChargeAlpha);
    }
}

void AHouseSeeker::PlayThrowAnim(const float ChargeAlpha)
{
    if (GetNetMode() == NM_DedicatedServer || !ThrowAnim)
    {
        return;
    }
    ChargeWindupAlpha = 0.f;
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        const float PlayRate = 1.48f + ChargeAlpha * 0.28f;
        AnimInst->PlaySlotAnimationAsDynamicMontage(ThrowAnim, TEXT("DefaultSlot"), 0.06f, 0.18f, PlayRate, 1);
    }
}

void AHouseSeeker::MulticastPlayCheckAnim_Implementation(const float FacingYaw)
{
    if (HasAuthority() || PredictedCheckUntil < HouseMischief::ServerNow(GetWorld()))
    {
        PlayCheckAnim(FacingYaw);
    }
}

void AHouseSeeker::PlayCheckAnim(const float FacingYaw)
{
    if (GetNetMode() == NM_DedicatedServer || !SpotCheckAnim)
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(SpotCheckAnim, TEXT("DefaultSlot"), 0.08f, 0.16f, 1.4f, 1);
    }
}

void AHouseSeeker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseSeeker, CarriedKid);
    DOREPLIFETIME(AHouseSeeker, CarryGesture);
    DOREPLIFETIME(AHouseSeeker, Slipper);
    DOREPLIFETIME(AHouseSeeker, StunnedUntil);
    DOREPLIFETIME(AHouseSeeker, SlipperCooldownUntil);
    DOREPLIFETIME(AHouseSeeker, SlipperCooldownDuration);
    DOREPLIFETIME(AHouseSeeker, bIsChargingSlipper);
    DOREPLIFETIME(AHouseSeeker, CheckBusyUntil);
    DOREPLIFETIME(AHouseSeeker, bPassedOut);
    DOREPLIFETIME(AHouseSeeker, PassOutAnchor);
    DOREPLIFETIME(AHouseSeeker, PassOutImpulse);
    DOREPLIFETIME(AHouseSeeker, StinkSlowUntil);
    DOREPLIFETIME(AHouseSeeker, LegoHopUntil);
    DOREPLIFETIME(AHouseSeeker, TiptoeUntil);
}
