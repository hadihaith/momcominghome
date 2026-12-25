#pragma once

#include "CoreMinimal.h"
#include "HouseMenuKit.h"
#include "Widgets/SCompoundWidget.h"

class AHouseController;
class AHouseHUD;
class AHousePlayerState;
class SVerticalBox;
class UHouseVoiceClips;

namespace HouseRoster
{
    enum class EAction : uint8 { None, Kick, Ban, Vote };

    /** An action that waits for a second click. */
    struct FQuestion
    {
        EAction Action = EAction::None;
        int32 PlayerId = 0;
        FString Name;

        FText GetQuestion() const;
        FText GetConfirm() const;
        void Run(AHouseController& Player) const;
    };
}

/**
 * Everybody in the house, one line each: their outfit's colour, their name and, in the lobby, whether they are ready. What can be done
 * about somebody stays behind their [•••]. The lobby and the pause menu share it.
 */
class SHouseRosterList final : public SCompoundWidget
{
public:
    DECLARE_DELEGATE_OneParam(FOnAsk, const HouseRoster::FQuestion&);

    SLATE_BEGIN_ARGS(SHouseRosterList) : _Lobby(false) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AHouseHUD>, OwnerHUD)
        /** Ready checks, handing Mom on and sending bots home belong to the lobby. */
        SLATE_ARGUMENT(bool, Lobby)
        SLATE_EVENT(FOnAsk, OnAsk)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    /** Builds the lines again if anything in them changed. True when that lost the keyboard focus: whoever had it has left. */
    bool Refresh();
    /** Opens somebody's actions, or closes them again. One line at a time. */
    void Toggle(int32 PlayerId);

private:
    AHouseController* Controller() const;
    UHouseVoiceClips* Clips() const;
    TArray<TSharedRef<SWidget>> BuildActions(AHouseController& Player, const AHousePlayerState& Member);

    TWeakObjectPtr<AHouseHUD> OwnerHUD;
    HouseMenu::FKit Kit;
    FOnAsk OnAsk;
    bool bLobby = false;
    int32 OpenId = INDEX_NONE;
    FString Key;
    TSharedPtr<SVerticalBox> Rows;
    /** What Rows holds, by player id. */
    TMap<int32, TSharedPtr<SWidget>> Lines;
};
