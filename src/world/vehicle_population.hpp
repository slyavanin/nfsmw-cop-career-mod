#pragma once

#include <array>
#include <cstdint>

#include "nfs/vehicle.hpp"
#include "nfs/vehicle_customization.hpp"

namespace cpa
{
// Called only on the gameplay thread. Saved identities are handles, never
// pointers into the outgoing world or temporary GRacerInfo records.
class VehiclePopulation final
{
public:
    static constexpr std::size_t MaximumRacers = 3;
    void Reset();
    void Update(const nfs::IVehicleView& player, bool enabled, bool paused, std::uint32_t now);
    bool KeepsVehicle(const nfs::IVehicleView& vehicle) const;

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
        RacerState state = RacerState::Empty;
        std::uint32_t distantSince = 0;
        std::uint32_t nextPlacement = 0;
        nfs::VehicleCustomization customization;

        void Reset()
        {
            handle = 0;
            state = RacerState::Empty;
            distantSince = 0;
            nextPlacement = 0;
            customization.Reset();
        }
    };

    std::array<Racer, MaximumRacers> m_racers{};
    std::uint32_t m_nextSpawn = 0;
    std::uint32_t m_nextUpdate = 0;
    bool m_wasReady = false;
    unsigned m_lastPerformanceBand = 0;
};
} // namespace cpa
