#include "HouseHider.h"
#include "Camera/CameraComponent.h"
#include "HouseAIController.h"
#include "HouseAchievements.h"
#include "HouseSenses.h"
#include "HouseWorldRegistry.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/RootMotionSource.h"
#include "HouseBindings.h"
#include "HouseBed.h"
#include "HouseCage.h"
#include "HouseController.h"
#include "HouseDisguise.h"
#include "HouseGameMode.h"
#include "HouseChaosEvents.h"
#include "HouseContraptions.h"
#include "HouseSlapstick.h"
#include "InputActionValue.h"
#include "PhysicsEngine/BodyInstance.h"
#include "HouseGameState.h"
#include "HouseHighlightCapture.h"
#include "HouseMischief.h"
#include "HouseNannyCam.h"
#include "HousePlayerState.h"
#include "HousePlaypenToy.h"
#include "HouseRulesConfig.h"
#include "HouseProp.h"
#include "HouseSeeker.h"
#include "HouseSkins.h"
#include "HouseSpectatorCam.h"
#include "HouseSpot.h"
#include "HouseTummy.h"
#include "HouseSpotAnimatorComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MotionWarpingComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FName Pelvis(TEXT("pelvis"));
    const FName MantleTarget(TEXT("MantleLedge"));
    constexpr double DodgeBufferSeconds = 0.15;
    /** For PlayActionAnim. */
    constexpr uint8 TossGesture = 5;
    /** A roll out of a fall may start this much before its cooldown is over. */
    constexpr double LandingRollSlack = 0.45;
    /** A remote player's moves arrive in fits and starts, so the server times them this much less strictly. */
    constexpr double RemoteJitterSeconds = 0.1;
    /** How late a roll may be and still have begun when its player says. */
    constexpr double MaxActionAge = 0.4;
    /** Remote players end their own bursts. This is for one whose moves have stopped coming. */
    constexpr float LostPlayerSeconds = 0.6f;
    constexpr double DustThreshold = 12.0;
    constexpr float InteractRange = 245.f;
    constexpr int32 TearDropCount = 4;
    constexpr int32 FartBurstPuffCount = 5;
    constexpr int32 FartCloudPuffCount = 6;
    const FName HeadBone(TEXT("head"));

    double HouseServerNow(const UWorld* World)
    {
        const AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
        return State ? State->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
    }

    template <typename T>
    T* FindReachable(const AHouseHider& Hider)
    {
        UWorld* World = Hider.GetWorld();
        T* Best = nullptr;
        double BestDistance = FMath::Square(InteractRange);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseInteract), false, &Hider);
        for (T* Candidate : UHouseWorldRegistry::Get<T>(World))
        {
            const double Distance = FVector::DistSquared(Hider.GetActorLocation(), Candidate->GetActorLocation());
            if (Distance >= BestDistance)
            {
                continue;
            }
            FHitResult Hit;
            if (!World->LineTraceSingleByChannel(Hit, Hider.GetActorLocation(), Candidate->GetActorLocation(), ECC_Visibility, Query) ||
                Hit.GetActor() == Candidate)
            {
                Best = Candidate;
                BestDistance = Distance;
            }
        }
        return Best;
    }
}

AHouseHider::AHouseHider()
{
    SetBodySize(1.08f, 520.f);
    static ConstructorHelpers::FObjectFinder<USoundBase> SplatAsset(TEXT("/Game/House/Audio/Detective/SC_Splat"));
    SplatSound = SplatAsset.Object;
    GetCapsuleComponent()->InitCapsuleSize(39.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->SetCrouchedHalfHeight(54.f);
    Move->MaxWalkSpeedCrouched = 190.f;
    Move->MaxAcceleration = 2750.f;
    Move->GroundFriction = 8.2f;
    Move->BrakingFrictionFactor = 1.65f;
    Move->BrakingDecelerationWalking = 1900.f;
    Move->AirControl = 0.56f;
    Move->AirControlBoostMultiplier = 2.0f;
    Move->FallingLateralFriction = 1.35f;
    Move->RotationRate = FRotator(0.f, 840.f, 0.f);
    Move->GravityScale = 1.68f;
    Move->JumpZVelocity = 630.f;
    CrouchedEyeHeight = 35.f;
    PrimaryActorTick.bCanEverTick = true;
    SetNetUpdateFrequency(30.f);

    MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));

    static ConstructorHelpers::FObjectFinder<UAnimSequence> KissAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_AirKiss"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SnackAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_EatingOnParty"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> KickEmoteAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_RightLegKick2"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> LevitateAsset(TEXT("/Game/FreeAnimationsPack/Animations/AS_FlyingUp"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadLieAAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Lie_05"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadLieBAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Lie_12"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DeadSitAsset(TEXT("/Game/DeadBodies_Poses_nikoff/Animations/AS_DeadBody_Pose_Sit_03"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SabotageKickAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Door/AS_KickDoor"));
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> DodgeRollAsset(TEXT("/Game/House/Animation/A_DodgeRoll"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> TossAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Update_2/Grappel/AS_Grappel_Throw"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SpotOpenAsset(TEXT("/Game/FreeSampleAnimationSet/Animations/StorageUnitsSet/Mannequin/LockerSingleKnob/Idle/A_LockerSingleKnob_100cm_Open_R"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GetUpAsset(TEXT("/Game/FreeAnimationLibrary/Animations/UnarmedProne/anim_Prone_To_Stand"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> DiveHideAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Slide/anim_Slide_L"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> RescueHopAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Jump/anim_InPlace_Jump_L"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> LockPressAsset(TEXT("/Game/FreeAnimationLibrary/Animations/Interaction/anim_PushButton_R"));

    EmoteAirKiss = KissAsset.Object;
    EmoteSnack = SnackAsset.Object;
    EmoteKick = KickEmoteAsset.Object;
    EmoteLevitate = LevitateAsset.Object;
    PoseDeadLieA = DeadLieAAsset.Object;
    PoseDeadLieB = DeadLieBAsset.Object;
    PoseDeadSit = DeadSitAsset.Object;
    SabotageKickAnim = SabotageKickAsset.Object;
    TossAnim = TossAsset.Object;
    DodgeRollAnim = DodgeRollAsset.Get();
    SpotOpenAnim = SpotOpenAsset.Object;
    GetUpAnim = GetUpAsset.Object;
    DiveHideAnim = DiveHideAsset.Object;
    RescueHop = RescueHopAsset.Object;
    LockPressAnim = LockPressAsset.Object;
    static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> TantrumAsset(TEXT("/Game/House/Animation/Emotes/A_Emote_Tantrum"));
    EmoteFloorFlop = TantrumAsset.Get();

    static ConstructorHelpers::FObjectFinder<USoundBase> EnterSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Wood_and_Door_Creak_01_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ExitSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Door_Close_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RollSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_4-1_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> RollLandAsset(TEXT("/Game/Free_Sounds_Pack/cue/Bag_Handle_1-5_Cue"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepWoodAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Wood"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepCarpetAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Carpet"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepTileAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Tile"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepStairsAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Stairs"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepGrassAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Grass"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepConcreteAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Concrete"));
    static ConstructorHelpers::FObjectFinder<USoundBase> StepWaterAsset(TEXT("/Game/House/Audio/Footsteps/SC_Step_Kid_Water"));
    static ConstructorHelpers::FObjectFinder<USoundBase> MantleSoundAsset(TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_1-1_Cue"));

    HideEnterSound = EnterSoundAsset.Object;
    HideExitSound = ExitSoundAsset.Object;
    DodgeRollSound = RollSoundAsset.Object;
    RollLandSound = RollLandAsset.Object;
    StepWoodSound = StepWoodAsset.Object;
    StepCarpetSound = StepCarpetAsset.Object;
    StepTileSound = StepTileAsset.Object;
    StepStairsSound = StepStairsAsset.Object;
    StepGrassSound = StepGrassAsset.Object;
    StepConcreteSound = StepConcreteAsset.Object;
    StepWaterSound = StepWaterAsset.Object;
    StepInnerRadius = HouseFootstepTuning::KidInnerRadius;
    StepFalloff = HouseFootstepTuning::KidFalloff;
    MantleSound = MantleSoundAsset.Object;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SparkMesh(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SparkMaterial(TEXT("/Game/House/Materials/Finishes/MI_Mustard"));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FName Name(*FString::Printf(TEXT("BonkSparkle%d"), Index));
        UStaticMeshComponent* Spark = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Spark->SetupAttachment(GetCapsuleComponent());
        Spark->SetStaticMesh(SparkMesh.Object);
        Spark->SetMaterial(0, SparkMaterial.Object);
        Spark->SetCollisionProfileName(TEXT("NoCollision"));
        Spark->SetCastShadow(false);
        Spark->SetVisibility(false);
        BonkSparkles.Add(Spark);
    }

    for (int32 Index = 0; Index < TearDropCount; ++Index)
    {
        UStaticMeshComponent* Tear = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TearDrop%d"), Index));
        Tear->SetupAttachment(GetCapsuleComponent());
        Tear->SetAbsolute(true, true, true);
        Tear->SetStaticMesh(SparkMesh.Object);
        Tear->SetCollisionProfileName(TEXT("NoCollision"));
        Tear->SetCastShadow(false);
        Tear->SetVisibility(false);
        TearDrops.Add(Tear);
    }
    for (int32 Index = 0; Index < FartBurstPuffCount + FartCloudPuffCount; ++Index)
    {
        UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("FartPuff%d"), Index));
        Puff->SetupAttachment(GetCapsuleComponent());
        Puff->SetAbsolute(true, true, true);
        Puff->SetStaticMesh(SparkMesh.Object);
        Puff->SetCollisionProfileName(TEXT("NoCollision"));
        Puff->SetCastShadow(false);
        Puff->SetVisibility(false);
        FartPuffs.Add(Puff);
    }
    FartPuffStates.SetNum(FartPuffs.Num());

    static ConstructorHelpers::FObjectFinder<USoundBase> FartCueAsset(TEXT("/Game/House/Audio/Farts/SC_Fart"));
    // Real recordings (Yle Arkisto, CC BY 4.0; see Content/House/Audio/AUDIO_LICENSES.md). The server picks one,
    // never the same twice in a row, and replicates the choice and pitch so every client hears the same fart.
    static ConstructorHelpers::FObjectFinder<USoundBase> FartThunderAsset(TEXT("/Game/House/Audio/Farts/S_Fart_Real_Thunder"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FartRumbleAsset(TEXT("/Game/House/Audio/Farts/S_Fart_Real_Rumble"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FartPopAsset(TEXT("/Game/House/Audio/Farts/S_Fart_Real_Pop"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FartTootAsset(TEXT("/Game/House/Audio/Farts/S_Fart_Real_Toot"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FartSqueakAsset(TEXT("/Game/House/Audio/Farts/S_Fart_Real_Squeak"));
    static ConstructorHelpers::FObjectFinder<USoundBase> FartClassicAsset(TEXT("/Game/House/Audio/Farts/S_Fart_Real_Classic"));
    static ConstructorHelpers::FObjectFinder<USoundBase> LegoGrabAsset(TEXT("/Game/House/Audio/Mischief/SC_LegoSpill"));
    LegoGrabSound = LegoGrabAsset.Object;
    static ConstructorHelpers::FObjectFinder<USoundBase> SugarAsset(TEXT("/Game/House/Audio/Chaos/SC_SugarRush"));
    static ConstructorHelpers::FObjectFinder<USoundBase> PrankAsset(TEXT("/Game/House/Audio/Chaos/SC_PhonePrank"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ClothGlowAsset(TEXT("/Game/House/Materials/M_HouseGlow"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TumbleAsset(TEXT("/Game/House/Audio/Slapstick/SC_Tumble"));
    TumbleSound = TumbleAsset.Object;
    SugarFx = CreateDefaultSubobject<UHouseSugarFx>(TEXT("SugarFx"));
    BonkStars = CreateDefaultSubobject<UHouseBonkStars>(TEXT("BonkStars"));
    Disguise = CreateDefaultSubobject<UHouseDisguiseComponent>(TEXT("Disguise"));
    Tummy = CreateDefaultSubobject<UHouseTummyComponent>(TEXT("Tummy"));
    SugarRushSound = SugarAsset.Object;
    PhonePrankSound = PrankAsset.Object;
    ClothGlowMaterial = ClothGlowAsset.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> OutfitAsset(TEXT("/Game/House/Materials/M_KidOutfit"));
    KidOutfitMaterial = OutfitAsset.Object;
    FartSound = FartCueAsset.Object;
    for (USoundBase* Variant : {FartThunderAsset.Object, FartRumbleAsset.Object, FartPopAsset.Object,
        FartTootAsset.Object, FartSqueakAsset.Object, FartClassicAsset.Object})
    {
        if (Variant)
        {
            FartVariants.Add(Variant);
        }
    }

    DustPuffStates.SetNum(6);
    for (int32 Index = 0; Index < DustPuffStates.Num(); ++Index)
    {
        const FName Name(*FString::Printf(TEXT("RollDustPuff%d"), Index));
        UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Puff->SetupAttachment(GetCapsuleComponent());
        Puff->SetAbsolute(true, true, true);
        Puff->SetStaticMesh(SparkMesh.Object);
        Puff->SetMaterial(0, SkinSolidMaterial);
        Puff->SetCollisionProfileName(TEXT("NoCollision"));
        Puff->SetCastShadow(false);
        Puff->SetVisibility(false);
        RollDustPuffs.Add(Puff);
    }
}

void AHouseHider::BindKeys(UInputComponent& Input)
{
    Super::BindKeys(Input);
    const FHouseBindings& Keys = FHouseBindings::Get();
    Keys.Bind(Input, EHouseAction::Interact, IE_Pressed, this, &ThisClass::Interact, false);
    Keys.Bind(Input, EHouseAction::Interact, IE_Released, this, &ThisClass::ReleaseInteract);
    Keys.Bind(Input, EHouseAction::Roll, IE_Pressed, this, &ThisClass::DodgeRoll, false);
    Keys.Bind(Input, EHouseAction::Faint, IE_Pressed, this, &ThisClass::ToggleRagdoll, false);
    Keys.Bind(Input, EHouseAction::Yeet, IE_Pressed, this, &ThisClass::Sabotage);
    Keys.Bind(Input, EHouseAction::Lego, IE_Pressed, this, &ThisClass::DropLegos);
    Keys.Bind(Input, EHouseAction::Fart, IE_Pressed, this, &ThisClass::Fart);
    Keys.Bind(Input, EHouseAction::Cry, IE_Pressed, this, &ThisClass::Cry);
    Keys.Bind(Input, EHouseAction::Cry, IE_Released, this, &ThisClass::StopEating);
    Keys.Bind(Input, EHouseAction::TossToy, IE_Pressed, this, &ThisClass::TossToy);
    Keys.Bind(Input, EHouseAction::Sneeze1, IE_Pressed, this, &ThisClass::SneezeF, false);
    Keys.Bind(Input, EHouseAction::Sneeze2, IE_Pressed, this, &ThisClass::SneezeG, false);
    Keys.Bind(Input, EHouseAction::Sneeze3, IE_Pressed, this, &ThisClass::SneezeH, false);
    Keys.Bind(Input, EHouseAction::Note1, IE_Pressed, this, &ThisClass::Emote1, false);
    Keys.Bind(Input, EHouseAction::Note2, IE_Pressed, this, &ThisClass::Emote2, false);
    Keys.Bind(Input, EHouseAction::Note3, IE_Pressed, this, &ThisClass::Emote3, false);
    if (Keys.IsFree(EKeys::Eight)) { Input.BindKey(EKeys::Eight, IE_Pressed, this, &ThisClass::Emote4); }
    if (Keys.IsFree(EKeys::Nine)) { Input.BindKey(EKeys::Nine, IE_Pressed, this, &ThisClass::Emote5); }
    // At the Lullaby Lock these three are its notes.
    Input.BindKey(FHouseBindings::GetInfo(EHouseAction::Interact).Pad, IE_Pressed, this, &ThisClass::PadInteract);
    Input.BindKey(FHouseBindings::GetInfo(EHouseAction::Faint).Pad, IE_Pressed, this, &ThisClass::PadFaint);
    Input.BindKey(FHouseBindings::GetInfo(EHouseAction::Roll).Pad, IE_Pressed, this, &ThisClass::PadRoll);
    Input.BindKey(FHouseBindings::GetInfo(EHouseAction::Roll).Pad, IE_Released, this, &ThisClass::PadRollReleased);
}

bool AHouseHider::CanCrouch() const
{
    return (AllowsMovementInput() || bDodgeRolling) &&
        (GetCharacterMovement()->IsMovingOnGround() || bDodgeRolling) &&
        Super::CanCrouch();
}

void AHouseHider::ResetLocomotionPlayRate()
{
    LocomotionRate = 1.f;
    GetMesh()->GlobalAnimRateScale = 1.f;
}

void AHouseHider::UpdateLocomotionPlayRate(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer || !GetMesh())
    {
        return;
    }
    const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
    const UAnimMontage* ActiveMontage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
    if (!AllowsMovementInput() || !GetCharacterMovement()->IsMovingOnGround() ||
        (ActiveMontage && ActiveMontage != CrouchPose) || bIsCrouched)
    {
        ResetLocomotionPlayRate();
        return;
    }
    const float Speed2D = GetVelocity().Size2D();
    const float RefSpeed = FMath::Max(1.f, 460.f * BaseMeshScale);
    // Tiny legs go into a blur on sugar.
    const float TargetRate = Speed2D > 12.f ? FMath::Clamp(Speed2D / RefSpeed, 0.72f, 1.85f) * (IsSugarRushing() ? 1.45f : 1.f) : 1.f;
    LocomotionRate = FMath::FInterpTo(LocomotionRate, TargetRate, DeltaSeconds, 10.f);
    GetMesh()->GlobalAnimRateScale = LocomotionRate;
}

bool AHouseHider::IsInPlay() const
{
    const EHousePhase Phase = GetRoundPhase();
    return Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt;
}

bool AHouseHider::AllowsMovementInput() const
{
    if (!IsInPlay() || bRagdoll || HideSpot || bMantling || bDodgeRolling || IsRidingChute() || IsAwaitingSpot())
    {
        return false;
    }
    if (Detention == EHouseDetention::Caged)
    {
        const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
        return BabyMotion.Kind != EHouseBabyMotion::Place ||
            !State || State->GetServerWorldTimeSeconds() >= BabyMotion.StartedAt + HousePlaypenTiming::Place;
    }
    return Detention == EHouseDetention::Free;
}

bool AHouseHider::CanSolveCage() const
{
    return GetRoundPhase() == EHousePhase::Hunt && Detention == EHouseDetention::Free && AllowsMovementInput();
}

bool AHouseHider::HasJailbreakGrace() const
{
    return JailbreakGraceEndsAt > 0.0 && HouseMischief::ServerNow(GetWorld()) < JailbreakGraceEndsAt;
}

bool AHouseHider::HasDodgeRollInvulnerability() const
{
    return bDodgeRolling && RollElapsed <= HouseSlipperTuning::DodgeRollIFrameSeconds;
}

bool AHouseHider::WasOutOfReachAt(const double ServerTime) const
{
    const double RolledAt = DodgeRollUntil - GetDodgeRollCooldown();
    const bool bRolledClear = DodgeRollUntil > 0.0 && ServerTime >= RolledAt && ServerTime <= RolledAt + HouseSlipperTuning::DodgeRollIFrameSeconds;
    const bool bTuckedAway = HideSpot && HideMotion.Phase == EHouseHidePhase::Hidden && HideMotion.StartedAt + HideMotion.Duration <= ServerTime;
    return bRolledClear || bTuckedAway;
}

float AHouseHider::GetJailbreakGraceRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(JailbreakGraceEndsAt - HouseMischief::ServerNow(GetWorld())));
}

float AHouseHider::GetDodgeRollCooldownRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(DodgeRollUntil - HouseMischief::ServerNow(GetWorld())));
}

float AHouseHider::GetDodgeRollCooldown() const { return HouseMovementTuning::DodgeRollCooldown * HouseRules::Get(GetWorld()).CooldownScale; }

float AHouseHider::GetFartCooldown() const { return HouseFartTuning::CooldownSeconds * HouseRules::Get(GetWorld()).CooldownScale; }

float AHouseHider::GetCryCooldown() const { return HouseCryTuning::BurstCooldownSeconds * HouseRules::Get(GetWorld()).CooldownScale; }

float AHouseHider::GetToyCooldown() const
{
    return FMath::Max(HousePlaypenToyTuning::ShortestCooldown, HousePlaypenToyTuning::CooldownSeconds * HouseRules::Get(GetWorld()).CooldownScale);
}

float AHouseHider::GetToyCooldownRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(ToyReadyAt - HouseMischief::ServerNow(GetWorld())));
}

float AHouseHider::GetRagdollCooldownRemaining() const
{
    if (!GetWorld())
    {
        return 0.f;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const double Until = HasAuthority() ? RagdollUntil : LocalRagdollCooldownUntil;
    return FMath::Max(0.f, static_cast<float>(Until - Now));
}

bool AHouseHider::CanMantleNow() const
{
    FHouseMantlePlan Plan;
    return (AllowsMovementInput() || CanCancelDodgeRoll()) && FindMantle(Plan);
}

/** Whether anything but another player is in the way. Players block every channel, so they have to be left out by type. */
static bool IsBlockedByHouse(const UWorld& World, const FVector& Location, const FCollisionShape& Shape, const FCollisionQueryParams& Query)
{
    ECollisionChannel Channel = ECC_Pawn;
    FCollisionResponseParams Response;
    UCollisionProfile::GetChannelAndResponseParams(TEXT("Pawn"), Channel, Response);
    Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    return World.OverlapBlockingTestByChannel(Location, FQuat::Identity, Channel, Shape, Query, Response);
}

bool AHouseHider::FindHidingExit(const AHouseSpot& Spot, FVector& OutLocation) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const float HalfHeight = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Capsule->GetShapeScale();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FVector Origin = Spot.GetExitLocation();
    const FVector Outward = Spot.GetOutwardDirection();
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Outward);
    FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(HouseSpotExit), false, this);
    FloorQuery.AddIgnoredActor(&Spot);
    FCollisionResponseParams FloorResponse(Capsule->GetCollisionResponseToChannels());
    FloorResponse.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    const FCollisionQueryParams FitQuery(SCENE_QUERY_STAT(HouseSpotExitFit), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    const FVector Candidates[] = {Origin, Origin + Outward * Radius, Origin + Outward * (2.f * Radius),
        Origin + (Outward + Side) * Radius, Origin + (Outward - Side) * Radius,
        Origin + Outward * (3.f * Radius)};

    const auto TryCandidates = [&](bool bIgnorePawns)
    {
        for (const FVector& Base : Candidates)
        {
            FHitResult Floor;
            if (GetWorld()->LineTraceSingleByChannel(Floor, Base + FVector(0, 0, 45), Base - FVector(0, 0, 220),
                Capsule->GetCollisionObjectType(), FloorQuery, FloorResponse) && !Floor.bStartPenetrating &&
                GetCharacterMovement()->IsWalkable(Floor))
            {
                const FVector Center = Floor.ImpactPoint + FVector(0, 0, HalfHeight + 3.0);
                const bool bBlocked = bIgnorePawns
                    ? IsBlockedByHouse(*GetWorld(), Center, Shape, FitQuery)
                    : GetWorld()->OverlapBlockingTestByProfile(Center, FQuat::Identity, TEXT("Pawn"), Shape, FitQuery);
                if (!bBlocked)
                {
                    OutLocation = Center;
                    return true;
                }
            }
        }
        return false;
    };

    if (TryCandidates(false) || TryCandidates(true))
    {
        return true;
    }
    constexpr float Reach = 400.f;
    const double HighestFloorZ = Origin.Z + 24.0;
    return FindStandingPlace(Origin, HighestFloorZ, 220.f, OutLocation, true, Reach) ||
        FindStandingPlace(Origin, HighestFloorZ, 220.f, OutLocation, false, Reach);
}

bool AHouseHider::CanStandAt(const FVector& Location, bool bIgnorePawns) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseKidPlacement), false, this);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    if (bIgnorePawns)
    {
        return !IsBlockedByHouse(*GetWorld(), Location, Shape, Query);
    }
    return !GetWorld()->OverlapBlockingTestByProfile(Location, FQuat::Identity, TEXT("Pawn"), Shape, Query);
}

void AHouseHider::ApplyMovementSpeed()
{
    const AHouseHider* Defaults = GetClass()->GetDefaultObject<AHouseHider>();
    const float BaseSpeed = Defaults->GetCharacterMovement()->MaxWalkSpeed;
    float Wanted = BaseSpeed;
    if (Detention == EHouseDetention::Caged)
    {
        Wanted = 235.f;
    }
    else if (Detention == EHouseDetention::Free)
    {
        // Bursts do not stack with each other; Bedtime Overdrive lifts whatever is going on.
        const float Jailbreak = HasJailbreakGrace() ? HousePlaypenTiming::JailbreakSpeedMultiplier : 1.f;
        const float Boost = GetSpeedBoostRemaining() > 0.f ? HouseChaosTuning::GetBoostMultiplier(SpeedBoost.Kind) : 1.f;
        const UHouseChaosEventComponent* Chaos = UHouseChaosEventComponent::Get(GetWorld());
        const float Crash = GetSugarCrashRemaining() > 0.f ? HouseRules::Get(GetWorld()).GetSugarCrashMultiplier() : 1.f;
        Wanted *= FMath::Max(Jailbreak, Boost) * Crash * (Chaos && Chaos->IsOverdrive() ? HouseChaosTuning::OverdriveKidMultiplier : 1.f);
    }
    GetHouseMovement().SetWalkSpeed(Wanted);
}

float AHouseHider::GetSpeedBoostRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(SpeedBoost.Until - HouseMischief::ServerNow(GetWorld())));
}

