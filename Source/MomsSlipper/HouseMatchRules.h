#pragma once

#include "HouseTypes.h"
#include "UObject/Object.h"
#include "HouseMatchRules.generated.h"

class AHouseGameMode;
class AHouseHider;
class AHousePlayerState;

/** What every player reads about a mode, in the lobby and while Mom parks the car. */
struct FHouseModeInfo
{
    const TCHAR* Title;
    /** A handful of words, for the intro, the lobby and the guide. */
    const TCHAR* Objective;
};

namespace HouseMatch
{
    inline constexpr int32 ModeCount = 5;
    /** How the host's line about a new Mom ends. A real name comes before it. */
    inline constexpr TCHAR IsNowMom[] = TEXT(" is now Mom!");

    const FHouseModeInfo& GetInfo(EHouseMatchMode Mode);
    EHouseMatchMode GetMode(const UWorld* World);
    /** A round is running: the lobby is behind everybody and the results are still ahead. */
    inline bool IsUnderWay(const EHousePhase Phase) { return Phase != EHousePhase::Lobby && Phase != EHousePhase::Results; }
    inline bool IsMode(const UWorld* World, const EHouseMatchMode Mode) { return GetMode(World) == Mode; }
}

/** How a round came to its end. Each mode decides who that makes the winner. */
enum class EHouseEnding : uint8
{
    AllCaught, TimeUp, JarsEmptied, TuckedIn
};

struct FHouseVerdict
{
    bool bMomWon = false;
    FString Result;
    FString Banner;
    FString Subtitle;
};

/**
 * The rules of a match mode, and Classic itself. The game mode keeps one for each round and calls it at the few points
 * where modes differ; everything else (slipper, hiding, chaos, results) is shared. Server only: what clients need to
 * see travels on the game state, the player state or the mode's own actors.
 *
 * A new mode is an EHouseMatchMode entry, its FHouseModeInfo, and a subclass in Create.
 */
UCLASS()
class UHouseMatchRules : public UObject
{
    GENERATED_BODY()

public:
    static UHouseMatchRules* Create(AHouseGameMode& Mode, EHouseMatchMode Match);

    /** Mom is pulling up; the last round's leftovers are gone. */
    virtual void BeginRound() {}
    /** Mom is home. */
    virtual void BeginHunt() {}
    /** How long the kids have before that, instead of the usual time. */
    virtual float GetHeadStart(float Usual) const { return Usual; }
    /** The PlayerStarts Mom comes in at. */
    virtual FName GetMomStart() const { return TEXT("Mom"); }
    /** A kid has been put into the running round. */
    virtual void OnKidArrived(AHouseHider& Kid) {}
    /** The round was won, or abandoned. Called for both, possibly twice. */
    virtual void EndRound() {}
    /** Mom has put a kid in the playpen, and somebody is still loose. */
    virtual void OnKidCaged(AHouseHider& Kid) {}
    virtual FHouseVerdict Judge(EHouseEnding Ending) const;
    /** Prizes only this mode gives. They come before the usual ones. */
    virtual void AddAwards(TConstArrayView<const AHousePlayerState*> Players, bool bMomWon, TArray<FHouseAward>& Awards) const {}

protected:
    AHouseGameMode& GetMode() const;
    static FString NameOf(const AHousePlayerState& Player);
};
