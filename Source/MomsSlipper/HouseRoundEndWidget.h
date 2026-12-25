#pragma once

#include "CoreMinimal.h"
#include "HouseMenuKit.h"
#include "HouseTypes.h"

class AHouseController;
class AHouseGameState;
class AHouseHUD;
class SBox;
class SHouseLetterbox;
class SHousePolaroidWall;
class SVerticalBox;

/**
 * After the victory scene: who won, up to three awards, where to go next and the Polaroids on the fridge. Everything else about
 * the match is a TAB away.
 */
class SHouseRoundEndWidget final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SHouseRoundEndWidget) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
    SLATE_END_ARGS()

    static constexpr int32 MaxAwards = 3;

    void Construct(const FArguments& InArgs);
    void Show();
    void Hide();
    void RestoreFocus() { bNeedsFocus = true; }
    /** The scoreboard, and the host's options for the next round. */
    void ShowStats(bool bShow);
    bool AreStatsShown() const { return bStats; }
    SHousePolaroidWall& GetPolaroids() const { return *Polaroids; }

    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    TSharedRef<SWidget> BuildFlash();
    TSharedRef<SWidget> BuildClimax();
    TSharedRef<SWidget> BuildResult();
    TSharedRef<SWidget> BuildStats();
    void WriteAwards(const AHouseGameState& Game);
    void WriteStats(const AHouseGameState& Game);
    TSharedRef<SWidget> BuildAward(const FHouseAward& Award, int32 Index) const;
    TSharedRef<SWidget> BuildRow(const FHousePlayerSummary& Row) const;
    /** As this player may see it: Streamer Mode hides the names of the others. */
    FString GetName(const FHousePlayerSummary& Row) const;
    void GoToLobby();

    AHouseController* Controller() const;
    const AHouseGameState* State() const;
    bool DidMomWin() const;
    bool IsHost() const;
    bool CanPlayAgain() const;
    /** Leaving would end a session in the editor. */
    bool CanLeave() const;
    bool IsResultReady() const;
    double GetElapsedReal() const;
    float GetResultAge() const;
    /** Between the menu and the photos, or within either. */
    bool Navigate(const FIntPoint& Direction, uint32 UserIndex) const;

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    HouseMenu::FKit Kit;
    TSharedPtr<SHouseLetterbox> Letterbox;
    TSharedPtr<SBox> Climax;
    TSharedPtr<SWidget> Rail;
    TSharedPtr<SWidget> Stats;
    TSharedPtr<SHousePolaroidWall> Polaroids;
    TSharedPtr<SVerticalBox> Awards;
    TSharedPtr<SVerticalBox> Rows;
    TSharedPtr<SButton> PlayAgain;
    TSharedPtr<SButton> Lobby;
    TSharedPtr<SButton> StatsButton;
    FString WrittenAwards;
    FString WrittenRows;
    double FallbackShownAt = 0.0;
    double ResultAt = -1.0;
    float StatsAge = 0.f;
    int32 ChimesPlayed = 0;
    bool bStats = false;
    bool bNeedsFocus = false;
    bool bVisible = false;
};