float AHouseHider::GetSugarCrashRemaining() const
{
    if (SpeedBoost.Kind != EHouseBoost::SugarRush || GetSpeedBoostRemaining() > 0.f)
    {
        return 0.f;
    }
    return FMath::Max(0.f, static_cast<float>(SpeedBoost.Until + HouseSlapstickTuning::SugarCrashSeconds - HouseMischief::ServerNow(GetWorld())));
}

void AHouseHider::GiveSpeedBoost(const EHouseBoost Kind)
{
    if (!HasAuthority())
    {
        return;
    }
    SpeedBoost.Kind = Kind;
    SpeedBoost.Until = HouseMischief::ServerNow(GetWorld()) + HouseChaosTuning::GetBoostSeconds(Kind);
    OnRep_SpeedBoost();
    ApplyMovementSpeed();
    ForceNetUpdate();
}

void AHouseHider::OnRep_SpeedBoost()
{
    USoundBase* Sound = SpeedBoost.Kind == EHouseBoost::SugarRush ? SugarRushSound.Get() : SpeedBoost.Kind == EHouseBoost::PhonePrank ? PhonePrankSound.Get() : nullptr;
    if (GetNetMode() != NM_DedicatedServer && Sound && GetSpeedBoostRemaining() > 0.f)
    {
        UGameplayStatics::SpawnSoundAttached(Sound, GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
            true, 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 450.f, 3200.f));
    }
}

void AHouseHider::DressBody(USkeletalMeshComponent& Body, const int32 ColorIndex) const
{
    HouseKidColors::DyeOutfit(Body, KidOutfitMaterial, ColorIndex);
}

void AHouseHider::SetClothGlow(const float Strength)
{
    USkeletalMeshComponent* Body = GetVisibleBody();
    if (!Body || (Strength <= 0.f && ClothGlow <= 0.f))
    {
        return;
    }
    if (!ClothGlowPaint && ClothGlowMaterial)
    {
        ClothGlowPaint = UMaterialInstanceDynamic::Create(ClothGlowMaterial, this);
    }
    ClothGlow = Strength;
    if (ClothGlowPaint)
    {
        ClothGlowPaint->SetScalarParameterValue(TEXT("Strength"), Strength * 0.6f);
        ClothGlowPaint->SetScalarParameterValue(TEXT("ClothOnly"), 1.f);
        ClothGlowPaint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.12f, 1.f, 0.55f));
        Body->SetOverlayMaterial(Strength > 0.f ? ClothGlowPaint.Get() : nullptr);
    }
}

void AHouseHider::OnRep_JailbreakGrace()
{
    ApplyMovementSpeed();
}

void AHouseHider::EndJailbreakGrace()
{
    if (!HasAuthority())
    {
        return;
    }
    JailbreakGraceEndsAt = 0.0;
    OnRep_JailbreakGrace();
    ForceNetUpdate();
}

void AHouseHider::SetDetention(EHouseDetention NewState)
{
    Detention = NewState;
    if (NewState != EHouseDetention::Free)
    {
        Disguise->Drop();
        Tummy->NotifyCaught();
        // A slipper cures any sugar rush.
        SpeedBoost = FHouseSpeedBoost();
    }
    if (NewState == EHouseDetention::Downed || NewState == EHouseDetention::Carried) { StandUp(); }
    if (AHousePlayerState* State = GetPlayerState<AHousePlayerState>())
    {
        State->bCaught = NewState == EHouseDetention::Caged;
        State->ForceNetUpdate();
    }
    ApplyDetention();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Detention() { ApplyDetention(); }

void AHouseHider::ApplyDetention()
{
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    ApplyMovementSpeed();
    if (Detention != EHouseDetention::Free)
    {
        SetBodyVisible(true);
        if (bDodgeRolling)
        {
            EndDodgeRoll(true);
        }
        if (bMantling)
        {
            FinishMantle(true);
        }
    }
    const bool bImmobilized = bRagdoll || HideSpot ||
        Detention == EHouseDetention::Downed || Detention == EHouseDetention::Carried;
    GetCapsuleComponent()->SetCollisionEnabled(bImmobilized ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (bImmobilized)
    {
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
    }
    else if (Movement->MovementMode == MOVE_None)
    {
        Movement->SetMovementMode(MOVE_Falling);
    }
    // While attached to Mom the attachment drives the kid. A ticking movement component would keep
    // sending moves, receiving corrections and smoothing the mesh of simulated proxies, all of which
    // fight the attachment and the carry animation.
    const bool bCarried = Detention == EHouseDetention::Carried;
    if (Movement->IsComponentTickEnabled() == bCarried)
    {
        Movement->SetComponentTickEnabled(!bCarried);
    }
    if (HasAuthority() && IsReplicatingMovement() == bCarried)
    {
        SetReplicateMovement(!bCarried);
    }
    RefreshCarryCollision();
    if (AHouseController* Player = Detention != EHouseDetention::Caged && IsLocallyControlled() ? Cast<AHouseController>(GetController()) : nullptr)
    {
        // Out of the playpen, so out of everybody else's shoes.
        Player->GetSpectatorCam().ReturnToBody(HouseSpectatorTuning::ReturnSeconds);
    }
    if (AHouseAIController* Bot = Cast<AHouseAIController>(GetController())) { Bot->NotifyDetention(); }
}

void AHouseHider::RefreshCarryCollision()
{
    if (Detention == EHouseDetention::Carried)
    {
        // A carried kid sits inside Mom's camera boom. The hidden animation mesh still answers camera
        // and visibility queries, and Mom's spring arm only ignores Mom herself, so its wiggling
        // physics bodies would flip the probe between hit and clear every few frames.
        TArray<UPrimitiveComponent*> Components;
        GetComponents<UPrimitiveComponent>(Components);
        for (UPrimitiveComponent* Component : Components)
        {
            if (!Component)
            {
                continue;
            }
            if (!CarryCollisionBackup.Contains(Component))
            {
                FSavedCarryResponses Saved;
                Saved.Camera = Component->GetCollisionResponseToChannel(ECC_Camera);
                Saved.Visibility = Component->GetCollisionResponseToChannel(ECC_Visibility);
                Saved.Pawn = Component->GetCollisionResponseToChannel(ECC_Pawn);
                CarryCollisionBackup.Add(Component, Saved);
            }
            if (Component->GetCollisionResponseToChannel(ECC_Camera) != ECR_Ignore)
            {
                Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
            }
            if (Component->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Ignore)
            {
                Component->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
            }
            if (Component->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Ignore)
            {
                Component->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
            }
        }
        bCarryCollisionApplied = true;
        return;
    }
    if (!bCarryCollisionApplied)
    {
        return;
    }
    for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FSavedCarryResponses>& Pair : CarryCollisionBackup)
    {
        if (UPrimitiveComponent* Component = Pair.Key.Get())
        {
            Component->SetCollisionResponseToChannel(ECC_Camera, Pair.Value.Camera);
            Component->SetCollisionResponseToChannel(ECC_Visibility, Pair.Value.Visibility);
            Component->SetCollisionResponseToChannel(ECC_Pawn, Pair.Value.Pawn);
        }
    }
    CarryCollisionBackup.Reset();
    bCarryCollisionApplied = false;
}

bool AHouseHider::FlushFromSpot(AHouseSpot& Spot, bool bFromSlipper)
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || Detention != EHouseDetention::Free || HasJailbreakGrace())
    {
        return false;
    }
    if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
    {
        ActiveCage->CancelPuzzle(this);
    }

    GetWorldTimerManager().ClearTimer(HideEnterTimer);
    GetWorldTimerManager().ClearTimer(HideExitTimer);
    PendingExitSpot.Reset();
    PendingExitLocation = FVector::ZeroVector;
    if (Spot.GetOccupant() == this)
    {
        Spot.ClearOccupantImmediate(this);
    }
    HideSpot = nullptr;
    HideMotion = FHouseHideMotion();
    ContinuousHideSeconds = 0.f;
    ClearDust();
    SetVoiceSpace(EHouseVoice::Open);

    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr; AnimInst && HidePoseMontage)
    {
        AnimInst->Montage_Stop(0.08f, HidePoseMontage);
        HidePoseMontage = nullptr;
    }
    MulticastStopDodgeRoll();
    BufferedDodgeTime = -1.0;
    BufferedDodgeDirection = FVector::ZeroVector;
    EndDodgeRoll(true);
    if (bMantling)
    {
        FinishMantle(true);
    }
    StopEmoteSlot();

    FVector Exit;
    if (!FindHidingExit(Spot, Exit))
    {
        Exit = Spot.GetExitLocation();
    }
    const FVector OutDir = Spot.GetOutwardDirection();
    const FVector LaunchOrigin = FMath::Lerp(Spot.GetHiddenPoseLocation(), Exit, 0.55f);
    SetActorLocationAndRotation(LaunchOrigin, OutDir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
    RestMesh();
    SetBodyVisible(true);
    LastStandingLocation = Exit;

    OnRep_HideMotion();

    const FVector FlushImpulse = OutDir * (bFromSlipper ? 350.f : 280.f) + FVector(0.f, 0.f, 185.f);
    if (!bRagdoll)
    {
        SetRagdoll(true, &FlushImpulse);
        LastStandingLocation = Exit;
    }
    StartTumble(FlushImpulse, Exit);
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    KnockdownEndsAt = Now + HousePlaypenTiming::Knockdown;
    SetDetention(EHouseDetention::Downed);
    GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, HousePlaypenTiming::Knockdown);
    ForceNetUpdate();
    return true;
}

bool AHouseHider::KnockDown(const FVector* KnockbackImpulse)
{
    if (!HasAuthority() || GetRoundPhase() != EHousePhase::Hunt || Detention != EHouseDetention::Free ||
        HasJailbreakGrace() || HasDodgeRollInvulnerability() || IsRidingChute())
    {
        return false;
    }
    if (HideSpot)
    {
        return FlushFromSpot(*HideSpot, true);
    }
    if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
    {
        ActiveCage->CancelPuzzle(this);
    }
    MulticastStopDodgeRoll();
    BufferedDodgeTime = -1.0;
    BufferedDodgeDirection = FVector::ZeroVector;
    EndDodgeRoll(true);
    if (bMantling)
    {
        FinishMantle(true);
    }
    StopEmoteSlot();
    if (!bRagdoll)
    {
        LastStandingLocation = GetActorLocation();
        SetRagdoll(true, KnockbackImpulse);
    }
    StartTumble(KnockbackImpulse ? *KnockbackImpulse : FVector(RagdollImpulse), GetActorLocation());
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    KnockdownEndsAt = Now + HousePlaypenTiming::Knockdown;
    SetDetention(EHouseDetention::Downed);
    GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, HousePlaypenTiming::Knockdown);
    return true;
}

bool AHouseHider::PickUp(AHouseSeeker& Mom)
{
    const FVector From = GetBabyVisualCenter();
    if (!HasAuthority() || Detention != EHouseDetention::Downed ||
        !AttachToActor(&Mom, FAttachmentTransformRules::KeepWorldTransform))
    {
        return false;
    }
    Carrier = &Mom;
    Tumble.bSettled = true;
    SetDetention(EHouseDetention::Carried);
    if (bIsCrouched)
    {
        GetCharacterMovement()->UnCrouch();
    }
    bRagdoll = false;
    OnRep_Ragdoll();
    SetActorRelativeLocation({116, 24, 16}, false, nullptr, ETeleportType::TeleportPhysics);
    SetActorRelativeRotation({0, 65, 0});
    QueueBabyMotion(EHouseBabyMotion::Lift, From);
    ForceNetUpdate();
    Bark(EHouseVoiceEvent::Kid_PickedUp);
    return true;
}

bool AHouseHider::EnterCage(const FVector& WorldFloor, const FTransform& CageTransform, const bool bIgnorePawns)
{
    const FVector Center = WorldFloor + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2);
    if (!HasAuthority() || Detention != EHouseDetention::Carried || !CanStandAt(Center, bIgnorePawns))
    {
        return false;
    }
    const FVector From = GetBabyVisualCenter();
    FVector RailClearance = CageTransform.InverseTransformPosition(From);
    RailClearance.X = FMath::Max(RailClearance.X, 170.0 + GetCapsuleComponent()->GetScaledCapsuleRadius());
    RailClearance.Z = FMath::Max(RailClearance.Z,
        HousePlaypenGeometry::RailTop + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 12.0);
    const FRotator LandingFacing = CageTransform.GetRotation().Rotator();
    const float StartYaw = static_cast<float>(FMath::FindDeltaAngleDegrees(LandingFacing.Yaw, GetActorRotation().Yaw));
    GetWorldTimerManager().ClearTimer(KnockdownTimer);
    KnockdownEndsAt = 0;
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (AHouseSeeker* Mom = Carrier.Get())
    {
        Mom->ClearCarriedKid(*this);
    }
    Carrier.Reset();
    SetActorLocationAndRotation(Center, LandingFacing, false, nullptr, ETeleportType::TeleportPhysics);
    QueueBabyMotion(EHouseBabyMotion::Place, From, CageTransform.TransformPosition(RailClearance));
    BabyMotion.SetDownYaw = StartYaw;
    SetDetention(EHouseDetention::Caged);
    return true;
}

bool AHouseHider::LeaveCage(const FVector& WorldFloor, bool bIgnorePawns)
{
    if (!HasAuthority() || Detention != EHouseDetention::Caged)
    {
        return false;
    }
    if (bIsCrouched) { StandUp(); }
    const float HalfHeight = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Center = WorldFloor + FVector(0, 0, HalfHeight + 2);
    if (!CanStandAt(Center, bIgnorePawns))
    {
        return false;
    }
    const FVector From = GetBabyVisualCenter();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
    QueueBabyMotion(EHouseBabyMotion::Rescue, From);
    SetDetention(EHouseDetention::Free);
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    JailbreakGraceEndsAt = Now + HousePlaypenTiming::JailbreakGrace;
    OnRep_JailbreakGrace();
    GetWorldTimerManager().SetTimer(JailbreakGraceTimer, this, &ThisClass::EndJailbreakGrace, HousePlaypenTiming::JailbreakGrace);
    ForceNetUpdate();
    Bark(EHouseVoiceEvent::Kid_Jailbreak);
    return true;
}

void AHouseHider::RecoverFromBonk()
{
    if (!HasAuthority() || (Detention != EHouseDetention::Downed && Detention != EHouseDetention::Carried))
    {
        return;
    }
    const bool bWasCarried = Detention == EHouseDetention::Carried;
    const FVector From = GetBabyVisualCenter();
    if (bWasCarried)
    {
        FVector Stand = LastStandingLocation;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseDrop), false, this);
        AHouseSeeker* Mom = Carrier.Get();
        if (Mom)
        {
            Query.AddIgnoredActor(Mom);
            const double BesideMom = Mom->GetCapsuleComponent()->GetScaledCapsuleRadius() + GetCapsuleComponent()->GetScaledCapsuleRadius() + 6.0;
            for (const FVector& Dir : {Mom->GetActorRightVector(), -Mom->GetActorRightVector(),
                -Mom->GetActorForwardVector(), Mom->GetActorForwardVector()})
            {
                const FVector Side = Mom->GetActorLocation() + Dir * BesideMom;
                FHitResult Floor;
                if (GetWorld()->LineTraceSingleByChannel(Floor, Side + FVector(0, 0, 20), Side - FVector(0, 0, 230), ECC_Visibility, Query) &&
                    Floor.ImpactNormal.Z >= 0.65)
                {
                    const FVector Candidate = Floor.ImpactPoint + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3);
                    if (CanStandAt(Candidate))
                    {
                        Stand = Candidate;
                        break;
                    }
                }
            }
        }
        if (!CanStandAt(Stand))
        {
            GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, 0.25f);
            return;
        }
        DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        if (Mom)
        {
            Mom->ClearCarriedKid(*this);
        }
        Carrier.Reset();
        SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
    }
    else if (bRagdoll)
    {
        SetRagdoll(false);
        if (bRagdoll)
        {
            GetWorldTimerManager().SetTimer(KnockdownTimer, this, &ThisClass::RecoverFromBonk, 0.25f);
            return;
        }
    }
    GetWorldTimerManager().ClearTimer(KnockdownTimer);
    KnockdownEndsAt = 0;
    QueueBabyMotion(bWasCarried ? EHouseBabyMotion::Wriggle : EHouseBabyMotion::Recover, From);
    SetDetention(EHouseDetention::Free);
}

void AHouseHider::QueueBabyMotion(EHouseBabyMotion Kind, const FVector& From, const FVector& OverRail)
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    BabyMotion.From = From;
    BabyMotion.OverRail = OverRail;
    BabyMotion.SetDownYaw = 0.f;
    BabyMotion.StartedAt = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    BabyMotion.Kind = Kind;
}

FVector AHouseHider::GetBabyVisualCenter() const
{
    if (bRagdoll)
    {
        return GetMesh()->GetSocketLocation(Pelvis);
    }
    const FVector MeshOffset = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeLocation();
    return GetMesh()->GetComponentLocation() - GetActorTransform().TransformVector(MeshOffset);
}

FVector AHouseHider::GetBabyHead() const
{
    return GetVisibleBody()->GetSocketLocation(HeadBone);
}

