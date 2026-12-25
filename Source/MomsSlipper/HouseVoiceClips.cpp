#include "HouseVoiceClips.h"
#include "Algo/Count.h"
#include "Components/AudioComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "HouseAudioSettings.h"
#include "HouseController.h"
#include "HouseGameInstance.h"
#include "HouseGameState.h"
#include "HousePlayerState.h"
#include "HouseSocialSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"

bool FHouseClipChunk::NetSerialize(FArchive& Ar, UPackageMap*, bool& bOutSuccess)
{
    uint8 SlotByte = static_cast<uint8>(Slot);
    uint32 Total = NumSamples;
    uint32 Start = Offset;
    uint32 Length = Bytes.Num();
    Ar << PlayerId << SlotByte << Serial;
    Ar.SerializeIntPacked(Total);
    Ar.SerializeIntPacked(Start);
    Ar.SerializeIntPacked(Length);
    if (Ar.IsLoading())
    {
        if (Ar.IsError() || SlotByte >= HouseVoice::SlotCount || Total > HouseClipTuning::MaxSamples || Start > HouseClipTuning::MaxPackedBytes ||
            Length > HouseClipSync::ChunkBytes)
        {
            Ar.SetError();
            bOutSuccess = false;
            return true;
        }
        Slot = static_cast<EHouseVoiceEvent>(SlotByte);
        NumSamples = Total;
        Offset = Start;
        Bytes.SetNumUninitialized(Length);
    }
    Ar.Serialize(Bytes.GetData(), Length);
    bOutSuccess = !Ar.IsError();
    return true;
}

UHouseVoiceClips* UHouseVoiceClips::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UHouseVoiceClips>() : nullptr;
}

void UHouseVoiceClips::Deinitialize()
{
    Close();
    Super::Deinitialize();
}

TStatId UHouseVoiceClips::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UHouseVoiceClips, STATGROUP_Tickables);
}

bool UHouseVoiceClips::IsServer() const
{
    return GetWorld()->GetNetMode() != NM_Client;
}

double UHouseVoiceClips::GetNow() const
{
    return GetWorld()->GetRealTimeSeconds();
}

bool UHouseVoiceClips::IsInLobby() const
{
    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    return State && State->Round.Phase == EHousePhase::Lobby;
}

AHouseController* UHouseVoiceClips::GetLocalController() const
{
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (AHouseController* Player = Cast<AHouseController>(It->Get()); Player && Player->IsLocalController())
        {
            return Player;
        }
    }
    return nullptr;
}

int32 UHouseVoiceClips::GetLocalPlayerId() const
{
    const AHouseController* Player = GetLocalController();
    return Player && Player->PlayerState ? Player->PlayerState->GetPlayerId() : INDEX_NONE;
}

void UHouseVoiceClips::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const bool bInLobby = IsInLobby();
    if (IsRecording())
    {
        if (!bInLobby)
        {
            CancelRecording();
        }
        else if (Recorder->IsFull())
        {
            StopRecording();
        }
        else if (Recorder->IsStalled())
        {
            CancelRecording();
            Notice = FText::FromString(TEXT("The microphone stopped working. Nothing was kept."));
        }
    }
    if (PreviewAudio && (!bInLobby || GetNow() >= PreviewEndsAt))
    {
        StopPreview();
    }
    if (IsServer())
    {
        Listeners.RemoveAllSwap([](const FOutbox& Listener) { return !Listener.To.IsValid(); });
        for (FOutbox& Listener : Listeners) { Pump(Listener, false); }
    }
    else if (!ToServer.Queue.IsEmpty())
    {
        ToServer.To = GetLocalController();
        Pump(ToServer, true);
    }
}

bool UHouseVoiceClips::StartRecording(const EHouseVoiceEvent Slot)
{
    if (bClosed || !HouseVoice::IsSlot(Slot) || !IsInLobby() || GetLocalPlayerId() == INDEX_NONE)
    {
        return false;
    }
    BeginRecording(Slot);
    if (!Recorder->Open())
    {
        CancelRecording();
        Notice = FText::FromString(TEXT("No microphone found. Check the sound and privacy settings in Windows."));
        return false;
    }
    return true;
}

