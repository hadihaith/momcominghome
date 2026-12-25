#pragma once

#include "CoreMinimal.h"
#include "HouseBots.h"
#include "HouseGameplayHud.h"

class APlayerController;
class AHouseCharacter;
class AHousePlayerState;

/**
 * Whether the viewer's screen may point out the target: two kids, or two seekers, and never oneself. Mom's side is never
 * shown a kid and kids are never shown Mom's side, in any mode or state. Everything above a teammate's head goes through here.
 */
bool ShouldShowTeammateTooltip(const AHousePlayerState* Viewer, const AHousePlayerState* Target);

/**
 * Over the heads of the local player's own team: a small arrow through walls and far away, a name up close, and a call for
 * help from a kid who is being carried or sits in the playpen. Every frame starts from the rule above, so somebody who
 * changes sides is gone at once on both ends.
 */
class SHouseTeamIndicators final : public SHouseHudZone
{
public:
    static constexpr float NearDistance = 900.f;

    struct FTag
    {
        int32 PlayerId = INDEX_NONE;
        FString Name;
        FLinearColor Color = FLinearColor::White;
        EHouseKidStatus Status = EHouseKidStatus::Free;
        /** Over their head. */
        FVector Place = FVector::ZeroVector;
        float Distance = 0.f;
        /** Nothing stands between the camera and them. */
        bool bInSight = false;
        /** 0 is the arrow and 1 the name. */
        float Open = 0.f;
        float Voice = 0.f;
        float Level = 0.f;
        double NextLook = 0.0;
        double NextName = 0.0;

        bool NeedsHelp() const { return Status == EHouseKidStatus::Carried || Status == EHouseKidStatus::Caged; }
    };

    virtual void Advance(const FHouseHudView& View, const AHouseHUD& HUD, float DeltaSeconds) override;
    virtual bool IsResting() const override { return Num() == 0; }
    void Clear();
    int32 Num() const;
    const FTag* Find(int32 PlayerId) const;

protected:
    virtual void PaintZone(const FHouseHudPainter& Painter) const override;

private:
    void Follow(FTag& Mark, const AHousePlayerState& Member, const AHouseCharacter& Body, const FHouseHudView& View,
        const APlayerController& Player, bool bNames, float DeltaSeconds);
    void PaintMark(const FHouseHudPainter& Painter, const FTag& Mark, FVector2f Point, float Width, float Open) const;
    void PaintWave(const FHouseHudPainter& Painter, const FTag& Mark, FVector2f Left) const;

    /** One for everybody the house has room for, kept so that nothing is allocated during a round. */
    FTag Tags[HouseBots::MostPlayers];
    TWeakObjectPtr<const APlayerController> Viewer;
};