void AHouseHider::UpdatePlaypenAnimation()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    const bool bBonked = Detention == EHouseDetention::Downed && !BonkStars->IsPlaying();
    const FVector SparkCenter = bBonked ? GetBabyHead() + FVector(0, 0, 26) : FVector::ZeroVector;
    for (int32 Index = 0; Index < BonkSparkles.Num(); ++Index)
    {
        UStaticMeshComponent* Spark = BonkSparkles[Index];
        if (Spark->IsVisible() != bBonked)
        {
            Spark->SetVisibility(bBonked);
        }
        if (bBonked)
        {
            const double Angle = Now * 3.6 + Index * 2.0 * PI / BonkSparkles.Num();
            const double Pulse = 0.84 + 0.16 * FMath::Sin(Angle * 2);
            Spark->SetWorldLocation(SparkCenter + FVector(29 * FMath::Cos(Angle), 29 * FMath::Sin(Angle), 7 * FMath::Sin(Angle)));
            Spark->SetWorldScale3D(FVector(.085, .085, .125) * Pulse);
        }
    }

    USkeletalMeshComponent* BodyMesh = GetMesh();
    UAnimInstance* Anim = BodyMesh->GetAnimInstance();
    const bool bCarried = Detention == EHouseDetention::Carried && !bRagdoll;
    const double Elapsed = FMath::Max(0.0, Now - BabyMotion.StartedAt);
    const bool bPlacing = BabyMotion.Kind == EHouseBabyMotion::Place && Elapsed < HousePlaypenTiming::Place - .14;
    const bool bFolded = bCarried || (bPlacing && Detention == EHouseDetention::Caged);
    if (Anim && bFolded && PoseDeadSit && (!CarryPose || !Anim->Montage_IsActive(CarryPose)))
    {
        CarryPose = Anim->PlaySlotAnimationAsDynamicMontage(PoseDeadSit, TEXT("DefaultSlot"), .18f, .16f,
            1.f, 1, -1.f, PoseDeadSit->GetPlayLength() * .5f);
        if (CarryPose)
        {
            Anim->Montage_Pause(CarryPose);
        }
    }
    else if (Anim && !bFolded && CarryPose)
    {
        Anim->Montage_Stop(.16f, CarryPose);
        CarryPose = nullptr;
    }

    if (HideSpot || bRagdoll || (BabyMotion.Kind == EHouseBabyMotion::None && !bCarried))
    {
        return;
    }

    double Duration = 0.0;
    double StartDelay = 0.0;
    double Height = 0.0;
    double Roll = 0.0;
    switch (BabyMotion.Kind)
    {
    case EHouseBabyMotion::Lift: Duration = HousePlaypenTiming::Lift; Height = 7; Roll = -9; break;
    case EHouseBabyMotion::Place: Duration = HousePlaypenTiming::Place; Roll = 13; break;
    case EHouseBabyMotion::Wriggle: Duration = HousePlaypenTiming::Wriggle; Height = 27; Roll = -27; break;
    case EHouseBabyMotion::Rescue:
        StartDelay = HousePlaypenTiming::GateRise;
        Duration = HousePlaypenTiming::Rescue;
        Height = 25;
        Roll = 8;
        break;
    case EHouseBabyMotion::Recover: Duration = .24; Height = 0; break;
    default: break;
    }

    const FTransform Rest = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform();
    FVector To = GetActorLocation();
    FRotator Rotation = Rest.Rotator();
    bool bHasCradle = false;
    if (bCarried)
    {
        Rotation.Pitch -= 12;
        Rotation.Roll += 11.0 * FMath::Sin(Now * 11.5);
        Rotation.Pitch += 6.0 * FMath::Sin(Now * 15.2 + 0.8);
        Rotation.Yaw += 9.0 * FMath::Sin(Now * 8.4);
        const AHouseSeeker* Mom = Cast<AHouseSeeker>(GetAttachParentActor());
        const USkeletalMeshComponent* Body = Mom ? Mom->GetVisibleBody() : nullptr;
        if (Body)
        {
            const FName Left = Mom->HasRetargetedBody() ? FName(TEXT("LeftHand")) : FName(TEXT("hand_l"));
            const FName Right = Mom->HasRetargetedBody() ? FName(TEXT("RightHand")) : FName(TEXT("hand_r"));
            if (Body->DoesSocketExist(Left) && Body->DoesSocketExist(Right))
            {
                const FVector Hands = (Body->GetSocketLocation(Left) + Body->GetSocketLocation(Right)) * .5;
                const FVector Cradle = Hands + Mom->GetActorForwardVector() * HousePlaypenTiming::CarryForward + FVector(0, 0, HousePlaypenTiming::CarryUp);
                const USkeletalMeshComponent* BabyBody = GetVisibleBody();
                const FVector Torso = BabyBody != BodyMesh && BabyBody->DoesSocketExist(TEXT("Spine01"))
                    ? BabyBody->GetRelativeTransform().TransformPosition(
                        (BabyBody->GetSocketTransform(TEXT("Hips"), RTS_Component).GetLocation() +
                            BabyBody->GetSocketTransform(TEXT("Spine01"), RTS_Component).GetLocation()) * .5)
                    : (BodyMesh->GetSocketTransform(Pelvis, RTS_Component).GetLocation() +
                        BodyMesh->GetSocketTransform(TEXT("spine_03"), RTS_Component).GetLocation()) * .5;
                const FTransform Pose(Rotation, Rest.GetLocation(), BodyMesh->GetRelativeScale3D());
                const FVector TorsoAtRoot = GetActorTransform().TransformPosition(Pose.TransformPosition(Torso));
                To += Cradle - TorsoAtRoot;
                bHasCradle = true;
            }
        }
        if (!bHasCradle)
        {
            To.Z += 2.4 * FMath::Sin(Now * 9.0);
        }
    }
    if (Duration > 0.0 && Elapsed < StartDelay + Duration)
    {
        const double Fraction = (Elapsed - StartDelay) / Duration;
        const double Progress = BabyMotion.Kind == EHouseBabyMotion::Lift && bHasCradle
            ? FMath::SmoothStep(.06, .55, Fraction) : FMath::SmoothStep(0.0, 1.0, Fraction);
        const double Arc = FMath::Sin(PI * Progress);
        const FVector From(BabyMotion.From);
        if (BabyMotion.Kind == EHouseBabyMotion::Place)
        {
            const FVector OverRail(BabyMotion.OverRail);
            const double Lifted = FMath::SmoothStep(0.0, .32, Fraction);
            const double Across = FMath::SmoothStep(.32, .70, Fraction);
            const double Lowered = FMath::SmoothStep(.70, 1.0, Fraction);
            FVector AboveSeat = FMath::Lerp(OverRail, To, Across);
            AboveSeat.Z = FMath::Lerp(OverRail.Z, To.Z, Lowered);
            To = FMath::Lerp(From, AboveSeat, Lifted);
            Rotation.Pitch -= 12 * (1.0 - Lowered);
            Rotation.Yaw += BabyMotion.SetDownYaw * (1.0 - Across);
        }
        else
        {
            To = FMath::Lerp(From, To, Progress) + FVector(0, 0, Height * Arc);
        }
        Rotation.Roll += Roll * Arc;
        if (Anim && BabyMotion.Kind == EHouseBabyMotion::Rescue && Elapsed >= StartDelay &&
            PlayedBabyMotionAt != BabyMotion.StartedAt && RescueHop && !RescueHop->HasRootMotion())
        {
            PlayedBabyMotionAt = BabyMotion.StartedAt;
            Anim->PlaySlotAnimationAsDynamicMontage(RescueHop, TEXT("DefaultSlot"), .13f, .16f,
                RescueHop->GetPlayLength() / HousePlaypenTiming::Rescue);
        }
    }
    else if (!bCarried)
    {
        return;
    }
    const FVector Offset = GetActorTransform().InverseTransformVector(To - GetActorLocation());
    BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + Offset, Rotation);
}

void AHouseHider::RefreshSkin()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    const AHousePlayerState* Player = GetPlayerState<AHousePlayerState>();
    const int32 SkinIdx = Player ? Player->ColorIndex : HouseKidColors::None;
    if (HasRetargetedBody())
    {
        DressBody(*GetVisibleBody(), SkinIdx);
        SyncHiddenVisibility();
        return;
    }
    if (AppliedSkinIndex != SkinIdx || SkinCosmetics.IsEmpty())
    {
        AppliedSkinIndex = SkinIdx;
        HouseSkins::ApplyKidSkin(GetMesh(), SkinIdx, SkinSolidMaterial, SkinCosmetics);
        SyncHiddenVisibility();
    }
}

void AHouseHider::SetBodyVisible(bool bVisible)
{
    bVisible &= !Disguise->IsDisguised();
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetMesh()->SetVisibility(false);
    if (HasRetargetedBody())
    {
        GetVisibleBody()->SetVisibility(bVisible);
    }
    for (UStaticMeshComponent* Part : SkinCosmetics)
    {
        if (IsValid(Part))
        {
            Part->SetVisibility(bVisible);
        }
    }
}

void AHouseHider::BeginPlay()
{
    Super::BeginPlay();
    UHouseWorldRegistry::Register(*this);
    if (GetNetMode() == NM_DedicatedServer || !SkinSolidMaterial)
    {
        return;
    }
    for (UStaticMeshComponent* Tear : TearDrops)
    {
        if (UMaterialInstanceDynamic* Material = Tear ? Tear->CreateDynamicMaterialInstance(0, SkinSolidMaterial) : nullptr)
        {
            Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.42f, 0.74f, 1.f));
            Material->SetScalarParameterValue(TEXT("Roughness"), 0.12f);
        }
    }
    const FLinearColor PuffColors[] = {
        FLinearColor(0.46f, 0.86f, 0.18f), FLinearColor(0.80f, 0.90f, 0.22f), FLinearColor(0.30f, 0.70f, 0.20f)
    };
    for (int32 Index = 0; Index < FartPuffs.Num(); ++Index)
    {
        UMaterialInstanceDynamic* Material = FartPuffs[Index] ? FartPuffs[Index]->CreateDynamicMaterialInstance(0, SkinSolidMaterial) : nullptr;
        if (Material)
        {
            Material->SetVectorParameterValue(TEXT("Color"), PuffColors[Index % UE_ARRAY_COUNT(PuffColors)]);
            Material->SetScalarParameterValue(TEXT("Roughness"), 0.92f);
        }
        FartPuffMaterials.Add(Material);
    }
}

void AHouseHider::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const UCharacterMovementComponent* Movement = GetCharacterMovement();
    const double WorldNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    const double WiggleAge = WorldNow - FartWiggleStartedAt;
    if (WiggleAge >= 0.0 && WiggleAge < 0.55 && AllowsProceduralMeshPhysics() && GetNetMode() != NM_DedicatedServer)
    {
        // Comedic hip wiggle and a little forward recoil after a toot.
        const float Damp = 1.f - static_cast<float>(WiggleAge / 0.55);
        FRotator MeshRotation = GetMesh()->GetRelativeRotation();
        MeshRotation.Pitch += FMath::Sin(static_cast<float>(WiggleAge) * 38.f) * 9.f * Damp;
        MeshRotation.Roll += 7.f * Damp * Damp;
        GetMesh()->SetRelativeRotation(MeshRotation);
    }
    if (HasAuthority())
    {
        UpdateStinkCloud();
        UpdateSugarEscape();
        WipeSoles();
    }
    UpdateCrying(DeltaSeconds);
    UpdateFartVisuals(DeltaSeconds);
    UpdateLegoPack();
    UpdateDecoyPack();
    SugarFx->Update(*this, DeltaSeconds);
    BonkStars->Update(GetBabyHead(), GetVisibleBody()->IsVisible(), DeltaSeconds);
    if (HitStop.Update(*this)) { ReleaseRagdoll(); }
    ApplyMovementSpeed();
    if (bJumpDue)
    {
        bJumpDue = false;
        if (AllowsMovementInput() && !TryMantle() && CanJump()) { Jump(); }
    }
    if (bRollDue)
    {
        bRollDue = false;
        StartDodgeRoll(BufferedDodgeDirection.IsNearlyZero() ? nullptr : &BufferedDodgeDirection, true);
        BufferedDodgeDirection = FVector::ZeroVector;
    }
    if (Movement->IsMovingOnGround())
    {
        LastGroundedTime = WorldNow;
        bJumpedSinceGrounded = false;
        if (HasAuthority() && !bRagdoll && !HideSpot && Detention == EHouseDetention::Free &&
            Movement->CurrentFloor.IsWalkableFloor())
        {
            LastGroundedLocation = GetActorLocation();
        }
    }

    if (bJumpKeyHeld && IsLocallyControlled() && Detention == EHouseDetention::Free &&
        Movement->IsFalling() && AllowsMovementInput())
    {
        TryMantle();
    }

    if (bMantling)
    {
        UpdateActiveMantle(DeltaSeconds);
    }
    if (bDodgeRolling)
    {
        UpdateActiveDodgeRoll(DeltaSeconds);
    }
    UpdateDustPuffs(DeltaSeconds);

    if (IsPlayedHere() && GetNetMode() != NM_DedicatedServer)
    {
        const bool bSpeedBurst = bDodgeRolling || HasJailbreakGrace() || GetSpeedBoostRemaining() > 0.f;
        CameraFovBoost = IsSugarRushing() ? HouseSlapstickTuning::SugarCameraFovBoost : bSpeedBurst ? HouseMovementTuning::BurstCameraFovBoost : 0.f;
        if (!bDodgeRolling && !bMantling)
        {
            ExtraCameraOffsetZ = FMath::FInterpTo(ExtraCameraOffsetZ, 0.f, DeltaSeconds, 12.f);
            ExtraCameraRollDeg = FMath::FInterpTo(ExtraCameraRollDeg, 0.f, DeltaSeconds, 12.f);
        }
    }

    if (HideSpot && HideSpot->SpotAnimator && GetNetMode() != NM_DedicatedServer)
    {
        HideSpot->SpotAnimator->SetVoiceLevel(GetVoiceLevel());
    }
    if (bRagdoll)
    {
        if (!HitStop.IsOn()) { UpdateRagdoll(DeltaSeconds); }
    }
    if (IsRidingChute())
    {
        UpdateChuteRide();
    }
    else if (HideMotion.Phase != EHouseHidePhase::None || HideSpot)
    {
        UpdateHideAnimation();
    }
    else
    {
        UpdatePlaypenAnimation();
    }
    if (HasAuthority() && HideSpot && HideMotion.Phase == EHouseHidePhase::Hidden && IsInPlay())
    {
        UpdateHidingTells(DeltaSeconds);
    }
    if (HasAuthority())
    {
        if (AHousePlayerState* PS = GetPlayerState<AHousePlayerState>())
        {
            const EHousePhase Phase = GetRoundPhase();
            if (Phase == EHousePhase::Hunt && Detention != EHouseDetention::Caged)
            {
                PS->TimeSurvivedSeconds += DeltaSeconds;
            }
            if ((Phase == EHousePhase::Chaos || Phase == EHousePhase::Hunt) && HideSpot != nullptr)
            {
                PS->TimeHiddenSeconds += DeltaSeconds;
            }
        }
    }
    // The key can go down before they are able to crouch, and stay down all through a bonk.
    if (bCrouchKeyHeld) { Crouch(); }
    UpdateCrouchAnimation();
    UpdateLocomotionPlayRate(DeltaSeconds);
    if (HasAuthority() && EmotePose.Index >= FHousePose::FirstLasting && !CanEmote())
    {
        EmotePose.Index = 0;
        ApplyPose();
    }
    if (HasAuthority() && JailbreakGraceEndsAt > 0.0 && !HasJailbreakGrace())
    {
        EndJailbreakGrace();
    }
}

void AHouseHider::EndPlay(EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearAllTimersForObject(this);
    if (FartAudio)
    {
        // Spawned unowned at the fart's location, so it would otherwise outlive this kid.
        FartAudio->DestroyComponent();
        FartAudio = nullptr;
    }
    bCryActive = false;
    if (HasAuthority())
    {
        if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
        {
            ActiveCage->CancelPuzzle(this);
        }
        if (AHouseSeeker* Mom = Carrier.Get())
        {
            Mom->ClearCarriedKid(*this);
        }
    }
    if (HasAuthority() && HideSpot)
    {
        HideSpot->ClearOccupantImmediate(this);
    }
    UHouseWorldRegistry::Unregister(*this);
    Super::EndPlay(Reason);
}

void AHouseHider::Destroyed()
{
    if (HasAuthority() && HideSpot)
    {
        HideSpot->ClearOccupantImmediate(this);
    }
    Super::Destroyed();
}

void AHouseHider::ToggleRagdoll()
{
    if (!IsLocallyControlled())
    {
        return;
    }
    if (Disguise->IsDisguised())
    {
        // A lamp does not faint. R turns it instead.
        Disguise->RequestToggleLock();
        return;
    }
    if (Tummy->RequestWipe())
    {
        return;
    }
    ServerToggleRagdoll();
}

void AHouseHider::ServerToggleRagdoll_Implementation()
{
    if (IsInPlay() && Detention == EHouseDetention::Free && !HideSpot && !bMantling && !IsRidingChute() && !Disguise->IsDisguised() && GetWorld()->GetTimeSeconds() >= RagdollUntil)
    {
        SetRagdoll(!bRagdoll);
    }
}

void AHouseHider::SetRagdoll(bool bEnabled, const FVector* OverrideImpulse)
{
    if (bEnabled)
    {
        if (!GetMesh()->GetPhysicsAsset())
        {
            return;
        }
        Disguise->Drop();
        if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
        {
            ActiveCage->CancelPuzzle(this);
        }
        MulticastStopDodgeRoll();
        BufferedDodgeTime = -1.0;
        BufferedDodgeDirection = FVector::ZeroVector;
        EndDodgeRoll(true);
        if (bMantling)
        {
            FinishMantle(true);
        }
        if (bIsCrouched) { StandUp(); }
        StopEmoteSlot();
        LastStandingLocation = GetActorLocation();
        RagdollAnchor = LastStandingLocation;
        RagdollImpulse = OverrideImpulse ? *OverrideImpulse : (GetVelocity() + GetActorForwardVector() * 145 + FVector(0, 0, 150));
        RagdollUntil = GetWorld()->GetTimeSeconds() + 0.45;
    }
    else
    {
        FVector StandLocation;
        if (!FindRagdollRecoveryLocation(StandLocation))
        {
            return;
        }

        RagdollAnchor = StandLocation;
        RagdollUntil = GetWorld()->GetTimeSeconds() + 0.25;
    }

    bRagdoll = bEnabled;
    OnRep_Ragdoll();
    ForceNetUpdate();
}

void AHouseHider::GetUp()
{
    if (bRagdoll)
    {
        ServerToggleRagdoll_Implementation();
    }
}

bool AHouseHider::FindRagdollRecoveryLocation(FVector& OutLocation) const
{
    const float CurrentHalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector PelvisLocation = GetMesh()->GetSocketLocation(Pelvis);
    constexpr float Depth = 165.f;
    // Boxed in on every side, anywhere nearby will do.
    for (const bool bOpenAir : {true, false})
    {
        if (FindStandingPlace(PelvisLocation, PelvisLocation.Z + 24.0, Depth, OutLocation, bOpenAir) ||
            FindStandingPlace(LastStandingLocation, LastStandingLocation.Z - CurrentHalfHeight + 36.0, Depth, OutLocation, bOpenAir) ||
            (LastGroundedLocation.IsSet() && FindStandingPlace(LastGroundedLocation.GetValue(), LastGroundedLocation->Z - CurrentHalfHeight + 36.0, Depth, OutLocation, bOpenAir)))
        {
            return true;
        }
    }
    return false;
}

bool AHouseHider::FindStandingPlace(const FVector& Center, const double HighestFloorZ, const float Depth, FVector& OutLocation, const bool bOpenAir, const float Reach) const
{
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const UCapsuleComponent* DefaultCapsule = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent();
    const float StandingHalfHeight = DefaultCapsule->GetUnscaledCapsuleHalfHeight() * Capsule->GetShapeScale();
    const float CurrentHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, StandingHalfHeight);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseStand), false, this);
    FCollisionResponseParams FloorResponse(Capsule->GetCollisionResponseToChannels());
    FloorResponse.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

    // Only floor the kid could get to through open air counts: up, across and down again. Without this, a spot uphill
    // from the middle of a staircase would be found under it.
    FHitResult Blocked;
    const FVector Above = Center + FVector(0, 0, 12);
    FVector Top = Center + FVector(0, 0, 120);
    if (bOpenAir && TraceAsKid(Blocked, Above, Top))
    {
        if (Blocked.bStartPenetrating)
        {
            return false;
        }
        Top.Z = FMath::Max(Above.Z, Blocked.ImpactPoint.Z - 8.0);
    }

    const auto TryFloor = [&](const FVector& Sample)
    {
        FHitResult Floor;
        const FVector TraceStart(Sample.X, Sample.Y, HighestFloorZ);
        if (!GetWorld()->LineTraceSingleByChannel(Floor, TraceStart, Sample - FVector(0, 0, Depth),
            Capsule->GetCollisionObjectType(), Query, FloorResponse) || Floor.bStartPenetrating ||
            !GetCharacterMovement()->IsWalkable(Floor))
        {
            return false;
        }
        const FVector Feet = Floor.ImpactPoint + FVector(0, 0, 3);
        if (GetWorld()->OverlapBlockingTestByProfile(Feet + FVector(0, 0, StandingHalfHeight),
            FQuat::Identity, TEXT("Pawn"), Shape, Query))
        {
            return false;
        }
        const FVector Over(Sample.X, Sample.Y, Top.Z);
        if (bOpenAir && (TraceAsKid(Blocked, Top, Over) || TraceAsKid(Blocked, Over, Feet)))
        {
            return false;
        }
        OutLocation = Feet + FVector(0, 0, CurrentHalfHeight);
        return true;
    };

    if (TryFloor(Center))
    {
        return true;
    }
    const float Furthest = FMath::Max(Reach, Radius * 3.f + 28.f);
    for (float Distance = Radius + 12.f; Distance <= Furthest + 1.f; Distance += Radius + 8.f)
    {
        for (int32 Direction = 0; Direction < 8; ++Direction)
        {
            double Sin, Cos;
            FMath::SinCos(&Sin, &Cos, Direction * (UE_DOUBLE_PI / 4.0));
            if (TryFloor(Center + FVector(Cos, Sin, 0) * Distance))
            {
                return true;
            }
        }
    }
    return false;
}

bool AHouseHider::TraceAsKid(FHitResult& Hit, const FVector& From, const FVector& To) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseTumble), false, this);
    FCollisionResponseParams Solid(GetCapsuleComponent()->GetCollisionResponseToChannels());
    Solid.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    Solid.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Ignore);
    Solid.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
    return GetWorld()->LineTraceSingleByChannel(Hit, From, To, GetCapsuleComponent()->GetCollisionObjectType(), Query, Solid);
}

bool AHouseHider::FindTumbleDrop(const FVector& From, const FVector& Preferred, FVector& OutDirection) const
{
    using namespace HouseSlapstickTuning;
    FHitResult Hit;
    if (!TraceAsKid(Hit, From, From - FVector(0, 0, 260)))
    {
        return false;
    }
    const double FloorZ = Hit.ImpactPoint.Z;
    // Knee height, so a banister or a wall in the way rules a direction out.
    const FVector Knee(From.X, From.Y, FloorZ + 45.0);
    double Best = 0.0;
    for (int32 Index = 0; Index < 32; ++Index)
    {
        double Sin, Cos;
        FMath::SinCos(&Sin, &Cos, UE_DOUBLE_TWO_PI * Index / 16.0);
        const FVector Way(Cos, Sin, 0);
        // Right here first, then a little farther, as across a landing.
        const FVector Out = Knee + Way * (Index < 16 ? TumbleDropReach : TumbleDropReach * 1.5f);
        if (TraceAsKid(Hit, Knee, Out) || !TraceAsKid(Hit, Out, Out - FVector(0, 0, 500)))
        {
            continue;
        }
        const double Drop = FloorZ - Hit.ImpactPoint.Z;
        const double Facing = FVector::DotProduct(Way, Preferred);
        const double Score = FMath::Min(Drop, 150.0) + 60.0 * Facing;
        // Never straight back into the slipper.
        if (Drop > TumbleMinDrop && Facing > -0.6 && Score > Best)
        {
            Best = Score;
            OutDirection = Way;
        }
    }
    return Best > 0.0;
}

void AHouseHider::StartTumble(const FVector& Impulse, const FVector& ClearFrom)
{
    using namespace HouseSlapstickTuning;
    if (!HasAuthority() || !bRagdoll)
    {
        return;
    }
    FVector Way = Impulse.GetSafeNormal2D();
    if (Way.IsNearlyZero())
    {
        Way = GetActorForwardVector().GetSafeNormal2D();
    }
    FVector Push = Impulse;
    FVector Drop;
    TumbleWay = FVector::ZeroVector;
    if (FindTumbleDrop(ClearFrom, Way, Drop))
    {
        Way = (Drop + Way * 0.25).GetSafeNormal2D();
        TumbleWay = Drop;
        Push = Way * FMath::Max(Impulse.Size2D() * 1.1, 420.0) + FVector(0, 0, FMath::Max(Impulse.Z, 230.0));
    }
    if (FVector::DistSquared(GetMesh()->GetSocketLocation(Pelvis), ClearFrom) > FMath::Square(70.0))
    {
        // Hit while still swinging out of Mom's arms or a hiding spot: start from where the kid really is.
        GetMesh()->SetAllPhysicsPosition(ClearFrom - FVector(0, 0, 20));
    }
    TumbleClear = ClearFrom;
    TumbleStartZ = ClearFrom.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    RagdollImpulse = Push;
    Tumble.StartedAt = HouseServerNow(GetWorld());
    Tumble.bSettled = false;
    OnRep_Tumble();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Tumble()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    if (!BodyMesh->IsSimulatingPhysics(Pelvis))
    {
        return;
    }
    if (Tumble.bSettled)
    {
        // Out of breath: everything drags, so the body comes to rest instead of jittering on.
        BodyMesh->SetLinearDamping(3.5f);
        BodyMesh->SetAngularDamping(5.f);
        return;
    }
    // Head over heels around the hips, rather than every limb spinning on its own.
    const FVector Push(RagdollImpulse);
    const FVector Spin = FVector::CrossProduct(FVector::UpVector, Push.GetSafeNormal2D()) * HouseSlapstickTuning::TumbleSpin;
    const FVector Middle = BodyMesh->GetSocketLocation(Pelvis);
    for (FBodyInstance* Body : BodyMesh->Bodies)
    {
        if (Body && Body->IsInstanceSimulatingPhysics())
        {
            Body->SetLinearVelocity(Push + FVector::CrossProduct(Spin, Body->GetUnrealWorldTransform().GetLocation() - Middle), false);
            Body->SetAngularVelocityInRadians(Spin, false);
        }
    }
    HoldRagdoll();
    if (GetNetMode() != NM_DedicatedServer && HouseServerNow(GetWorld()) - Tumble.StartedAt < 1.0)
    {
        UGameplayStatics::SpawnSoundAttached(TumbleSound, GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
            true, 1.f, 1.f, 0.f, HouseMischief::MakeAttenuation(*this, 400.f, 3000.f));
    }
}

