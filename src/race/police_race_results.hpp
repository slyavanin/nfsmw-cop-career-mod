#pragma once
#include "platform/sdk.hpp"

#include "race/race_status.hpp"

namespace cpa
{
// Police outcome policy composed from borrowed game objects. No native
// pointers are retained across calls or frontend/world transitions.
class PoliceRaceResults final
{
public:
    // Publish standings only; does not advance the native race scenario.
    static bool Publish(const nfs::GRaceStatusView& race, native::ISimable* player, bool victory);
    // Verify/record the career win without replaying finish rewards.
    static bool EnsureCareerWin(const nfs::GRaceStatusView& race, native::ISimable* player);
    // Call once per victory. Success means queued, not transition completed.
    // The activity key is output only and is zero on failure.
    static bool QueueBossVictory(
        const nfs::GRaceStatusView& race,
        native::ISimable* player,
        std::uint32_t& queuedActivityKey
    );
};
} // namespace cpa
