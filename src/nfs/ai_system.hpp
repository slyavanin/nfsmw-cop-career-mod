#pragma once

#include "nfs/cop_manager.hpp"
#include "nfs/cop_spawn_service.hpp"
#include "nfs/freeroam_racers.hpp"
#include "nfs/sound_ai.hpp"

namespace cpa::nfs
{
// Common access to AI services. Owns plugin adapters, not native world objects.
// Per-vehicle AI, pursuits and targets remain borrowed views obtained from their
// respective vehicle or cop manager; their lifetime belongs to the loaded world.
class CAISystem final
{
private:
    SoundAiFacade m_soundAI;
    CopSpawnService m_copSpawn;
    CFreeroamRacers m_freeroamRacers;

public:
    CAISystem() = default;
    CAISystem(const CAISystem&) = delete;
    CAISystem& operator=(const CAISystem&) = delete;

    SoundAiFacade* const pSoundAI = &m_soundAI;
    CopSpawnService* const pCopSpawn = &m_copSpawn;
    CFreeroamRacers* const pFreeroamRacers = &m_freeroamRacers;

    // Resolve on each access; never retain the returned view across loading.
    CAICopManager GetCopManager() const;
};
} // namespace cpa::nfs