void AHouseHider::PlayBonk(const FVector& Way)
{
    HitStop.Begin(*this);
    HoldRagdoll();
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    Squash(1.2f);
    BonkStars->Play();
    const FVector Middle = GetBabyHead();
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FVector Out = FRotator(0, 120.0 * Index + 40.0, 0).RotateVector(FVector::ForwardVector);
        SpawnDustPuff(Middle + Out * 12.0, Out * 90.0 + FVector(0, 0, 70));
    }
    if (IsPlayedHere() && Camera)
    {
        CameraKick.Start(FVector2D(Way | Camera->GetForwardVector(), Way | Camera->GetRightVector()));
    }
}

void AHouseHider::HoldRagdoll()
{
    const USkeletalMeshComponent* BodyMesh = GetMesh();
    if (!HitStop.IsOn() || !BodyMesh->IsSimulatingPhysics(Pelvis))
    {
        return;
    }
    HeldMotion.Reset();
    for (FBodyInstance* Body : BodyMesh->Bodies)
    {
        const bool bMoves = Body && Body->IsInstanceSimulatingPhysics();
        const TPair<FVector, FVector>& Motion = HeldMotion.Emplace_GetRef(
            bMoves ? Body->GetUnrealWorldVelocity() : FVector::ZeroVector, bMoves ? Body->GetUnrealWorldAngularVelocityInRadians() : FVector::ZeroVector);
        if (bMoves)
        {
            Body->SetLinearVelocity(Motion.Key * HouseFeel::HitStopDilation, false);
            Body->SetAngularVelocityInRadians(Motion.Value * HouseFeel::HitStopDilation, false);
        }
    }
}

void AHouseHider::ReleaseRagdoll()
{
    const TArray<FBodyInstance*>& Bodies = GetMesh()->Bodies;
    for (int32 Index = 0; Index < HeldMotion.Num() && Index < Bodies.Num(); ++Index)
    {
        if (Bodies[Index] && Bodies[Index]->IsInstanceSimulatingPhysics())
        {
            Bodies[Index]->SetLinearVelocity(HeldMotion[Index].Key, false);
            Bodies[Index]->SetAngularVelocityInRadians(HeldMotion[Index].Value, false);
        }
    }
    HeldMotion.Reset();
}

void AHouseHider::UpdateTumble()
{
    using namespace HouseSlapstickTuning;
    USkeletalMeshComponent* BodyMesh = GetMesh();
    const float Age = static_cast<float>(HouseServerNow(GetWorld()) - Tumble.StartedAt);
    FVector Hips = BodyMesh->GetSocketLocation(Pelvis);
    FHitResult Hit;
    if (!TraceAsKid(Hit, TumbleClear, Hips))
    {
        TumbleClear = Hips;
    }
    else if (FVector::DistSquared(Hit.ImpactPoint, Hips) > FMath::Square(14.0) || Hit.bStartPenetrating)
    {
        // Slipped through a wall, a floor or a banister between two frames: back to the near side, and bounce off.
        const FVector Back = Hit.bStartPenetrating ? TumbleClear : FVector(Hit.ImpactPoint + Hit.ImpactNormal * 16.0);
        BodyMesh->SetAllPhysicsPosition(Back);
        const FVector Velocity = BodyMesh->GetPhysicsLinearVelocity(Pelvis);
        BodyMesh->SetAllPhysicsLinearVelocity(Velocity - 1.35 * FMath::Min(0.0, FVector::DotProduct(Velocity, Hit.ImpactNormal)) * Hit.ImpactNormal);
        Hips = Back;
    }

    const bool bGrounded = TraceAsKid(Hit, Hips + FVector(0, 0, 20), Hips - FVector(0, 0, 58));
    const FVector Downhill = bGrounded ? FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0) : FVector::ZeroVector;
    const bool bSlope = Downhill.SizeSquared() > FMath::Square(0.14);
    // Downhill on the stairs, or over the edge of them: a body skidding to a halt on the top step is no tumble.
    const bool bToEdge = !bSlope && !TumbleWay.IsZero() && Age < TumbleSeconds && TumbleStartZ - Hips.Z < TumbleMinDrop;
    if (bToEdge || (bSlope && Age < TumbleMaxSeconds - 0.4f))
    {
        const FVector Way = bSlope ? Downhill.GetSafeNormal() : TumbleWay;
        const FVector Spin = FVector::CrossProduct(FVector::UpVector, Way);
        const bool bHurry = FVector::DotProduct(BodyMesh->GetPhysicsLinearVelocity(Pelvis), Way) < TumbleTopSpeed;
        for (FBodyInstance* Body : BodyMesh->Bodies)
        {
            if (Body && Body->IsInstanceSimulatingPhysics())
            {
                if (bHurry) { Body->AddForce(Way * TumbleSlopePush, true, true); }
                Body->AddTorqueInRadians(Spin * 22.0, true, true);
            }
        }
    }
    if (Age >= TumbleMaxSeconds || (Age >= TumbleSeconds && bGrounded && !bSlope))
    {
        SettleTumble();
    }
}

void AHouseHider::SettleTumble()
{
    // The same room to stand that getting up will need, which also means Mom can walk right up to it.
    const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FVector Stand;
    // Caught halfway down a flight: too steep to stand on, so on to the foot of it.
    if (FindStandingPlace(TumbleClear, TumbleClear.Z + 24.0, 900.f, Stand) ||
        FindStandingPlace(TumbleClear, TumbleClear.Z + 24.0, 450.f, Stand, true, 620.f) ||
        FindStandingPlace(LastStandingLocation, LastStandingLocation.Z - HalfHeight + 36.0, 165.f, Stand) ||
        (LastGroundedLocation.IsSet() && FindStandingPlace(LastGroundedLocation.GetValue(), LastGroundedLocation->Z - HalfHeight + 36.0, 165.f, Stand)))
    {
        LastStandingLocation = Stand;
        RagdollAnchor = Stand + FVector(0, 0, HouseSlapstickTuning::LyingHeight - HalfHeight);
    }
    else
    {
        RagdollAnchor = TumbleClear;
    }
    Tumble.bSettled = true;
    OnRep_Tumble();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Ragdoll()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (GetWorld())
    {
        LocalRagdollCooldownUntil = GetWorld()->GetTimeSeconds() + (bRagdoll ? 0.45 : 0.25);
    }
    if (bRagdoll)
    {
        // Whether somebody crouches goes out to every machine but their own.
        if (GetLocalRole() == ROLE_AutonomousProxy) { StandUp(); }
        RagdollWobbleUntil = GetWorld()->GetTimeSeconds() + 1.1;
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BodyMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
        BodyMesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
        BodyMesh->SetLinearDamping(0.45f);
        BodyMesh->SetAngularDamping(0.85f);
        BodyMesh->SetSimulatePhysics(true);
        BodyMesh->SetUseCCD(true, Pelvis);
        BodyMesh->WakeAllRigidBodies();
        BodyMesh->SetAllPhysicsLinearVelocity(RagdollImpulse);
        BodyMesh->AddAngularImpulseInDegrees(FVector(
            FMath::FRandRange(-240.f, 240.f),
            FMath::FRandRange(220.f, 360.f),
            FMath::FRandRange(-200.f, 200.f)), Pelvis, true);
        bApplyRagdoll = true;
        RefreshCarryCollision();
        return;
    }

    if (bApplyRagdoll)
    {
        BodyMesh->SetSimulatePhysics(false);
        BodyMesh->SetCollisionProfileName(TEXT("CharacterMesh"));
        if (Detention != EHouseDetention::Carried && Detention != EHouseDetention::Caged)
        {
            SetActorLocation(RagdollAnchor, false, nullptr, ETeleportType::TeleportPhysics);
        }
        BodyMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        RestMesh();
        bApplyRagdoll = false;
        ApplyDetention();
        if (Detention != EHouseDetention::Carried && Detention != EHouseDetention::Caged && GetNetMode() != NM_DedicatedServer && GetUpAnim)
        {
            StopEmoteSlot();
            if (UAnimInstance* AnimInst = BodyMesh->GetAnimInstance())
            {
                AnimInst->PlaySlotAnimationAsDynamicMontage(GetUpAnim, TEXT("DefaultSlot"), 0.08f, 0.28f, 2.55f, 1);
            }
        }
    }
}

void AHouseHider::UpdateRagdoll(float DeltaSeconds)
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    // A bonked kid rolls freely, then is held where the server laid them down. Everyone else's ragdoll just follows the server's.
    const bool bLaidDown = Detention == EHouseDetention::Downed && Tumble.bSettled;
    if (HasAuthority() && Detention == EHouseDetention::Downed && !Tumble.bSettled)
    {
        UpdateTumble();
    }
    if (HasAuthority() && (Detention != EHouseDetention::Downed || !Tumble.bSettled))
    {
        RagdollAnchor = BodyMesh->GetSocketLocation(Pelvis);
    }
    else
    {
        const FVector Error = FVector(RagdollAnchor) - BodyMesh->GetSocketLocation(Pelvis);
        if (Error.SizeSquared() > FMath::Square(bLaidDown ? 70.0 : 260.0))
        {
            BodyMesh->SetAllPhysicsPosition(RagdollAnchor);
        }
        else if (Error.SizeSquared() > FMath::Square(18.0))
        {
            const FVector Vel = BodyMesh->GetPhysicsLinearVelocity(Pelvis);
            BodyMesh->AddForce((Error * 45.f - Vel * 4.5f).GetClampedToMaxSize(9000.f), Pelvis, true);
        }
    }
    if (!GetActorLocation().Equals(RagdollAnchor, 1.0))
    {
        SetActorLocation(RagdollAnchor, false, nullptr, ETeleportType::TeleportPhysics);
    }
    const double Time = GetWorld()->GetTimeSeconds();
    if (Time < RagdollWobbleUntil && GetNetMode() != NM_DedicatedServer && BodyMesh->IsSimulatingPhysics(Pelvis))
    {
        const float WobbleStrength = Detention == EHouseDetention::Downed ? 3600.f : 1100.f;
        const FVector Torque(
            FMath::Sin(Time * (Detention == EHouseDetention::Downed ? 8.2 : 2.6)) * WobbleStrength,
            FMath::Cos(Time * (Detention == EHouseDetention::Downed ? 6.9 : 2.1)) * WobbleStrength,
            0.f);
        BodyMesh->AddTorqueInRadians(Torque, Pelvis, true);
    }
}

void AHouseHider::PrepareReturn(const FVector& Center)
{
    Super::PrepareReturn(Center);
    if (bDodgeRolling)
    {
        MulticastStopDodgeRoll();
        EndDodgeRoll(true);
    }
    if (bMantling)
    {
        FinishMantle(true);
    }
    LastStandingLocation = Center;
    if (bRagdoll)
    {
        TumbleClear = Center;
        RagdollAnchor = Center + FVector(0, 0, HouseSlapstickTuning::LyingHeight - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        GetMesh()->SetAllPhysicsPosition(RagdollAnchor);
        GetMesh()->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
    }
}

void AHouseHider::Landed(const FHitResult& Hit)
{
    const float FallSpeed = -GetVelocity().Z;
    if (HasAuthority())
    {
        bHardLandingPending = GetVelocity().Z < -980.f && !Cast<AHouseTrampoline>(Hit.GetActor());
    }
    Super::Landed(Hit);

    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    LastGroundedTime = Now;
    bJumpedSinceGrounded = false;

    if (GetNetMode() != NM_DedicatedServer && FallSpeed > 220.f)
    {
        PlayFootstep(FMath::Clamp(FallSpeed / 700.f, 0.25f, 0.72f), FMath::FRandRange(0.9f, 1.0f));
    }
}

void AHouseHider::OnJumped_Implementation()
{
    Super::OnJumped_Implementation();
    bJumpedSinceGrounded = true;
    BufferedJumpUntil = -1.0;
    AHouseNannyCam::Hear(*this, GetActorLocation(), EHouseCamAlert::Jump);
}

bool AHouseHider::CanCoyoteJump() const
{
    return Detention == EHouseDetention::Free && !bIsCrouched && !bRagdoll && !HideSpot &&
        !bMantling && !bDodgeRolling && !bJumpedSinceGrounded &&
        GetCharacterMovement()->IsFalling() && GetWorld() && LastGroundedTime >= 0.0 &&
        (GetWorld()->GetTimeSeconds() - LastGroundedTime) <= HouseMovementTuning::CoyoteTime + (IsPlayedRemotely() ? RemoteJitterSeconds : 0.0);
}

void AHouseHider::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
    Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
    const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (bGrounded)
    {
        LastGroundedTime = Now;
        bJumpedSinceGrounded = false;
        if (PrevMovementMode == MOVE_Falling && BufferedJumpUntil >= Now && Detention == EHouseDetention::Free && AllowsMovementInput())
        {
            BufferedJumpUntil = -1.0;
            bJumpDue = true;
        }
    }

    if (!HasAuthority() && !IsLocallyControlled())
    {
        return;
    }
    if (!IsPlayedRemotely() && !bGrounded && bDodgeRolling && GetVelocity().Z < -340.f)
    {
        if (HasAuthority()) { MulticastStopDodgeRoll(); }
        EndDodgeRoll(true);
    }
    if (PrevMovementMode != MOVE_Falling)
    {
        return;
    }

    const bool bHardLanding = bHardLandingPending;
    bHardLandingPending = false;
    bRollDue = bGrounded && BufferedDodgeTime >= 0.0 && Now - BufferedDodgeTime <= DodgeBufferSeconds;
    BufferedDodgeTime = -1.0;
    if (bHardLanding && bGrounded && Detention == EHouseDetention::Free && AllowsMovementInput())
    {
        const auto Crumple = FTimerDelegate::CreateWeakLambda(this, [this]
        {
            // Unless they rolled out of it.
            if (Detention == EHouseDetention::Free && AllowsMovementInput())
            {
                SetRagdoll(true);
            }
        });
        if (IsPlayedRemotely())
        {
            FTimerHandle Moment;
            GetWorldTimerManager().SetTimer(Moment, Crumple, static_cast<float>(RemoteJitterSeconds), false);
        }
        else
        {
            GetWorldTimerManager().SetTimerForNextTick(Crumple);
        }
    }
}

void AHouseHider::JumpPressed(const FInputActionValue& Value)
{
    if (HideSpot && HideSpot->IsBed())
    {
        Interact();
        return;
    }
    bJumpKeyHeld = true;
    if (bDodgeRolling && CanCancelDodgeRoll())
    {
        EndDodgeRoll(true);
    }
    if (Detention != EHouseDetention::Free || !AllowsMovementInput())
    {
        return;
    }
    if (TryMantle())
    {
        return;
    }
    if (CanJump())
    {
        bJumpedSinceGrounded = true;
        Jump();
        return;
    }
    if (GetCharacterMovement()->IsFalling() && GetWorld())
    {
        BufferedJumpUntil = GetWorld()->GetTimeSeconds() + HouseMovementTuning::JumpBufferTime;
    }
}

void AHouseHider::JumpReleased(const FInputActionValue& Value)
{
    bJumpKeyHeld = false;
    Super::JumpReleased(Value);
}

bool AHouseHider::CanJumpInternal_Implementation() const
{
    const bool bRollOk = !bDodgeRolling || CanCancelDodgeRoll();
    return Detention == EHouseDetention::Free && !bIsCrouched && !bRagdoll && !HideSpot &&
        !bMantling && bRollOk && (Super::CanJumpInternal_Implementation() || CanCoyoteJump());
}

bool AHouseHider::FindMantle(FHouseMantlePlan& OutPlan) const
{
    OutPlan = FHouseMantlePlan();
    if (Detention != EHouseDetention::Free || bIsCrouched || bRagdoll || HideSpot ||
        bMantling || bDodgeRolling || AHouseCage::FindActiveFor(*this))
    {
        return false;
    }
    const UCharacterMovementComponent* Movement = GetCharacterMovement();
    const bool bGrounded = Movement->IsMovingOnGround();
    if (!bGrounded && !Movement->IsFalling())
    {
        return false;
    }

    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const FVector Up = FVector::UpVector;
    FVector FacingDir = GetActorForwardVector().GetSafeNormal2D();
    const FVector InputVec = GetLastMovementInputVector().GetSafeNormal2D();
    if (!InputVec.IsNearlyZero() && FVector::DotProduct(InputVec, FacingDir) > 0.55f)
    {
        FacingDir = InputVec;
    }

    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const double Radius = Capsule->GetScaledCapsuleRadius();
    const FVector Feet = GetActorLocation() - Up * HalfHeight;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMantle), false, this);

    FHitResult Wall;
    bool bFoundWall = false;
    const auto ProbeWall = [&](const FHitResult& Candidate)
    {
        if (FMath::Abs(Candidate.ImpactNormal.Z) > 0.35 || !Candidate.GetActor())
        {
            return false;
        }
        AActor* HitActor = Candidate.GetActor();
        if (HitActor->IsA<AHouseCage>() || HitActor->IsA<AHouseCharacter>() || HitActor->IsA<AHouseProp>())
        {
            return false;
        }
        if (!HitActor->ActorHasTag(TEXT("MantleSurface")))
        {
            if (HitActor->IsA<AHouseSpot>())
            {
                return false;
            }
            const UPrimitiveComponent* Comp = Candidate.GetComponent();
            if (!Comp || Comp->GetCollisionObjectType() != ECC_WorldStatic)
            {
                return false;
            }
        }
        return true;
    };

    const double Reach = 135.0;
    const TArray<double> LineHeights = bGrounded ? TArray<double>{35.0, 68.0} : TArray<double>{35.0, 74.0, 14.0};
    for (const double ZOff : LineHeights)
    {
        FHitResult Candidate;
        if (GetWorld()->LineTraceSingleByChannel(Candidate, Feet + Up * ZOff, Feet + Up * ZOff + FacingDir * Reach,
            ECC_Visibility, Query) && ProbeWall(Candidate))
        {
            Wall = Candidate;
            bFoundWall = true;
            break;
        }
    }
    if (!bFoundWall)
    {
        FHitResult SphereHit;
        if (GetWorld()->SweepSingleByChannel(SphereHit, Feet + Up * 52.0, Feet + Up * 52.0 + FacingDir * Reach,
            FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(14.f), Query) && ProbeWall(SphereHit))
        {
            Wall = SphereHit;
            bFoundWall = true;
        }
    }
    if (!bFoundWall)
    {
        return false;
    }

    const FVector Edge = Wall.ImpactPoint + FacingDir * (Radius + 24.0);
    const double MinTopZ = Feet.Z + (bGrounded ? HouseMovementTuning::LowVaultMinHeight : HouseMovementTuning::AirMantleMinHeight);
    const double MaxTopZ = Feet.Z + HouseMovementTuning::HighMantleMaxHeight;
    FHitResult Top;
    if (!GetWorld()->LineTraceSingleByChannel(Top, FVector(Edge.X, Edge.Y, MaxTopZ + 52.0),
        FVector(Edge.X, Edge.Y, MinTopZ - 4.0), ECC_Visibility, Query) ||
        Top.ImpactNormal.Z < 0.78 || !Top.GetActor() || Top.GetActor()->IsA<AHouseCage>())
    {
        return false;
    }

    const double LedgeHeight = Top.ImpactPoint.Z - Feet.Z;
    if (LedgeHeight > HouseMovementTuning::HighMantleMaxHeight ||
        (bGrounded && LedgeHeight < HouseMovementTuning::LowVaultMinHeight) ||
        (!bGrounded && LedgeHeight < HouseMovementTuning::AirMantleMinHeight))
    {
        return false;
    }

    const FVector Floor = Top.ImpactPoint + Up * 3.0;
    FCollisionQueryParams ClearQuery(SCENE_QUERY_STAT(HouseMantleClear), false, this);
    if (Wall.GetComponent())
    {
        ClearQuery.AddIgnoredComponent(Wall.GetComponent());
    }
    if (Top.GetComponent())
    {
        ClearQuery.AddIgnoredComponent(Top.GetComponent());
    }

    const auto FitsCapsuleAtHeight = [&](double TestHalfHeight)
    {
        const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, TestHalfHeight);
        const FVector DestCenter = Floor + Up * TestHalfHeight;
        if (GetWorld()->OverlapBlockingTestByProfile(Floor + Up * TestHalfHeight, FQuat::Identity, TEXT("Pawn"), Shape, Query))
        {
            return false;
        }
        const FVector Crossing(GetActorLocation().X, GetActorLocation().Y, FMath::Max(GetActorLocation().Z, DestCenter.Z));
        return !GetWorld()->SweepTestByProfile(Crossing, DestCenter, FQuat::Identity, TEXT("Pawn"), Shape, ClearQuery);
    };

    bool bEndCrouched = false;
    if (!FitsCapsuleAtHeight(HalfHeight))
    {
        const double CrouchedHH = Movement->GetCrouchedHalfHeight();
        if (!FitsCapsuleAtHeight(CrouchedHH))
        {
            return false;
        }
        bEndCrouched = true;
    }

    OutPlan.Floor = Floor;
    OutPlan.Facing = FacingDir.Rotation();
    OutPlan.Obstacle = Wall.GetComponent();
    OutPlan.Tier = LedgeHeight <= HouseMovementTuning::LowVaultMaxHeight
        ? EHouseMantleTier::LowVault
        : EHouseMantleTier::HighMantle;
    OutPlan.bEndCrouched = bEndCrouched;
    OutPlan.CarrySpeed = FMath::Max(0.f, FVector::DotProduct(GetVelocity(), FacingDir));
    return true;
}

