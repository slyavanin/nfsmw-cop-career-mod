#pragma once
#include "platform/sdk.hpp"

#include <array>
#include <cstdint>

#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "world/world_vehicle_ref.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/CarCustomization.h>

namespace cpa
{
// Called only on the gameplay thread. Saved identities are handles, never
// pointers into the outgoing world or temporary GRacerInfo records.
class VehiclePopulation final
{
public:
    static constexpr std::size_t MaximumRacers = 3;
    void Reset();

    void RequestMilestoneRacer()
    {
        if (!m_spawnRequested)
        {
            m_nextSpawn = 0u;
            m_nextUpdate = 0u;
            for (auto& racer : m_racers)
            {
                racer.nextPlacement = 0u;
            }
        }
        m_spawnRequested = true;
    }

    void ReleaseMilestoneRacer()
    {
        m_spawnRequested = false;
        m_milestoneRacer = {};
    }

    WorldVehicleRef GetMilestoneRacer() const;
    void Update(const nfs::IVehicle& player, bool enabled, bool paused, std::uint32_t now);
    bool KeepsVehicle(const nfs::IVehicle& vehicle) const;

private:
    enum class RacerState
    {
        Empty,
        Loading,
        WaitingForRoad,
        Active,
        Retiring
    };

    struct Racer
    {
        std::uint32_t handle = 0;
        std::uint64_t order = 0;
        RacerState state = RacerState::Empty;
        std::uint32_t distantSince = 0;
        std::uint32_t nextPlacement = 0;
        nfs::CarCustomization customization;

        void Reset()
        {
            handle = 0;
            order = 0;
            state = RacerState::Empty;
            distantSince = 0;
            nextPlacement = 0;
            customization.Reset();
        }
    };

    struct UpdateFrame;
    bool PrepareUpdate(const nfs::IVehicle& player, bool enabled, bool paused);
    bool EnsureNativeSupport();
    bool BeginScheduledUpdate(std::uint32_t now);
    void ResetDistanceTimers();
    void UpdateTrackedRacers(const UpdateFrame& frame);
    void UpdateTrackedRacer(Racer& entry, const UpdateFrame& frame);
    void TryPlaceRacer(Racer& entry, const nfs::IVehicle& vehicle, const UpdateFrame& frame);
    void UpdateActiveRacer(Racer& entry, const nfs::IVehicle& vehicle, const UpdateFrame& frame);
    void ScheduleSpawn(const UpdateFrame& frame);
    void RetireOldestIdleRacer(const UpdateFrame& frame);
    static bool SelectRacerModel(const nfs::IVehicle& player, std::uint32_t& key);
    void CreateRacer(Racer& entry, bool requested, const UpdateFrame& frame);

    // A foreground assignment must not wait for ambient retirement.
    std::array<Racer, MaximumRacers + 1u> m_racers{};
    WorldVehicleRef m_milestoneRacer{};
    std::uint64_t m_creationOrder = 0;
    std::uint32_t m_nextSpawn = 0;
    std::uint32_t m_nextUpdate = 0;
    bool m_wasReady = false;
    bool m_spawnRequested = false;
    unsigned m_lastPerformanceBand = 0;
};
} // namespace cpa
