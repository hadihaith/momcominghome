#pragma once

#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "HouseNannyMonitor.generated.h"

class AHouseNannyCam;
class AHouseSeeker;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneCaptureComponent2D;
class USoundBase;
class UTextureRenderTarget2D;

/**
 * The parent receiver in a seeker's hand, on their own machine only. One small picture that is taken anew twenty times a second
 * while it is up. Put away it takes no pictures, so it costs nothing.
 */
UCLASS()
class UHouseNannyMonitor final : public UActorComponent
{
    GENERATED_BODY()

public:
    UHouseNannyMonitor();

    /** The key went down or came up. A tap puts the monitor up or away, and a long press shows it for as long as it lasts. */
    void Press();
    void Release();
    /** The pad's button also makes Mom laugh. Up after half a moment, and put away with a tap. */
    void PadPress();
    /** True for a short tap that did nothing, which is a laugh. */
    bool PadRelease();

    void Open();
    void Close();
    bool IsOpen() const { return bOpen; }
    /** The next cam. */
    void Cycle();
    /** The one on screen, or null while there are none. */
    AHouseNannyCam* GetCam() const;

    /** What the HUD draws: the feed, made to look like a cheap baby monitor. */
    UMaterialInstanceDynamic* GetScreen() const { return Screen; }
    UTextureRenderTarget2D* GetFeed() const { return Feed; }
    const USceneCaptureComponent2D* GetLens() const { return Lens; }
    /** Pictures taken since the round began. */
    int32 GetFramesTaken() const { return FramesTaken; }

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    AHouseSeeker& GetMom() const;
    void Prepare();
    void TakeFrame();

    UPROPERTY(Transient)
    TObjectPtr<USceneCaptureComponent2D> Lens;

    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> Feed;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Screen;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> ScreenMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> NightVision;

    UPROPERTY()
    TObjectPtr<USoundBase> OpenSound;

    UPROPERTY()
    TObjectPtr<USoundBase> CloseSound;

    FTimerHandle FrameTimer;
    FTimerHandle PadTimer;
    double PressedAt = -1.0;
    int32 FramesTaken = 0;
    uint8 Shown = 1;
    bool bOpen = false;
};
