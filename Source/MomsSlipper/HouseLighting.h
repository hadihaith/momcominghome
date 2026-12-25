#pragma once

#include "Components/LightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"

namespace HouseLighting
{
    /**
     * L_House keeps each floor's unshadowed practicals on its own lighting channel so they cannot bleed
     * through the slab: channel 0 is the ground floor, 1 the upstairs and 2 the stair hall
     * (Scripts/build_second_floor.py). The basement borrows the upstairs channel and the garage the stair hall's, each
     * too far away to notice (Scripts/build_yard_and_basement.py). Anything that moves between floors receives all three.
     */
    inline void ReceiveAllFloors(AActor& Actor)
    {
        TInlineComponentArray<UPrimitiveComponent*> Components(&Actor);
        for (UPrimitiveComponent* Component : Components)
        {
            if (Component && !(Component->LightingChannels.bChannel1 && Component->LightingChannels.bChannel2))
            {
                Component->SetLightingChannels(Component->LightingChannels.bChannel0, true, true);
            }
        }
    }

    /** For a light that stays put: the ground floor and yard, or the upstairs and the basement. */
    inline void LightFloorOf(ULightComponent& Light, const FVector& Place)
    {
        const bool bGround = Place.Z > -40.0 && Place.Z < 660.0;
        Light.SetLightingChannels(bGround, !bGround, false);
    }
}
