#pragma once

#include "nfs/mw05/types.hpp"

#include "pursuit/enums/police_player_session_enums.hpp"

#include <cstdint>

namespace cpa
{
class PolicePlayerPursuitSession
{
public:
    void Reset();
    void SelectCandidate(native::ISimable* targetSimable, std::uint32_t targetWorldGeneration = 0);
    void BeginJoin(
        native::IVehicle* playerVehicle,
        native::ISimable* targetSimable,
        std::uint32_t timestamp,
        std::uint32_t targetWorldGeneration = 0
    );
    bool Activate(native::IPursuit* pursuit, native::ISimable* targetSimable, std::uint32_t targetWorldGeneration = 0);
    void FailJoin();
    void SetCooldown(bool cooldown);
    void Finish();

    bool IsJoining() const;
    bool HasJoinFailed() const;
    bool IsActive() const;
    bool OwnsPursuit(native::IPursuit* pursuit) const;

    PolicePursuitPhase phase = PolicePursuitPhase::Patrol;
    native::IVehicle* playerVehicle = nullptr;
    native::ISimable* candidateTarget = nullptr;
    native::ISimable* activeTarget = nullptr;
    native::IPursuit* activePursuit = nullptr;
    std::uint32_t candidateWorldGeneration = 0;
    std::uint32_t activeWorldGeneration = 0;
    std::uint32_t joinStartedAt = 0;
};
} // namespace cpa
