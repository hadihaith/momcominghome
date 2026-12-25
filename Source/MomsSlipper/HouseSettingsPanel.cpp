#include "HouseSettingsPanel.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HouseControlSettings.h"
#include "HouseGameInstance.h"
#include "HouseHUD.h"
#include "HouseKeysPage.h"
#include "HouseSocialSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace HouseSettingsPage
{
    constexpr float FrameRates[] = {0.f, 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f};
    constexpr float ResolutionScales[] = {50.f, 60.f, 70.f, 75.f, 80.f, 85.f, 90.f, 100.f};

    const TCHAR* WindowModeName(const EWindowMode::Type Mode)
    {
        switch (Mode)
        {
        case EWindowMode::Fullscreen: return TEXT("Exclusive fullscreen");
        case EWindowMode::WindowedFullscreen: return TEXT("Borderless screen");
        default: return TEXT("Windowed");
        }
    }

    TAttribute<FText> OnOff(TFunction<bool()> Value)
    {
        return TAttribute<FText>::CreateLambda([Value = MoveTemp(Value)] { return HouseMenu::Text(Value() ? TEXT("ON") : TEXT("OFF")); });
    }

    /** One setting under another, evenly spaced. */
    TSharedRef<SWidget> Stack(const TArray<TSharedRef<SWidget>>& Rows)
    {
        const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
        for (const TSharedRef<SWidget>& Row : Rows) { Page->AddSlot().AutoHeight().Padding(0, 0, 0, 12)[Row]; }
        return Page;
    }
}

void SHouseSettingsPanel::Construct(const FArguments& Args)
{
    using HouseMenu::Text;
    using HouseMenu::FStyles;
    OwnerHUD = Args._OwnerHUD;
    Kit.HUD = OwnerHUD;
    const FStyles& Styles = FStyles::Get();
    const TCHAR* Names[] = {TEXT("Gameplay"), TEXT("Sound"), TEXT("Video"), TEXT("Controls"), TEXT("Credits")};
    constexpr float TabWidths[] = {1.25f, .95f, .9f, 1.15f, 1.f};
    const TSharedRef<SHorizontalBox> TabBar = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        const ETab Page = static_cast<ETab>(Index);
        TSharedRef<SButton> TabButton = Kit.Button(Text(Names[Index]), [this, Page] { SetTab(Page); }, true, true,
            Index == 0 ? &Styles.TabActiveButtonStyle : &Styles.TabInactiveButtonStyle);
        Tabs.Add(TabButton);
        TabBar->AddSlot().FillWidth(TabWidths[Index]).Padding(0, 0, Index + 1 < UE_ARRAY_COUNT(Names) ? 5 : 0, 0)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[TabButton]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SBox).HeightOverride(2)
                [SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .ColorAndOpacity_Lambda([this, Page] { return Tab == Page ? HouseMenu::Gold : HouseMenu::Line; })]
            ]
        ];
    }
    const TSharedRef<SHorizontalBox> Footer = SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, FHouseUIStyle::Gap, 0)
        [Kit.Button(Text(TEXT("Back")), [OnBack = Args._OnBack] { OnBack.ExecuteIfBound(); }, true, true)];
    if (Args._OnGuide.IsBound())
    {
        // The home screen's rail has the guide itself.
        Footer->AddSlot().AutoWidth()
        [
            SNew(SBox).Visibility_Lambda([this] { return OwnerHUD.IsValid() && OwnerHUD->IsTitleScreen() ? EVisibility::Collapsed : EVisibility::Visible; })
            [Kit.Button(Text(TEXT("How to play")), [OnGuide = Args._OnGuide] { OnGuide.ExecuteIfBound(); }, true, true)]
        ];
    }
    const auto OnTab = [this](const ETab Page)
    {
        return TAttribute<EVisibility>::CreateLambda([this, Page] { return Tab == Page ? EVisibility::Visible : EVisibility::Collapsed; });
    };
    Footer->AddSlot().FillWidth(1.f).HAlign(HAlign_Right)
    [
        SNew(SBox).Visibility(OnTab(ETab::Video))
        [Kit.Button(Text(TEXT("Apply")), [this] { ApplyVideo(); }, TAttribute<bool>::CreateLambda([this] { return IsVideoDirty(); }), false, &Styles.StartStyle)]
    ];
    SAssignNew(Keys, SHouseKeysPage).Kit(Kit);
    LoadSettings();
    ChildSlot
    [
        Kit.Page(SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Kit.Heading(Text(TEXT("SETTINGS")))]
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)[TabBar],
            SAssignNew(Pages, SWidgetSwitcher)
            + SWidgetSwitcher::Slot()[BuildGameplay()]
            + SWidgetSwitcher::Slot()[BuildSound()]
            + SWidgetSwitcher::Slot()[BuildVideo()]
            + SWidgetSwitcher::Slot()[Keys.ToSharedRef()]
            + SWidgetSwitcher::Slot()[BuildCredits()],
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(OnTab(ETab::Controls)).Padding(FMargin(0, 0, 0, 10))[Keys->BuildFooter()]]
            + SVerticalBox::Slot().AutoHeight()[Footer], &Scroller)
    ];
}

