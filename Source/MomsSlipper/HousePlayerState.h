#pragma once

#include "GameFramework/PlayerState.h"
#include "HouseKidColors.h"
#include "HouseTypes.h"
#include "HousePlayerState.generated.h"

UCLASS()
class AHousePlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    EHouseRole HouseRole = EHouseRole::Waiting;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    bool bCaught = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SlipperBonks = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float FirstBonkSeconds = -1.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 KidsRescued = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 PropsYeeted = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    int32 SneezesSuppressed = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float TimeHiddenSeconds = 0.f;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Round")
    float TimeSurvivedSeconds = 0.f;

    UPROPERTY(ReplicatedUsing = OnRep_Emote)
    FHouseEmoteEvent EmoteEvent;

    /** This player's outfit colour as a kid, from HouseKidColors. Handed out on join and kept, also while they play Mom. */
    UPROPERTY(ReplicatedUsing = OnRep_ColorIndex, BlueprintReadOnly, Category = "Round")
    uint8 ColorIndex = HouseKidColors::None;

    /** Server only: takes the first colour nobody else in the house wears. */
    void AssignColor();

    /** Server only. Returns false when the player is pressing faster than the spam limit. */
    bool TriggerEmote(EHouseEmote Emote);
    /** True while EmoteEvent is recent enough to show, so late joiners do not replay it. */
    bool HasFreshEmote() const;

    void ResetRoundStats();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UFUNCTION()
    void OnRep_Emote();

    UFUNCTION()
    void OnRep_ColorIndex();
};
