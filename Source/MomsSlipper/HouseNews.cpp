#include "HouseNews.h"
#include "Engine/World.h"
#include "HouseGameState.h"
#include "HouseHudPaint.h"
#include "HousePlayerState.h"
#include "HouseSocialSettings.h"

void HouseNews::Post(const UWorld* World, const EHouseNews Kind, const APlayerState* Who, const int32 Count)
{
    AHouseGameState* State = World ? World->GetGameState<AHouseGameState>() : nullptr;
    if (!State || !State->HasAuthority())
    {
        return;
    }
    FHouseNews News;
    News.Kind = Kind;
    if (const AHousePlayerState* Member = Cast<AHousePlayerState>(Who))
    {
        News.Name = Member->GetSafeName();
        News.ColorIndex = Member->ColorIndex;
        News.PlayerId = Member->GetPlayerId();
    }
    News.Count = static_cast<uint8>(FMath::Clamp(Count, 0, 255));
    State->AddNews(MoveTemp(News));
}

FHouseNewsText HouseNews::Describe(const FHouseNews& News, const bool bAboutMe)
{
    const FString Name = FHouseSocialSettings::Get().DisplayPlayerName(HouseHud::Shorten(News.Name), News.ColorIndex, bAboutMe).ToUpper();
    const FLinearColor Outfit = HouseHud::PlayerColor(false, News.ColorIndex);
    switch (News.Kind)
    {
    case EHouseNews::Caged:
        return {bAboutMe ? FString(TEXT("YOU'RE CAUGHT!")) : Name + TEXT(" CAUGHT"), bAboutMe ? HouseHud::Coral : Outfit, EHouseIcon::Bars, bAboutMe ? 3 : 2};
    case EHouseNews::Jailbreak:
        return {TEXT("PLAYPEN UNLOCKED!"), HouseHud::Gold, EHouseIcon::Key, 3};
    case EHouseNews::JarEmptied:
        return {News.Count == 0 ? FString(TEXT("ALL JARS EMPTY!")) : News.Count == 1 ? FString(TEXT("ONE JAR LEFT!")) : FString::Printf(TEXT("%d JARS LEFT"), News.Count),
            HouseHud::Gold, EHouseIcon::CookieBitten, 2};
    case EHouseNews::TurnedTattletale:
        return {bAboutMe ? FString(TEXT("NOW HUNT THEM!")) : Name + TEXT(" TOLD MOM"), bAboutMe ? HouseHud::Coral : Outfit, EHouseIcon::Megaphone, bAboutMe ? 3 : 2};
    case EHouseNews::BackToBed:
        return {TEXT("GET BACK TO BED!"), HouseHud::Gold, EHouseIcon::Moon, 3};
    default:
        return {};
    }
}