void SHouseSettingsPanel::Open()
{
    LoadSettings();
    ReadResolutions();
    Keys->Open();
    PendingUi = FHouseUiSettings::Get();
}

void SHouseSettingsPanel::Close()
{
    SaveAudio();
    Keys->Close();
    if (bControlsDirty)
    {
        FHouseControlSettings::Get().Save();
        bControlsDirty = false;
    }
    LoadSettings();
}

bool SHouseSettingsPanel::TakeKey(const FKey& Key, const bool bRepeat)
{
    return Tab == ETab::Controls && Keys->TakeKey(Key, bRepeat);
}

FReply SHouseSettingsPanel::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (const int32 Turn = Event.GetKey() == EKeys::Gamepad_RightShoulder ? 1 : Event.GetKey() == EKeys::Gamepad_LeftShoulder ? -1 : 0; Turn != 0)
    {
        const int32 Next = HouseMenu::WrapIndex(static_cast<int32>(Tab), Turn, Tabs.Num());
        Kit.Click(true);
        SetTab(static_cast<ETab>(Next));
        FSlateApplication::Get().SetUserFocus(Event.GetUserIndex(), Tabs[Next], EFocusCause::Navigation);
        return FReply::Handled();
    }
    return SCompoundWidget::OnPreviewKeyDown(Geometry, Event);
}

void SHouseSettingsPanel::SetTab(const ETab Next)
{
    if (Next == Tab)
    {
        return;
    }
    SaveAudio();
    Keys->Open();
    Tab = Next;
    Pages->SetActiveWidgetIndex(static_cast<int32>(Tab));
    Scroller->ScrollToStart();
    const HouseMenu::FStyles& Styles = HouseMenu::FStyles::Get();
    for (int32 Index = 0; Index < Tabs.Num(); ++Index)
    {
        Tabs[Index]->SetButtonStyle(Index == static_cast<int32>(Tab) ? &Styles.TabActiveButtonStyle : &Styles.TabInactiveButtonStyle);
    }
}

