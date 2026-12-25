#include "HouseControlSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    constexpr TCHAR ControlSection[] = TEXT("/Script/MomsSlipper.ControlSettings");
}

FVector2D FHouseControlSettings::ApplyToLook(const FVector2D& Axis) const
{
    return FVector2D(Axis.X, bInvertY ? -Axis.Y : Axis.Y) * LookSensitivity;
}

FVector2D FHouseControlSettings::ApplyToStick(const FVector2D& Axis) const
{
    return FVector2D(Axis.X * StickSensitivityX, (bInvertY ? -Axis.Y : Axis.Y) * StickSensitivityY);
}

FHouseControlSettings& FHouseControlSettings::Get()
{
    static FHouseControlSettings Settings = []
    {
        FHouseControlSettings Loaded;
        if (GConfig)
        {
            GConfig->GetFloat(ControlSection, TEXT("LookSensitivity"), Loaded.LookSensitivity, GGameUserSettingsIni);
            GConfig->GetBool(ControlSection, TEXT("bInvertY"), Loaded.bInvertY, GGameUserSettingsIni);
            GConfig->GetFloat(ControlSection, TEXT("FieldOfView"), Loaded.FieldOfView, GGameUserSettingsIni);
            GConfig->GetFloat(ControlSection, TEXT("StickSensitivityX"), Loaded.StickSensitivityX, GGameUserSettingsIni);
            GConfig->GetFloat(ControlSection, TEXT("StickSensitivityY"), Loaded.StickSensitivityY, GGameUserSettingsIni);
            GConfig->GetFloat(ControlSection, TEXT("StickDeadzone"), Loaded.StickDeadzone, GGameUserSettingsIni);
        }
        Loaded.LookSensitivity = FMath::Clamp(Loaded.LookSensitivity, MinSensitivity, MaxSensitivity);
        Loaded.StickSensitivityX = FMath::Clamp(Loaded.StickSensitivityX, MinSensitivity, MaxSensitivity);
        Loaded.StickSensitivityY = FMath::Clamp(Loaded.StickSensitivityY, MinSensitivity, MaxSensitivity);
        Loaded.StickDeadzone = FMath::Clamp(Loaded.StickDeadzone, MinDeadzone, MaxDeadzone);
        Loaded.FieldOfView = FMath::Clamp(Loaded.FieldOfView, MinFieldOfView, MaxFieldOfView);
        return Loaded;
    }();
    return Settings;
}

void FHouseControlSettings::Save() const
{
    if (GConfig)
    {
        GConfig->SetFloat(ControlSection, TEXT("LookSensitivity"), LookSensitivity, GGameUserSettingsIni);
        GConfig->SetBool(ControlSection, TEXT("bInvertY"), bInvertY, GGameUserSettingsIni);
        GConfig->SetFloat(ControlSection, TEXT("FieldOfView"), FieldOfView, GGameUserSettingsIni);
        GConfig->SetFloat(ControlSection, TEXT("StickSensitivityX"), StickSensitivityX, GGameUserSettingsIni);
        GConfig->SetFloat(ControlSection, TEXT("StickSensitivityY"), StickSensitivityY, GGameUserSettingsIni);
        GConfig->SetFloat(ControlSection, TEXT("StickDeadzone"), StickDeadzone, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
    OnSaved.Broadcast();
}
