#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/LocalPlayer.h"
#include "HousePlayTest.h"
#include "HouseSocialSettings.h"
#include "HouseTestWorld.h"
#include "HouseVoiceClips.h"
#include "HouseVoiceTestTools.h"
#include "Misc/ScopeExit.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundGenerator.h"

namespace HouseVoiceTest
{
    void PlayLobby(FAutomationTestBase& Test, UWorld& World, int64 BytesBefore);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseVoiceClipTest, "MomsSlipper.Voice.FiveSecondCapAndWipe",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseVoiceClipTest::RunTest(const FString& Parameters)
{
    using namespace HouseVoiceTest;
    const TSet<FString> FilesBefore = FindSavedSounds();
    const int64 BytesBefore = FHouseClipSamples::GetLiveBytes();
    const FHouseSocialSettings PriorSocial = FHouseSocialSettings::Get();
    ON_SCOPE_EXIT { FHouseSocialSettings::Get() = PriorSocial; };
    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::All;

    // The microphone buffer.
    {
        FHouseMicRecorder Recorder;
        TArray<float> Block;
        Block.Init(0.5f, 480 * 2);
        for (int32 Index = 0; Index < 700; ++Index)
        {
            FHouseMicRecorder::Feed(Recorder.GetBuffer(), Block.GetData(), 480, 2, 48000);
            if (Index == 99) { TestEqual(TEXT("A second in is a second recorded"), Recorder.GetSeconds(), 1.f); }
        }
        TestTrue(TEXT("Seven seconds of sound stop at five"), Recorder.IsFull());
        TestEqual(TEXT("Not a sample more"), Recorder.GetBuffer().Samples.Num(), 5 * 48000);
        TestTrue(TEXT("The meter moves"), Recorder.GetLevel() > 0.9f);
    }

    // Cleaning up what was said.
    {
        TArray<float> Scream = HouseClipAudio::Resample(MakeSpeech(5.f, 48000, 3.5f), 48000);
        TestEqual(TEXT("Five seconds at 48 kHz are five at 16"), Scream.Num(), HouseClipTuning::MaxSamples);
        TestTrue(TEXT("A scream is kept"), HouseClipAudio::Condition(Scream));
        TestTrue(TEXT("But never goes over the ceiling"), Peak(Scream) <= HouseClipTuning::Ceiling);
        TArray<float> Whisper = HouseClipAudio::Resample(MakeSpeech(1.5f, 44100, 0.01f, 1.f, 1.2f), 44100);
        TestTrue(TEXT("A whisper is kept"), HouseClipAudio::Condition(Whisper));
        TestTrue(TEXT("Without the silence around it"), Whisper.Num() > 1.4f * HouseClipTuning::SampleRate && Whisper.Num() < 1.8f * HouseClipTuning::SampleRate);
        TestTrue(TEXT("And about as loud as the scream"), FMath::IsNearlyEqual(Loudness(Whisper), Loudness(Scream), Loudness(Scream) * 0.25f));
        TArray<float> Nothing;
        Nothing.SetNumZeroed(40000);
        TestFalse(TEXT("Silence is not a clip"), HouseClipAudio::Condition(Nothing));
        TestEqual(TEXT("Ten seconds are cut to five"), HouseClipAudio::Resample(MakeSpeech(10.f, 44100, 0.2f), 44100).Num(), HouseClipTuning::MaxSamples);
        TArray<float> Spikes;
        Spikes.SetNumZeroed(2000);
        for (int32 Index = 0; Index < Spikes.Num(); Index += 37) { Spikes[Index] = (Index % 2) ? -9.f : 6.f; }
        HouseClipAudio::Limit(Spikes);
        TestTrue(TEXT("Sudden spikes are caught in time"), Peak(Spikes) <= HouseClipTuning::Ceiling);

        // Packing.
        const TArray<uint8> Packed = HouseClipAudio::Pack(Scream);
        TestTrue(TEXT("A full clip is 40 KB"), Packed.Num() <= HouseClipTuning::MaxPackedBytes && Packed.Num() > 39000);
        TArray<int16> Unpacked;
        TestTrue(TEXT("It unpacks"), HouseClipAudio::Unpack(Packed, Scream.Num(), Unpacked) && Unpacked.Num() == Scream.Num());
        double Error = 0.0, Signal = 0.0;
        for (int32 Index = 0; Index < Unpacked.Num(); ++Index)
        {
            Error += FMath::Square(Unpacked[Index] / 32767.0 - Scream[Index]);
            Signal += FMath::Square(Scream[Index]);
        }
        TestTrue(FString::Printf(TEXT("And sounds the same (%.0f dB clean)"), 10.0 * FMath::LogX(10.0, Signal / Error)), Signal / Error > 100.0);
        TArray<uint8> TooLong;
        TooLong.SetNumZeroed(HouseClipTuning::MaxPackedBytes + 1);
        TestFalse(TEXT("One sample over five seconds is refused"), HouseClipAudio::Unpack(TooLong, HouseClipTuning::MaxSamples + 1, Unpacked));
        TestFalse(TEXT("So are bytes that do not add up"), HouseClipAudio::Unpack(TooLong, 5000, Unpacked));
        const FRandomStream Random(7);
        TArray<uint8> Noise;
        for (int32 Index = 0; Index < HouseClipTuning::MaxPackedBytes; ++Index) { Noise.Add(static_cast<uint8>(Random.RandHelper(256))); }
        TestTrue(TEXT("Deliberate noise unpacks"), HouseClipAudio::Unpack(Noise, HouseClipTuning::MaxSamples, Unpacked));
        const FHouseClipSamples Blast(MoveTemp(Unpacked));
        TestTrue(TEXT("But peaks no higher than anybody else"), Peak(Blast) <= HighestSample);
        double Sum = 0.0;
        for (float Time = 0.01f; Time < 5.f; Time += 0.02f) { Sum += FMath::Square(Blast.GetLevel(Time)); }
        TestTrue(TEXT("And is no louder"), FMath::Sqrt(Sum / 250.0) < HouseClipTuning::TargetLoudness * 1.3f);
    }

    // On the wire.
    {
        FHouseClipChunk Sent;
        Sent.PlayerId = 12;
        Sent.Slot = EHouseVoiceEvent::Kid_Cry;
        Sent.Serial = 3;
        Sent.NumSamples = 60000;
        Sent.Offset = 8192;
        Sent.Bytes.Init(0xA7, HouseClipSync::ChunkBytes);
        bool bGood = false;
        FBitWriter Writer(0, true);
        Sent.NetSerialize(Writer, nullptr, bGood);
        FBitReader Reader(Writer.GetData(), Writer.GetNumBits());
        FHouseClipChunk Got;
        Got.NetSerialize(Reader, nullptr, bGood);
        TestTrue(TEXT("A piece survives the trip"), bGood && Got.PlayerId == 12 && Got.Slot == Sent.Slot && Got.Serial == 3 && Got.NumSamples == 60000 &&
            Got.Offset == 8192 && Got.Bytes == Sent.Bytes);
        Sent.NumSamples = HouseClipTuning::MaxSamples + 1;
        FBitWriter Long(0, true);
        Sent.NetSerialize(Long, nullptr, bGood);
        FBitReader LongReader(Long.GetData(), Long.GetNumBits());
        FHouseClipChunk Refused;
        Refused.NetSerialize(LongReader, nullptr, bGood);
        TestTrue(TEXT("A clip over five seconds does not even get in"), !bGood && Refused.Bytes.IsEmpty());
    }

    // A lobby of one machine.
    const UWorld::InitializationValues Setup = UWorld::InitializationValues().CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    PlayLobby(*this, *World, BytesBefore);
    HouseTestWorld::Destroy(*World);

    // The world by itself, without anybody calling Close.
    UWorld* Short = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Setup);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Short);
    Short->InitializeActorsForPlay(FURL());
    AHousePlayerState* Player = Short->SpawnActor<AHousePlayerState>();
    Player->SetPlayerId(5);
    AHouseController* Controller = Short->SpawnActor<AHouseController>();
    Controller->PlayerState = Player;
    Controller->Player = NewObject<ULocalPlayer>(GEngine);
    TArray<float> Raw = MakeSpeech(2.f, 48000, 0.2f);
    TestTrue(TEXT("A clip in a lobby"), UHouseVoiceClips::Get(Short)->KeepRecording(EHouseVoiceEvent::Kid_Cry, Raw, 48000) && FHouseClipSamples::GetLiveBytes() > BytesBefore);
    Controller->Player = nullptr;
    Short->DestroyWorld(false);
    GEngine->DestroyWorldContext(Short);
    TestEqual(TEXT("is gone with the lobby"), FHouseClipSamples::GetLiveBytes(), BytesBefore);
    TestTrue(TEXT("Nothing was written to Saved"), FindSavedSounds().Difference(FilesBefore).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseVoiceResampleTest, "MomsSlipper.Voice.ResampleAndSilence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseVoiceResampleTest::RunTest(const FString& Parameters)
{
    using namespace HouseVoiceTest;
    // Every rate and channel count a Windows microphone comes with ends up as the same sound.
    for (const int32 Rate : {8000, 16000, 22050, 32000, 44100, 48000, 96000, 192000})
    {
        for (const int32 Channels : {1, 2, 6})
        {
            const TArray<float> Tone = MakeTone(1000.f, 2.f, Rate);
            TArray<float> Frames;
            for (const float Sample : Tone)
            {
                for (int32 Channel = 0; Channel < Channels; ++Channel) { Frames.Add(Sample); }
            }
            FHouseMicRecorder Recorder;
            FHouseMicRecorder::Feed(Recorder.GetBuffer(), Frames.GetData(), Tone.Num(), Channels, Rate);
            TArray<float> Raw;
            int32 RawRate = 0;
            Recorder.Take(Raw, RawRate);
            const TArray<float> Got = HouseClipAudio::Resample(Raw, RawRate);
            const TArray<float> Wanted = MakeTone(1000.f, 2.f, HouseClipTuning::SampleRate);
            double Signal = 0.0, Error = 0.0;
            for (int32 Index = 400; Index < FMath::Min(Got.Num(), Wanted.Num()) - 400; ++Index)
            {
                Signal += FMath::Square(Wanted[Index]);
                Error += FMath::Square(Got[Index] - Wanted[Index]);
            }
            TestTrue(FString::Printf(TEXT("%d Hz, %d channels: same pitch and length"), Rate, Channels),
                RawRate == Rate && FMath::Abs(Got.Num() - Wanted.Num()) <= 1 && Error < Signal * 1.e-5);
        }
    }
    const TArray<float> OneSide = []
    {
        TArray<float> Frames;
        for (const float Sample : MakeTone(500.f, 0.5f, 48000)) { Frames.Append({Sample, 0.f}); }
        return Frames;
    }();
    FHouseMicRecorder Half;
    FHouseMicRecorder::Feed(Half.GetBuffer(), OneSide.GetData(), OneSide.Num() / 2, 2, 48000);
    TestTrue(TEXT("Stereo is mixed, not read as mono at half speed"), Half.GetSeconds() == 0.5f && FMath::IsNearlyEqual(Peak(Half.GetBuffer().Samples), 0.25f, 0.001f));
    TestTrue(TEXT("What 16 kHz cannot hold does not fold back as a whistle"), Loudness(HouseClipAudio::Resample(MakeTone(11000.f, 1.f, 48000), 48000)) < 0.005f);

    const double Started = FPlatformTime::Seconds();
    HouseClipAudio::Resample(MakeTone(300.f, 5.f, 96000), 96000);
    const double Milliseconds = (FPlatformTime::Seconds() - Started) * 1000.0;
    UE_LOG(LogTemp, Display, TEXT("Five seconds at 96 kHz resampled in %.1f ms"), Milliseconds);
    TestTrue(FString::Printf(TEXT("Without a freeze (%.0f ms)"), Milliseconds), Milliseconds < 60.0);

    // Nothing that is not a voice gets through, and nothing that is not a number gets out.
    constexpr float Infinite = std::numeric_limits<float>::infinity();
    constexpr float NotNumber = std::numeric_limits<float>::quiet_NaN();
    const float NotNumbers[] = {NotNumber, Infinite, -Infinite, 1.e30f, NotNumber};
    auto IsClean = [](const TConstArrayView<float> Samples)
    {
        for (const float Sample : Samples)
        {
            if (!FMath::IsFinite(Sample) || FMath::Abs(Sample) > HighestSample) { return false; }
        }
        return true;
    };
    for (const float Level : {0.f, 1.e-30f, 1.e-5f, 0.5f})
    {
        TArray<float> Quiet;
        Quiet.Init(Level, HouseClipTuning::MaxSamples);
        if (Level < 0.1f)
        {
            TestFalse(FString::Printf(TEXT("A constant %g is not a clip"), Level), HouseClipAudio::Condition(Quiet));
            TestTrue(TEXT("And leaves nothing behind"), Quiet.IsEmpty());
        }
        else
        {
            HouseClipAudio::Condition(Quiet);
            TestTrue(TEXT("A broken microphone's hum stays a number"), IsClean(Quiet));
        }
    }
    FHouseMicRecorder Broken;
    TArray<float> Speech = MakeSpeech(2.f, 48000, 0.3f);
    for (int32 Index = 0; Index < Speech.Num(); Index += 997) { Speech[Index] = NotNumbers[Index % UE_ARRAY_COUNT(NotNumbers)]; }
    FHouseMicRecorder::Feed(Broken.GetBuffer(), Speech.GetData(), Speech.Num(), 1, 48000);
    TestTrue(TEXT("The meter survives a broken driver"), FMath::IsFinite(Broken.GetLevel()) && Broken.GetLevel() <= 1.f);
    TArray<float> Raw;
    int32 Rate = 0;
    Broken.Take(Raw, Rate);
    TArray<float> Cleaned = HouseClipAudio::Resample(Raw, Rate);
    TestTrue(TEXT("So does the clip"), HouseClipAudio::Condition(Cleaned) && IsClean(Cleaned) && Loudness(Cleaned) > 0.05f);
    TArray<float> Bare = MakeSpeech(1.f, HouseClipTuning::SampleRate, 0.3f);
    Bare[5000] = NotNumber;
    Bare[6000] = Infinite;
    TestTrue(TEXT("Even straight into the limiter"), HouseClipAudio::Condition(Bare) && IsClean(Bare));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseVoicePlaybackTest, "MomsSlipper.Voice.RepeatedPlayback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHouseVoicePlaybackTest::RunTest(const FString& Parameters)
{
    using namespace HouseVoiceTest;
    TArray<float> Speech = MakeSpeech(1.2f, HouseClipTuning::SampleRate, 0.3f);
    HouseClipAudio::Condition(Speech);
    TArray<int16> Unpacked;
    HouseClipAudio::Unpack(HouseClipAudio::Pack(Speech), Speech.Num(), Unpacked);
    const FHouseClipSamplesRef Clip = MakeShared<FHouseClipSamples, ESPMode::ThreadSafe>(MoveTemp(Unpacked));
    const TArray<float> Wanted = Copy(*Clip);
    TStrongObjectPtr<UHouseClipWave> Wave(UHouseClipWave::Create(*GetTransientPackage(), Clip));
    TestEqual(TEXT("The wave is as long as the clip"), Wave->GetDuration(), Clip->GetSeconds());
    TestTrue(TEXT("It stops softly and never pretends to loop"), Wave->bRequiresStopFade && Wave->IsOneShot());

    // What the mixer does with it.
    auto Render = [](ISoundGenerator& Generator, const int32 MaxSamples = MAX_int32)
    {
        TArray<float> Heard;
        float Block[1024];
        while (!Generator.IsFinished() && Heard.Num() < MaxSamples)
        {
            const int32 Written = Generator.GetNextBuffer(Block, UE_ARRAY_COUNT(Block));
            if (Written <= 0) { break; }
            Heard.Append(Block, Written);
        }
        return Heard;
    };
    const FSoundGeneratorInitParams Params{};
    for (int32 Time = 1; Time <= 4; ++Time)
    {
        CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
        const ISoundGeneratorPtr Generator = Wave->CreateSoundGenerator(Params);
        TestTrue(FString::Printf(TEXT("Play %d is the whole clip"), Time), Generator && Render(*Generator) == Wanted);
        TestTrue(TEXT("And then it is over, not silent for ever"), Generator && Generator->IsFinished());
    }
    const ISoundGeneratorPtr First = Wave->CreateSoundGenerator(Params);
    const ISoundGeneratorPtr Second = Wave->CreateSoundGenerator(Params);
    Render(*First, 4000);
    TestTrue(TEXT("Two at once do not steal from each other"), Render(*Second) == Wanted);
    Clip->Wipe();
    TestTrue(TEXT("A wiped clip ends in the middle of a word"), First->IsFinished() && Render(*First).IsEmpty());
    const ISoundGeneratorPtr Late = Wave->CreateSoundGenerator(Params);
    TestTrue(TEXT("And cannot be played again"), Late->IsFinished());
    return true;
}

void HouseVoiceTest::PlayLobby(FAutomationTestBase& Test, UWorld& World, const int64 BytesBefore)
{
    AActor* Foundation = World.SpawnActor<AActor>();
    UBoxComponent* Floor = NewObject<UBoxComponent>(Foundation);
    Foundation->SetRootComponent(Floor);
    Floor->SetRelativeLocation({0, 0, -20});
    Floor->InitBoxExtent({4000, 4000, 20});
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->RegisterComponent();
    World.InitializeActorsForPlay(FURL());
    World.SetBegunPlay(true);
    AHouseGameState* State = World.SpawnActor<AHouseGameState>();
    World.SetGameState(State);
    UHouseVoiceClips* Clips = UHouseVoiceClips::Get(&World);
    UClass* BabyClass = LoadClass<AHouseHider>(nullptr, TEXT("/Game/House/Blueprints/BP_Hider.BP_Hider_C"));
    UClass* MomClass = LoadClass<AHouseSeeker>(nullptr, TEXT("/Game/House/Blueprints/BP_Seeker.BP_Seeker_C"));
    if (!Test.TestTrue(TEXT("The lobby has somewhere to keep clips"), Clips && BabyClass && MomClass)) { return; }

    auto AddPlayer = [&World](const int32 Id, const EHouseRole Role)
    {
        AHousePlayerState* Player = World.SpawnActor<AHousePlayerState>();
        Player->SetPlayerId(Id);
        Player->HouseRole = Role;
        Player->AssignColor();
        return Player;
    };
    AHousePlayerState* Me = AddPlayer(1, EHouseRole::Hider);
    AHousePlayerState* Other = AddPlayer(2, EHouseRole::Seeker);
    AHouseController* Mine = World.SpawnActor<AHouseController>();
    AHouseController* Theirs = World.SpawnActor<AHouseController>();
    for (AHouseController* Controller : {Mine, Theirs})
    {
        if (Controller->PlayerState) { Controller->PlayerState->Destroy(); }
    }
    Mine->PlayerState = Me;
    Theirs->PlayerState = Other;
    Mine->Player = NewObject<ULocalPlayer>(GEngine);
    ON_SCOPE_EXIT { Mine->Player = nullptr; };
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AHouseHider* Kid = World.SpawnActor<AHouseHider>(BabyClass, FVector(0, 0, 60), FRotator::ZeroRotator, Params);
    AHouseSeeker* Mom = World.SpawnActor<AHouseSeeker>(MomClass, FVector(500, 0, 100), FRotator::ZeroRotator, Params);
    Kid->SetPlayerState(Me);
    Mom->SetPlayerState(Other);
    UHouseVoiceComponent& Voice = *Kid->GetVoice();
    UHouseVoiceComponent& MomVoice = *Mom->GetVoice();
    auto Play = [&World](const float Seconds)
    {
        for (float Left = Seconds; Left > 0.f; Left -= 0.05f)
        {
            ++GFrameCounter;
            World.Tick(LEVELTICK_All, 0.05f);
        }
    };

    // Nobody has recorded anything yet.
    const UHouseVoiceBank* Bank = Voice.GetBank();
    if (!Test.TestNotNull(TEXT("There is a voice bank"), Bank)) { return; }
    for (int32 Event = 0; Event < static_cast<int32>(EHouseVoiceEvent::Count); ++Event)
    {
        const FHouseVoiceLine* Line = Bank->Find(static_cast<EHouseVoiceEvent>(Event));
        Test.TestTrue(FString::Printf(TEXT("Event %d has a default sound"), Event), Line && !Line->Sounds.IsEmpty() && !Line->Sounds.Contains(nullptr));
    }
    Test.TestTrue(TEXT("A kid yells without a recording"), Voice.Speak(EHouseVoiceEvent::Kid_PickedUp, 1) &&
        Voice.GetSpeaking() == EHouseVoiceEvent::Kid_PickedUp && !Voice.IsSpeakingClip());
    Test.TestFalse(TEXT("A smaller remark waits its turn"), Voice.Speak(EHouseVoiceEvent::Kid_Bonked, 0));
    Test.TestTrue(TEXT("Crying, which the player asked for, does not"), Voice.Speak(EHouseVoiceEvent::Kid_Cry, 0) && Voice.GetSpeaking() == EHouseVoiceEvent::Kid_Cry);
    const UAudioComponent* Emitter = Voice.GetEmitter();
    Test.TestTrue(TEXT("One mouth each, on the head"), Emitter && Emitter->GetAttachSocketName() == TEXT("head") &&
        Emitter->AttenuationSettings && Emitter->AttenuationSettings->Attenuation.bSpatialize);
    Test.TestTrue(TEXT("Two kids do not sound alike"), HouseVoice::GetKidPitch(1) != HouseVoice::GetKidPitch(2));
    MomVoice.Speak(EHouseVoiceEvent::Mom_Mutter, 0);
    Test.TestTrue(TEXT("Something urgent cuts a mumble short"), MomVoice.Speak(EHouseVoiceEvent::Mom_LegoStep, 0) && MomVoice.GetSpeaking() == EHouseVoiceEvent::Mom_LegoStep);
    MomVoice.Silence();
    Mom->SetVoiceTransmitting(true);
    Play(2.5f);
    Mom->Bark(EHouseVoiceEvent::Mom_Mutter);
    Test.TestFalse(TEXT("No mumbling while the player holds V"), MomVoice.IsSpeaking());
    Mom->Bark(EHouseVoiceEvent::Mom_LegoStep);
    Test.TestTrue(TEXT("Treading on Lego still hurts"), MomVoice.GetSpeaking() == EHouseVoiceEvent::Mom_LegoStep);
    Mom->SetVoiceTransmitting(false);
    MomVoice.Silence();
    Play(2.5f);
    Mom->Bark(EHouseVoiceEvent::Mom_Mutter);
    Test.TestTrue(TEXT("She mumbles to herself"), MomVoice.IsSpeakingCasually());
    Mom->SetVoiceTransmitting(true);
    Test.TestFalse(TEXT("Until the player has something to say"), MomVoice.IsSpeaking());
    Play(2.5f);
    Mom->ChangeHands();
    Mom->Bark(EHouseVoiceEvent::Mom_Mutter);
    Test.TestTrue(TEXT("AI does not go on holding V for whoever played her before"), MomVoice.IsSpeakingCasually());
    MomVoice.Silence();
    Voice.Silence();

    // Recording past the end.
    FHouseMicBuffer* Mic = Clips->StartTestRecording(EHouseVoiceEvent::Kid_Cry);
    const TArray<float> Long = MakeSpeech(6.5f, 48000, 0.3f);
    for (int32 Start = 0; Start < Long.Num() && Clips->IsRecording(); Start += 2400)
    {
        FHouseMicRecorder::Feed(*Mic, &Long[Start], FMath::Min(2400, Long.Num() - Start), 1, 48000);
        Play(0.05f);
    }
    Test.TestFalse(TEXT("The recorder stops by itself"), Clips->IsRecording());
    const FHouseVoiceClip* Clip = Clips->FindMine(EHouseVoiceEvent::Kid_Cry);
    if (!Test.TestNotNull(TEXT("The clip is there"), Clip)) { return; }
    Test.TestTrue(TEXT("Five seconds at the very most"), Clip->Samples->GetSeconds() <= 5.f && Clip->Samples->GetSeconds() > 4.8f);
    Test.TestTrue(TEXT("Safe to listen to"), Peak(*Clip->Samples) <= HighestSample);
    const int64 HeldBefore = Clips->GetHeldBytes();
    Test.TestTrue(TEXT("It is counted"), Clips->GetHeldBytes() > 190000 && FHouseClipSamples::GetLiveBytes() > BytesBefore + 150000);
    Clips->Preview(EHouseVoiceEvent::Kid_Cry);
    Test.TestTrue(TEXT("It can be heard before anybody else does"), Clips->IsPreviewing(EHouseVoiceEvent::Kid_Cry));
    Clips->Preview(EHouseVoiceEvent::Kid_Cry);
    Test.TestFalse(TEXT("And stopped"), Clips->IsPreviewing(EHouseVoiceEvent::Kid_Cry));

    // One thing at a time.
    Mine->SetPawn(Kid);
    Clips->Preview(EHouseVoiceEvent::Kid_Cry);
    Mic = Clips->StartTestRecording(EHouseVoiceEvent::Kid_Fart);
    Test.TestFalse(TEXT("Recording stops the preview"), Clips->IsPreviewing(EHouseVoiceEvent::Kid_Cry));
    Mine->StartVoice();
    Kid->Bark(EHouseVoiceEvent::Kid_Bonked);
    Test.TestTrue(TEXT("V does nothing while a clip is being recorded"), Voice.IsSpeakingCasually());
    Voice.Silence();
    FHouseMicRecorder::Feed(*Mic, Long.GetData(), 48000, 1, 48000);
    Play(0.05f);
    Test.TestTrue(TEXT("A second in"), Clips->IsRecording());
    Mic->LastFedAt -= 2.0;
    Play(0.05f);
    Test.TestTrue(TEXT("Pulling out the headset ends it, and says so"), !Clips->IsRecording() && !Clips->GetNotice().IsEmpty() && !Clips->FindMine(EHouseVoiceEvent::Kid_Fart));
    Mic = Clips->StartTestRecording(EHouseVoiceEvent::Kid_Fart);
    Mic->LastFedAt -= 2.0;
    Play(0.05f);
    Test.TestTrue(TEXT("A slow headset gets time to start"), Clips->IsRecording());
    Mic->LastFedAt -= 3.0;
    Play(0.05f);
    Test.TestTrue(TEXT("But not for ever"), !Clips->IsRecording() && Clips->GetHeldBytes() == HeldBefore);
    for (int32 Time = 0; Time < 50; ++Time)
    {
        FHouseMicRecorder::Feed(*Clips->StartTestRecording(static_cast<EHouseVoiceEvent>(Time % HouseVoice::SlotCount)), Long.GetData(), 4800, 1, 48000);
        if (Time % 3) { Clips->CancelRecording(); }
    }
    Clips->CancelRecording();
    Test.TestEqual(TEXT("Starting and cancelling leaves nothing behind"), Clips->GetHeldBytes(), HeldBefore);

    // Playing it, over and over, while the garbage collector looks for something to take.
    for (int32 Time = 0; Time < 4; ++Time)
    {
        Test.TestTrue(FString::Printf(TEXT("Cry %d is still the player's own"), Time + 1), Voice.Speak(EHouseVoiceEvent::Kid_Cry, 0) && Voice.IsSpeakingClip());
        CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
        const UHouseClipWave* Playing = Cast<UHouseClipWave>(Emitter->Sound);
        Test.TestTrue(TEXT("And still in memory"), IsValid(Playing) && Playing->GetDuration() == Clip->Samples->GetSeconds());
        Play(Clip->Samples->GetSeconds() + 0.1f);
        Test.TestFalse(TEXT("It ends by itself"), Voice.IsSpeaking());
    }
    Test.TestTrue(TEXT("The kid cries with the player's own voice"), Voice.Speak(EHouseVoiceEvent::Kid_Cry, 0) && Voice.IsSpeakingClip());
    Test.TestEqual(TEXT("At its own pitch"), Emitter->PitchMultiplier, 1.f);
    float Widest = 0.f;
    for (int32 Frame = 0; Frame < 8; ++Frame)
    {
        Play(0.05f);
        Widest = FMath::Max(Widest, Kid->GetMouthLevel());
    }
    Test.TestTrue(FString::Printf(TEXT("The head bobs along (%.2f)"), Widest), Widest > 0.3f);
    Test.TestEqual(TEXT("Nobody takes it for the microphone"), Kid->GetVoiceLevel(), 0.f);
    Test.TestFalse(TEXT("Out in the open it is clear"), static_cast<bool>(Emitter->bEnableLowPassFilter));
    Voice.ApplySpace(EHouseVoice::Muffled);
    Test.TestTrue(TEXT("In a closet it is muffled"), Emitter->bEnableLowPassFilter && Emitter->VolumeMultiplier < 0.7f);
    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::Off;
    Play(0.05f);
    Test.TestFalse(TEXT("Switching clips off cuts it short"), Voice.IsSpeaking());
    Test.TestTrue(TEXT("And brings the default back"), Voice.Speak(EHouseVoiceEvent::Kid_Cry, 0) && !Voice.IsSpeakingClip());
    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::Friends;
    Test.TestTrue(TEXT("Friends only still plays my own"), Voice.HasClip(EHouseVoiceEvent::Kid_Cry));
    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::All;

    // Somebody else's clips, piece by piece, as the server sees them.
    TArray<float> Speech = MakeSpeech(2.f, 16000, 0.2f);
    HouseClipAudio::Condition(Speech);
    const TArray<uint8> Packed = HouseClipAudio::Pack(Speech);
    auto Send = [&](const EHouseVoiceEvent Slot, const int32 Offset)
    {
        FHouseClipChunk Chunk;
        Chunk.PlayerId = Me->GetPlayerId(); // A lie.
        Chunk.Slot = Slot;
        Chunk.Serial = 1;
        Chunk.NumSamples = Speech.Num();
        Chunk.Offset = Offset;
        Chunk.Bytes.Append(Packed.GetData() + Offset, FMath::Min(HouseClipSync::ChunkBytes, Packed.Num() - Offset));
        Clips->ServerReceive(*Theirs, Chunk);
    };
    auto SendAll = [&](const EHouseVoiceEvent Slot)
    {
        for (int32 Offset = 0; Offset < Packed.Num(); Offset += HouseClipSync::ChunkBytes) { Send(Slot, Offset); }
    };
    Send(EHouseVoiceEvent::Mom_LegoStep, HouseClipSync::ChunkBytes);
    Test.TestNull(TEXT("A piece without a beginning is nothing"), Clips->Find(2, EHouseVoiceEvent::Mom_LegoStep));
    SendAll(EHouseVoiceEvent::Mom_LegoStep);
    Test.TestNotNull(TEXT("All the pieces make a clip"), Clips->Find(2, EHouseVoiceEvent::Mom_LegoStep));
    Test.TestNull(TEXT("Filed under whoever sent it"), Clips->Find(1, EHouseVoiceEvent::Mom_LegoStep));
    Test.TestTrue(TEXT("Mom uses it for Lego"), MomVoice.Speak(EHouseVoiceEvent::Mom_LegoStep, 0) && MomVoice.IsSpeakingClip());
    Test.TestTrue(TEXT("And for stink clouds"), MomVoice.HasClip(EHouseVoiceEvent::Mom_Stink));
    Clips->SetMuted(2, true);
    Play(0.05f);
    Test.TestFalse(TEXT("Muting a player cuts their clip short"), MomVoice.IsSpeaking());
    Test.TestTrue(TEXT("Their default voice is still there"), MomVoice.Speak(EHouseVoiceEvent::Mom_LegoStep, 0) && !MomVoice.IsSpeakingClip());
    Clips->SetMuted(2, false);
    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::Friends;
    Test.TestFalse(TEXT("Friends only leaves strangers out"), MomVoice.HasClip(EHouseVoiceEvent::Mom_LegoStep));
    FHouseSocialSettings::Get().ClipFilter = EHouseClipFilter::All;
    Test.TestTrue(TEXT("Nothing was refused so far"), Clips->GetNotice().IsEmpty() || Clips->CountClips(2) == 1);
    for (int32 Round = 0; Round < 30; ++Round) { SendAll(EHouseVoiceEvent::Mom_CatchKid); }
    Test.TestFalse(TEXT("Sending without end is turned away"), Clips->GetNotice().IsEmpty());
    Test.TestTrue(TEXT("And costs no more memory"), Clips->CountClips(2) <= 2);

    // Gone.
    Clips->ClearMine(EHouseVoiceEvent::Kid_Cry);
    Test.TestTrue(TEXT("Clearing a clip brings the default back"), !Clips->FindMine(EHouseVoiceEvent::Kid_Cry) && !Voice.HasClip(EHouseVoiceEvent::Kid_Cry));
    Play(2.f);
    Send(EHouseVoiceEvent::Mom_SlipperBonk, 0);
    Test.TestTrue(TEXT("Half a clip is held while the rest is on its way"), Clips->GetHeldBytes() > 0);
    Mom->SetPlayerState(nullptr);
    Other->Destroy();
    Test.TestEqual(TEXT("Whoever leaves takes every byte along"), Clips->GetHeldBytes(), static_cast<int64>(0));
    TArray<float> Again = MakeSpeech(1.f, 48000, 0.2f);
    Test.TestTrue(TEXT("Another recording"), Clips->KeepRecording(EHouseVoiceEvent::Kid_Fart, Again, 48000) && Again.IsEmpty());
    Clips->StartTestRecording(EHouseVoiceEvent::Kid_Jailbreak);
    State->Round.Phase = EHousePhase::Glance;
    Play(0.05f);
    Test.TestFalse(TEXT("The round starts and the microphone closes"), Clips->IsRecording());
    Test.TestNotNull(TEXT("Clips last from round to round"), Clips->FindMine(EHouseVoiceEvent::Kid_Fart));
    Test.TestTrue(TEXT("Somebody is in the middle of playing it"), Voice.Speak(EHouseVoiceEvent::Kid_Fart, 0));
    Clips->Close();
    Test.TestEqual(TEXT("Leaving wipes everything"), Clips->GetHeldBytes(), static_cast<int64>(0));
    Test.TestEqual(TEXT("In the whole process"), FHouseClipSamples::GetLiveBytes(), BytesBefore);
    Again = MakeSpeech(1.f, 48000, 0.2f);
    Test.TestFalse(TEXT("And takes nothing more"), Clips->KeepRecording(EHouseVoiceEvent::Kid_Fart, Again, 48000));
}

#endif
