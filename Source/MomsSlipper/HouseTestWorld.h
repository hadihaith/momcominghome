#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace HouseTestWorld
{
    /** Ends a world the way changing maps does: a sound still playing would keep all of it in memory. */
    inline void Destroy(UWorld& World)
    {
        World.EndPlay(EEndPlayReason::RemovedFromWorld);
        if (FAudioDevice* Audio = World.GetAudioDeviceRaw()) { Audio->Flush(&World); }
        World.DestroyWorld(false);
        GEngine->DestroyWorldContext(&World);
    }
}

#endif
