#pragma once

#include "nfs/perpetrator.hpp"

#include "nfs/cop_manager.hpp"
#include "nfs/cop_spawn_service.hpp"
#include "nfs/freeroam_racers.hpp"

namespace cpa::nfs
{
// Common access to AI services. Owns plugin adapters, not native world objects.
// Per-vehicle AI, pursuits and targets remain borrowed views obtained from their
// respective vehicle or cop manager; their lifetime belongs to the loaded world.
class CAISystem final
{
private:
    CopSpawnService m_copSpawn;
    CFreeroamRacers m_freeroamRacers;

public:
    CAISystem() = default;
    CAISystem(const CAISystem&) = delete;
    CAISystem& operator=(const CAISystem&) = delete;

    CopSpawnService* const pCopSpawn = &m_copSpawn;
    CFreeroamRacers* const pFreeroamRacers = &m_freeroamRacers;

    // Resolve on each access; never retain the returned view across loading.
    void UpdateRacerDriveTask(void* task, float dt) const;
    CAICopManager GetCopManager() const;
    CAICopManager GetCopManager(
    native::AICopManager* object
    ) const
    {
        return CAICopManager(object);
    }
    bool ReadPoliceRoster(native::AICopManager* manager, native::IVehicle*** data, int* capacity, int* count) const;
    IVehicleAIView GetVehicleAI(
    native::IVehicleAI* object
    ) const
    {
        return IVehicleAIView(object);
    }
    IPursuitAIView GetPursuitAI(
    native::IPursuitAI* object
    ) const
    {
        return IPursuitAIView(object);
    }
    IPursuitView GetPursuit(
    native::IPursuit* object
    ) const
    {
        return IPursuitView(object);
    }
    CAITarget GetTarget(
    native::AITarget* object
    ) const
    {
        return CAITarget(object);
    }
    IPerpetratorView GetPerpetrator(
    native::IPerpetrator* object
    ) const
    {
        return IPerpetratorView(object);
    }
    IPerpetratorView FindPerpetrator(
    const IVehicleView& vehicle
    ) const
    {
        return IPerpetratorView::Find(vehicle);
    }
};
} // namespace cpa::nfs