TSharedRef<SWidget> SHouseSettingsPanel::BuildGameplay()
{
    using namespace HouseSettingsPage;
    using HouseMenu::Text;
    const auto Commit = [this]
    {
        FHouseControlSettings::Get().Save();
        bControlsDirty = false;
    };
    const auto Toggle = [this](const TCHAR* Name, bool FHouseSocialSettings::*Value, const TCHAR* Hint)
    {
        return Kit.Setting(Name, OnOff([Value] { return FHouseSocialSettings::Get().*Value; }), [Value](int32) { FHouseSocialSettings::Get().Flip(Value); }, Hint);
    };
    return Stack({
        Kit.Slider(TEXT("Mouse sensitivity"),
            TAttribute<FText>::CreateLambda([] { return FText::FromString(FString::Printf(TEXT("%.2fx"), FHouseControlSettings::Get().LookSensitivity)); }),
            TAttribute<float>::CreateLambda([] { return FHouseControlSettings::Get().LookSensitivity; }),
            [this](const float Value) { FHouseControlSettings::Get().LookSensitivity = Value; bControlsDirty = true; }, Commit,
            FHouseControlSettings::MinSensitivity, FHouseControlSettings::MaxSensitivity, .05f),
        Kit.Slider(TEXT("Field of view"),
            TAttribute<FText>::CreateLambda([] { return FText::FromString(FString::Printf(TEXT("%d°"), FMath::RoundToInt(FHouseControlSettings::Get().FieldOfView))); }),
            TAttribute<float>::CreateLambda([] { return FHouseControlSettings::Get().FieldOfView; }),
            [this](const float Value) { FHouseControlSettings::Get().FieldOfView = Value; bControlsDirty = true; }, Commit,
            FHouseControlSettings::MinFieldOfView, FHouseControlSettings::MaxFieldOfView, 1.f),
        Kit.Setting(TEXT("Invert Y-axis"), OnOff([] { return FHouseControlSettings::Get().bInvertY; }), [](int32)
        {
            FHouseControlSettings& Controls = FHouseControlSettings::Get();
            Controls.bInvertY = !Controls.bInvertY;
            Controls.Save();
        }),
        Kit.Setting(TEXT("Team markers"), TAttribute<FText>::CreateLambda([]
        {
            switch (FHouseSocialSettings::Get().TeamIndicators)
            {
            case EHouseTeamIndicators::Minimal: return Text(TEXT("NO NAMES"));
            case EHouseTeamIndicators::Off: return Text(TEXT("OFF"));
            default: return Text(TEXT("FULL"));
            }
        }), [](const int32 Step)
        {
            FHouseSocialSettings& Social = FHouseSocialSettings::Get();
            Social.TeamIndicators = static_cast<EHouseTeamIndicators>(HouseMenu::WrapIndex(static_cast<int32>(Social.TeamIndicators), Step, 3));
            Social.Save();
        }),
        Toggle(TEXT("Visual sound cues"), &FHouseSocialSettings::bVisualSoundCues, TEXT("See nearby sounds")),
        Toggle(TEXT("Streamer mode"), &FHouseSocialSettings::bStreamerMode, TEXT("Hides join codes")),
        Toggle(TEXT("Hide names"), &FHouseSocialSettings::bHideLobbyNames, TEXT("Strangers on stream"))});
}

