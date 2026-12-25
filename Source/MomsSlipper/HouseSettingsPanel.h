#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "HouseAudioSettings.h"
#include "HouseMenuKit.h"
#include "Widgets/SCompoundWidget.h"

class AHouseHUD;
class SButton;
class SHouseKeysPage;
class SScrollBox;
class SWidgetSwitcher;

/**
 * Every setting in the game, in five tabs, behind SETTINGS on the home screen, in the lobby and in the pause menu.
 * Everything applies as it changes, except the video mode, which waits for APPLY.
 */
class SHouseSettingsPanel final : public SCompoundWidget
{
public:
    enum class ETab : uint8 { Gameplay, Sound, Video, Controls, Credits };

    SLATE_BEGIN_ARGS(SHouseSettingsPanel) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
        SLATE_EVENT(FSimpleDelegate, OnBack)
        SLATE_EVENT(FSimpleDelegate, OnGuide)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    /** Reads every setting again. Call as the panel comes on screen. */
    void Open();
    /** Saves a slider that was being dragged and forgets video changes nobody applied. */
    void Close();
    void SetTab(ETab Next);
    const TArray<TSharedPtr<SButton>>& GetTabs() const { return Tabs; }
    /** The menu around it passes every key and mouse button here first: the Controls page may be waiting for one. */
    bool TakeKey(const FKey& Key, bool bRepeat = false);
    const TSharedPtr<SHouseKeysPage>& GetKeysPage() const { return Keys; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    bool IsVideoDirty() const;
    void ApplyVideo();

private:
    void LoadSettings();
    void PreviewAudio();
    void SaveAudio();
    void ReadResolutions();
    TSharedRef<SWidget> BuildGameplay();
    TSharedRef<SWidget> BuildSound();
    TSharedRef<SWidget> BuildVideo();
    /** The names the licences ask for. The CC BY recordings may only ship with this on screen. */
    TSharedRef<SWidget> BuildCredits();

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    HouseMenu::FKit Kit;
    TSharedPtr<SWidgetSwitcher> Pages;
    TSharedPtr<SScrollBox> Scroller;
    TSharedPtr<SHouseKeysPage> Keys;
    TArray<TSharedPtr<SButton>> Tabs;
    ETab Tab = ETab::Gameplay;
    FHouseVolumeSettings Volumes;
    bool bAudioDirty = false;
    bool bControlsDirty = false;
    /** While a slider is dragged. The menu under the mouse must not change size before it is let go. */
    FHouseUiSettings PendingUi;
    bool bPendingVSync = true;
    float PendingFrameRate = 0.f;
    float PendingResolutionScale = 100.f;
    int32 PendingQuality = 2;
    EWindowMode::Type PendingMode = EWindowMode::WindowedFullscreen;
    FIntPoint PendingResolution = FIntPoint(1920, 1080);
    TArray<FIntPoint> Resolutions;
};
