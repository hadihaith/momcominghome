#include "HouseSeeker.h"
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
#include "HouseController.h"
#include "HouseGameMode.h"
#include "HouseGameState.h"
#include "HouseHUD.h"
#include "HouseHider.h"
#include "HouseMischief.h"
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
    constexpr int32 AimArcDotCount = 14;
}

AHouseSeeker::AHouseSeeker()
{
    SetBodySize(1.76f, 780.f);
    GetCharacterMovement()->SetCrouchedHalfHeight(112.f);
    CrouchedEyeHeight = 72.f;
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    SlipperClass = AHouseSlipper::StaticClass();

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
    ThrowAnim = ThrowAnimAsset.Object;
    GetUpAnim = GetUpAnimAsset.Object;
    PassOutSound = PassOutSoundAsset.Object;
    LiftAnim = LiftAsset.Object;
    CarryHoldAnim = CarryHoldAsset.Object;
    SpotCheckAnim = SpotCheckAsset.Object;
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> FingerWagAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_FingerWag"));
    EmoteFloorFlop = FingerWagAsset.Get();

    static ConstructorHelpers::FObjectFinder<USoundBase> CoughAsset(TEXT("/Game/House/Audio/Mom/SC_MomEw"));
    StinkCoughSound = CoughAsset.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> OwAsset(TEXT("/Game/House/Audio/Mischief/SC_MomOww"));
    static ConstructorHelpers::FObjectFinder<USoundBase> MutterAsset(TEXT("/Game/House/Audio/Mischief/SC_MomMutter"));
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> LegoHopAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_LegoHop"));
    LegoOwSound = OwAsset.Object;
    MutterSound = MutterAsset.Object;
    LegoHopAnim = LegoHopAsset.Get();
    static ConstructorHelpers::FObjectFinder<USoundBase> FlashlightAsset(TEXT("/Game/House/Audio/Chaos/SC_Flashlight"));
    static ConstructorHelpers::FObjectFinder<USoundBase> SonarAsset(TEXT("/Game/House/Audio/Chaos/SC_Sonar"));
    FlashlightSound = FlashlightAsset.Object;
    SonarSound = SonarAsset.Object;

    static ConstructorHelpers::FObjectFinder<USoundBase> StepWoodAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Wood"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepCarpetAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Carpet"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepTileAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Tile"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepStairsAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Mom_Stairs"));
    StepWoodSound = StepWoodAsset.Object;
    StepCarpetSound = StepCarpetAsset.Object;
    StepTileSound = StepTileAsset.Object;
    StepStairsSound = StepStairsAsset.Object;
    StepInnerRadius = HouseFootstepTuning::MomInnerRadius;
    StepFalloff = HouseFootstepTuning::MomFalloff;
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
    if (GetNetMode() != NM_DedicatedServer)
    {
        UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere"));
        UMaterialInterface* DotMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/House/Materials/M_SkinSolid"));
        if (SphereMesh)
        {
            for (int32 i = 0; i < AimArcDotCount; ++i)
            {
                UStaticMeshComponent* Dot = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("AimArcDot_%d"), i));
                Dot->SetupAttachment(RootComponent);
                Dot->SetUsingAbsoluteLocation(true);
                Dot->SetUsingAbsoluteRotation(true);
                Dot->SetUsingAbsoluteScale(true);
                Dot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Dot->SetGenerateOverlapEvents(false);
                Dot->SetCastShadow(false);
                Dot->SetStaticMesh(SphereMesh);
                Dot->SetVisibility(false);
                Dot->RegisterComponent();
                AimArcDots.Add(Dot);
                AimArcMaterials.Add(DotMaterial ? Dot->CreateDynamicMaterialInstance(0, DotMaterial) : nullptr);
            }
        }
    }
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
            if (Error.SizeSquared() > FMath::Square(18.0))
            {
                const FVector Vel = BodyMesh->GetPhysicsLinearVelocity(SeekerPelvis);
                BodyMesh->AddForce((Error * 42.f - Vel * 4.5f).GetClampedToMaxSize(9000.f), SeekerPelvis, true);
            }
        }
        SetActorLocation(PassOutAnchor, false, nullptr, ETeleportType::TeleportPhysics);
    }
    UpdateCarryAnimation();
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
    // Runs on the server and on Mom's own client so movement prediction agrees on the speed.
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (!Movement)
    {
        return;
    }
    const float BaseSpeed = GetClass()->GetDefaultObject<AHouseSeeker>()->GetCharacterMovement()->MaxWalkSpeed;
    const float Stink = IsStinkSlowed() ? HouseFartTuning::MomSlowMultiplier : 1.f;
    const float Lego = IsLegoHopping(HouseMischief::ServerNow(GetWorld())) ? HouseMischiefTuning::LegoSlowMultiplier : 1.f;
    const float Wanted = BaseSpeed * FMath::Min(Stink, Lego);
    if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Wanted))
    {
        Movement->MaxWalkSpeed = Wanted;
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
        HideAimArc();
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
    ForceNetUpdate();
    return true;
}

