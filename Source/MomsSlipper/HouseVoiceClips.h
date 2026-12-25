#pragma once

#include "HouseVoice.h"
#include "Subsystems/WorldSubsystem.h"
#include "HouseVoiceClips.generated.h"

class AHouseController;
class APlayerState;
class FHouseMicStream;
class UAudioComponent;

namespace HouseClipSync
{
    inline constexpr int32 ChunkBytes = 8 * 1024;
    /** One chunk per listener this often; slower once the round is on, so a clip never competes with a chase. */
    inline constexpr double ChunkSeconds = 0.25;
    inline constexpr double ChunkSecondsInRound = 0.75;
    /** Between two of one player's uploads. */
    inline constexpr double UploadCooldownSeconds = 1.5;
    /** What the server takes from one player: a burst of five clips, then no faster than an honest client sends. */
    inline constexpr double BudgetBytes = 5.0 * HouseClipTuning::MaxPackedBytes;
    inline constexpr double BudgetBytesPerSecond = ChunkBytes / ChunkSeconds;
    /** Unacknowledged packets at which a chunk waits. The channel breaks the connection at 512. */
    inline constexpr int32 MaxBacklog = 48;
}

/** A piece of one clip. Written to the network by hand, so the length is checked before any memory is set aside for it. */
USTRUCT()
struct FHouseClipChunk
{
    GENERATED_BODY()

    /** Whose voice. The server fills this in itself and never believes the sender. */
    UPROPERTY()
    int32 PlayerId = INDEX_NONE;

    UPROPERTY()
    EHouseVoiceEvent Slot = EHouseVoiceEvent::Count;

    /** Goes up with every recording, so pieces of an older one are never mixed in. */
    UPROPERTY()
    uint16 Serial = 0;

    UPROPERTY()
    int32 NumSamples = 0;

    UPROPERTY()
    int32 Offset = 0;

    UPROPERTY()
    TArray<uint8> Bytes;

    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess);
};

template <>
struct TStructOpsTypeTraits<FHouseClipChunk> : public TStructOpsTypeTraitsBase2<FHouseClipChunk>
{
    enum { WithNetSerializer = true };
};

struct FHouseVoiceClip
{
    int32 PlayerId = INDEX_NONE;
    EHouseVoiceEvent Slot = EHouseVoiceEvent::Count;
    uint16 Serial = 0;
    /** Kept by the server for whoever joins later, and by the owner for sending. */
    TArray<uint8> Packed;
    FHouseClipSamplesPtr Samples;
};

struct FHouseMicBuffer
{
    ~FHouseMicBuffer() { HouseClipAudio::Wipe(Samples); }

    mutable FCriticalSection Lock;
    TArray<float> Samples;
    int32 Rate = 0;
    float Level = 0.f;
    double LastFedAt = FPlatformTime::Seconds();
    bool bOpen = true;
};

/** Takes sound from the default microphone into a buffer that holds five seconds and not a sample more. */
class FHouseMicRecorder
{
public:
    FHouseMicRecorder();
    ~FHouseMicRecorder();

    bool Open();
    /** Closes the microphone and hands the sound over. */
    void Take(TArray<float>& OutSamples, int32& OutRate);
    /** Interleaved frames from the capture thread, or from a test standing in for the microphone. */
    static void Feed(FHouseMicBuffer& Buffer, const float* Frames, int32 NumFrames, int32 NumChannels, int32 Rate);
    FHouseMicBuffer& GetBuffer() { return *Buffer; }

    bool IsFull() const;
    /** The microphone has stopped sending: unplugged, or it never started. */
    bool IsStalled() const;
    float GetSeconds() const;
    float GetLevel() const;
    int64 GetHeldBytes() const;

private:
    void Close();

    /** Shared with the capture callback, which may still be running when the recorder goes away. */
    TSharedRef<FHouseMicBuffer, ESPMode::ThreadSafe> Buffer;
    TUniquePtr<FHouseMicStream> Stream;
};

/**
 * The lobby's custom voice clips, in memory only. There is one of these per world and a lobby is a world, so leaving, joining
 * another house, losing the connection and quitting all end in Deinitialize, which wipes everything. Rounds do not.
 *
 * The owner sends a clip to the server in small pieces; the server checks it and passes it on to everybody else.
 */