TSharedRef<SWidget> SHouseSettingsPanel::BuildSound()
{
    using HouseMenu::Text;
    using HouseMenu::Label;
    // One row per channel: name and level, a slider that previews live, and its own mute toggle.
    // The ini is written once a drag ends (mouse) or after each step, never on every tick.
    const auto Channel = [this](const TCHAR* Name, float FHouseVolumeSettings::*Level, bool FHouseVolumeSettings::*Silenced)
    {
        const TSharedRef<SButton> MuteButton = Kit.Toggle(TEXT("Mute"), TEXT("Unmute"), [this, Silenced] { return Volumes.*Silenced; },
            [this, Silenced] { Volumes.*Silenced = !(Volumes.*Silenced); bAudioDirty = true; PreviewAudio(); SaveAudio(); }, true, false, &HouseMenu::FStyles::Get().SmallStyle);
        const TSharedRef<HouseMenu::SStepSlider> Bar = SNew(HouseMenu::SStepSlider).Style(&HouseMenu::FStyles::Get().VolumeStyle).StepSize(.05f)
            .RequiresControllerLock(false)
            .Value_Lambda([this, Level] { return Volumes.*Level; })
            .OnValueChanged_Lambda([this, Level](float Value)
            {
                Volumes.*Level = Value;
                bAudioDirty = true;
                PreviewAudio();
            })
            .OnMouseCaptureEnd(this, &SHouseSettingsPanel::SaveAudio);
        Bar->OnStepped = [this] { Kit.Hover(); SaveAudio(); };
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0, 0, 14, 0)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(1.f)[Label(Text(Name))]
                    + SHorizontalBox::Slot().AutoWidth()
                    [Label(TAttribute<FText>::CreateLambda([this, Level, Silenced] { return Volumes.*Silenced ? Text(TEXT("Muted")) : FText::AsPercent(Volumes.*Level); }),
                        FHouseUIStyle::LabelSize, HouseMenu::Gold, true)]
                ]
                + SVerticalBox::Slot().AutoHeight()[Bar]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MuteButton];
    };
    return HouseSettingsPage::Stack({
        Channel(TEXT("Master"), &FHouseVolumeSettings::Master, &FHouseVolumeSettings::bMasterMuted),
        Channel(TEXT("Music"), &FHouseVolumeSettings::Music, &FHouseVolumeSettings::bMusicMuted),
        Channel(TEXT("Sound effects"), &FHouseVolumeSettings::Sfx, &FHouseVolumeSettings::bSfxMuted),
        Channel(TEXT("Character voices"), &FHouseVolumeSettings::Voices, &FHouseVolumeSettings::bVoicesMuted),
        Kit.Setting(TEXT("Custom clips"), TAttribute<FText>::CreateLambda([]
        {
            switch (FHouseSocialSettings::Get().ClipFilter)
            {
            case EHouseClipFilter::Friends: return Text(TEXT("FRIENDS"));
            case EHouseClipFilter::Off: return Text(TEXT("OFF"));
            default: return Text(TEXT("ALL"));
            }
        }), [](const int32 Step)
        {
            FHouseSocialSettings& Social = FHouseSocialSettings::Get();
            Social.ClipFilter = static_cast<EHouseClipFilter>(HouseMenu::WrapIndex(static_cast<int32>(Social.ClipFilter), Step, 3));
            Social.Save();
        }, TEXT("Other players' clips"))});
}