bool AHouseHider::TryMantle()
{
    FHouseMantlePlan Plan;
    if ((!HasAuthority() && !IsLocallyControlled()) || !AllowsMovementInput() || !FindMantle(Plan))
    {
        return false;
    }
    if (HasAuthority())
    {
        BeginMantle(Plan);
        MulticastMantle(Plan.Floor, Plan.Facing, Plan.Obstacle.Get(), static_cast<uint8>(Plan.Tier), Plan.bEndCrouched, Plan.CarrySpeed);
        return true;
    }
    const FHouseMoveAction Mantle = GetHouseMovement().BeginAction(EHouseMoveAction::Mantle, FRotator::ZeroRotator, Plan);
    BeginMantle(Mantle.Plan, Mantle.MoveTime);
    return true;
}

bool AHouseHider::IsMantlePlausible(const FHouseMantlePlan& Plan) const
{
    if (!IsInPlay() || Detention != EHouseDetention::Free || bRagdoll || HideSpot || bMantling || IsRidingChute() ||
        AHouseCage::FindActiveFor(*this) || Plan.Tier == EHouseMantleTier::None || Plan.Floor.ContainsNaN())
    {
        return false;
    }
    const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const double Rise = Plan.Floor.Z - Feet.Z;
    constexpr double Reach = 260.0, Slack = 30.0;
    if (FVector::Dist2D(Plan.Floor, Feet) > Reach || Rise > HouseMovementTuning::HighMantleMaxHeight + Slack || Rise < -Slack)
    {
        return false;
    }
    FHitResult Top;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMantleCheck), false, this);
    if (!GetWorld()->LineTraceSingleByChannel(Top, Plan.Floor + FVector(0, 0, 20), Plan.Floor - FVector(0, 0, 20), ECC_Visibility, Query) ||
        Top.ImpactNormal.Z < 0.7 || !Top.GetActor() || Top.GetActor()->IsA<AHouseCage>())
    {
        return false;
    }
    const float HalfHeight = Plan.bEndCrouched ? GetCharacterMovement()->GetCrouchedHalfHeight() * GetCapsuleComponent()->GetShapeScale() : GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return !GetWorld()->OverlapBlockingTestByProfile(Plan.Floor + FVector(0, 0, HalfHeight + 2.0), FQuat::Identity, TEXT("Pawn"),
        FCollisionShape::MakeCapsule(GetCapsuleComponent()->GetScaledCapsuleRadius() - 2.f, HalfHeight - 2.f), Query);
}

void AHouseHider::ReceiveMoveAction(const FHouseMoveAction& Wanted)
{
    if (ReceivedAction.IsSame(Wanted))
    {
        return;
    }
    if (ReceivedAction.Kind == EHouseMoveAction::Roll && bDodgeRolling) { EndDodgeRoll(false); }
    if (ReceivedAction.Kind == EHouseMoveAction::Mantle && bMantling) { FinishMantle(false); }
    ReceivedAction = Wanted;
    const double Now = HouseMischief::ServerNow(GetWorld());
    const double StartedAt = FMath::Clamp(Wanted.StartedAt, Now - MaxActionAge, Now);
    bool bAgreed = true;
    if (Wanted.Kind == EHouseMoveAction::Roll)
    {
        bAgreed = CanStartDodgeRoll(StartedAt, LandingRollSlack + RemoteJitterSeconds) && AllowsMovementInput();
        if (bAgreed)
        {
            BeginDodgeRollMotion(Wanted.Direction.Vector(), StartedAt, Wanted.MoveTime);
            AnnounceDodgeRoll(Wanted.Direction.Vector(), StartedAt);
        }
    }
    else if (Wanted.Kind == EHouseMoveAction::Mantle)
    {
        bAgreed = IsMantlePlausible(Wanted.Plan);
        if (bAgreed)
        {
            const FHouseMantlePlan& Plan = Wanted.Plan;
            BeginMantle(Plan, Wanted.MoveTime);
            MulticastMantle(Plan.Floor, Plan.Facing, Plan.Obstacle.Get(), static_cast<uint8>(Plan.Tier), Plan.bEndCrouched, Plan.CarrySpeed);
        }
    }
    if (!bAgreed) { ClientRefuseMoveAction(Wanted.Id, DodgeRollUntil); }
}

void AHouseHider::ClientRefuseMoveAction_Implementation(const uint8 Id, const double RollReadyAt)
{
    const FHouseMoveAction Refused = GetHouseMovement().GetAction();
    if (Refused.Id != Id)
    {
        return;
    }
    if (Refused.Kind == EHouseMoveAction::Roll)
    {
        EndDodgeRoll(true);
        DodgeRollUntil = RollReadyAt;
    }
    else if (Refused.Kind == EHouseMoveAction::Mantle)
    {
        FinishMantle(true);
    }
}

void AHouseHider::MulticastMantle_Implementation(FVector_NetQuantize Floor, FRotator Facing,
    UPrimitiveComponent* Obstacle, uint8 TierByte, bool bEndCrouched, float CarrySpeed)
{
    if (HasAuthority() || IsLocallyControlled())
    {
        return;
    }
    FHouseMantlePlan Plan;
    Plan.Floor = Floor;
    Plan.Facing = Facing;
    Plan.Obstacle = Obstacle;
    Plan.Tier = static_cast<EHouseMantleTier>(TierByte);
    Plan.bEndCrouched = bEndCrouched;
    Plan.CarrySpeed = CarrySpeed;
    BeginMantle(Plan);
}

void AHouseHider::BeginMantle(const FHouseMantlePlan& Plan, const float MoveTime)
{
    if (bMantling)
    {
        return;
    }
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    if (!Movement || !Capsule)
    {
        return;
    }

    StopEmoteSlot();
    ResetLocomotionPlayRate();
    bMantling = true;
    ActiveMantleTier = Plan.Tier == EHouseMantleTier::None ? EHouseMantleTier::LowVault : Plan.Tier;
    bMantleEndCrouched = Plan.bEndCrouched;
    MantleFloor = Plan.Floor;
    MantleObstacle = Plan.Obstacle;
    MantleCarrySpeed = Plan.CarrySpeed;
    MantleDuration = ActiveMantleTier == EHouseMantleTier::LowVault
        ? HouseMovementTuning::LowVaultDuration
        : HouseMovementTuning::HighMantleDuration;
    MantleStartedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

    if (UPrimitiveComponent* Obstacle = MantleObstacle.Get())
    {
        GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, true);
    }
    const bool bWasGrounded = Movement->IsMovingOnGround();
    if ((HasAuthority() || IsLocallyControlled()) && bMantleEndCrouched)
    {
        const float CrouchedHH = Movement->GetCrouchedHalfHeight();
        const float ScaledCrouchedHH = CrouchedHH * Capsule->GetShapeScale();
        const float DeltaHH = Capsule->GetScaledCapsuleHalfHeight() - ScaledCrouchedHH;
        GetCapsuleComponent()->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), CrouchedHH, true);
        if (bWasGrounded && DeltaHH > 0.f)
        {
            SetActorLocation(GetActorLocation() - FVector(0.f, 0.f, DeltaHH), false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
    SetActorRotation(FRotator(0.f, Plan.Facing.Yaw, 0.f));
    Movement->StopMovementImmediately();
    Movement->SetMovementMode(MOVE_Flying);

    if (HasAuthority() || IsLocallyControlled())
    {
        const float TargetHalfHeight = bMantleEndCrouched
            ? Movement->GetCrouchedHalfHeight() * Capsule->GetShapeScale()
            : Capsule->GetScaledCapsuleHalfHeight();
        const FVector TargetLocation = Plan.Floor + FVector(0.f, 0.f, TargetHalfHeight + 2.f);

        TSharedPtr<FRootMotionSource_MoveToForce> MoveTo = MakeShared<FRootMotionSource_MoveToForce>();
        MoveTo->InstanceName = TEXT("HouseMantle");
        MoveTo->StartTime = MoveTime;
        MoveTo->AccumulateMode = ERootMotionAccumulateMode::Override;
        MoveTo->Priority = 10;
        MoveTo->StartLocation = GetActorLocation();
        MoveTo->TargetLocation = TargetLocation;
        MoveTo->Duration = MantleDuration;
        MoveTo->bRestrictSpeedToExpected = true;
        MoveTo->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
        MoveTo->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
        MantleRootMotionId = Movement->ApplyRootMotionSource(MoveTo);
    }

    if (MantleMontage && GetMesh() && GetMesh()->GetAnimInstance())
    {
        MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(MantleTarget, Plan.Floor, Plan.Facing);
        const float AnimLen = FMath::Max(0.2f, MantleMontage->GetPlayLength());
        const float PlayRate = FMath::Clamp(AnimLen / MantleDuration, 0.9f, 2.2f);
        PlayAnimMontage(MantleMontage, PlayRate);
    }

    if (GetNetMode() != NM_DedicatedServer && MantleSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, MantleSound, GetActorLocation(),
            ActiveMantleTier == EHouseMantleTier::LowVault ? 0.35f : 0.50f,
            ActiveMantleTier == EHouseMantleTier::LowVault ? 1.18f : 0.96f);
    }

    GetWorldTimerManager().SetTimer(MantleTimer,
        FTimerDelegate::CreateUObject(this, &ThisClass::FinishMantle, false),
        MantleDuration + (IsPlayedRemotely() ? LostPlayerSeconds : 0.f), false);
}

void AHouseHider::UpdateActiveMantle(float DeltaSeconds)
{
    if (!IsPlayedHere() || GetNetMode() == NM_DedicatedServer || !GetWorld())
    {
        return;
    }
    const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - MantleStartedAt);
    const float Alpha = MantleDuration > 0.f ? FMath::Clamp(Elapsed / MantleDuration, 0.f, 1.f) : 1.f;
    const float DipDepth = ActiveMantleTier == EHouseMantleTier::HighMantle ? -12.f : -6.f;
    ExtraCameraOffsetZ = DipDepth * FMath::Sin(Alpha * UE_PI);
}

void AHouseHider::FinishMantle(bool bCanceled)
{
    GetWorldTimerManager().ClearTimer(MantleTimer);
    GetHouseMovement().EndAction(EHouseMoveAction::Mantle);
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (Movement && MantleRootMotionId != 0)
    {
        Movement->RemoveRootMotionSourceByID(MantleRootMotionId);
    }
    MantleRootMotionId = 0;

    if (UPrimitiveComponent* Obstacle = MantleObstacle.Get())
    {
        GetCapsuleComponent()->IgnoreComponentWhenMoving(Obstacle, false);
    }
    MantleObstacle.Reset();
    MotionWarping->RemoveWarpTarget(MantleTarget);

    const EHouseMantleTier CompletedTier = ActiveMantleTier;
    const bool bShouldEndCrouched = bMantleEndCrouched;
    const float SavedCarry = MantleCarrySpeed;
    bMantling = false;
    ActiveMantleTier = EHouseMantleTier::None;
    bMantleEndCrouched = false;
    MantleCarrySpeed = 0.f;

    if (MantleMontage && GetMesh() && GetMesh()->GetAnimInstance())
    {
        StopAnimMontage(MantleMontage);
    }

    if (!Movement)
    {
        return;
    }

    if (Movement->MovementMode == MOVE_Flying)
    {
        Movement->SetMovementMode(MOVE_Falling);
    }

    if (!bCanceled && !bRagdoll && Detention == EHouseDetention::Free)
    {
        if (bShouldEndCrouched)
        {
            Movement->SetMovementMode(MOVE_Walking);
            SetIsCrouched(true);
            Movement->bWantsToCrouch = true;
        }
        if (SavedCarry > 120.f)
        {
            const float Mult = CompletedTier == EHouseMantleTier::LowVault ? 0.65f : 0.30f;
            const float ExitSpeed = FMath::Clamp(SavedCarry * Mult, 0.f, 320.f);
            Movement->Velocity = GetActorForwardVector().GetSafeNormal2D() * ExitSpeed;
        }
        else
        {
            Movement->Velocity = FVector::ZeroVector;
        }
    }
    else if (bShouldEndCrouched && GetCapsuleComponent())
    {
        const float DefaultHH = GetClass()->GetDefaultObject<AHouseHider>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
        if (GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() < DefaultHH - 1.f)
        {
            SetIsCrouched(true);
            Movement->bWantsToCrouch = false;
            Movement->UnCrouch(false);
        }
    }
}

AHouseSpot* AHouseHider::FindNearbySpot() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }
    AHouseSpot* Best = nullptr;
    double BestDistance = UE_DOUBLE_BIG_NUMBER;
    for (AHouseSpot* Spot : UHouseWorldRegistry::Get<AHouseSpot>(World))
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

bool AHouseHider::CanReachSpot(const AHouseSpot& Spot, const float Slack, double& OutDistanceSq) const
{
    const FVector Reach = Spot.GetReachPoint();
    OutDistanceSq = FVector::DistSquared(GetActorLocation(), Reach);
    if (OutDistanceSq >= FMath::Square(InteractRange + Slack) || !Spot.CanEnter(*this))
    {
        return false;
    }
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseInteract), false, this);
    // A small kid feels for a mattress above their head.
    const FVector From(FVector2D(GetActorLocation()), Spot.IsBed() ? FMath::Max(GetActorLocation().Z, Reach.Z) : GetActorLocation().Z);
    return !GetWorld()->LineTraceSingleByChannel(Hit, From, Reach, ECC_Visibility, Query) ||
        Hit.GetActor() == &Spot;
}

AHouseProp* AHouseHider::FindNearbyProp() const { return FindReachable<AHouseProp>(*this); }

bool AHouseHider::CanUseMischief(const AActor& Target, const float Slack, double& OutDistanceSq) const
{
    const AHouseLegoBucket* Bucket = Cast<AHouseLegoBucket>(&Target);
    const AHouseAppliance* Appliance = Cast<AHouseAppliance>(&Target);
    const AHouseEventPickup* Pickup = Cast<AHouseEventPickup>(&Target);
    const bool bUsable = !Target.IsActorBeingDestroyed() && ((Bucket && !bHasLegos) || (Appliance && Appliance->CanTurnOn()) ||
        (Pickup && Pickup->IsUsableBy(*this)));
    if (!bUsable || !IsInPlay() || Detention != EHouseDetention::Free || HideSpot || bRagdoll || bMantling || IsRidingChute())
    {
        return false;
    }
    if (Pickup)
    {
        return Pickup->IsInReach(*this, Slack, OutDistanceSq);
    }
    const FVector Point = Bucket ? Bucket->GetInteractPoint() : Appliance->GetInteractPoint();
    const float Range = Slack + (Bucket ? HouseMischiefTuning::BucketRange : HouseMischiefTuning::ApplianceRange);
    OutDistanceSq = FVector::DistSquared(GetActorLocation(), Point);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseMischiefReach), false, this);
    Query.AddIgnoredActor(&Target);
    return OutDistanceSq <= FMath::Square(Range) &&
        !GetWorld()->LineTraceTestByChannel(GetActorLocation(), Point, ECC_Visibility, Query);
}

AActor* AHouseHider::FindNearbyMischief() const
{
    if (IsInPlay() && IsFreeOnFoot())
    {
        double Aim = 0.0;
        AHouseFixture* Fixture = AHouseFixture::FindLookedAt(*this, Aim);
        const AHouseSpot* Rival = Fixture ? FindNearbySpot() : nullptr;
        if (Fixture && (!Rival || AHouseFixture::GetAim(*this, Rival->GetActorLocation()) < Aim)) { return Fixture; }
    }
    AActor* Best = nullptr;
    double BestDistance = UE_DOUBLE_BIG_NUMBER;
    const auto Consider = [this, &Best, &BestDistance](AActor* Target)
    {
        double Distance = 0.0;
        if (CanUseMischief(*Target, 0.f, Distance) && Distance < BestDistance)
        {
            Best = Target;
            BestDistance = Distance;
        }
    };
    for (AHouseLegoBucket* Bucket : UHouseWorldRegistry::Get<AHouseLegoBucket>(GetWorld())) { Consider(Bucket); }
    for (AHouseAppliance* Appliance : UHouseWorldRegistry::Get<AHouseAppliance>(GetWorld())) { Consider(Appliance); }
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(GetWorld()))
    {
        if (!Pickup->IsA<AHouseFixture>()) { Consider(Pickup); }
    }
    const AHouseSpot* Spot = Best ? FindNearbySpot() : nullptr;
    const AHouseEventPickup* Treat = Cast<AHouseEventPickup>(Best);
    return Spot && !(Treat && Treat->BeatsSpots()) && FVector::DistSquared(GetActorLocation(), Spot->GetActorLocation()) < BestDistance ? nullptr : Best;
}

bool AHouseHider::UseMischief(AActor* Target)
{
    double Distance = 0.0;
    if (!HasAuthority() || !IsValid(Target) || !CanUseMischief(*Target, HouseMischiefTuning::ServerRangeSlack, Distance))
    {
        return false;
    }
    if (AHouseLegoBucket* Bucket = Cast<AHouseLegoBucket>(Target))
    {
        return Bucket->Claim(*this);
    }
    if (AHouseEventPickup* Pickup = Cast<AHouseEventPickup>(Target))
    {
        return Pickup->UseByKid(*this);
    }
    AHouseAppliance* Appliance = Cast<AHouseAppliance>(Target);
    if (!Appliance || !Appliance->TurnOn(*this))
    {
        return false;
    }
    MulticastPlayActionAnim(4);
    return true;
}

void AHouseHider::SetHasLegos(const bool bHas)
{
    if (HasAuthority() && bHasLegos != bHas)
    {
        bHasLegos = bHas;
        OnRep_HasLegos();
        ForceNetUpdate();
    }
}

void AHouseHider::OnRep_HasLegos()
{
    if (GetNetMode() == NM_DedicatedServer || !bHasLegos)
    {
        UpdateLegoPack();
        return;
    }
    if (!LegoPack)
    {
        LegoPack = NewObject<USceneComponent>(this, TEXT("LegoPack"));
        LegoPack->SetupAttachment(GetCapsuleComponent());
        LegoPack->SetRelativeScale3D(FVector(0.75f));
        LegoPack->RegisterComponent();
        GetDefault<AHouseLegoBucket>()->BuildTub(*this, *LegoPack);
    }
    UpdateLegoPack();
    if (LegoGrabSound && HasActorBegunPlay())
    {
        UGameplayStatics::PlaySoundAtLocation(this, LegoGrabSound, GetActorLocation(), 0.5f, 1.35f, 0.f, HouseMischief::MakeAttenuation(*this, 200.f, 1000.f));
    }
}

void AHouseHider::UpdateLegoPack()
{
    if (LegoPack)
    {
        const bool bShow = bHasLegos && !bRagdoll && GetVisibleBody()->IsVisible();
        if (LegoPack->IsVisible() != bShow)
        {
            LegoPack->SetVisibility(bShow, true);
        }
        if (bShow)
        {
            // Ride on the spine, so it crouches, rolls and toddles along with the kid. The tub's origin is its base.
            const FVector Spine = GetVisibleBody()->GetBoneLocation(TEXT("Spine01"));
            LegoPack->SetWorldLocation(Spine - GetActorForwardVector() * 28.f - FVector(0.f, 0.f, 14.f));
        }
    }
}

void AHouseHider::SetHasDecoy(const bool bHas)
{
    if (HasAuthority() && bHasDecoy != bHas)
    {
        bHasDecoy = bHas;
        OnRep_HasDecoy();
        ForceNetUpdate();
    }
}

void AHouseHider::OnRep_HasDecoy()
{
    if (bHasDecoy && !DecoyPack && GetNetMode() != NM_DedicatedServer)
    {
        DecoyPack = NewObject<USceneComponent>(this, TEXT("DecoyPack"));
        DecoyPack->SetupAttachment(GetCapsuleComponent());
        DecoyPack->SetRelativeScale3D(FVector(0.6f));
        DecoyPack->RegisterComponent();
        const AHousePlayerState* Player = GetPlayerState<AHousePlayerState>();
        GetDefault<AHouseDecoy>()->BuildDummy(*this, *DecoyPack, Player ? Player->ColorIndex : HouseKidColors::None);
    }
    UpdateDecoyPack();
}

void AHouseHider::UpdateDecoyPack()
{
    if (DecoyPack)
    {
        const bool bShow = bHasDecoy && !bRagdoll && GetVisibleBody()->IsVisible();
        if (DecoyPack->IsVisible() != bShow)
        {
            DecoyPack->SetVisibility(bShow, true);
        }
        if (bShow)
        {
            // Tucked under the right arm, feet trailing behind.
            DecoyPack->SetWorldLocationAndRotation(GetVisibleBody()->GetBoneLocation(TEXT("Spine01")) + GetActorRightVector() * 27.f -
                GetActorForwardVector() * 20.f - FVector(0, 0, 4), GetActorRotation() + FRotator(-68, 0, 0));
        }
    }
}

bool AHouseHider::CanPlaceDecoy() const
{
    return bHasDecoy && IsInPlay() && Detention == EHouseDetention::Free && !HideSpot && !bRagdoll && !bMantling && !IsRidingChute();
}

bool AHouseHider::PlaceDecoyAuthority(AHouseSpot* Spot)
{
    if (!HasAuthority() || !CanPlaceDecoy() || (Spot && Spot->IsBed()))
    {
        return false;
    }
    double Distance = 0.0;
    if (Spot && (!IsValid(Spot) || !CanReachSpot(*Spot, HouseMischiefTuning::ServerRangeSlack, Distance)))
    {
        return false;
    }
    if (!AHouseDecoy::Place(*this, Spot))
    {
        return false;
    }
    SetHasDecoy(false);
    MulticastPlayActionAnim(4);
    return true;
}

void AHouseHider::ServerPlaceDecoy_Implementation(AHouseSpot* Spot) { PlaceDecoyAuthority(Spot); }

bool AHouseHider::CanDropLegos() const
{
    return bHasLegos && IsInPlay() && Detention == EHouseDetention::Free && !HideSpot && !bRagdoll && !bMantling && !IsRidingChute();
}

bool AHouseHider::DropLegosAuthority()
{
    if (!HasAuthority() || !CanDropLegos() || !AHouseLegoPatch::Spill(*this))
    {
        return false;
    }
    SetHasLegos(false);
    return true;
}

void AHouseHider::DropLegos()
{
    if (CanDropLegos())
    {
        ServerDropLegos();
    }
}

void AHouseHider::ServerDropLegos_Implementation() { DropLegosAuthority(); }

void AHouseHider::Interact()
{
    AHouseController* Player = Cast<AHouseController>(GetController());
    if (!Player)
    {
        return;
    }
    if (HideSpot)
    {
        Player->RequestInteract(HideSpot.Get());
        return;
    }
    if (CanSolveCage())
    {
        if (AHouseCage* Cage = AHouseCage::FindReachable(*this); Cage && Cage->HasPrisoner())
        {
            Player->RequestInteract(Cage);
            return;
        }
    }
    if (Disguise->HandleInteract())
    {
        return;
    }
    if (AActor* Mischief = FindNearbyMischief())
    {
        Player->RequestInteract(Mischief);
        return;
    }
    AHouseSpot* NearbySpot = FindNearbySpot();
    if (CanPlaceDecoy() && !(NearbySpot && NearbySpot->IsBed()))
    {
        ServerPlaceDecoy(NearbySpot);
        return;
    }
    if (bDodgeRolling && CanCancelDodgeRoll() && NearbySpot)
    {
        EndDodgeRoll(true);
    }
    // Even with nothing in reach here: the server may know better.
    Player->RequestInteract(NearbySpot);
}