void AHouseSeeker::OnRep_LegoHop()
{
    if (GetNetMode() == NM_DedicatedServer || !IsLegoHopping(HouseMischief::ServerNow(GetWorld())))
    {
        return;
    }
    if (!ShoutAttenuation)
    {
        ShoutAttenuation = HouseMischief::MakeAttenuation(*this, 700.f, 5000.f);
    }
    if (LegoOwSound)
    {
        UGameplayStatics::SpawnSoundAttached(LegoOwSound, GetRootComponent(), NAME_None, FVector(0.f, 0.f, BaseEyeHeight),
            EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, ShoutAttenuation);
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
    if (HasAuthority())
    {
        MulticastMutter();
    }
}

void AHouseSeeker::MulticastMutter_Implementation()
{
    if (GetNetMode() != NM_DedicatedServer && MutterSound)
    {
        UGameplayStatics::SpawnSoundAttached(MutterSound, GetRootComponent(), NAME_None, FVector(0.f, 0.f, BaseEyeHeight),
            EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 350.f, 2000.f));
    }
}

AHouseAppliance* AHouseSeeker::FindNoisyAppliance() const
{
    AHouseAppliance* Best = nullptr;
    double BestDistance = FMath::Square(HouseMischiefTuning::ApplianceRange);
    for (AHouseAppliance* Appliance : UHouseWorldRegistry::Get<AHouseAppliance>(GetWorld()))
    {
        double Distance = 0.0;
        if (Appliance->IsRunning() && CanReachPoint(Appliance->GetInteractPoint(), *Appliance, Distance) && Distance < BestDistance)
        {
            Best = Appliance;
            BestDistance = Distance;
        }
    }
    return Best;
}

bool AHouseSeeker::CanReachPoint(const FVector& Point, const AActor& Target, double& OutDistanceSq) const
{
    OutDistanceSq = FVector::DistSquared2D(GetActorLocation(), Point);
    if (OutDistanceSq >= FMath::Square(HouseMischiefTuning::ApplianceRange) || FMath::Abs(Point.Z - GetActorLocation().Z) > 190.0)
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
        if (Phone && Phone->IsAvailable() && CanReachPoint(Phone->GetInteractPoint(), *Phone, Distance))
        {
            return Phone;
        }
    }
    return nullptr;
}

bool AHouseSeeker::AnswerPhone(AHouseEventPhone* Phone)
{
    return HasAuthority() && IsValid(Phone) && !bPassedOut && !CarriedKid && AllowsMovementInput() &&
        Phone == FindRingingPhone() && Phone->AnswerAsMom(*this);
}

void AHouseSeeker::ServerAnswerPhone_Implementation(AHouseEventPhone* Phone) { AnswerPhone(Phone); }

void AHouseSeeker::ClientSonarPing_Implementation(const FString& Room, const FVector_NetQuantize Center)
{
    SonarRoom = Room;
    SonarCenter = Center;
    SonarUntil = GetWorld()->GetTimeSeconds() + HouseChaosTuning::SonarSeconds;
    UGameplayStatics::PlaySound2D(this, SonarSound);
}