TSharedRef<SWidget> SHouseSettingsPanel::BuildVideo()
{
    using HouseMenu::Text;
    using HouseMenu::WrapIndex;
    using namespace HouseSettingsPage;
    const auto UiSlider = [this](const TCHAR* Name, float FHouseUiSettings::*Value, const float Min, const float Max, const float Step)
    {
        return Kit.Slider(Name, TAttribute<FText>::CreateLambda([this, Value] { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(100.f * PendingUi.*Value))); }),
            TAttribute<float>::CreateLambda([this, Value] { return PendingUi.*Value; }), [this, Value](const float Next) { PendingUi.*Value = Next; }, [this]
            {
                FHouseUiSettings::Get() = PendingUi;
                PendingUi.Save();
                PendingUi.Apply();
            }, Min, Max, Step);
    };
    return Stack({
        Kit.Setting(TEXT("Display mode"), TAttribute<FText>::CreateLambda([this] { return Text(WindowModeName(PendingMode)); }),
            [this](int32 Step) { PendingMode = static_cast<EWindowMode::Type>(WrapIndex(PendingMode, Step, 3)); }),
        Kit.Setting(TEXT("Resolution"), TAttribute<FText>::CreateLambda([this]
        {
            return FText::FromString(FString::Printf(TEXT("%d × %d"), PendingResolution.X, PendingResolution.Y));
        }), [this](int32 Step)
        {
            if (!Resolutions.IsEmpty()) { PendingResolution = Resolutions[WrapIndex(Resolutions.IndexOfByKey(PendingResolution), Step, Resolutions.Num())]; }
        }),
        Kit.Setting(TEXT("Quality"), TAttribute<FText>::CreateLambda([this]
        {
            static const TCHAR* Quality[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")};
            return Text(PendingQuality >= 0 && PendingQuality < UE_ARRAY_COUNT(Quality) ? Quality[PendingQuality] : TEXT("Custom"));
        }), [this](int32 Step)
        {
            PendingQuality = WrapIndex(PendingQuality, Step, 5);
            if (PendingQuality >= 0 && PendingQuality < UE_ARRAY_COUNT(UHouseGameInstance::PresetResolutionScales))
            {
                PendingResolutionScale = UHouseGameInstance::PresetResolutionScales[PendingQuality];
            }
        }),
        Kit.Setting(TEXT("Render scale"), TAttribute<FText>::CreateLambda([this]
        {
            const TCHAR* Upscaler = PendingQuality <= 1 ? TEXT("TAA") : TEXT("TSR");
            return FText::FromString(FString::Printf(TEXT("%d%% (%s)"), FMath::RoundToInt(PendingResolutionScale), Upscaler));
        }), [this](int32 Step)
        {
            int32 Current = UE_ARRAY_COUNT(ResolutionScales) - 1;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(ResolutionScales); ++Index)
            {
                if (FMath::Abs(ResolutionScales[Index] - PendingResolutionScale) <= 2.5f)
                {
                    Current = Index;
                    break;
                }
            }
            PendingResolutionScale = ResolutionScales[WrapIndex(Current, Step, UE_ARRAY_COUNT(ResolutionScales))];
        }),
        Kit.Setting(TEXT("V-Sync"), OnOff([this] { return bPendingVSync; }), [this](int32) { bPendingVSync = !bPendingVSync; }),
        Kit.Setting(TEXT("Frame limit"), TAttribute<FText>::CreateLambda([this]
        {
            return PendingFrameRate <= 0 ? Text(TEXT("Unlimited"))
                : FText::FromString(FString::Printf(TEXT("%d FPS"), FMath::RoundToInt(PendingFrameRate)));
        }), [this](int32 Step)
        {
            int32 Current = INDEX_NONE;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(FrameRates); ++Index)
            {
                if (FMath::IsNearlyEqual(FrameRates[Index], PendingFrameRate)) { Current = Index; break; }
            }
            PendingFrameRate = FrameRates[WrapIndex(Current, Step, UE_ARRAY_COUNT(FrameRates))];
        }),
        UiSlider(TEXT("UI Scale"), &FHouseUiSettings::Scale, FHouseUiSettings::MinScale, FHouseUiSettings::MaxScale, .05f),
        UiSlider(TEXT("Safe area margin"), &FHouseUiSettings::SafeMargin, 0.f, FHouseUiSettings::MaxMargin, .01f)});
}

TSharedRef<SWidget> SHouseSettingsPanel::BuildCredits()
{
    using HouseMenu::Text;
    FString Version;
    if (GConfig)
    {
        GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
    }
    const TPair<const TCHAR*, FString> Credits[] = {
        {TEXT("VERSION"), Version},
        {TEXT("FART SOUNDS"), TEXT("“Farts // pieruja” by YleArkisto, freesound.org/s/425594. Licensed under CC BY 4.0 "
            "(creativecommons.org/licenses/by/4.0), edited.")},
        {TEXT("MODELS AND TEXTURES"), TEXT("Kenney (kenney.nl) and Poly Haven (polyhaven.com), CC0.")},
        {TEXT("MORE SOUNDS"), TEXT("Kenney, TinyWorlds, bart, LFA and rubberduck, from OpenGameArt.org, CC0.")},
        {TEXT("FONTS"), TEXT("Lilita One by Juan Montoreano, and Barlow by The Barlow Project Authors. SIL Open Font License 1.1.")},
        {TEXT("ENGINE"), TEXT("Mom's Coming Home uses the Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. "
            "in the United States of America and elsewhere. Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.")},
    };
    const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
    for (const TPair<const TCHAR*, FString>& Credit : Credits)
    {
        Page->AddSlot().AutoHeight().Padding(0, 0, 0, 2)[HouseMenu::Label(Text(Credit.Key), FHouseUIStyle::SmallestText, HouseMenu::Gold, true)];
        Page->AddSlot().AutoHeight().Padding(0, 0, 0, 11)
        [SNew(STextBlock).Text(FText::FromString(Credit.Value)).Font(FHouseUIStyle::Meta()).ColorAndOpacity(HouseMenu::Muted).AutoWrapText(true)];
    }
    return Page;
}