void AHouseHider::ReleaseInteract()
{
    // Sent on every release, because the press may still be on its way.
    if (AHouseController* Player = Cast<AHouseController>(GetController())) { Player->ReleaseInteract(); }
}

void AHouseHider::PredictInteract(AActor& Target)
{
    if (HideSpot)
    {
        return;
    }
    PredictedAction = Target.IsA<AHouseCage>() ? 3 : 4;
    PredictedActionAt = GetWorld()->GetTimeSeconds();
    PlayActionAnim(PredictedAction);
}

void AHouseHider::RollBackInteract()
{
    PredictedActionAt = -10.0;
    if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
    {
        Anim->StopSlotAnimation(0.1f, TEXT("DefaultSlot"));
    }
}

bool AHouseHider::IsAwaitingSpot() const
{
    const AHouseController* Player = !HasAuthority() && !HideSpot && IsLocallyControlled() ? Cast<AHouseController>(GetController()) : nullptr;
    return Player && Cast<AHouseSpot>(Player->GetPendingInteract());
}

bool AHouseHider::HandleInteractRequest(AActor* Target, const double PressedAt)
{
    if (AHouseSpot* Spot = Cast<AHouseSpot>(Target); Spot || !Target)
    {
        return HandleHideInteractRequest(Spot, PressedAt);
    }
    if (AHouseCage* Cage = Cast<AHouseCage>(Target))
    {
        return Cage->StartPuzzle(*this);
    }
    return UseMischief(Target);
}

bool AHouseHider::HandleHideInteractRequest(AHouseSpot* Spot, const double PressedAt)
{
    if (!HasAuthority() || !IsInPlay() || Detention != EHouseDetention::Free || bRagdoll || bMantling || IsRidingChute() ||
        (bDodgeRolling && !CanCancelDodgeRoll()))
    {
        return false;
    }
    if (bDodgeRolling)
    {
        EndDodgeRoll(true);
    }

    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();

    if (HideSpot)
    {
        if (HideMotion.Phase == EHouseHidePhase::Exiting)
        {
            return false;
        }
        FVector Exit;
        if (!FindHidingExit(*HideSpot, Exit))
        {
            return false;
        }
        GetWorldTimerManager().ClearTimer(HideEnterTimer);

        FVector CurrentFrom = GetActorLocation();
        if (HideMotion.Phase == EHouseHidePhase::Entering && HideMotion.Duration > 0.f)
        {
            const float Alpha = FMath::Clamp(static_cast<float>((Now - HideMotion.StartedAt) / HideMotion.Duration), 0.f, 1.f);
            CurrentFrom = FMath::Lerp(FVector(HideMotion.FromLocation), FVector(HideMotion.ToLocation), FMath::SmoothStep(0.f, 1.f, Alpha));
        }

        PendingExitLocation = Exit;
        PendingExitSpot = HideSpot;
        HideSpot->BeginExit(*this);
        ClearDust();
        ContinuousHideSeconds = 0.f;
        SetVoiceSpace(EHouseVoice::Open);

        HideMotion.Phase = EHouseHidePhase::Exiting;
        HideMotion.FromLocation = CurrentFrom;
        HideMotion.ToLocation = Exit;
        HideMotion.FromYaw = GetActorRotation().Yaw;
        HideMotion.ToYaw = HideSpot->GetOutwardDirection().Rotation().Yaw;
        HideMotion.StartedAt = Now;
        HideMotion.Duration = HouseHidingTiming::ExitDuration;
        OnRep_HideMotion();
        ForceNetUpdate();

        GetWorldTimerManager().SetTimer(HideExitTimer, this, &ThisClass::CompleteHideExit,
            HouseHidingTiming::ExitDuration, false);
        return true;
    }

    if (AHouseCage* Cage = AHouseCage::FindReachable(*this); CanSolveCage() && Cage && Cage->HasPrisoner())
    {
        return Cage->StartPuzzle(*this);
    }
    // The client picked the spot it saw as nearest. Positions differ slightly between machines, so any spot in reach will do.
    double Distance = 0.0;
    if (!IsValid(Spot) || !CanReachSpot(*Spot, HouseMischiefTuning::ServerRangeSlack, Distance))
    {
        return false;
    }
    if (AHouseCage* ActiveCage = AHouseCage::FindActiveFor(*this))
    {
        ActiveCage->CancelPuzzle(this);
    }
    if (bIsCrouched) { StandUp(); }

    const double EnteredAt = PressedAt > 0.0 ? FMath::Clamp(PressedAt, Now - HouseSlipperTuning::MaxGraceSeconds, Now) : Now;
    if (!Spot->BeginEnter(*this, EnteredAt))
    {
        return false;
    }
    EnterSpot(*Spot, EnteredAt);
    return true;
}

bool AHouseHider::TuckInto(AHouseSpot& Bed)
{
    if (!HasAuthority() || !IsInPlay() || HideSpot || bRagdoll || !Bed.BeginEnter(*this))
    {
        return false;
    }
    if (bIsCrouched) { StandUp(); }
    SetActorLocationAndRotation(Bed.GetHiddenPoseLocation(), Bed.GetHiddenPoseRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    EnterSpot(Bed, HouseMischief::ServerNow(GetWorld()));
    return true;
}

void AHouseHider::EnterSpot(AHouseSpot& Spot, const double EnteredAt)
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    // A guest's own machine drops it first, but may not have heard yet that they are a toy.
    Disguise->Drop();
    if (JailbreakGraceEndsAt > 0.0)
    {
        // Jailbreak grace protects an escape on foot. Hiding ends it so a spot can always be flushed.
        GetWorldTimerManager().ClearTimer(JailbreakGraceTimer);
        EndJailbreakGrace();
    }
    const FVector FromLoc = GetActorLocation();
    const float FromYaw = GetActorRotation().Yaw;
    const FVector ToLoc = Spot.GetHiddenPoseLocation();
    const float ToYaw = Spot.GetHiddenPoseRotation().Yaw;

    HideSpot = &Spot;
    PendingExitLocation = FVector::ZeroVector;
    PendingExitSpot.Reset();
    ContinuousHideSeconds = 0.f;
    NextRestlessTellAt = HouseHidingTiming::RestlessStartSeconds;

    HideMotion.Phase = EHouseHidePhase::Entering;
    HideMotion.FromLocation = FromLoc;
    HideMotion.ToLocation = ToLoc;
    HideMotion.FromYaw = FromYaw;
    HideMotion.ToYaw = ToYaw;
    HideMotion.StartedAt = EnteredAt;
    HideMotion.Duration = HouseHidingTiming::EnterDuration;

    SetActorLocationAndRotation(ToLoc, FRotator(0.f, ToYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
    if (const AHouseBed* Bed = Cast<AHouseBed>(&Spot)) { Tummy->NotifyInBed(*Bed); }
    OnRep_Hiding();
    OnRep_HideMotion();
    ForceNetUpdate();

    GetWorldTimerManager().SetTimer(HideEnterTimer, this, &ThisClass::CompleteHideEnter,
        static_cast<float>(FMath::Max(0.01, EnteredAt + HouseHidingTiming::EnterDuration - Now)), false);
}

void AHouseHider::CompleteHideEnter()
{
    if (!HasAuthority() || !HideSpot || HideMotion.Phase != EHouseHidePhase::Entering)
    {
        return;
    }
    if (Detention != EHouseDetention::Free || bRagdoll)
    {
        HideSpot->ClearOccupantImmediate(this);
        HideSpot = nullptr;
        HideMotion = FHouseHideMotion();
        OnRep_Hiding();
        OnRep_HideMotion();
        ForceNetUpdate();
        return;
    }
    HideMotion.Phase = EHouseHidePhase::Hidden;
    SetVoiceSpace(HideSpot->Voice);
    HideSpot->FinishEnter(this);
    HideSpot->SetOccupantTalking(bVoiceTransmitting);
    OnRep_HideMotion();
    ForceNetUpdate();
}

void AHouseHider::CompleteHideExit()
{
    if (!HasAuthority() || HideMotion.Phase != EHouseHidePhase::Exiting)
    {
        return;
    }
    AHouseSpot* ExitingSpot = PendingExitSpot.Get() ? PendingExitSpot.Get() : HideSpot.Get();
    const FVector OutDir = ExitingSpot ? ExitingSpot->GetOutwardDirection() : GetActorForwardVector().GetSafeNormal2D();
    const FVector FinalExit = PendingExitLocation.IsNearlyZero() && ExitingSpot ? ExitingSpot->GetExitLocation() : PendingExitLocation;

    if (ExitingSpot)
    {
        ExitingSpot->FinishExit(this);
    }
    HideSpot = nullptr;
    PendingExitSpot.Reset();
    PendingExitLocation = FVector::ZeroVector;
    HideMotion = FHouseHideMotion();

    SetActorLocationAndRotation(FinalExit, OutDir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
    RestMesh();
    OnRep_Hiding();
    OnRep_HideMotion();
    LaunchCharacter(OutDir * 145.f + FVector(0.f, 0.f, 95.f), true, false);
    ForceNetUpdate();
}

bool AHouseHider::RideChute(AHouseLaundryChute& Chute)
{
    if (!HasAuthority() || !IsFreeOnFoot() || !IsInPlay())
    {
        return false;
    }
    if (AHouseCage* Cage = AHouseCage::FindActiveFor(*this))
    {
        Cage->CancelPuzzle(this);
    }
    ChuteRide.Chute = &Chute;
    ChuteRide.StartedAt = HouseServerNow(GetWorld());
    OnRep_ChuteRide();
    GetWorldTimerManager().SetTimer(ChuteRideTimer, this, &ThisClass::FinishChuteRide, HouseYardTuning::ChuteRideSeconds);
    ForceNetUpdate();
    return true;
}

void AHouseHider::FinishChuteRide()
{
    if (!ChuteRide.Chute)
    {
        return;
    }
    // Beside whoever is still sitting in the laundry.
    const FVector Landing = ChuteRide.Chute->GetRidePoint(1.f);
    FVector Stand;
    ChuteRide.Exit = FindStandingPlace(Landing, Landing.Z + 24.0, 400.f, Stand) ? Stand : Landing;
    ChuteRide.Chute = nullptr;
    OnRep_ChuteRide();
    ForceNetUpdate();
}

void AHouseHider::OnRep_ChuteRide()
{
    if (IsRidingChute() == bInChute)
    {
        return;
    }
    bInChute = IsRidingChute();
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    APlayerController* Player = IsLocallyControlled() ? Cast<APlayerController>(GetController()) : nullptr;
    if (bInChute)
    {
        StopEmoteSlot();
        if (GetLocalRole() != ROLE_SimulatedProxy) { StandUp(); }
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // Someone who joins mid-ride hears nothing.
        if (HouseMischief::IsFresh(GetWorld(), ChuteRide.StartedAt))
        {
            ChuteRide.Chute->ShowUse(true);
        }
        return;
    }
    RestMesh();
    if (Player && Player->PlayerCameraManager)
    {
        Player->PlayerCameraManager->StopCameraFade();
    }
    if (Detention == EHouseDetention::Free && !bRagdoll && !HideSpot)
    {
        SetActorLocation(ChuteRide.Exit, false, nullptr, ETeleportType::TeleportPhysics);
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Movement->SetMovementMode(MOVE_Falling);
        Squash(1.f);
    }
}

void AHouseHider::UpdateChuteRide()
{
    const float Alpha = FMath::Clamp(static_cast<float>((HouseServerNow(GetWorld()) - ChuteRide.StartedAt) / HouseYardTuning::ChuteRideSeconds), 0.f, 1.f);
    SetActorLocation(ChuteRide.Chute->GetRidePoint(Alpha), false, nullptr, ETeleportType::TeleportPhysics);
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    // Feet first, leaning right back.
    const FTransform Rest = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform();
    const float Lean = FMath::SmoothStep(0.f, 0.15f, Alpha) * (1.f - FMath::SmoothStep(0.9f, 1.f, Alpha));
    const FQuat Back(FVector::RightVector, FMath::DegreesToRadians(-62.f * Lean));
    GetMesh()->SetRelativeLocationAndRotation(Back.RotateVector(Rest.GetLocation()), Back * Rest.GetRotation());
    if (const APlayerController* Player = IsLocallyControlled() ? Cast<APlayerController>(GetController()) : nullptr; Player && Player->PlayerCameraManager)
    {
        // Dark inside the wall, where the camera has nothing to see.
        const float Dark = FMath::SmoothStep(0.12f, 0.3f, Alpha) * (1.f - FMath::SmoothStep(0.84f, 0.98f, Alpha));
        Player->PlayerCameraManager->SetManualCameraFade(Dark, FLinearColor::Black, false);
    }
}

void AHouseHider::Move(const FInputActionValue& Value)
{
    Super::Move(Value);
    const double Now = GetWorld()->GetTimeSeconds();
    if (HideSpot && HideSpot->bLeafy && Now >= NextWiggleAt && !Value.Get<FVector2D>().IsNearlyZero())
    {
        NextWiggleAt = Now + HouseYardTuning::WiggleSeconds;
        ServerWiggleInSpot();
    }
}

void AHouseHider::ServerWiggleInSpot_Implementation()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (HideSpot && HideSpot->bLeafy && HideMotion.Phase == EHouseHidePhase::Hidden && (IsLocallyControlled() || Now >= NextWiggleAt))
    {
        NextWiggleAt = Now + HouseYardTuning::WiggleSeconds * 0.7;
        HideSpot->NotifyRestlessTell();
    }
}

void AHouseHider::OnRep_Hiding()
{
    if (Detention != EHouseDetention::Free || bRagdoll)
    {
        return;
    }
    const bool bInsideSpot = HideSpot != nullptr;
    GetCapsuleComponent()->SetCollisionEnabled(bInsideSpot ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    if (bInsideSpot)
    {
        if (GetLocalRole() == ROLE_AutonomousProxy) { StandUp(); }
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
        StopEmoteSlot();
    }
    else
    {
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    SyncHiddenVisibility();
}

void AHouseHider::OnRep_HideMotion()
{
    if (AHouseController* Player = Cast<AHouseController>(GetController())) { Player->ForgetPendingInteract(); }
    SyncHiddenVisibility();
    if (GetNetMode() == NM_DedicatedServer || !GetMesh())
    {
        return;
    }
    if (HideMotion.Phase == EHouseHidePhase::None)
    {
        if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance(); AnimInst && HidePoseMontage)
        {
            AnimInst->Montage_Stop(0.14f, HidePoseMontage);
            HidePoseMontage = nullptr;
        }
        if (!bRagdoll) { RestMesh(); }
        return;
    }
    UpdateHideAnimation();
}

void AHouseHider::SyncHiddenVisibility()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!HideSpot)
    {
        SetBodyVisible(true);
        return;
    }
    const bool bShow = HideMotion.Phase == EHouseHidePhase::Entering ||
        HideMotion.Phase == EHouseHidePhase::Exiting ||
        HideSpot->IsBed() || HideSpot->IsDoorVisuallyOpen();
    SetBodyVisible(bShow);
}

void AHouseHider::UpdateHideAnimation()
{
    USkeletalMeshComponent* BodyMesh = GetMesh();
    if (!BodyMesh || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    SyncHiddenVisibility();

    const FTransform Rest = GetClass()->GetDefaultObject<AHouseHider>()->GetMesh()->GetRelativeTransform();
    UAnimInstance* AnimInst = BodyMesh->GetAnimInstance();
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    const double Now = State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);

    if (HideMotion.Phase == EHouseHidePhase::Entering)
    {
        const float Fraction = HideMotion.Duration > 0.f
            ? FMath::Clamp(static_cast<float>((Now - HideMotion.StartedAt) / HideMotion.Duration), 0.f, 1.f)
            : 1.f;
        const float Smooth = FMath::SmoothStep(0.f, 1.f, Fraction);
        const FVector WorldPos = FMath::Lerp(FVector(HideMotion.FromLocation), FVector(HideMotion.ToLocation), Smooth)
            + FVector(0.0, 0.0, FMath::Sin(PI * Smooth) * 14.0);
        const float YawDelta = static_cast<float>(FMath::FindDeltaAngleDegrees(HideMotion.FromYaw, HideMotion.ToYaw)) * (1.f - Smooth);
        const FVector Offset = GetActorTransform().InverseTransformVector(WorldPos - GetActorLocation());
        FRotator Rot = Rest.Rotator();
        Rot.Yaw -= YawDelta;
        Rot.Pitch -= 16.f * FMath::Sin(PI * Smooth);
        BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + Offset + FVector(0.f, 0.f, 18.f * Smooth), Rot);

        if (AnimInst && PlayedHidePhase != EHouseHidePhase::Entering && DiveHideAnim && !DiveHideAnim->HasRootMotion())
        {
            PlayedHidePhase = EHouseHidePhase::Entering;
            PlayedHideMotionAt = HideMotion.StartedAt;
            StopEmoteSlot();
            HidePoseMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(DiveHideAnim, TEXT("DefaultSlot"), 0.06f, 0.14f, 1.85f, 1);
        }
        return;
    }

    if (HideMotion.Phase == EHouseHidePhase::Hidden)
    {
        const bool bInBed = HideSpot && HideSpot->IsBed();
        FRotator Rot = Rest.Rotator();
        if (!bInBed) { Rot.Pitch -= 14.f; }
        BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + (bInBed ? HouseBedtimeTuning::LyingOffset : FVector(0, 0, 22)), Rot);
        UAnimSequence* Pose = bInBed ? PoseDeadLieA.Get() : CrouchIdle.Get();
        if (AnimInst && Pose && !Pose->HasRootMotion() &&
            (!HidePoseMontage || !AnimInst->Montage_IsActive(HidePoseMontage) || PlayedHidePhase != EHouseHidePhase::Hidden))
        {
            PlayedHidePhase = EHouseHidePhase::Hidden;
            HidePoseMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(Pose, TEXT("DefaultSlot"), 0.12f, 0.14f, 1.f, 1);
            if (HidePoseMontage)
            {
                AnimInst->Montage_SetNextSection(TEXT("Default"), TEXT("Default"), HidePoseMontage);
            }
        }
        return;
    }

    if (HideMotion.Phase == EHouseHidePhase::Exiting)
    {
        const float Fraction = HideMotion.Duration > 0.f
            ? FMath::Clamp(static_cast<float>((Now - HideMotion.StartedAt) / HideMotion.Duration), 0.f, 1.f)
            : 1.f;
        const float Smooth = FMath::SmoothStep(0.f, 1.f, Fraction);
        const FVector WorldPos = FMath::Lerp(FVector(HideMotion.FromLocation), FVector(HideMotion.ToLocation), Smooth)
            + FVector(0.0, 0.0, FMath::Sin(PI * Smooth) * 24.0);
        const FVector Offset = GetActorTransform().InverseTransformVector(WorldPos - GetActorLocation());
        FRotator Rot = Rest.Rotator();
        Rot.Pitch += 10.f * FMath::Sin(PI * Smooth);
        BodyMesh->SetRelativeLocationAndRotation(Rest.GetLocation() + Offset, Rot);

        if (AnimInst && (PlayedHidePhase != EHouseHidePhase::Exiting || PlayedHideMotionAt != HideMotion.StartedAt))
        {
            PlayedHidePhase = EHouseHidePhase::Exiting;
            PlayedHideMotionAt = HideMotion.StartedAt;
            StopEmoteSlot();
            if (RescueHop && !RescueHop->HasRootMotion())
            {
                HidePoseMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(RescueHop, TEXT("DefaultSlot"), 0.06f, 0.14f,
                    RescueHop->GetPlayLength() / HouseHidingTiming::ExitDuration, 1);
            }
        }
        return;
    }

    PlayedHidePhase = EHouseHidePhase::None;
}

void AHouseHider::SetVoiceTransmitting(bool bTalking)
{
    Super::SetVoiceTransmitting(bTalking);
    if (HasAuthority() && HideSpot)
    {
        HideSpot->SetOccupantTalking(bTalking);
    }
}

void AHouseHider::UpdateHidingTells(float DeltaSeconds)
{
    if (!HideSpot || HideSpot->IsBed())
    {
        return;
    }
    ContinuousHideSeconds += DeltaSeconds;
    if (ContinuousHideSeconds >= NextRestlessTellAt)
    {
        NextRestlessTellAt += HouseHidingTiming::RestlessIntervalSeconds;
        HideSpot->NotifyRestlessTell();
    }
    UpdateDust(DeltaSeconds);
}

void AHouseHider::Sabotage()
{
    ServerSabotage(FindNearbyProp());
}

void AHouseHider::ServerSabotage_Implementation(AHouseProp* Prop) { SabotageAuthority(Prop); }

void AHouseHider::SabotageAuthority(AHouseProp* Prop)
{
    // The client picks the prop it sees as nearest. Positions differ slightly between machines, so
    // the server accepts any prop within reach and in sight instead of re-picking the nearest one.
    const auto IsReachableProp = [this](const AHouseProp* Candidate)
    {
        constexpr float NetSlack = 60.f;
        if (!IsValid(Candidate) ||
            FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation()) > FMath::Square(InteractRange + NetSlack))
        {
            return false;
        }
        FHitResult Hit;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSabotageReach), false, this);
        return !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Candidate->GetActorLocation(), ECC_Visibility, Query) ||
            Hit.GetActor() == Candidate;
    };
    if (GetRoundPhase() == EHousePhase::Chaos && Detention == EHouseDetention::Free && AllowsMovementInput() && !bUsedSabotage &&
        IsReachableProp(Prop) &&
        Prop->Sabotage((Prop->GetActorLocation() - GetActorLocation()).GetSafeNormal2D()))
    {
        bUsedSabotage = true;
        MulticastPlayActionAnim(0);
        if (AHousePlayerState* PS = GetPlayerState<AHousePlayerState>())
        {
            ++PS->PropsYeeted;
            PS->ForceNetUpdate();
        }
        ForceNetUpdate();
    }
}

void AHouseHider::UpdateDust(float DeltaSeconds)
{
    if (!HideSpot->bDusty)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    if (SneezeKey)
    {
        if (Now >= SneezeDeadline)
        {
            HideSpot->NotifySneeze(false);
            MulticastSneeze(HideSpot->GetActorLocation());
            ClearDust();
        }
        return;
    }

    DustSeconds += DeltaSeconds;
    DustPercent = FMath::Min(100, FMath::FloorToInt(100 * DustSeconds / DustThreshold));
    if (DustPercent == 100)
    {
        SneezeKey = FMath::RandRange(1, 3);
        SneezeDeadline = Now + 1.8;
        ForceNetUpdate();
    }
}

