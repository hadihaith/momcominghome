#pragma once

#include "GameFramework/Actor.h"
#include "HouseHighlight.h"
#include "HouseTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "HouseHighlightCapture.generated.h"

class SWidget;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** Mom's camera. It never films: it takes one photo when it is told to, and does nothing at all in between. */
UCLASS(NotPlaceable, Transient)
class AHousePolaroidCamera final : public AActor
{
    GENERATED_BODY()

public:
    AHousePolaroidCamera();

    /** One photo, in the light this player sees the house in. */
    void Snap(const FTransform& From, UTextureRenderTarget2D& Photo);
    /** From now on it leaves nothing out, however small or far away. */
    void SeeEverything();
    const USceneCaptureComponent2D& GetLens() const { return *Lens; }

private:
    UPROPERTY()
    TObjectPtr<USceneCaptureComponent2D> Lens;
};

/** Where a photo went that the player wanted to keep. */
enum class EHousePolaroidSave : uint8 { None, Saving, Steam, File, Failed };

USTRUCT()
struct FHousePolaroid
{
    GENERATED_BODY()

    /** Set aside before the first photo and used again for every one after it. */
    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> Photo;

    /** The photo as it is printed: a little warm, dark in the corners and grainy. */
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Print;

    FHouseHighlightMoment Moment;
    /** Who it stars, as they were then: they may have left since. */
    FHousePlayerSummary Star;
    bool bTaken = false;
    EHousePolaroidSave Saved = EHousePolaroidSave::None;
};

/**
 * The Polaroids on Mom's fridge. The server picks the three best moments of a round and names them to everybody; every machine
 * with a screen then takes its own photos, to show them once the round is over.
 */
UCLASS()
class UHouseHighlightCaptureSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UHouseHighlightCaptureSubsystem();
    static UHouseHighlightCaptureSubsystem* Get(const UWorld* World);

    /** Server. Something funny happened to Subject, perhaps with Partner, best seen from the side Facing points to. Does nothing on other machines. */
    static void Report(const UWorld* World, EHouseHighlight Kind, const AHouseCharacter* Subject, const AHouseCharacter* Partner, const FVector& Spot, const FVector& Facing);

    /**
     * One photo of the whole house, thrown away at once. The first photo on a computer makes the graphics driver build what
     * it takes to draw one, which can hold the game up for half a second, so that is better done before anybody plays.
     */
    void WarmUp();
    /** Every machine: the server has picked a moment. */
    void Receive(const FHouseHighlightMoment& Moment);
    /** Takes the last round's photos off the fridge. */
    void StartNewRound();
    /** The same, and lets go of the camera and its film. */
    void Reset();

    /** This round's photos in the order they were taken, as slots for GetPolaroid. */
    TArray<int32> GetTaken() const;
    const FHousePolaroid& GetPolaroid(int32 Slot) const { return Polaroids[Slot]; }
    const FHouseHighlightReel& GetReel() const { return Reel; }
    const AHousePolaroidCamera* GetCamera() const { return Camera; }

    /**
     * Keeps a card for good: in Steam's screenshots, or without Steam as a PNG in GetFolder(). It is drawn once more for that,
     * Scale times its own size. False if this photo is being kept or has been already.
     */
    bool Save(int32 Slot, const TSharedRef<SWidget>& Card, FVector2D CardSize, float Scale);
    static FString GetFolder();
    /** Three bytes a pixel and no alpha, the way Steam takes them. Empty if there are not as many pixels as Size says. */
    static TArray<uint8> MakeRgb(TConstArrayView<FColor> Pixels, FIntPoint Size);
    static bool WritePng(const FString& File, TConstArrayView<FColor> Pixels, FIntPoint Size);

    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

private:
    /** The camera and the film, before anybody needs them. */
    void Prepare();
    void TakePhoto(FHouseHighlightMoment Moment);
    void Keep(int32 Slot, double TakenAt, TArray<FColor> Pixels, FIntPoint Size);
    void FinishSave(int32 Slot, double TakenAt, EHousePolaroidSave Result, const FString& File);
    bool IsThisRound(const FHouseHighlightMoment& Moment) const;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> PrintMaterial;

    UPROPERTY(Transient)
    TObjectPtr<AHousePolaroidCamera> Camera;

    UPROPERTY(Transient)
    TArray<FHousePolaroid> Polaroids;

    /** Server. */
    FHouseHighlightReel Reel;
    FTimerHandle Shutter;
    double LastPhotoAt = -HouseHighlightTuning::Cooldown;
};
