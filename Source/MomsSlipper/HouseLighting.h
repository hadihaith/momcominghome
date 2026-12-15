#pragma once

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"

namespace HouseLighting
{
    /**
     * L_House keeps each floor's unshadowed practicals on its own lighting channel so they cannot bleed
     * through the slab: channel 0 is the ground floor, 1 the upstairs and 2 the stair hall
     * (Scripts/build_second_floor.py). Anything that moves between floors receives all three.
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
}