void UHouseVoiceClips::BeginRecording(const EHouseVoiceEvent Slot)
{
    CancelRecording();
    StopPreview();
    // What goes into a clip does not go out over proximity voice as well.
    if (AHouseController* Player = GetLocalController()) { Player->StopVoice(); }
    Notice = FText::GetEmpty();
    Recorder = MakeShared<FHouseMicRecorder>();
    RecordingSlot = Slot;
}

#if WITH_DEV_AUTOMATION_TESTS
FHouseMicBuffer* UHouseVoiceClips::StartTestRecording(const EHouseVoiceEvent Slot)
{
    BeginRecording(Slot);
    return &Recorder->GetBuffer();
}
#endif

void UHouseVoiceClips::StopRecording()
{
    if (!IsRecording())
    {
        return;
    }
    const EHouseVoiceEvent Slot = RecordingSlot;
    TArray<float> Raw;
    int32 Rate = 0;
    Recorder->Take(Raw, Rate);
    CancelRecording();
    if (!KeepRecording(Slot, Raw, Rate))
    {
        Notice = FText::FromString(TEXT("Nothing to hear in that one. Try again, closer to the microphone."));
    }
}

void UHouseVoiceClips::CancelRecording()
{
    Recorder.Reset();
    RecordingSlot = EHouseVoiceEvent::Count;
}

float UHouseVoiceClips::GetRecordedSeconds() const
{
    return Recorder ? FMath::Min(Recorder->GetSeconds(), HouseClipTuning::MaxSeconds) : 0.f;
}

float UHouseVoiceClips::GetMicLevel() const
{
    return Recorder ? Recorder->GetLevel() : 0.f;
}

bool UHouseVoiceClips::KeepRecording(const EHouseVoiceEvent Slot, TArray<float>& Raw, const int32 Rate)
{
    const int32 Me = GetLocalPlayerId();
    TArray<float> Samples = HouseClipAudio::Resample(Raw, Rate);
    HouseClipAudio::Wipe(Raw);
    const bool bHeard = !bClosed && HouseVoice::IsSlot(Slot) && Me != INDEX_NONE && HouseClipAudio::Condition(Samples);
    if (bHeard)
    {
        // Stored from the packed bytes, so a preview is exactly what the others will hear.
        const FSendItem Item{Me, Slot, ++LastSerial};
        Store(Item, HouseClipAudio::Pack(Samples), Samples.Num());
        if (IsServer())
        {
            Broadcast(Item);
        }
        else
        {
            auto IsOlder = [Slot](const FSendItem& Old) { return Old.Slot == Slot; };
            if (!ToServer.Queue.IsEmpty() && IsOlder(ToServer.Queue[0])) { ToServer.Offset = 0; }
            ToServer.Queue.RemoveAll(IsOlder);
            ToServer.Queue.Add(Item);
        }
    }
    HouseClipAudio::Wipe(Samples);
    return bHeard;
}

void UHouseVoiceClips::Preview(const EHouseVoiceEvent Slot)
{
    const bool bStop = IsPreviewing(Slot);
    StopPreview();
    if (bStop || IsRecording())
    {
        return;
    }
    USoundBase* Sound = nullptr;
    if (const FHouseVoiceClip* Clip = FindMine(Slot))
    {
        Sound = UHouseClipWave::Create(*this, Clip->Samples.ToSharedRef());
    }
    else if (const UHouseVoiceBank* Bank = GetDefault<UHouseVoiceComponent>()->GetBank())
    {
        const FHouseVoiceLine* Line = Bank->Find(Slot);
        Sound = Line && !Line->Sounds.IsEmpty() ? Line->Sounds[FMath::RandHelper(Line->Sounds.Num())].Get() : nullptr;
    }
    if (!Sound)
    {
        return;
    }
    PreviewSlot = Slot;
    PreviewEndsAt = GetNow() + Sound->GetDuration();
    PreviewAudio = UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
    if (PreviewAudio)
    {
        PreviewAudio->SoundClassOverride = HouseAudio::GetVoicesClass();
        PreviewAudio->Play();
    }
}

bool UHouseVoiceClips::IsPreviewing(const EHouseVoiceEvent Slot) const
{
    return PreviewSlot == Slot && Slot != EHouseVoiceEvent::Count && GetNow() < PreviewEndsAt;
}