void AHouseSeeker::ClientBamboozled_Implementation(const FVector_NetQuantize Where)
{
    BamboozledAt = Where;
    BamboozledUntil = GetWorld()->GetTimeSeconds() + HouseSlapstickTuning::BamboozledSeconds;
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
    return HasAuthority() && IsValid(Appliance) && !bPassedOut && !CarriedKid && AllowsMovementInput() &&
        Appliance == FindNoisyAppliance() && Appliance->TurnOff(*this);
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
    ForceNetUpdate();
    return true;
}

void AHouseSeeker::MulticastStinkReaction_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (StinkCoughSound)
    {
        if (!CoughAttenuation)
        {
            CoughAttenuation = NewObject<USoundAttenuation>(this);
            CoughAttenuation->Attenuation.bSpatialize = true;
            CoughAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
            CoughAttenuation->Attenuation.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
            CoughAttenuation->Attenuation.FalloffDistance = 2000.f;
        }
        const FVector Mouth = GetActorLocation() + FVector(0.f, 0.f, BaseEyeHeight);
        UGameplayStatics::PlaySoundAtLocation(this, StinkCoughSound, Mouth, 1.f, 1.f, 0.f, CoughAttenuation);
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

void AHouseSeeker::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ThisClass::RequestThrow);
    PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ThisClass::BeginAimCharge);
    PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ThisClass::EndAimCharge);
    PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ThisClass::InteractWithKid);
}

bool AHouseSeeker::AllowsMovementInput() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    return State && State->Round.Phase == EHousePhase::Hunt && Now >= StunnedUntil && Now >= CheckBusyUntil;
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
    if (!HasAuthority() && GetWorld() && LocalCooldownUntil > GetWorld()->GetTimeSeconds())
    {
        Remaining = FMath::Max(Remaining, LocalCooldownUntil - GetWorld()->GetTimeSeconds());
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
    const float Total = (StunnedUntil > ServerNow) ? 3.f : FMath::Max(0.25f, SlipperCooldownDuration);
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
        HideAimArc();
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
        HideAimArc();
    }
    if (IsLocallyControlled() && IsSlipperReady(ServerNow))
    {
        if (const APlayerController* PC = Cast<APlayerController>(GetController()))
        {
            if (AHouseHUD* HUD = Cast<AHouseHUD>(PC->GetHUD()))
            {
                HUD->NotifySlipperThrown(ChargeAlpha);
            }
        }
    }
    ServerThrow(ChargeAlpha);
}

void AHouseSeeker::ServerThrow_Implementation(float ClientChargeAlpha)
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
    if (!IsSlipperReady(Now))
    {
        return;
    }

    float VerifiedCharge = 0.f;
    if (bIsChargingSlipper && GetWorld() && ServerChargeStartedAt >= 0.0)
    {
        const float ServerHeld = FMath::Max(0.f, static_cast<float>(GetWorld()->GetTimeSeconds() - ServerChargeStartedAt)) + 0.08f;
        const float MaxAllowed = FMath::Clamp(ServerHeld / HouseSlipperTuning::MaxChargeSeconds, 0.f, 1.f);
        VerifiedCharge = FMath::Clamp(ClientChargeAlpha, 0.f, MaxAllowed);
    }

    bIsChargingSlipper = false;
    ServerChargeStartedAt = -1.0;

    FVector SpawnLoc, LaunchVel;
    float GravityScale = HouseSlipperTuning::BaseGravityScale;
    ComputeThrowTrajectory(VerifiedCharge, SpawnLoc, LaunchVel, GravityScale);

    MulticastPlayThrowAnim(VerifiedCharge);
    Slipper->Throw(LaunchVel.GetSafeNormal(), VerifiedCharge, &SpawnLoc);
    ForceNetUpdate();
}

void AHouseSeeker::NotifySlipperOutcome(EHouseSlipperImpact Impact)
{
    if (!HasAuthority())
    {
        return;
    }
    if (Impact == EHouseSlipperImpact::KidBonk || Impact == EHouseSlipperImpact::SpotFlush)
    {
        const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
        const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
        const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
        SlipperCooldownDuration = HouseSlipperTuning::HitCooldownSeconds * (Chaos && Chaos->IsOverdrive() ? HouseChaosTuning::OverdriveSlipperCooldown : 1.f);
        SlipperCooldownUntil = Now + SlipperCooldownDuration;
        GetWorldTimerManager().ClearTimer(SlipperReadyTimer);
        GetWorldTimerManager().SetTimer(SlipperReadyTimer, this, &ThisClass::RevealSlipperInHand, SlipperCooldownDuration, false);
        ForceNetUpdate();
    }
    ClientNotifySlipperFeedback(Impact);
}