void AHouseHider::ClearDust()
{
    DustSeconds = 0;
    DustPercent = 0;
    SneezeKey = 0;
    SneezeDeadline = 0;
    ForceNetUpdate();
}

void AHouseHider::SneezeF() { if (SneezeKey) { ServerSneezeResponse(1); } }
void AHouseHider::SneezeG() { if (SneezeKey) { ServerSneezeResponse(2); } }
void AHouseHider::SneezeH() { if (SneezeKey) { ServerSneezeResponse(3); } }

void AHouseHider::ServerSneezeResponse_Implementation(const uint8 Key) { AnswerSneezeAuthority(Key); }

void AHouseHider::AnswerSneezeAuthority(const uint8 Key)
{
    if (!IsInPlay() || !HideSpot || !SneezeKey)
    {
        return;
    }
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
    if (Key != SneezeKey || Now >= SneezeDeadline)
    {
        HideSpot->NotifySneeze(false);
        MulticastSneeze(HideSpot->GetActorLocation());
    }
    else
    {
        HideSpot->NotifySneeze(true);
        MulticastPlayActionAnim(4);
        if (AHousePlayerState* PS = GetPlayerState<AHousePlayerState>())
        {
            ++PS->SneezesSuppressed;
            PS->ForceNetUpdate();
            if (PS->SneezesSuppressed >= HouseAchievements::NostrilSneezes && PS->TimesBusted == 0)
            {
                HouseAchievements::Award(PS, EHouseAchievement::IronNostrils);
            }
        }
    }
    ClearDust();
}

void AHouseHider::MulticastSneeze_Implementation(FVector_NetQuantize Origin)
{
    if (!SneezeSound || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!SneezeAttenuation)
    {
        SneezeAttenuation = NewObject<USoundAttenuation>(this);
        SneezeAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
        SneezeAttenuation->Attenuation.AttenuationShapeExtents = FVector(250, 0, 0);
        SneezeAttenuation->Attenuation.FalloffDistance = 2300;
    }
    constexpr float Volume = 1.3f;
    UGameplayStatics::PlaySoundAtLocation(this, SneezeSound, Origin, Volume, FMath::FRandRange(0.85f, 1.25f), 0.f, SneezeAttenuation);
    FHouseSoundCues::Report(*this, EHouseSoundCue::Sneeze, Origin, Volume, SneezeAttenuation);
}

bool AHouseHider::CanEmote() const
{
    // Works on foot and in the playpen. AllowsMovementInput() already covers hiding, rolling, mantling, fainting,
    // being carried and being set down, but it is false once the round ends, when the last pose may still play.
    const bool bFree = IsInPlay() ? AllowsMovementInput()
        : !bRagdoll && !HideSpot && !bMantling && !bDodgeRolling && Detention != EHouseDetention::Carried;
    return bFree && (Detention == EHouseDetention::Caged || !AHouseCage::FindActiveFor(*this)) && Super::CanEmote();
}

bool AHouseHider::WantsBabyVoice() const
{
    const AHouseGameState* State = GetWorld() ? GetWorld()->GetGameState<AHouseGameState>() : nullptr;
    return State && State->bBabyVoicePitch;
}

void AHouseHider::Emote1()
{
    if (!IsLocallyControlled()) { return; }
    if (CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(1); }
        return;
    }
    ServerPlayEmote(1);
}
void AHouseHider::Emote2()
{
    if (!IsLocallyControlled()) { return; }
    if (CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(2); }
        return;
    }
    ServerPlayEmote(2);
}
void AHouseHider::Emote3()
{
    if (!IsLocallyControlled()) { return; }
    if (CanSolveCage() && AHouseCage::FindActiveFor(*this))
    {
        if (AHouseController* PC = Cast<AHouseController>(GetController())) { PC->SubmitRescueInput(3); }
        return;
    }
    ServerPlayEmote(3);
}
void AHouseHider::Emote4() { if (IsLocallyControlled()) { ServerPlayEmote(4); } }
void AHouseHider::Emote5() { if (IsLocallyControlled()) { ServerPlayEmote(5); } }
bool AHouseHider::AnswerLock(const uint8 Note)
{
    AHouseController* Player = GetController<AHouseController>();
    if (!Player || !IsLocallyControlled() || !AHouseCage::FindActiveFor(*this))
    {
        return false;
    }
    if (Note == 0) { Player->CancelRescue(); }
    else if (CanSolveCage()) { Player->SubmitRescueInput(Note); }
    return true;
}

bool AHouseHider::AnswerCue(const uint8 Cue)
{
    if (SneezeKey && IsLocallyControlled())
    {
        if (Cue != 0) { ServerSneezeResponse(Cue); }
        return true;
    }
    return AnswerLock(Cue);
}

void AHouseHider::PadInteract() { if (!AnswerLock(1)) { Interact(); } }
void AHouseHider::PadFaint() { if (!AnswerLock(2)) { ToggleRagdoll(); } }
void AHouseHider::PadRoll()
{
    if (!AnswerLock(3))
    {
        DodgeRoll();
        GetWorldTimerManager().SetTimer(PadCrouchTimer, this, &ThisClass::StartCrouch, HouseMovementTuning::PadCrouchHold);
    }
}
void AHouseHider::PadRollReleased()
{
    if (GetWorldTimerManager().IsTimerActive(PadCrouchTimer)) { GetWorldTimerManager().ClearTimer(PadCrouchTimer); }
    else if (bCrouchKeyHeld) { StopCrouch(); }
}
void AHouseHider::DodgeRoll()
{
    if (!IsLocallyControlled() || Detention != EHouseDetention::Free || !AllowsMovementInput() || AHouseCage::FindActiveFor(*this))
    {
        return;
    }
    const FVector RollDir = ResolveDodgeRollDirection();
    if (!GetCharacterMovement()->IsFalling())
    {
        StartDodgeRoll(&RollDir);
    }
    else if (HouseMischief::ServerNow(GetWorld()) >= DodgeRollUntil - LandingRollSlack)
    {
        BufferedDodgeTime = GetWorld()->GetTimeSeconds();
        BufferedDodgeDirection = RollDir;
    }
}

void AHouseHider::ServerPlayEmote_Implementation(uint8 EmoteIndex)
{
    if (Detention != EHouseDetention::Free || !AllowsMovementInput())
    {
        return;
    }
    if (AHouseCage* Cage = AHouseCage::FindActiveFor(*this))
    {
        Cage->SubmitNote(*this, EmoteIndex);
        return;
    }
    const uint8 ResolvedIndex = EmoteIndex == 5 ? static_cast<uint8>(FMath::RandRange(5, 7)) : EmoteIndex;
    EmotePose.Index = ResolvedIndex;
    ++EmotePose.Sequence;
    EmotePose.StartedAt = HouseMischief::ServerNow(GetWorld());
    ApplyPose();
    ForceNetUpdate();
}

void AHouseHider::OnRep_Pose() { ApplyPose(); }

void AHouseHider::ApplyPose()
{
    if (EmotePose.Index == 0)
    {
        StopEmoteSlot(HouseEmoteTuning::CancelSeconds);
        return;
    }
    if (EmotePose.Index < FHousePose::FirstLasting && !HouseMischief::IsFresh(GetWorld(), EmotePose.StartedAt))
    {
        return;
    }
    if (GetNetMode() == NM_DedicatedServer || bRagdoll || HideSpot || bMantling || bDodgeRolling || IsRidingChute())
    {
        return;
    }
    UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    if (!AnimInst)
    {
        return;
    }

    UAnimSequence* Seq = nullptr;
    int32 LoopCount = 1;
    switch (EmotePose.Index)
    {
    case 1: Seq = EmoteAirKiss; break;
    case 2: Seq = EmoteSnack; break;
    case 3: Seq = EmoteKick; break;
    case 4: Seq = EmoteLevitate; break;
    case 5: Seq = PoseDeadLieA; LoopCount = 60; break;
    case 6: Seq = PoseDeadLieB; LoopCount = 60; break;
    case 7: Seq = PoseDeadSit; LoopCount = 60; break;
    default: break;
    }

    if (Seq)
    {
        ActiveEmote = EHouseEmote::None;
        ActiveEmoteMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.18f, 0.22f, 1.f, LoopCount);
    }
}

FVector AHouseHider::ResolveDodgeRollDirection(const FVector* OverrideDirection) const
{
    FVector Dir = OverrideDirection ? FVector(OverrideDirection->X, OverrideDirection->Y, 0.f) : FVector::ZeroVector;
    if (Dir.IsNearlyZero())
    {
        const FVector InputVec = GetLastMovementInputVector();
        Dir = FVector(InputVec.X, InputVec.Y, 0.f);
    }
    if (Dir.IsNearlyZero() && GetCharacterMovement())
    {
        const FVector Accel = GetCharacterMovement()->GetCurrentAcceleration();
        Dir = FVector(Accel.X, Accel.Y, 0.f);
    }
    if (Dir.IsNearlyZero())
    {
        const FVector Fwd = GetActorForwardVector();
        Dir = FVector(Fwd.X, Fwd.Y, 0.f);
    }
    return Dir.GetSafeNormal(SMALL_NUMBER, FVector::ForwardVector);
}

bool AHouseHider::CanCancelDodgeRoll() const
{
    return bDodgeRolling && RollElapsed >= HouseMovementTuning::DodgeRollDuration * HouseMovementTuning::DodgeRollCancelFraction;
}

bool AHouseHider::DodgeRollAuthority(const FVector& Direction)
{
    return HasAuthority() && AllowsMovementInput() && StartDodgeRoll(&Direction);
}

bool AHouseHider::CanStartDodgeRoll(const double At, const double CooldownSlack) const
{
    return Detention == EHouseDetention::Free && !bRagdoll && !HideSpot && !bMantling && !bDodgeRolling && !IsRidingChute() &&
        !AHouseCage::FindActiveFor(*this) && At >= DodgeRollUntil - CooldownSlack;
}

bool AHouseHider::StartDodgeRoll(const FVector* OverrideDirection, bool bAllowLandingBufferGrace)
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    if ((!HasAuthority() && !IsLocallyControlled()) || !CanStartDodgeRoll(Now, bAllowLandingBufferGrace ? LandingRollSlack : 0.0))
    {
        return false;
    }
    const FVector RollDir = ResolveDodgeRollDirection(OverrideDirection);
    if (HasAuthority())
    {
        BeginDodgeRollMotion(RollDir, Now);
        AnnounceDodgeRoll(RollDir, Now);
        return true;
    }
    const FHouseMoveAction Roll = GetHouseMovement().BeginAction(EHouseMoveAction::Roll, RollDir.Rotation(), FHouseMantlePlan());
    BeginDodgeRollMotion(Roll.Direction.Vector(), Roll.StartedAt, Roll.MoveTime);
    return true;
}

void AHouseHider::AnnounceDodgeRoll(const FVector& RollDir, const double StartedAt)
{
    ++RollMotion.Sequence;
    RollMotion.Direction = RollDir;
    RollMotion.StartedAt = StartedAt;
    ForceNetUpdate();
}

void AHouseHider::OnRep_RollMotion()
{
    // Somebody who has just joined, or whose connection hung, has missed it.
    if (HouseMischief::ServerNow(GetWorld()) - RollMotion.StartedAt < HouseMovementTuning::DodgeRollDuration)
    {
        BeginDodgeRollMotion(RollMotion.Direction, RollMotion.StartedAt);
    }
}

void AHouseHider::BeginDodgeRollMotion(const FVector& RollDir, const double StartedAt, const float MoveTime)
{
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (!Movement)
    {
        return;
    }
    StopEmoteSlot();
    const FVector CleanDir = FVector(RollDir.X, RollDir.Y, 0.f).GetSafeNormal(SMALL_NUMBER, FVector::ForwardVector);
    bDodgeRolling = true;
    ActiveRollDirection = CleanDir;
    // The animation moves the body, so it has to run at the same rate on the server.
    ResetLocomotionPlayRate();
    // The server counts from when the player saw it begin, so their moment out of reach is over when they think it is.
    RollElapsed = FMath::Clamp(static_cast<float>(HouseMischief::ServerNow(GetWorld()) - StartedAt), 0.f, HouseMovementTuning::DodgeRollDuration);
    DodgeRollUntil = StartedAt + GetDodgeRollCooldown();

    SetActorRotation(CleanDir.Rotation());

    if (HasAuthority() || IsLocallyControlled())
    {
        // A remote player's moves say when they crouch.
        if (!IsPlayedRemotely())
        {
            Crouch();
            Movement->bWantsToCrouch = true;
            Movement->Crouch(false);
        }

        if (RollRootMotionId != 0)
        {
            Movement->RemoveRootMotionSourceByID(RollRootMotionId);
            RollRootMotionId = 0;
        }
        TSharedPtr<FRootMotionSource_ConstantForce> ForceSource = MakeShared<FRootMotionSource_ConstantForce>();
        ForceSource->InstanceName = TEXT("HouseDodgeRoll");
        ForceSource->StartTime = MoveTime;
        ForceSource->AccumulateMode = ERootMotionAccumulateMode::Override;
        ForceSource->Priority = 8;
        // A roll is as fast as the kid runs, or it would only slow a turbo toddler down.
        ForceSource->Force = CleanDir * HouseMovementTuning::DodgeRollStartSpeed * GetHouseMovement().GetRulesScale();
        ForceSource->Duration = HouseMovementTuning::DodgeRollDuration;
        ForceSource->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
        ForceSource->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
        ForceSource->FinishVelocityParams.ClampVelocity = 240.f;
        RollRootMotionId = Movement->ApplyRootMotionSource(ForceSource);
    }

    if (GetNetMode() != NM_DedicatedServer)
    {
        if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr; AnimInst && DodgeRollAnim)
        {
            const float AnimLen = FMath::Max(0.2f, DodgeRollAnim->GetPlayLength());
            const float Rate = FMath::Clamp(AnimLen / HouseMovementTuning::DodgeRollDuration, 0.85f, 2.2f);
            ActiveDodgeRollMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(DodgeRollAnim, TEXT("DefaultSlot"), 0.08f, 0.14f, Rate);
        }
        if (DodgeRollSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, DodgeRollSound, GetActorLocation(), 0.7f, FMath::FRandRange(0.95f, 1.15f));
        }
        const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        SpawnDustPuff(Feet + FVector(0.f, 0.f, 8.f), -CleanDir * 95.f + FVector(0.f, 0.f, 45.f));
    }

    GetWorldTimerManager().SetTimer(DodgeRollTimer,
        FTimerDelegate::CreateUObject(this, &ThisClass::EndDodgeRoll, false),
        IsPlayedRemotely() ? HouseMovementTuning::DodgeRollDuration + LostPlayerSeconds : FMath::Max(0.05f, HouseMovementTuning::DodgeRollDuration - RollElapsed), false);
}

void AHouseHider::UpdateActiveDodgeRoll(float DeltaSeconds)
{
    RollElapsed += DeltaSeconds;
    const float Alpha = FMath::Clamp(RollElapsed / HouseMovementTuning::DodgeRollDuration, 0.f, 1.f);
    if (IsPlayedHere() && GetNetMode() != NM_DedicatedServer)
    {
        const float Pulse = FMath::Sin(Alpha * UE_PI);
        ExtraCameraOffsetZ = -18.f * Pulse;
        ExtraCameraRollDeg = 3.5f * Pulse;
    }
}

void AHouseHider::EndDodgeRoll(bool bCanceled)
{
    GetWorldTimerManager().ClearTimer(DodgeRollTimer);
    GetHouseMovement().EndAction(EHouseMoveAction::Roll);
    if (!bDodgeRolling && RollRootMotionId == 0 && !ActiveDodgeRollMontage)
    {
        return;
    }
    bDodgeRolling = false;
    RollElapsed = 0.f;

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    if (Movement && RollRootMotionId != 0)
    {
        Movement->RemoveRootMotionSourceByID(RollRootMotionId);
    }
    RollRootMotionId = 0;

    if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr; AnimInst && ActiveDodgeRollMontage)
    {
        AnimInst->Montage_Stop(0.08f, ActiveDodgeRollMontage);
    }
    ActiveDodgeRollMontage = nullptr;

    if ((HasAuthority() || IsLocallyControlled()) && !IsPlayedRemotely() && Movement && !bCrouchKeyHeld)
    {
        // The roll wanted them low, not the player. Off their feet they only stop wanting it.
        UnCrouch();
        if (Detention == EHouseDetention::Free && !bRagdoll) { Movement->UnCrouch(false); }
    }

    if (!bCanceled && GetNetMode() != NM_DedicatedServer && GetCapsuleComponent())
    {
        const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        SpawnDustPuff(Feet + FVector(0.f, 0.f, 6.f), ActiveRollDirection * 65.f + FVector(0.f, 0.f, 38.f));
        Squash(0.8f);
        if (RollLandSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, RollLandSound, Feet, 0.32f, FMath::FRandRange(1.05f, 1.25f));
        }
    }
}

void AHouseHider::MulticastStopDodgeRoll_Implementation()
{
    if (bDodgeRolling)
    {
        EndDodgeRoll(true);
    }
}

void AHouseHider::SpawnDustPuff(const FVector& WorldLocation, const FVector& DriftVelocity)
{
    if (GetNetMode() == NM_DedicatedServer || RollDustPuffs.Num() == 0 || DustPuffStates.Num() != RollDustPuffs.Num())
    {
        return;
    }
    const int32 Index = NextDustPuffIndex % RollDustPuffs.Num();
    ++NextDustPuffIndex;
    FDustPuffState& State = DustPuffStates[Index];
    State.bActive = true;
    State.Age = 0.f;
    State.Origin = WorldLocation;
    State.Velocity = DriftVelocity;
    if (UStaticMeshComponent* Puff = RollDustPuffs[Index])
    {
        Puff->SetWorldLocation(WorldLocation);
        Puff->SetWorldScale3D(FVector(0.16f));
        Puff->SetVisibility(true);
    }
}

void AHouseHider::UpdateDustPuffs(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    constexpr float PuffLifetime = 0.28f;
    for (int32 Index = 0; Index < DustPuffStates.Num() && Index < RollDustPuffs.Num(); ++Index)
    {
        FDustPuffState& State = DustPuffStates[Index];
        UStaticMeshComponent* Puff = RollDustPuffs[Index];
        if (!State.bActive || !Puff)
        {
            continue;
        }
        State.Age += DeltaSeconds;
        if (State.Age >= PuffLifetime)
        {
            State.bActive = false;
            Puff->SetVisibility(false);
            continue;
        }
        const float Alpha = State.Age / PuffLifetime;
        const FVector Pos = State.Origin + State.Velocity * State.Age + FVector(0.f, 0.f, 18.f * Alpha);
        const float Scale = FMath::Lerp(0.16f, 0.34f, Alpha) * (1.f - 0.7f * Alpha * Alpha);
        Puff->SetWorldLocation(Pos);
        Puff->SetWorldScale3D(FVector(FMath::Max(0.02f, Scale)));
    }
}

bool AHouseHider::GetStepProfile(const float Speed2D, FHouseStepProfile& OutProfile) const
{
    if (!AllowsMovementInput())
    {
        return false;
    }
    if (bIsCrouched)
    {
        // Ctrl-sneaking: short, near-silent steps.
        OutProfile.StrideDistance = 78.f * BaseMeshScale;
        OutProfile.Volume = HouseFootstepTuning::CrouchVolume;
        OutProfile.Pitch = FMath::FRandRange(1.08f, 1.2f);
        return true;
    }
    // Light, quick patter: shorter strides and much quieter than Mom.
    OutProfile.StrideDistance = 100.f * BaseMeshScale;
    OutProfile.Volume = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 520.f), FVector2D(0.2f, 0.38f), Speed2D);
    OutProfile.Pitch = FMath::FRandRange(1.0f, 1.14f);
    if (IsSugarRushing())
    {
        OutProfile.StrideDistance *= 0.5f;
        OutProfile.Pitch *= 1.35f;
    }
    return true;
}

void AHouseHider::PlayLockPress()
{
    MulticastPlayActionAnim(3);
}

void AHouseHider::MulticastPlayActionAnim_Implementation(const uint8 ActionType)
{
    if (!HasAuthority() && ActionType == PredictedAction && GetWorld()->GetTimeSeconds() - PredictedActionAt < 0.6)
    {
        PredictedActionAt = -10.0;
        return;
    }
    PlayActionAnim(ActionType);
}

void AHouseHider::PlayActionAnim(const uint8 ActionType)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    StopEmoteSlot();
    UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    if (ActionType == 0)
    {
        if (AnimInst && SabotageKickAnim)
        {
            AnimInst->PlaySlotAnimationAsDynamicMontage(SabotageKickAnim, TEXT("DefaultSlot"), 0.1f, 0.2f, 1.3f, 1);
        }
    }
    else if (ActionType == 1)
    {
        if (AnimInst && SpotOpenAnim)
        {
            AnimInst->PlaySlotAnimationAsDynamicMontage(SpotOpenAnim, TEXT("DefaultSlot"), 0.1f, 0.2f, 1.3f, 1);
        }
        if (HideExitSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, HideExitSound, GetActorLocation(), 0.8f);
        }
    }
    else if (ActionType == 2)
    {
        if (HideEnterSound)
        {
            UGameplayStatics::PlaySoundAtLocation(this, HideEnterSound, GetActorLocation(), 0.8f);
        }
    }
    else if (ActionType == 3 && AnimInst && LockPressAnim)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(LockPressAnim, TEXT("DefaultSlot"),
            .05f, .1f, LockPressAnim->GetPlayLength() / .38f, 1);
    }
    else if (ActionType == 4 && AnimInst && LockPressAnim)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(LockPressAnim, TEXT("DefaultSlot"),
            .10f, .14f, 1.8f, 1);
    }
    else if (ActionType == TossGesture && AnimInst && TossAnim)
    {
        AnimInst->PlaySlotAnimationAsDynamicMontage(TossAnim, TEXT("DefaultSlot"), .05f, .2f, 2.f, 1);
    }
}

void AHouseHider::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHouseHider, bRagdoll);
    DOREPLIFETIME(AHouseHider, bHasLegos);
    DOREPLIFETIME(AHouseHider, SpeedBoost);
    DOREPLIFETIME(AHouseHider, Soles);
    DOREPLIFETIME(AHouseHider, bHasDecoy);
    DOREPLIFETIME(AHouseHider, Tumble);
    DOREPLIFETIME(AHouseHider, Detention);
    DOREPLIFETIME(AHouseHider, KnockdownEndsAt);
    DOREPLIFETIME(AHouseHider, JailbreakGraceEndsAt);
    DOREPLIFETIME(AHouseHider, BabyMotion);
    DOREPLIFETIME(AHouseHider, HideMotion);
    DOREPLIFETIME(AHouseHider, EmotePose);
    DOREPLIFETIME(AHouseHider, ChuteRide);
    DOREPLIFETIME_CONDITION(AHouseHider, RollMotion, COND_SkipOwner);
    DOREPLIFETIME(AHouseHider, RagdollAnchor);
    DOREPLIFETIME(AHouseHider, RagdollImpulse);
    DOREPLIFETIME(AHouseHider, HideSpot);
    DOREPLIFETIME(AHouseHider, FartEvent);
    DOREPLIFETIME_CONDITION(AHouseHider, FartReadyAt, COND_OwnerOnly);
    DOREPLIFETIME(AHouseHider, CryBurstSequence);
    DOREPLIFETIME(AHouseHider, CryBurstStartedAt);
    DOREPLIFETIME_CONDITION(AHouseHider, DustPercent, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, SneezeKey, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, SneezeDeadline, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(AHouseHider, bUsedSabotage, COND_OwnerOnly);
}