void UHouseVoiceClips::StopPreview()
{
    if (PreviewAudio)
    {
        PreviewAudio->Stop();
        PreviewAudio->DestroyComponent();
        PreviewAudio = nullptr;
    }
    PreviewSlot = EHouseVoiceEvent::Count;
}

const FHouseVoiceClip* UHouseVoiceClips::Find(const int32 PlayerId, const EHouseVoiceEvent Slot) const
{
    return PlayerId == INDEX_NONE ? nullptr
        : Clips.FindByPredicate([PlayerId, Slot](const FHouseVoiceClip& Clip) { return Clip.PlayerId == PlayerId && Clip.Slot == Slot; });
}

const FHouseVoiceClip* UHouseVoiceClips::FindMine(const EHouseVoiceEvent Slot) const
{
    return Find(GetLocalPlayerId(), Slot);
}

int32 UHouseVoiceClips::CountClips(const int32 PlayerId) const
{
    return static_cast<int32>(Algo::CountIf(Clips, [PlayerId](const FHouseVoiceClip& Clip) { return Clip.PlayerId == PlayerId; }));
}

int32 UHouseVoiceClips::CountMine() const
{
    return CountClips(GetLocalPlayerId());
}

bool UHouseVoiceClips::IsSending() const
{
    const int32 Me = GetLocalPlayerId();
    return !ToServer.Queue.IsEmpty() || Listeners.ContainsByPredicate([Me](const FOutbox& Listener)
    {
        return Listener.Queue.ContainsByPredicate([Me](const FSendItem& Item) { return Item.PlayerId == Me; });
    });
}

FHouseClipSamplesPtr UHouseVoiceClips::FindAudible(const APlayerState* Speaker, const EHouseVoiceEvent Slot) const
{
    const EHouseClipFilter Filter = FHouseSocialSettings::Get().ClipFilter;
    const FHouseVoiceClip* Clip = Speaker && Filter != EHouseClipFilter::Off ? Find(Speaker->GetPlayerId(), Slot) : nullptr;
    if (!Clip || IsMuted(Clip->PlayerId) ||
        (Filter == EHouseClipFilter::Friends && Clip->PlayerId != GetLocalPlayerId() && !UHouseGameInstance::IsFriend(Speaker->GetUniqueId())))
    {
        return nullptr;
    }
    return Clip->Samples;
}

void UHouseVoiceClips::SetMuted(const int32 PlayerId, const bool bMuted)
{
    if (bMuted) { Muted.Add(PlayerId); }
    else { Muted.Remove(PlayerId); }
}

void UHouseVoiceClips::ClearMine(const EHouseVoiceEvent Slot)
{
    if (RecordingSlot == Slot) { CancelRecording(); }
    if (PreviewSlot == Slot) { StopPreview(); }
    const int32 Me = GetLocalPlayerId();
    if (!Find(Me, Slot))
    {
        return;
    }
    // It is only found under the local player's id, so there is one.
    AHouseController& Player = *GetLocalController();
    if (IsServer())
    {
        // Erases it too, and has to see it first to know that the others must be told.
        ServerClear(Player, Slot);
        return;
    }
    Erase(Me, Slot);
    Player.ServerClearVoiceClip(Slot);
}

void UHouseVoiceClips::ClearAllMine()
{
    for (int32 Slot = 0; Slot < HouseVoice::SlotCount; ++Slot)
    {
        ClearMine(static_cast<EHouseVoiceEvent>(Slot));
    }
}

void UHouseVoiceClips::WipeClip(FHouseVoiceClip& Clip)
{
    HouseClipAudio::Wipe(Clip.Packed);
    if (Clip.Samples)
    {
        // Whoever is playing it right now goes quiet at once.
        Clip.Samples->Wipe();
        Clip.Samples.Reset();
    }
}

