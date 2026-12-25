#include "HouseSocialSettings.h"
#include "HouseKidColors.h"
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

FString FHouseSocialSettings::DisplayPlayerName(const FString& Name, const uint8 ColorIndex, const bool bLocalPlayer) const
{
    return HidesLobbyNames() && !bLocalPlayer && ColorIndex != HouseKidColors::None ? FString::Printf(TEXT("The %s kid"), HouseKidColors::GetName(ColorIndex)) : Name;
}

FString FHouseSocialSettings::DisplayLobbyName(const FString& HostName, const bool bFriend, const int32 Index) const
{
    if (HidesLobbyNames() && !bFriend)
    {
        return FString::Printf(TEXT("House #%d"), Index + 1);
    }
    return HostName.IsEmpty() ? FString(TEXT("Unnamed house")) : HostName;
}

void FHouseSocialSettings::Flip(bool FHouseSocialSettings::*Flag)
{
    this->*Flag = !(this->*Flag);
    Save();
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
            GConfig->GetBool(SocialSection, TEXT("bVisualSoundCues"), Loaded.bVisualSoundCues, GGameUserSettingsIni);
            GConfig->GetBool(SocialSection, TEXT("bTutorialCompleted"), Loaded.bTutorialCompleted, GGameUserSettingsIni);
            int32 Filter = 0;
            GConfig->GetInt(SocialSection, TEXT("CustomClips"), Filter, GGameUserSettingsIni);
            Loaded.ClipFilter = static_cast<EHouseClipFilter>(FMath::Clamp(Filter, 0, static_cast<int32>(EHouseClipFilter::Off)));
            int32 Team = 0;
            GConfig->GetInt(SocialSection, TEXT("TeammateIndicators"), Team, GGameUserSettingsIni);
            Loaded.TeamIndicators = static_cast<EHouseTeamIndicators>(FMath::Clamp(Team, 0, static_cast<int32>(EHouseTeamIndicators::Off)));
            int32 Opening = 0;
            GConfig->GetInt(SocialSection, TEXT("IntroCutscene"), Opening, GGameUserSettingsIni);
            Loaded.Intro = static_cast<EHouseIntro>(FMath::Clamp(Opening, 0, static_cast<int32>(EHouseIntro::Off)));
            int32 Bots = static_cast<int32>(EHouseBotSkill::Rowdy);
            GConfig->GetInt(SocialSection, TEXT("BotSkill"), Bots, GGameUserSettingsIni);
            Loaded.BotSkill = static_cast<EHouseBotSkill>(FMath::Clamp(Bots, 0, static_cast<int32>(EHouseBotSkill::Menace)));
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
        GConfig->SetBool(SocialSection, TEXT("bVisualSoundCues"), bVisualSoundCues, GGameUserSettingsIni);
        GConfig->SetBool(SocialSection, TEXT("bTutorialCompleted"), bTutorialCompleted, GGameUserSettingsIni);
        GConfig->SetInt(SocialSection, TEXT("CustomClips"), static_cast<int32>(ClipFilter), GGameUserSettingsIni);
        GConfig->SetInt(SocialSection, TEXT("TeammateIndicators"), static_cast<int32>(TeamIndicators), GGameUserSettingsIni);
        GConfig->SetInt(SocialSection, TEXT("IntroCutscene"), static_cast<int32>(Intro), GGameUserSettingsIni);
        GConfig->SetInt(SocialSection, TEXT("BotSkill"), static_cast<int32>(BotSkill), GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}