bool AHouseHider::CanFartNow() const
{
    return IsInPlay() && (Detention == EHouseDetention::Free || Detention == EHouseDetention::Carried) &&
        GetFartCooldownRemaining() <= 0.f;
}

float AHouseHider::GetFartCooldownRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(FartReadyAt - HouseServerNow(GetWorld())));
}

bool AHouseHider::CanCryNow() const
{
    return IsInPlay() && Detention == EHouseDetention::Carried && GetRoundPhase() == EHousePhase::Hunt &&
        GetCryCooldownRemaining() <= 0.f;
}

float AHouseHider::GetCryCooldownRemaining() const
{
    return FMath::Max(0.f, static_cast<float>(CryBurstStartedAt + GetCryCooldown() - HouseServerNow(GetWorld())));
}

void AHouseHider::Cry()
{
    if (IsLocallyControlled() && !Tummy->RequestEat(true) && CanCryNow())
    {
        ServerCry();
    }
}

void AHouseHider::StopEating() { Tummy->RequestEat(false); }

bool AHouseHider::CanTossToy() const
{
    return Detention == EHouseDetention::Caged && AllowsMovementInput();
}

void AHouseHider::TossToy()
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    if (!IsLocallyControlled() || !CanTossToy() || Now < ToyReadyAt)
    {
        return;
    }
    const FVector Way = GetControlRotation().Vector();
    if (HasAuthority())
    {
        TossToyAuthority(Way);
        return;
    }
    ToyTosses = NextTossId();
    ToyReadyAt = Now + GetToyCooldown();
    PredictedAction = TossGesture;
    PredictedActionAt = GetWorld()->GetTimeSeconds();
    PlayActionAnim(TossGesture);
    AHousePlaypenToyProjectile::Predict(*this, Way, ToyTosses);
    ServerTossToy(Way, ToyTosses, Now);
}

void AHouseHider::ServerTossToy_Implementation(const FVector_NetQuantizeNormal Way, const uint8 TossId, const double ThrownAt)
{
    TossToyAuthority(Way, TossId, ThrownAt);
}

bool AHouseHider::TossToyAuthority(const FVector& Way, const uint8 TossId, const double ThrownAt)
{
    const double Now = HouseMischief::ServerNow(GetWorld());
    const double Thrown = ThrownAt > 0.0 ? FMath::Clamp(ThrownAt, Now - HouseSlipperTuning::MaxGraceSeconds, Now) : Now;
    AHouseCage* Cage = AHouseCage::FindAny(GetWorld());
    if (!HasAuthority() || !Cage || !CanTossToy() || Way.ContainsNaN() || Way.IsNearlyZero() || Thrown < ToyReadyAt - HousePlaypenToyTuning::CooldownSlack)
    {
        return false;
    }
    // From when it was due, so that being early never adds up.
    ToyReadyAt = FMath::Max(Thrown, ToyReadyAt) + GetToyCooldown();
    ToyTosses = TossId ? TossId : NextTossId();
    Cage->TossToy(*this, Way, ToyTosses, ThrownAt);
    MulticastPlayActionAnim(TossGesture);
    return true;
}

void AHouseHider::ServerCry_Implementation()
{
    TriggerCryAuthority();
}

bool AHouseHider::TriggerCryAuthority()
{
    if (!HasAuthority() || !CanCryNow())
    {
        return false;
    }
    CryBurstStartedAt = HouseServerNow(GetWorld());
    CryBurstSequence = CryBurstSequence == 255 ? 1 : CryBurstSequence + 1;
    OnRep_CryBurst();
    HouseBots::MakeNoise(*this, GetActorLocation(), EHouseNoise::Cry);
    ForceNetUpdate();
    return true;
}

void AHouseHider::OnRep_CryBurst()
{
    if (CryBurstSequence == 0 || CryBurstSequence == SeenCryBurstSequence)
    {
        return;
    }
    SeenCryBurstSequence = CryBurstSequence;
    UWorld* World = GetWorld();
    // A client that joins or regains relevancy later must not replay an old cry.
    if (GetNetMode() == NM_DedicatedServer || !World || Detention != EHouseDetention::Carried ||
        HouseServerNow(World) - CryBurstStartedAt > HouseCryTuning::BurstSeconds)
    {
        return;
    }
    GetVoice()->Speak(EHouseVoiceEvent::Kid_Cry, CryBurstSequence);
    CryBurstUntil = World->GetTimeSeconds() + HouseCryTuning::BurstSeconds;
    CryVisualTime = 0.f;
}

void AHouseHider::Fart()
{
    if (IsLocallyControlled() && CanFartNow())
    {
        ServerTriggerFart();
    }
}

void AHouseHider::ServerTriggerFart_Implementation()
{
    TriggerFartAuthority();
}

void AHouseHider::CoatSoles(const EHouseSpillKind Kind)
{
    using namespace HouseFootprintTuning;
    const double Until = HouseServerNow(GetWorld()) + CoatedSeconds;
    // Standing in it, the soles stay fresh, but there is no need to tell everybody ten times a second.
    if (HasAuthority() && (Soles.Kind != Kind || Until - Soles.CoatedUntil > 0.4))
    {
        const bool bWasClean = GetCoatedSeconds() <= 0.f;
        Soles.Kind = Kind;
        Soles.CoatedUntil = Until;
        if (bWasClean) { OnRep_Soles(); }
    }
}

float AHouseHider::GetCoatedSeconds() const { return FMath::Max(0.f, static_cast<float>(Soles.CoatedUntil - HouseServerNow(GetWorld()))); }

void AHouseHider::OnRep_Soles()
{
    // Only the first step into something is heard, and not by those who join later.
    if (GetNetMode() != NM_DedicatedServer && GetCoatedSeconds() > HouseFootprintTuning::CoatedSeconds - 0.35f && GetWorld()->GetTimeSeconds() >= NextSplatAt)
    {
        UGameplayStatics::PlaySoundAtLocation(this, SplatSound, GetActorLocation() - FVector(0, 0, GetSimpleCollisionHalfHeight()), 0.5f, 1.f, 0.f,
            HouseMischief::MakeAttenuation(*this, 150.f, 900.f));
        NextSplatAt = GetWorld()->GetTimeSeconds() + 1.0;
    }
}

void AHouseHider::WipeSoles()
{
    constexpr double Every = 0.25;
    FVector Foot;
    const double Now = GetWorld()->GetTimeSeconds();
    if (GetCoatedSeconds() > 0.f && Now >= NextSoleWipeAt)
    {
        NextSoleWipeAt = Now + Every;
        if (GetCharacterMovement()->IsMovingOnGround() && FindStepSurface(Foot) == EHouseStepSurface::Carpet)
        {
            Soles.CoatedUntil -= Every * (HouseFootprintTuning::RugWipe - 1.f);
        }
    }
}

void AHouseHider::LandFoot(const FVector& Foot, const EHouseStepSurface Surface)
{
    bLeftFoot = !bLeftFoot;
    UHouseFootprints* Prints = UHouseFootprints::Get(GetWorld());
    if (Prints && Surface != EHouseStepSurface::Water && GetCoatedSeconds() > 0.f)
    {
        Prints->Stamp(Foot, GetVelocity(), bLeftFoot, bIsCrouched ? HouseFootprintTuning::CrouchedBrightness : 1.f, Soles.Kind);
    }
}

FVector AHouseHider::GetFartOrigin(EHouseFartContext Context, FVector& OutDirection) const
{
    const FVector Up = FVector::UpVector;
    if (Context == EHouseFartContext::Carried)
    {
        if (const AHouseSeeker* Mom = Carrier.Get())
        {
            const USkeletalMeshComponent* MomBody = Mom->GetVisibleBody();
            FVector Face = Mom->GetActorLocation() + Up * Mom->BaseEyeHeight;
            for (const FName Socket : {FName(TEXT("head")), FName(TEXT("Head"))})
            {
                if (MomBody && MomBody->DoesSocketExist(Socket))
                {
                    Face = MomBody->GetSocketLocation(Socket);
                    break;
                }
            }
            Face += Mom->GetActorForwardVector() * 26.f;
            OutDirection = (Face - GetMesh()->GetSocketLocation(Pelvis)).GetSafeNormal(UE_SMALL_NUMBER, -Mom->GetActorForwardVector());
            return Face;
        }
    }
    if (Context == EHouseFartContext::Hidden && HideSpot)
    {
        const FVector Outward = HideSpot->GetOutwardDirection();
        const float Depth = HideSpot->HitBox ? HideSpot->HitBox->GetScaledBoxExtent().X : 22.f;
        OutDirection = (Outward + Up * 0.15f).GetSafeNormal();
        return HideSpot->GetActorLocation() + Outward * (Depth + 14.f) + Up * 6.f;
    }
    const FVector Back = -GetActorForwardVector().GetSafeNormal2D();
    OutDirection = (Back + Up * 0.3f).GetSafeNormal();
    return GetMesh()->GetSocketLocation(Pelvis) + Back * 20.f;
}

void AHouseHider::TriggerFartAuthority()
{
    if (!HasAuthority() || !CanFartNow())
    {
        return;
    }
    const double Now = HouseServerNow(GetWorld());
    const EHouseFartContext Context = Detention == EHouseDetention::Carried ? EHouseFartContext::Carried
        : (HideSpot ? EHouseFartContext::Hidden : EHouseFartContext::OnFoot);

    FVector Direction;
    const FVector Origin = GetFartOrigin(Context, Direction);

    uint8 Variant = 0;
    if (FartVariants.Num() > 1)
    {
        // Random without an immediate repeat.
        Variant = static_cast<uint8>(FMath::RandRange(0, FartVariants.Num() - 2));
        if (LastFartVariant != 255 && Variant >= LastFartVariant)
        {
            ++Variant;
        }
    }
    LastFartVariant = Variant;

    const float Pitch = FMath::FRandRange(HouseFartTuning::PitchMin, HouseFartTuning::PitchMax);
    FartReadyAt = Now + GetFartCooldown();
    Disguise->PutOffTaunt();
    FartEvent.Sequence = FartEvent.Sequence == 255 ? 1 : FartEvent.Sequence + 1;
    FartEvent.Context = Context;
    FartEvent.Variant = Variant;
    FartEvent.PitchByte = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((Pitch - 1.f) * 200.f) + 100, 0, 255));
    FartEvent.Origin = Origin;
    FartEvent.Direction = Direction;
    FartEvent.ServerTime = Now;
    OnRep_FartEvent();
    ForceNetUpdate();

    if (Context == EHouseFartContext::Carried)
    {
        if (AHouseSeeker* Mom = Carrier.Get())
        {
            if (Mom->ReactToStink())
            {
                UHouseHighlightCaptureSubsystem::Report(GetWorld(), EHouseHighlight::FaceFart, Mom, this, Origin, Mom->GetActorForwardVector().RotateAngleAxis(35.0, FVector::UpVector));
            }
            HouseAchievements::Award(GetPlayerState(), EHouseAchievement::FaceFart);
        }
        bStinkCloudSpent = true;
    }
    else
    {
        StinkCloudOrigin = Origin;
        StinkCloudUntil = Now + HouseFartTuning::StinkCloudSeconds;
        bStinkCloudSpent = false;
        UpdateStinkCloud();
        if (Context == EHouseFartContext::OnFoot)
        {
            HouseBots::MakeNoise(*this, Origin, EHouseNoise::Fart);
            AHouseNannyCam::Smell(*this, Origin);
        }
    }
    if (Context == EHouseFartContext::Hidden && HideSpot)
    {
        HideSpot->NotifyFart();
    }
}

void AHouseHider::UpdateSugarEscape()
{
    const bool bRushing = IsSugarRushing();
    if (Detention != EHouseDetention::Free)
    {
        bSugarChased = false;
    }
    else if (bRushing && !bSugarChased)
    {
        for (const AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
        {
            bSugarChased |= FVector::DistSquared(Mom->GetActorLocation(), GetActorLocation()) <= FMath::Square(HouseAchievements::ChaseDistance);
        }
    }
    // The rush ran out with Mom having been close, and the kid still on their feet.
    if (bWasSugarRushing && !bRushing && bSugarChased)
    {
        HouseAchievements::Award(GetPlayerState(), EHouseAchievement::SugarEscape);
    }
    bSugarChased &= bRushing;
    bWasSugarRushing = bRushing;
}

void AHouseHider::UpdateStinkCloud()
{
    if (bStinkCloudSpent || !GetWorld())
    {
        return;
    }
    if (HouseServerNow(GetWorld()) >= StinkCloudUntil)
    {
        bStinkCloudSpent = true;
        return;
    }
    for (AHouseSeeker* Mom : UHouseWorldRegistry::Get<AHouseSeeker>(GetWorld()))
    {
        const FVector Delta = Mom->GetActorLocation() - StinkCloudOrigin;
        if (Delta.SizeSquared2D() <= FMath::Square(HouseFartTuning::StinkCloudRadius) &&
            FMath::Abs(Delta.Z) <= HouseFartTuning::StinkCloudHeight && Mom->ReactToStink())
        {
            bStinkCloudSpent = true;
            HouseAchievements::Award(GetPlayerState(), EHouseAchievement::FaceFart);
            // From where the kid runs off to, with Mom behind them.
            UHouseHighlightCaptureSubsystem::Report(GetWorld(), EHouseHighlight::FaceFart, Mom, this, StinkCloudOrigin,
                (GetActorLocation() - Mom->GetActorLocation()).RotateAngleAxis(48.0, FVector::UpVector));
            return;
        }
    }
}

void AHouseHider::OnRep_FartEvent()
{
    if (FartEvent.Sequence == 0 || FartEvent.Sequence == SeenFartSequence)
    {
        return;
    }
    SeenFartSequence = FartEvent.Sequence;
    if (GetNetMode() == NM_DedicatedServer || !GetWorld() ||
        HouseServerNow(GetWorld()) - FartEvent.ServerTime > HouseFartTuning::ReplayWindowSeconds)
    {
        // Late joiners and actors becoming relevant again receive the last fart. Do not replay it.
        return;
    }

    // Somebody's own recording replaces the real thing.
    const bool bOwnSound = GetVoice()->HasClip(EHouseVoiceEvent::Kid_Fart) && GetVoice()->Speak(EHouseVoiceEvent::Kid_Fart, FartEvent.Variant);
    USoundBase* Sound = FartVariants.IsValidIndex(FartEvent.Variant) ? FartVariants[FartEvent.Variant].Get() : FartSound.Get();
    if (Sound && !bOwnSound)
    {
        if (!FartAttenuation)
        {
            FartAttenuation = NewObject<USoundAttenuation>(this);
            FartAttenuation->Attenuation.bSpatialize = true;
            FartAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
            FartAttenuation->Attenuation.AttenuationShapeExtents = FVector(320.f, 0.f, 0.f);
            FartAttenuation->Attenuation.FalloffDistance = 2200.f;
        }
        const float Pitch = 1.f + (static_cast<float>(FartEvent.PitchByte) - 100.f) / 200.f;
        const bool bHiddenFart = FartEvent.Context == EHouseFartContext::Hidden;
        const float Volume = bHiddenFart ? 1.05f : 1.25f;
        if (!FartAudio)
        {
            // One reusable emitter per kid; the cooldown is longer than any fart clip.
            FartAudio = UGameplayStatics::SpawnSoundAtLocation(this, Sound, FartEvent.Origin, FRotator::ZeroRotator,
                Volume, Pitch, 0.f, FartAttenuation, nullptr, false);
        }
        else
        {
            FartAudio->SetWorldLocation(FartEvent.Origin);
            FartAudio->SetSound(Sound);
            FartAudio->SetVolumeMultiplier(Volume);
            FartAudio->SetPitchMultiplier(Pitch);
            FartAudio->Play();
        }
        if (FartAudio)
        {
            FartAudio->SetLowPassFilterEnabled(bHiddenFart);
            FartAudio->SetLowPassFilterFrequency(1500.f);
        }
    }
    SpawnFartPuffs(FartEvent);
    if (FartEvent.Context == EHouseFartContext::OnFoot)
    {
        FartWiggleStartedAt = GetWorld()->GetTimeSeconds();
        Squash(-0.8f);
    }
}

void AHouseHider::SpawnFartPuffs(const FHouseFartEvent& Event)
{
    if (GetNetMode() == NM_DedicatedServer || FartPuffStates.Num() != FartPuffs.Num())
    {
        return;
    }
    const FVector Direction = FVector(Event.Direction).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
    const bool bCarried = Event.Context == EHouseFartContext::Carried;
    const float SizeScale = bCarried ? 0.75f : 1.f;
    for (int32 Index = 0; Index < FartPuffStates.Num(); ++Index)
    {
        FFartPuffState& State = FartPuffStates[Index];
        const bool bBurst = Index < FartBurstPuffCount;
        State.bActive = true;
        State.Age = 0.f;
        if (bBurst)
        {
            const float Spread = (Index - (FartBurstPuffCount - 1) * 0.5f) / FartBurstPuffCount;
            State.Origin = Event.Origin;
            State.Velocity = Direction * FMath::FRandRange(110.f, 190.f) + Side * Spread * 150.f +
                FVector::UpVector * FMath::FRandRange(25.f, 70.f);
            State.Lifetime = FMath::FRandRange(0.55f, 0.8f);
            State.PeakScale = FMath::FRandRange(0.2f, 0.3f) * SizeScale;
        }
        else
        {
            // Spread the lingering puffs over the stink cloud's footprint so Mom can see where not to walk.
            const int32 CloudIndex = Index - FartBurstPuffCount;
            const float Angle = (CloudIndex + FMath::FRandRange(-0.3f, 0.3f)) * UE_TWO_PI / FartCloudPuffCount;
            const float Reach = (bCarried ? 25.f : HouseFartTuning::StinkCloudRadius * 0.55f) * FMath::FRandRange(0.5f, 1.f);
            State.Origin = FVector(Event.Origin) + Direction * 20.f + (Direction * FMath::Cos(Angle) + Side * FMath::Sin(Angle)) * Reach +
                FVector::UpVector * FMath::FRandRange(0.f, 30.f);
            State.Velocity = Direction * 14.f + FVector::UpVector * 10.f;
            State.Lifetime = bCarried ? 1.1f : HouseFartTuning::StinkCloudSeconds;
            State.PeakScale = FMath::FRandRange(0.36f, 0.5f) * SizeScale;
        }
        if (UStaticMeshComponent* Puff = FartPuffs[Index])
        {
            Puff->SetWorldLocation(State.Origin);
            Puff->SetWorldScale3D(FVector(0.02f));
            Puff->SetVisibility(true);
        }
    }
}

void AHouseHider::UpdateFartVisuals(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    for (int32 Index = 0; Index < FartPuffStates.Num() && Index < FartPuffs.Num(); ++Index)
    {
        FFartPuffState& State = FartPuffStates[Index];
        UStaticMeshComponent* Puff = FartPuffs[Index];
        if (!State.bActive || !Puff)
        {
            continue;
        }
        State.Age += DeltaSeconds;
        if (State.Age >= State.Lifetime)
        {
            State.bActive = false;
            Puff->SetVisibility(false);
            continue;
        }
        const float Alpha = State.Age / State.Lifetime;
        // Velocity decays quickly so the puff pops out and then hangs in the air.
        const float Travel = (1.f - FMath::Exp(-4.f * State.Age)) / 4.f;
        const float Grow = FMath::Min(1.f, Alpha / 0.12f);
        const float Shrink = Alpha > 0.7f ? (1.f - Alpha) / 0.3f : 1.f;
        const float Wobble = 1.f + 0.08f * FMath::Sin(State.Age * 13.f + Index);
        Puff->SetWorldLocation(State.Origin + State.Velocity * Travel + FVector(0.f, 0.f, 6.f * State.Age));
        Puff->SetWorldScale3D(FVector(FMath::Max(0.01f, State.PeakScale * Grow * Shrink * Wobble)));
    }
}

void AHouseHider::UpdateCrying(float DeltaSeconds)
{
    if (GetNetMode() == NM_DedicatedServer || !GetWorld())
    {
        return;
    }
    // Crying is on demand only: a burst plays after each LMB press while carried, and stops the moment the kid
    // is deposited, dropped or freed.
    const bool bCarried = Detention == EHouseDetention::Carried && !IsActorBeingDestroyed();
    if (!bCarried)
    {
        CryBurstUntil = 0.0;
    }
    const bool bShouldCry = bCarried && GetWorld()->GetTimeSeconds() < CryBurstUntil;
    if (bShouldCry)
    {
        bCryActive = true;
        CryVisualTime += DeltaSeconds;
    }
    else
    {
        bCryActive = false;
    }
    // Some cries are longer than their burst of tears, so this cannot hang on the burst ending.
    if (!bCarried && GetVoice()->GetSpeaking() == EHouseVoiceEvent::Kid_Cry)
    {
        GetVoice()->Silence(HouseCryTuning::FadeOutSeconds);
    }

    // A burst of cartoon tears springs sideways off the baby's face with each cry.
    const bool bShowTears = bCryActive && GetMesh();
    const FVector Head = bShowTears ? GetBabyHead() : FVector::ZeroVector;
    const AActor* Holder = Carrier.Get() ? static_cast<const AActor*>(Carrier.Get()) : GetAttachParentActor();
    const FVector Side = Holder ? Holder->GetActorRightVector() : GetActorRightVector();
    const FVector Toward = Holder ? -Holder->GetActorForwardVector() : -GetActorForwardVector();
    for (int32 Index = 0; Index < TearDrops.Num(); ++Index)
    {
        UStaticMeshComponent* Tear = TearDrops[Index];
        if (!Tear)
        {
            continue;
        }
        if (Tear->IsVisible() != bShowTears)
        {
            Tear->SetVisibility(bShowTears);
        }
        if (!bShowTears)
        {
            continue;
        }
        const float Phase = FMath::Frac(CryVisualTime * 1.8f + static_cast<float>(Index) / TearDrops.Num());
        const float Sign = Index % 2 == 0 ? 1.f : -1.f;
        const FVector Offset = Side * Sign * (6.f + 20.f * Phase) + Toward * 5.f +
            FVector::UpVector * (5.f + 24.f * Phase - 72.f * Phase * Phase);
        Tear->SetWorldLocation(Head + Offset);
        Tear->SetWorldScale3D(FVector(0.034f, 0.034f, 0.054f) * (1.f - 0.45f * Phase));
    }
}