bool UHouseVoiceClips::Store(const FSendItem& Item, TArray<uint8>&& Packed, const int32 NumSamples)
{
    TArray<int16> Samples;
    if (bClosed || !HouseClipAudio::Unpack(Packed, NumSamples, Samples))
    {
        HouseClipAudio::Wipe(Packed);
        return false;
    }
    FHouseVoiceClip* Clip = const_cast<FHouseVoiceClip*>(Find(Item.PlayerId, Item.Slot));
    if (Clip) { WipeClip(*Clip); }
    else { Clip = &Clips.AddDefaulted_GetRef(); }
    Clip->PlayerId = Item.PlayerId;
    Clip->Slot = Item.Slot;
    Clip->Serial = Item.Serial;
    Clip->Samples = MakeShared<FHouseClipSamples, ESPMode::ThreadSafe>(MoveTemp(Samples));
    if (IsServer() || Item.PlayerId == GetLocalPlayerId()) { Clip->Packed = MoveTemp(Packed); }
    else { HouseClipAudio::Wipe(Packed); }
    return true;
}

void UHouseVoiceClips::Erase(const int32 PlayerId, const EHouseVoiceEvent Slot)
{
    auto IsIt = [PlayerId, Slot](const auto& Item) { return Item.PlayerId == PlayerId && (Slot == EHouseVoiceEvent::Count || Item.Slot == Slot); };
    for (int32 Index = Clips.Num() - 1; Index >= 0; --Index)
    {
        if (IsIt(Clips[Index]))
        {
            WipeClip(Clips[Index]);
            Clips.RemoveAtSwap(Index);
        }
    }
    auto Unqueue = [&IsIt](FOutbox& Outbox)
    {
        if (!Outbox.Queue.IsEmpty() && IsIt(Outbox.Queue[0])) { Outbox.Offset = 0; }
        Outbox.Queue.RemoveAll(IsIt);
    };
    for (FOutbox& Listener : Listeners) { Unqueue(Listener); }
    Unqueue(ToServer);
    if (IsIt(FromServer.Partial)) { DropPartial(FromServer); }
    if (FInbox* Inbox = Inboxes.Find(PlayerId); Inbox && IsIt(Inbox->Partial)) { DropPartial(*Inbox); }
}

void UHouseVoiceClips::DropPartial(FInbox& Inbox)
{
    HouseClipAudio::Wipe(Inbox.Partial.Bytes);
    Inbox.Partial = FHouseClipChunk();
}

UHouseVoiceClips::EAssembled UHouseVoiceClips::Assemble(FInbox& Inbox, FHouseClipChunk& Chunk)
{
    FHouseClipChunk& Partial = Inbox.Partial;
    const int32 PackedBytes = (Chunk.NumSamples + 1) / 2;
    bool bFits = HouseVoice::IsSlot(Chunk.Slot) && Chunk.NumSamples >= HouseClipTuning::MinSamples && Chunk.NumSamples <= HouseClipTuning::MaxSamples &&
        !Chunk.Bytes.IsEmpty() && Chunk.Bytes.Num() <= HouseClipSync::ChunkBytes && Chunk.Offset >= 0 && Chunk.Offset + Chunk.Bytes.Num() <= PackedBytes;
    if (bFits && Chunk.Offset == 0)
    {
        DropPartial(Inbox);
        Partial.PlayerId = Chunk.PlayerId;
        Partial.Slot = Chunk.Slot;
        Partial.Serial = Chunk.Serial;
        Partial.NumSamples = Chunk.NumSamples;
        Partial.Bytes.Reserve(PackedBytes);
    }
    bFits = bFits && Partial.PlayerId == Chunk.PlayerId && Partial.Slot == Chunk.Slot && Partial.Serial == Chunk.Serial &&
        Partial.NumSamples == Chunk.NumSamples && Partial.Bytes.Num() == Chunk.Offset;
    if (bFits) { Partial.Bytes.Append(Chunk.Bytes); }
    else { DropPartial(Inbox); }
    HouseClipAudio::Wipe(Chunk.Bytes);
    return !bFits ? EAssembled::Refused : Partial.Bytes.Num() == PackedBytes ? EAssembled::Done : EAssembled::More;
}

