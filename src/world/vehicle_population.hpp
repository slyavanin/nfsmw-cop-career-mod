#pragma once

#include <array>
#include <cstdint>

#include "nfs/vehicle.hpp"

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
    struct Racer
    {
        std::uint32_t handle = 0;
        bool started = false;
        bool retiring = false;
        std::uint32_t distantSince = 0;
    };

    std::array<Racer, MaximumRacers> m_racers{};
    std::uint32_t m_nextSpawn = 0;
    std::uint32_t m_nextUpdate = 0;
    bool m_wasReady = false;
};
} // namespace cpa