void SHouseSettingsPanel::LoadSettings()
{
    Volumes = FHouseVolumeSettings::Load();
    PreviewAudio();
    if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        PendingResolution = Settings->GetScreenResolution();
        PendingMode = Settings->GetFullscreenMode();
        PendingQuality = UHouseGameInstance::GetVideoPreset(Scalability::GetQualityLevels());
        bPendingVSync = Settings->IsVSyncEnabled();
        PendingFrameRate = Settings->GetFrameRateLimit();
        float CurrentScale = 100.f;
        float MinScale = 50.f;
        float MaxScale = 100.f;
        Settings->GetResolutionScaleInformationEx(CurrentScale, CurrentScale, MinScale, MaxScale);
        PendingResolutionScale = FMath::Clamp(CurrentScale, 50.f, 100.f);
    }
}

void SHouseSettingsPanel::PreviewAudio()
{
    Volumes.Apply(OwnerHUD.IsValid() ? OwnerHUD->GetWorld() : nullptr);
}

void SHouseSettingsPanel::SaveAudio()
{
    if (bAudioDirty)
    {
        Volumes.Save();
        bAudioDirty = false;
    }
}

void SHouseSettingsPanel::ReadResolutions()
{
    Resolutions.Reset();
    FScreenResolutionArray Available;
    if (GDynamicRHI && GDynamicRHI->RHIGetAvailableResolutions(Available, true))
    {
        for (const FScreenResolutionRHI& Mode : Available)
        {
            if (Mode.Width >= 1024 && Mode.Height >= 600)
            {
                Resolutions.AddUnique(FIntPoint(Mode.Width, Mode.Height));
            }
        }
    }
    if (Resolutions.IsEmpty())
    {
        Resolutions = { {1280, 720}, {1600, 900}, {1920, 1080}, {1920, 1200}, {2560, 1440} };
    }
    if (PendingResolution.X > 0 && PendingResolution.Y > 0)
    {
        Resolutions.AddUnique(PendingResolution);
    }
    else
    {
        PendingResolution = Resolutions[0];
    }
    Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B)
    {
        return A.X == B.X ? A.Y < B.Y : A.X < B.X;
    });
}

bool SHouseSettingsPanel::IsVideoDirty() const
{
    const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
    if (!Settings)
    {
        return false;
    }
    float CurrentScale = 100.f;
    float MinScale = 50.f;
    float MaxScale = 100.f;
    Settings->GetResolutionScaleInformationEx(CurrentScale, CurrentScale, MinScale, MaxScale);
    return PendingResolution != Settings->GetScreenResolution() || PendingMode != Settings->GetFullscreenMode() ||
        PendingQuality != UHouseGameInstance::GetVideoPreset(Scalability::GetQualityLevels()) || bPendingVSync != Settings->IsVSyncEnabled() ||
        !FMath::IsNearlyEqual(PendingFrameRate, Settings->GetFrameRateLimit()) ||
        !FMath::IsNearlyEqual(PendingResolutionScale, CurrentScale, 0.5f);
}

void SHouseSettingsPanel::ApplyVideo()
{
    if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        Settings->SetScreenResolution(PendingResolution);
        Settings->SetFullscreenMode(PendingMode);
        if (PendingQuality != INDEX_NONE) { Settings->SetOverallScalabilityLevel(PendingQuality); }
        Settings->SetResolutionScaleValueEx(PendingResolutionScale);
        Settings->SetVSyncEnabled(bPendingVSync);
        Settings->SetFrameRateLimit(PendingFrameRate);
        Settings->ApplySettings(false);
        Settings->ConfirmVideoMode();
        Settings->SaveSettings();
        LoadSettings();
    }
}
