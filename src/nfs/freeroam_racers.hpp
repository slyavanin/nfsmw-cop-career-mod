#pragma once

#include <array>
#include <cstdint>

#include "nfs/vehicle.hpp"

namespace cpa::nfs {

// Called only on the gameplay thread. Saved identities are handles, never
// pointers into the outgoing world or temporary GRacerInfo records.
class CFreeroamRacers final {
public:
    void Update(const IVehicleView& player, bool enabled, bool paused,
                std::uint32_t now);
    bool KeepsVehicle(const IVehicleView& vehicle) const;

private:
    struct Racer {
        std::uint32_t handle = 0;
        bool started = false;
        bool retiring = false;
        std::uint32_t distantSince = 0;
    };
    std::array<Racer, 3> m_racers{};
    std::uint32_t m_nextSpawn = 0;
    std::uint32_t m_nextUpdate = 0;
    bool m_wasReady = false;
};

} // namespace cpa::nfs