void AHouseSeeker::RevealSlipperInHand()
{
    if (HasAuthority() && IsValid(Slipper))
    {
        Slipper->SetHandHidden(false);
    }
}

void AHouseSeeker::ClientNotifySlipperFeedback_Implementation(EHouseSlipperImpact Impact)
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController())
    {
        return;
    }
    if (Impact == EHouseSlipperImpact::KidBonk || Impact == EHouseSlipperImpact::SpotFlush)
    {
        if (GetWorld())
        {
            const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
            LocalCooldownUntil = GetWorld()->GetTimeSeconds() + HouseSlipperTuning::HitCooldownSeconds *
                (Chaos && Chaos->IsOverdrive() ? HouseChaosTuning::OverdriveSlipperCooldown : 1.f);
        }
        PC->AddPitchInput(-0.85f);
        PC->AddYawInput(FMath::FRandRange(-0.55f, 0.55f));
    }
    if (AHouseHUD* HUD = Cast<AHouseHUD>(PC->GetHUD()))
    {
        HUD->NotifySlipperHitmarker(Impact);
    }
}

void AHouseSeeker::HideAimArc()
{
    for (UStaticMeshComponent* Dot : AimArcDots)
    {
        if (Dot && Dot->IsVisible())
        {
            Dot->SetVisibility(false);
        }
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
    if (!bLocalCharging || !IsSlipperReady(ServerNow) || AimArcDots.IsEmpty() || !GetWorld())
    {
        if (bLocalCharging && !IsSlipperReady(ServerNow))
        {
            bLocalCharging = false;
            LocalChargeStartedAt = -1.0;
            ServerSetCharging(false);
        }
        HideAimArc();
        return;
    }

    const float ChargeAlpha = GetChargeAlpha();
    FVector SimPos, SimVel;
    float GravityScale = HouseSlipperTuning::BaseGravityScale;
    ComputeThrowTrajectory(ChargeAlpha, SimPos, SimVel, GravityScale);

    const float StepDt = 0.045f;
    const float GravityAccelZ = GetWorld()->GetGravityZ() * GravityScale;
    const FLinearColor DotTint = FMath::Lerp(FLinearColor(0.98f, 0.92f, 0.78f), FLinearColor(1.0f, 0.72f, 0.18f), ChargeAlpha);

    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSlipperArc), false, this);
    if (Slipper)
    {
        Query.AddIgnoredActor(Slipper);
    }

    bool bBlocked = false;
    for (int32 i = 0; i < AimArcDots.Num(); ++i)
    {
        UStaticMeshComponent* Dot = AimArcDots[i];
        if (!Dot)
        {
            continue;
        }
        if (bBlocked)
        {
            Dot->SetVisibility(false);
            continue;
        }
        SimVel.Z += GravityAccelZ * StepDt;
        const FVector NextPos = SimPos + SimVel * StepDt;
        FHitResult StepHit;
        if (GetWorld()->LineTraceSingleByChannel(StepHit, SimPos, NextPos, ECC_Visibility, Query))
        {
            Dot->SetWorldLocation(StepHit.ImpactPoint + StepHit.ImpactNormal * 3.f);
            Dot->SetWorldScale3D(FVector(0.085f));
            bBlocked = true;
        }
        else
        {
            const float Alpha = static_cast<float>(i) / FMath::Max(1, AimArcDots.Num() - 1);
            const float DotScale = FMath::Lerp(0.068f, 0.036f, Alpha);
            Dot->SetWorldLocation(NextPos);
            Dot->SetWorldScale3D(FVector(DotScale));
        }
        if (AimArcMaterials.IsValidIndex(i) && AimArcMaterials[i])
        {
            AimArcMaterials[i]->SetVectorParameterValue(TEXT("Color"), DotTint);
        }
        Dot->SetVisibility(true);
        SimPos = NextPos;
    }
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
        if (AHouseSpot* Spot = FindNearbySpot())
        {
            if (AHouseController* PC = Cast<AHouseController>(GetController()))
            {
                PC->RequestMomCheckSpot(Spot);
                return;
            }
        }
    }
    ServerInteractWithKid();
}

