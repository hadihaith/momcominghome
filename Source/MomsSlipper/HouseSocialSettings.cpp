#include "HouseSocialSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    constexpr TCHAR SocialSection[] = TEXT("/Script/MomsSlipper.SocialSettings");
}

FString FHouseSocialSettings::DisplayCode(const FString& Code) const
{
    // A fixed length, so the mask does not even reveal how long the code is.
    return bStreamerMode && !Code.IsEmpty() ? FString(TEXT("••••••")) : Code;
}

FString FHouseSocialSettings::DisplayLobbyName(const FString& HostName, const bool bFriend, const int32 Index) const
{
    if (HidesLobbyNames() && !bFriend)
    {
        return FString::Printf(TEXT("House #%d"), Index + 1);
    }
    return HostName.IsEmpty() ? FString(TEXT("Unnamed house")) : HostName;
}

FHouseSocialSettings& FHouseSocialSettings::Get()
{
    static FHouseSocialSettings Settings = []
    {
        FHouseSocialSettings Loaded;
        if (GConfig)
        {
            GConfig->GetBool(SocialSection, TEXT("bStreamerMode"), Loaded.bStreamerMode, GGameUserSettingsIni);
            GConfig->GetBool(SocialSection, TEXT("bHideLobbyNames"), Loaded.bHideLobbyNames, GGameUserSettingsIni);
            GConfig->GetBool(SocialSection, TEXT("bBabyVoicePitch"), Loaded.bBabyVoicePitch, GGameUserSettingsIni);
            GConfig->GetBool(SocialSection, TEXT("bChaosEvents"), Loaded.bChaosEvents, GGameUserSettingsIni);
        }
        return Loaded;
    }();
    return Settings;
}

void FHouseSocialSettings::Save() const
{
    if (GConfig)
    {
        GConfig->SetBool(SocialSection, TEXT("bStreamerMode"), bStreamerMode, GGameUserSettingsIni);
        GConfig->SetBool(SocialSection, TEXT("bHideLobbyNames"), bHideLobbyNames, GGameUserSettingsIni);
        GConfig->SetBool(SocialSection, TEXT("bBabyVoicePitch"), bBabyVoicePitch, GGameUserSettingsIni);
        GConfig->SetBool(SocialSection, TEXT("bChaosEvents"), bChaosEvents, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}
