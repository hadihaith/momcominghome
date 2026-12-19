#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class USkeletalMeshComponent;

/** The outfit colours that tell the kids apart. AHousePlayerState::ColorIndex picks one for every player. */
namespace HouseKidColors
{
    inline constexpr int32 Count = 8;
    /** A player who has not been given a colour yet. */
    inline constexpr uint8 None = 255;

    const TCHAR* GetName(int32 Index);
    /** Linear, for materials, lights and Slate. Out-of-range indices wrap; None is the baby's own sage green. */
    FLinearColor Get(int32 Index);
    /** Dyes the baby's knitted pajamas and diaper band, and tints the diaper. Skin, hair and face keep their own colours. */
    void DyeOutfit(USkeletalMeshComponent& Body, UMaterialInterface* Outfit, int32 Index);
}