void AHouseSeeker::ServerInteractWithKid_Implementation()
{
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
        }
        return;
    }
    if (AHouseSpot* Spot = FindNearbySpot())
    {
        HandleCheckSpotRequest(Spot);
    }
}

void AHouseSeeker::HandleCheckSpotRequest(AHouseSpot* Spot)
{
    if (!HasAuthority() || !DetentionCheckAllowed() || !IsValid(Spot) || Spot != FindNearbySpot())
    {
        return;
    }
    Spot->BeginManualCheck(*this);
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
    GetCharacterMovement()->StopMovementImmediately();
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
    const FVector Origin = GetActorLocation();
    AHouseSpot* Best = nullptr;
    double BestDistance = FMath::Square(265.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMomSpotCheck), false, this);
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(GetWorld()))
    {
        if (!IsValid(Spot) || !Spot->CanManualCheck(*this))
        {
            continue;
        }
        const double Distance = FVector::DistSquared(Origin, Spot->GetActorLocation());
        if (Distance >= BestDistance)
        {
            continue;
        }
        FHitResult Hit;
        const FVector EntranceTarget = Spot->GetExitLocation() + FVector(0, 0, 45.f);
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Origin, EntranceTarget, ECC_Visibility, Query) ||
            Hit.GetActor() == Spot)
        {
            Best = Spot;
            BestDistance = Distance;
        }
    }
    return Best;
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
    const FVector Origin = GetActorLocation();
    AHouseHider* Closest = nullptr;
    double DistanceLimit = FMath::Square(180.0);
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
                Kid->HasDodgeRollInvulnerability() || Kid->IsActorBeingDestroyed())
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

FVector AHouseSeeker::ResolveThrow() const
{
    FVector SpawnLoc, Vel;
    float GravScale = HouseSlipperTuning::BaseGravityScale;
    ComputeThrowTrajectory(0.f, SpawnLoc, Vel, GravScale);
    return Vel.GetSafeNormal();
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
    StunnedUntil = Now + 3.0;
    if (AHouseGameMode* Mode = GetWorld()->GetAuthGameMode<AHouseGameMode>())
    {
        const TCHAR* WhiffLines[] = {
            TEXT("MOM MISSED AND PASSED OUT!"),
            TEXT("MOM FAINTED FROM EMOTIONAL DAMAGE!"),
            TEXT("MOM COLLAPSED! SOMEBODY GET THE SMELLING SALTS!"),
            TEXT("THE SLIPPER MISSED! MOM FLATLINED!"),
            TEXT("WHO MOVED THAT TABLE?! MOM BLACKED OUT!")
        };
        Mode->PostEvent(WhiffLines[FMath::RandRange(0, UE_ARRAY_COUNT(WhiffLines) - 1)], 3.0f);
    }

    PassOutOrigin = GetActorLocation();
    PassOutAnchor = PassOutOrigin;
    PassOutImpulse = -GetActorForwardVector() * 115.f + FVector(0.f, 0.f, 45.f);
    bPassedOut = true;
    OnRep_PassedOut();
    ForceNetUpdate();

    GetWorldTimerManager().SetTimer(GetUpTimer, this, &ThisClass::BeginGetUpFromPassOut, 1.95f);
    GetWorldTimerManager().SetTimer(StunTimer, this, &ThisClass::EndStun, 3.0f);
}

void AHouseSeeker::OnRep_PassedOut()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (bPassedOut)
    {
        bLocalCharging = false;
        HideAimArc();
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
        const USkeletalMeshComponent* DefaultMesh = GetClass()->GetDefaultObject<AHouseSeeker>()->GetMesh();
        SetActorLocation(PassOutAnchor, false, nullptr, ETeleportType::TeleportPhysics);
        BodyMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        BodyMesh->SetRelativeTransform(DefaultMesh->GetRelativeTransform());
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

void AHouseSeeker::MulticastPlayThrowAnim_Implementation(float ChargeAlpha)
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

void AHouseSeeker::MulticastPlayCheckAnim_Implementation(float FacingYaw)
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
}
