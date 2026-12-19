#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HouseController.h"
#include "HouseGameState.h"
#include "HouseHider.h"
#include "HousePlayerState.h"
#include "HouseSeeker.h"
#include "HouseSocialSettings.h"
#include "HouseSpot.h"
#include "HouseSpotAnimatorComponent.h"
#include "HouseTalker.h"
#include "HouseVoiceEffect.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "OnlineSubsystemTypes.h"

namespace
{
    /** Pitch of a tone after the baby-voice effect, measured by counting rising zero crossings. */
    double ShiftedHz(const double InputHz, const float Semitones)
    {
        constexpr int32 Rate = 48000;
        constexpr int32 Block = 480;
        constexpr int32 Blocks = 200;
        UHouseVoicePitchPreset* Preset = NewObject<UHouseVoicePitchPreset>();
        Preset->Init();
        FHouseVoicePitchSettings Settings;
        Settings.Semitones = Semitones;
        Preset->SetSettings(Settings);
        FSoundEffectSourceInitData Init;
        Init.SampleRate = Rate;
        Init.NumSourceChannels = 1;
        TSharedPtr<FHouseVoicePitch, ESPMode::ThreadSafe> Effect =
            USoundEffectPreset::CreateInstance<FSoundEffectSourceInitData, FHouseVoicePitch>(Init, *Preset);
        Effect->SetEnabled(true);

        TArray<float> In, Out;
        In.SetNumZeroed(Block);
        Out.SetNumZeroed(Block);
        int32 Crossings = 0;
        float Last = 0.f;
        for (int32 BlockIndex = 0; BlockIndex < Blocks; ++BlockIndex)
        {
            for (int32 Frame = 0; Frame < Block; ++Frame)
            {
                In[Frame] = 0.5f * FMath::Sin(UE_DOUBLE_TWO_PI * InputHz * (BlockIndex * Block + Frame) / Rate);
            }
            FSoundEffectSourceInputData Data;
            Data.InputSourceEffectBufferPtr = In.GetData();
            Data.NumSamples = Block;
            Effect->Update();
            Effect->ProcessAudio(Data, Out.GetData());
            for (const float Sample : Out)
            {
                Crossings += BlockIndex >= Blocks / 2 && Last <= 0.f && Sample > 0.f ? 1 : 0;
                Last = Sample;
            }
        }
        USoundEffectPreset::UnregisterInstance(Effect);
        return Crossings / (static_cast<double>(Blocks / 2) * Block / Rate);
    }

