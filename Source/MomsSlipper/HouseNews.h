#pragma once

#include "CoreMinimal.h"
#include "HouseNews.generated.h"

class APlayerState;
enum class EHouseIcon : uint8;

/** What changes the round for everybody. Anything smaller is left to the eyes and ears. */
UENUM()
enum class EHouseNews : uint8
{
    None, Caged, Jailbreak, JarEmptied, TurnedTattletale, BackToBed
};

/** One piece of news, as bare facts. Each machine words it for its own player: see HouseNews::Describe. */
USTRUCT()
struct FHouseNews
{
    GENERATED_BODY()

    UPROPERTY()
    EHouseNews Kind = EHouseNews::None;

    /** Counts up over the whole session, so a client can tell what it has already shown. */
    UPROPERTY()
    int32 Id = 0;

    /** Server time, so players who join later do not replay it. */
    UPROPERTY()
    double At = 0.0;

    /** Kept as text and a colour, because the player may have left since. Empty for nobody. */
    UPROPERTY()
    FString Name;

    UPROPERTY()
    uint8 ColorIndex = 255;

    UPROPERTY()
    int32 PlayerId = INDEX_NONE;

    UPROPERTY()
    uint8 Count = 0;
};

/** Four words at most, for the pill under the clock. */
struct FHouseNewsText
{
    FString Line;
    FLinearColor Accent = FLinearColor::White;
    EHouseIcon Icon = static_cast<EHouseIcon>(0);
    /** From 0 to 3. Only something as important takes the pill from it. */
    int32 Weight = 0;
};

namespace HouseNews
{
    /** The latest few are kept, so two things at once never overwrite each other. */
    inline constexpr int32 Kept = 4;
    inline constexpr float FreshSeconds = 3.5f;

    /** Server: tells everybody. Does nothing in worlds without a round, like the unit tests'. */
    void Post(const UWorld* World, EHouseNews Kind, const APlayerState* Who = nullptr, int32 Count = 0);
    /** Follows Streamer Mode. */
    FHouseNewsText Describe(const FHouseNews& News, bool bAboutMe);
}