void UHouseVoiceClips::ServerReceive(AHouseController& From, FHouseClipChunk& Chunk)
{
    if (bClosed || !IsServer() || !From.PlayerState)
    {
        return;
    }
    Chunk.PlayerId = From.PlayerState->GetPlayerId();
    const EHouseVoiceEvent Slot = Chunk.Slot;
    FInbox& Inbox = Inboxes.FindOrAdd(Chunk.PlayerId);
    // Tell the sender once per clip, not for every piece that still follows.
    const bool bTell = Chunk.Offset == 0 || !Inbox.Partial.Bytes.IsEmpty();
    const double Now = GetNow();
    Inbox.Budget = FMath::Min(HouseClipSync::BudgetBytes, Inbox.Budget + (Now - Inbox.BudgetAt) * HouseClipSync::BudgetBytesPerSecond);
    Inbox.BudgetAt = Now;
    EAssembled Result = EAssembled::Refused;
    if (Inbox.Budget >= Chunk.Bytes.Num())
    {
        Inbox.Budget -= Chunk.Bytes.Num();
        Result = Assemble(Inbox, Chunk);
    }
    else
    {
        DropPartial(Inbox);
        HouseClipAudio::Wipe(Chunk.Bytes);
    }
    if (Result == EAssembled::Done)
    {
        const FSendItem Item{Inbox.Partial.PlayerId, Inbox.Partial.Slot, Inbox.Partial.Serial};
        if (Store(Item, MoveTemp(Inbox.Partial.Bytes), Inbox.Partial.NumSamples)) { Broadcast(Item); }
        else { Result = EAssembled::Refused; }
        DropPartial(Inbox);
    }
    if (Result == EAssembled::Refused && bTell)
    {
        From.ClientVoiceClipRefused(Slot);
    }
}

void UHouseVoiceClips::ServerClear(AHouseController& From, const EHouseVoiceEvent Slot)
{
    if (!IsServer() || !From.PlayerState || !HouseVoice::IsSlot(Slot))
    {
        return;
    }
    const int32 PlayerId = From.PlayerState->GetPlayerId();
    const bool bKnown = Find(PlayerId, Slot) != nullptr;
    Erase(PlayerId, Slot);
    if (!bKnown)
    {
        // Nobody else has heard of it. Passing this on would let one client fill everybody's connection.
        return;
    }
    for (const FOutbox& Listener : Listeners)
    {
        if (AHouseController* To = Listener.To.Get(); To && To != &From) { To->ClientClearVoiceClip(PlayerId, Slot); }
    }
}

void UHouseVoiceClips::Broadcast(const FSendItem& Item)
{
    for (FOutbox& Listener : Listeners)
    {
        const AHouseController* To = Listener.To.Get();
        if (!To || !To->PlayerState || To->PlayerState->GetPlayerId() == Item.PlayerId)
        {
            continue;
        }
        auto IsOlder = [&Item](const FSendItem& Old) { return Old.PlayerId == Item.PlayerId && Old.Slot == Item.Slot; };
        if (!Listener.Queue.IsEmpty() && IsOlder(Listener.Queue[0])) { Listener.Offset = 0; }
        Listener.Queue.RemoveAll(IsOlder);
        Listener.Queue.Add(Item);
    }
}

void UHouseVoiceClips::AddListener(AHouseController& Player)
{
    if (!IsServer() || Player.IsLocalController() || Listeners.ContainsByPredicate([&Player](const FOutbox& Known) { return Known.To == &Player; }))
    {
        return;
    }
    FOutbox& Listener = Listeners.AddDefaulted_GetRef();
    Listener.To = &Player;
    for (const FHouseVoiceClip& Clip : Clips)
    {
        Listener.Queue.Add({Clip.PlayerId, Clip.Slot, Clip.Serial});
    }
}