    /** How far the top of the head leans towards where the character looks: lower means tipped back. */
    double HeadLean(AHouseCharacter& Character)
    {
        USkeletalMeshComponent* Body = Character.GetVisibleBody();
        Character.GetMesh()->TickAnimation(0.f, false);
        Character.GetMesh()->RefreshBoneTransforms();
        Body->TickAnimation(0.f, false);
        Body->RefreshBoneTransforms();
        const FName Top = Body->GetBoneIndex(TEXT("head_end")) != INDEX_NONE ? FName(TEXT("head_end")) : FName(TEXT("HeadTop_End"));
        const FVector Up = Body->GetBoneLocation(Top) - Body->GetBoneLocation(TEXT("Head"));
        return FVector::DotProduct(Up.GetSafeNormal(), Character.GetActorForwardVector());
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseSocialTest, "MomsSlipper.Social.VoiceEmotesAndStreamerMode",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseSocialTest::RunTest(const FString& Parameters)
{
    // Streamer Mode only changes what is drawn.
    FHouseSocialSettings Social;
    const FString Code(TEXT("MOM-0123456789ABCDEF"));
    TestEqual(TEXT("The join code is shown with Streamer Mode off"), Social.DisplayCode(Code), Code);
    TestEqual(TEXT("Lobby names are shown with Streamer Mode off"), Social.DisplayLobbyName(TEXT("Stranger"), false, 0), FString(TEXT("Stranger")));
    Social.bStreamerMode = true;
    TestEqual(TEXT("Streamer Mode masks the join code"), Social.DisplayCode(Code), FString(TEXT("••••••")));
    TestEqual(TEXT("Codes of any length get the same mask"), Social.DisplayCode(TEXT("X")), Social.DisplayCode(Code));
    TestTrue(TEXT("An empty code stays empty"), Social.DisplayCode(FString()).IsEmpty());
    TestEqual(TEXT("Strangers are numbered"), Social.DisplayLobbyName(TEXT("Stranger"), false, 1), FString(TEXT("House #2")));
    TestEqual(TEXT("Friends keep their names"), Social.DisplayLobbyName(TEXT("Bestie"), true, 1), FString(TEXT("Bestie")));
    Social.bHideLobbyNames = false;
    TestEqual(TEXT("Hiding names is optional"), Social.DisplayLobbyName(TEXT("Stranger"), false, 1), FString(TEXT("Stranger")));

    // Baby voice raises pitch, and is a clean bypass when off.
    const double Raised = ShiftedHz(220.0, HouseVoiceTuning::BabySemitones) / 220.0;
    const double Expected = FMath::Pow(2.0, HouseVoiceTuning::BabySemitones / 12.0);
    TestTrue(FString::Printf(TEXT("Baby voice raises a 220 Hz tone by %.2fx (measured %.2fx)"), Expected, Raised),
        FMath::Abs(Raised - Expected) < 0.06);
    TestTrue(TEXT("Baby voice off leaves the pitch alone"), FMath::Abs(ShiftedHz(220.0, 0.f) - 220.0) < 2.5);

    const UWorld::InitializationValues Setup = UWorld::InitializationValues()
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    if (!TestNotNull(TEXT("Transient social test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::RemovedFromWorld);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AHouseGameState* State = World->SpawnActor<AHouseGameState>();
    World->SetGameState(State);
    State->Round.Phase = EHousePhase::Hunt;
    State->bBabyVoicePitch = true;
    AActor* Foundation = World->SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Foundation);
    Foundation->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({2000, 1600, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();

    AHouseSpot* Spot = World->SpawnActor<AHouseSpot>(FVector(0, 0, 72), FRotator::ZeroRotator);
    Spot->SpotName = TEXT("Hallway cabinet");
    Spot->ExitOffset = FVector(-120, 0, -40);
    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    const double KidZ = GetDefault<AHouseHider>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0;
    const double MomZ = GetDefault<AHouseSeeker>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0;
    AHouseHider* Kid = BabyClass ? World->SpawnActor<AHouseHider>(BabyClass, FVector(-125, 0, KidZ), FRotator::ZeroRotator) : nullptr;
    AHouseSeeker* Mom = MomClass ? World->SpawnActor<AHouseSeeker>(MomClass, FVector(-700, 400, MomZ), FRotator::ZeroRotator) : nullptr;
    if (!Kid || !Mom)
    {
        AddError(TEXT("Could not spawn the social test actors"));
        return false;
    }
    AHousePlayerState* KidState = World->SpawnActor<AHousePlayerState>();
    KidState->SetUniqueId(FUniqueNetIdRepl(FUniqueNetIdPtr(FUniqueNetIdString::Create(TEXT("SocialTestKid"), FName(TEXT("NULL"))))));
    AHousePlayerState* MomState = World->SpawnActor<AHousePlayerState>();
    MomState->SetUniqueId(FUniqueNetIdRepl(FUniqueNetIdPtr(FUniqueNetIdString::Create(TEXT("SocialTestMom"), FName(TEXT("NULL"))))));
    Kid->SetPlayerState(KidState);
    Mom->SetPlayerState(MomState);
    World->SetBegunPlay(true);
    Spot->DispatchBeginPlay();
    Kid->DispatchBeginPlay();
    Mom->DispatchBeginPlay();
    for (const AHouseCharacter* Character : {static_cast<AHouseCharacter*>(Kid), static_cast<AHouseCharacter*>(Mom)})
    {
        Character->GetCharacterMovement()->bRunPhysicsWithNoController = true;
        Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    auto Advance = [World](const int32 Steps, const float Delta = 0.05f)
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, Delta);
        }
    };
    // The voice level waits for the jitter buffer, which runs on real time.
    auto AdvanceUntil = [&Advance](const double Timeout, TFunctionRef<bool()> Done)
    {
        const double GiveUp = FPlatformTime::Seconds() + Timeout;
        while (!Done() && FPlatformTime::Seconds() < GiveUp)
        {
            Advance(1, 0.02f);
            FPlatformProcess::Sleep(0.01f);
        }
    };
    Advance(2);
    if (!TestTrue(TEXT("Both players have a proximity talker"), Kid->GetTalker() && Mom->GetTalker()))
    {
        return false;
    }

    // Head-bob follows the voice, on both rigs.
    for (AHouseCharacter* Character : {static_cast<AHouseCharacter*>(Kid), static_cast<AHouseCharacter*>(Mom)})
    {
        const FString Name = Character == Kid ? TEXT("Kid") : TEXT("Mom");
        TestEqual(Name + TEXT(" is still while silent"), Character->GetVoiceLevel(), 0.f);
        const double Silent = HeadLean(*Character);
        Character->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
        AdvanceUntil(3.0, [Character] { return Character->GetVoiceLevel() >= 0.9f; });
        TestTrue(Name + TEXT(" reaches full level on a shout"), Character->GetVoiceLevel() >= 0.9f);
        double Lowest = 1.0;
        double Highest = -1.0;
        for (int32 Index = 0; Index < 30; ++Index)
        {
            Advance(1, 0.02f);
            const double Lean = HeadLean(*Character);
            Lowest = FMath::Min(Lowest, Lean);
            Highest = FMath::Max(Highest, Lean);
        }
        TestTrue(FString::Printf(TEXT("%s's head tips back while talking (%.2f silent, %.2f loud)"), *Name, Silent, Lowest), Lowest < Silent - 0.1);
        TestTrue(Name + TEXT("'s head keeps bouncing rather than holding a pose"), Highest - Lowest > 0.04);
        Character->GetTalker()->TestAmplitude = 0.f;
        AdvanceUntil(3.0, [Character] { return Character->GetVoiceLevel() <= 0.f; });
        TestEqual(Name + TEXT(" settles once the voice stops"), Character->GetVoiceLevel(), 0.f);
    }
    TestTrue(TEXT("The host's baby voice applies to kids"), Kid->GetTalker()->IsBabyVoice());
    TestFalse(TEXT("The host's baby voice never applies to Mom"), Mom->GetTalker()->IsBabyVoice());

    // Emotes: every key, for both roles.
    TestEqual(TEXT("Keys 1 to 3 stay with the Lullaby Lock"), AHouseController::EmoteForKey(EKeys::Three), EHouseEmote::None);
    const FKey Keys[] = {EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven};
    for (const FKey& Key : Keys)
    {
        const EHouseEmote Emote = AHouseController::EmoteForKey(Key);
        for (AHouseCharacter* Character : {static_cast<AHouseCharacter*>(Kid), static_cast<AHouseCharacter*>(Mom)})
        {
            TestNotNull(TEXT("Every emote has an animation"), Character->GetEmoteAnim(Emote));
            Character->PlayEmote(Emote);
            Advance(2);
            TestEqual(FString::Printf(TEXT("%s emotes with key %s"), Character == Kid ? TEXT("Kid") : TEXT("Mom"), *Key.ToString()),
                Character->GetActiveEmote(), Emote);
        }
    }
    TestNotEqual(TEXT("Kids flop and Mom wags a finger"), Kid->GetEmoteAnim(EHouseEmote::FloorFlop), Mom->GetEmoteAnim(EHouseEmote::FloorFlop));
    Kid->PlayEmote(EHouseEmote::SpinTPose);
    Kid->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    Kid->GetCharacterMovement()->Velocity = FVector(0, 0, 300);
    Advance(1, 0.02f);
    TestEqual(TEXT("Jumping cancels the T-pose on the next frame"), Kid->GetActiveEmote(), EHouseEmote::None);
    Advance(40);
    TestTrue(TEXT("The kid can emote again after landing"), Kid->CanEmote());
    Kid->PlayEmote(EHouseEmote::VictoryDance);
    Kid->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Kid->GetCharacterMovement()->Velocity = FVector(0, 200, 0);
    Advance(1, 0.02f);
    TestEqual(TEXT("Walking cancels an emote"), Kid->GetActiveEmote(), EHouseEmote::None);
    Kid->GetCharacterMovement()->StopMovementImmediately();

    TestTrue(TEXT("The server accepts an emote"), KidState->TriggerEmote(EHouseEmote::PointAndLaugh));
    TestFalse(TEXT("The server drops presses that come faster than the limit"), KidState->TriggerEmote(EHouseEmote::SpinTPose));
    TestTrue(TEXT("A new emote is fresh"), KidState->HasFreshEmote());
    Advance(40);
    TestFalse(TEXT("Late joiners do not replay an old emote"), KidState->HasFreshEmote());

    // Hiding: muffled voice, and a door that rattles with it.
    Kid->SetActorLocation(FVector(-125, 0, KidZ), false, nullptr, ETeleportType::TeleportPhysics);
    Kid->HandleHideInteractRequest(Spot);
    Advance(10);
    if (!TestTrue(TEXT("The kid is hiding"), Kid->HideSpot == Spot && Spot->GetSpotState() == EHidingSpotState::Occupied))
    {
        return false;
    }
    TestFalse(TEXT("A hidden kid cannot emote"), Kid->CanEmote());
    TestNotEqual(TEXT("Hiding changes the voice"), Kid->GetTalker()->GetVoiceSpace(), EHouseVoice::Open);
    UAudioComponent* Voice = NewObject<UAudioComponent>(Kid);
    for (const EHouseVoice Space : {EHouseVoice::Muffled, EHouseVoice::Echo, EHouseVoice::Open})
    {
        Kid->GetTalker()->Configure(Kid->GetRootComponent(), Space);
        Kid->GetTalker()->OnTalkingBegin(Voice);
        TestEqual(TEXT("Every hiding spot low-passes the voice and open air does not"),
            static_cast<bool>(Voice->bEnableLowPassFilter), Space != EHouseVoice::Open);
    }
    Kid->GetTalker()->OnTalkingEnd();
    TestTrue(TEXT("A silent hiding spot is still"), Spot->SpotAnimator->GetVoiceShake() < 0.02f);
    Kid->GetTalker()->TestAmplitude = HouseVoiceTuning::LoudAmplitude;
    AdvanceUntil(3.0, [Spot] { return Spot->SpotAnimator->GetVoiceShake() >= 0.8f; });
    TestTrue(TEXT("A loud voice rattles the door"), Spot->SpotAnimator->GetVoiceShake() >= 0.8f);
    Kid->GetTalker()->TestAmplitude = 0.04f;
    AdvanceUntil(1.5, [] { return false; });
    const float Whisper = Spot->SpotAnimator->GetVoiceShake();
    TestTrue(FString::Printf(TEXT("A whisper rattles it less (%.2f)"), Whisper), Whisper > 0.02f && Whisper < 0.5f);
    return true;
}

#endif