UCLASS()
class UHouseVoiceClips final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static UHouseVoiceClips* Get(const UWorld* World);

    virtual void Deinitialize() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;
    virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

    // Recording, for the local player and only in the lobby.
    bool StartRecording(EHouseVoiceEvent Slot);
    /** Keeps what was said so far. */
    void StopRecording();
    void CancelRecording();
    bool IsRecording() const { return RecordingSlot != EHouseVoiceEvent::Count; }
    EHouseVoiceEvent GetRecordingSlot() const { return RecordingSlot; }
    float GetRecordedSeconds() const;
    /** 0 to 1, for the meter. */
    float GetMicLevel() const;
    /** What went wrong last, or nothing. */
    const FText& GetNotice() const { return Notice; }
    /** Cuts, cleans and stores raw microphone sound as my clip, and sends it on. Wipes Raw. */
    bool KeepRecording(EHouseVoiceEvent Slot, TArray<float>& Raw, int32 Rate);

    /** Plays my clip, or the default line, to me alone. Again to stop. */
    void Preview(EHouseVoiceEvent Slot);
    bool IsPreviewing(EHouseVoiceEvent Slot) const;
    void StopPreview();

    const FHouseVoiceClip* FindMine(EHouseVoiceEvent Slot) const;
    int32 CountMine() const;
    void ClearMine(EHouseVoiceEvent Slot);
    void ClearAllMine();
    /** Some of my clips are still on their way. */
    bool IsSending() const;

    // Listening.
    const FHouseVoiceClip* Find(int32 PlayerId, EHouseVoiceEvent Slot) const;
    /** The clip to play for this player, or null when there is none, they are muted, or the options say no. */
    FHouseClipSamplesPtr FindAudible(const APlayerState* Speaker, EHouseVoiceEvent Slot) const;
    void SetMuted(int32 PlayerId, bool bMuted);
    bool IsMuted(int32 PlayerId) const { return Muted.Contains(PlayerId); }
    int32 CountClips(int32 PlayerId) const;

    // Sync. The controllers' RPCs end up here.
    void ServerReceive(AHouseController& From, FHouseClipChunk& Chunk);
    void ServerClear(AHouseController& From, EHouseVoiceEvent Slot);
    /** Server: sends everything there is to somebody who just came in. */
    void AddListener(AHouseController& Player);
    void ClientReceive(FHouseClipChunk& Chunk);
    /** Count clears the whole player. */
    void ClientClear(int32 PlayerId, EHouseVoiceEvent Slot);
    void ClientRefused(EHouseVoiceEvent Slot);

    /** A player has left: their clips go, here and, from the server, everywhere. */
    void Forget(int32 PlayerId);
    /** Wipes everything and takes nothing more: the lobby is over for this machine. */
    void Close();
    /** Every byte of recorded sound held here: clips, half-received ones and the recording in progress. */
    int64 GetHeldBytes() const;

#if WITH_DEV_AUTOMATION_TESTS
    /** Records from whoever fills the buffer. Automation neither has a microphone nor should listen to one. */
    FHouseMicBuffer* StartTestRecording(EHouseVoiceEvent Slot);
#endif

private:
    void BeginRecording(EHouseVoiceEvent Slot);

    struct FSendItem
    {
        int32 PlayerId = INDEX_NONE;
        EHouseVoiceEvent Slot = EHouseVoiceEvent::Count;
        uint16 Serial = 0;
    };

    /** Everything on its way to one machine. */
    struct FOutbox
    {
        TWeakObjectPtr<AHouseController> To;
        TArray<FSendItem> Queue;
        int32 Offset = 0;
        double NextAt = 0.0;
    };

    /** A clip that is still arriving, and how much its sender may still send. */
    struct FInbox
    {
        FHouseClipChunk Partial;
        double Budget = HouseClipSync::BudgetBytes;
        double BudgetAt = 0.0;
    };

    enum class EAssembled : uint8 { Refused, More, Done };
    static EAssembled Assemble(FInbox& Inbox, FHouseClipChunk& Chunk);
    static void DropPartial(FInbox& Inbox);
    static void WipeClip(FHouseVoiceClip& Clip);
    bool Store(const FSendItem& Item, TArray<uint8>&& Packed, int32 NumSamples);
    void Erase(int32 PlayerId, EHouseVoiceEvent Slot);
    void Broadcast(const FSendItem& Item);
    void Pump(FOutbox& Outbox, bool bToServer);
    bool IsServer() const;
    bool IsInLobby() const;
    AHouseController* GetLocalController() const;
    int32 GetLocalPlayerId() const;
    double GetNow() const;

    TArray<FHouseVoiceClip> Clips;
    TArray<FOutbox> Listeners;
    FOutbox ToServer;
    TMap<int32, FInbox> Inboxes;
    FInbox FromServer;
    TSet<int32> Muted;

    TSharedPtr<FHouseMicRecorder> Recorder;
    EHouseVoiceEvent RecordingSlot = EHouseVoiceEvent::Count;
    FText Notice;
    uint16 LastSerial = 0;
    bool bClosed = false;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> PreviewAudio;

    EHouseVoiceEvent PreviewSlot = EHouseVoiceEvent::Count;
    double PreviewEndsAt = 0.0;
};