void UHouseVoiceClips::Pump(FOutbox& Outbox, const bool bToServer)
{
    AHouseController* Player = Outbox.To.Get();
    const double Now = GetNow();
    if (!Player || Outbox.Queue.IsEmpty() || Now < Outbox.NextAt)
    {
        return;
    }
    UNetConnection* Connection = Player->GetNetConnection();
    const UActorChannel* Channel = Connection ? Connection->FindActorChannelRef(Player) : nullptr;
    if (!Channel || Channel->NumOutRec > HouseClipSync::MaxBacklog)
    {
        return;
    }
    const FSendItem Item = Outbox.Queue[0];
    const FHouseVoiceClip* Clip = Find(Item.PlayerId, Item.Slot);
    if (!Clip || Clip->Serial != Item.Serial)
    {
        Outbox.Queue.RemoveAt(0);
        Outbox.Offset = 0;
        return;
    }
    FHouseClipChunk Chunk;
    Chunk.PlayerId = Item.PlayerId;
    Chunk.Slot = Item.Slot;
    Chunk.Serial = Item.Serial;
    Chunk.NumSamples = Clip->Samples->Num();
    Chunk.Offset = Outbox.Offset;
    const int32 Length = FMath::Min(HouseClipSync::ChunkBytes, Clip->Packed.Num() - Outbox.Offset);
    Chunk.Bytes.Append(Clip->Packed.GetData() + Outbox.Offset, Length);
    if (bToServer) { Player->ServerSendVoiceClip(Chunk); }
    else { Player->ClientSendVoiceClip(Chunk); }
    HouseClipAudio::Wipe(Chunk.Bytes);

    const AHouseGameState* State = GetWorld()->GetGameState<AHouseGameState>();
    const bool bInRound = State && (State->Round.Phase == EHousePhase::Chaos || State->Round.Phase == EHousePhase::Hunt);
    Outbox.NextAt = Now + (bInRound ? HouseClipSync::ChunkSecondsInRound : HouseClipSync::ChunkSeconds);
    Outbox.Offset += Length;
    if (Outbox.Offset >= Clip->Packed.Num())
    {
        Outbox.Queue.RemoveAt(0);
        Outbox.Offset = 0;
        if (bToServer) { Outbox.NextAt = Now + HouseClipSync::UploadCooldownSeconds; }
    }
}

void UHouseVoiceClips::ClientReceive(FHouseClipChunk& Chunk)
{
    if (!bClosed && Assemble(FromServer, Chunk) == EAssembled::Done)
    {
        FHouseClipChunk& Whole = FromServer.Partial;
        Store({Whole.PlayerId, Whole.Slot, Whole.Serial}, MoveTemp(Whole.Bytes), Whole.NumSamples);
        DropPartial(FromServer);
    }
}

void UHouseVoiceClips::ClientClear(const int32 PlayerId, const EHouseVoiceEvent Slot)
{
    if (Slot == EHouseVoiceEvent::Count) { Forget(PlayerId); }
    else { Erase(PlayerId, Slot); }
}

void UHouseVoiceClips::ClientRefused(const EHouseVoiceEvent Slot)
{
    if (!ToServer.Queue.IsEmpty() && ToServer.Queue[0].Slot == Slot)
    {
        ToServer.Queue.RemoveAt(0);
        ToServer.Offset = 0;
    }
    Notice = FText::FromString(TEXT("That clip did not reach the others. Wait a moment and record it again."));
}

void UHouseVoiceClips::Forget(const int32 PlayerId)
{
    const bool bKnown = CountClips(PlayerId) > 0;
    Erase(PlayerId, EHouseVoiceEvent::Count);
    Inboxes.Remove(PlayerId);
    Muted.Remove(PlayerId);
    if (bKnown && IsServer())
    {
        // Arrives after any piece of theirs that is already under way, so nobody is left holding half a clip.
        for (const FOutbox& Listener : Listeners)
        {
            AHouseController* To = Listener.To.Get();
            if (To && To->PlayerState && To->PlayerState->GetPlayerId() != PlayerId) { To->ClientClearVoiceClip(PlayerId, EHouseVoiceEvent::Count); }
        }
    }
}

void UHouseVoiceClips::Close()
{
    bClosed = true;
    CancelRecording();
    StopPreview();
    for (FHouseVoiceClip& Clip : Clips) { WipeClip(Clip); }
    for (TPair<int32, FInbox>& Inbox : Inboxes) { DropPartial(Inbox.Value); }
    DropPartial(FromServer);
    Clips.Empty();
    Inboxes.Empty();
    Listeners.Empty();
    ToServer = FOutbox();
    Muted.Empty();
    Notice = FText::GetEmpty();
}

int64 UHouseVoiceClips::GetHeldBytes() const
{
    int64 Bytes = FromServer.Partial.Bytes.Num() + (Recorder ? Recorder->GetHeldBytes() : 0);
    for (const FHouseVoiceClip& Clip : Clips) { Bytes += Clip.Packed.Num() + Clip.Samples->Num() * sizeof(int16); }
    for (const TPair<int32, FInbox>& Inbox : Inboxes) { Bytes += Inbox.Value.Partial.Bytes.Num(); }
    return Bytes;
}
