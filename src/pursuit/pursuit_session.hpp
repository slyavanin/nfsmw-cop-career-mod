#pragma once

#include "platform/mw05/types.hpp"

#include "pursuit/pursuit_session_enums.hpp"

#include <cstdint>

namespace cpa
{
struct PolicePursuitStatus
{
    std::uint64_t operationId = 0;
    // Registration may precede activation; filled by CPursuitSystem when read.
    native::IPursuit* registeredPursuit = nullptr;
    native::IVehicle* registeredVehicle = nullptr;
    PolicePursuitPhase phase = PolicePursuitPhase::Patrol;
    native::IVehicle* playerVehicle = nullptr;
    native::ISimable* candidateTarget = nullptr;
    native::ISimable* activeTarget = nullptr;
    native::IPursuit* activePursuit = nullptr;
    std::uint32_t candidateWorldGeneration = 0;
    std::uint32_t activeWorldGeneration = 0;
    std::uint32_t joinStartedAt = 0;

    bool IsJoining() const;
    bool HasJoinFailed() const;
    bool IsActive() const;
    bool OwnsPursuit(native::IPursuit* pursuit) const;
};

// Private lifecycle component of CPolicePursuit; native objects are borrowed.
class PursuitSession
{
public:
    void Reset(bool preserveOperation = false);
    void SelectCandidate(native::ISimable* targetSimable, std::uint32_t targetWorldGeneration = 0);
    void BeginJoin(
        native::IVehicle* playerVehicle,
        native::ISimable* targetSimable,
        std::uint32_t timestamp,
        std::uint32_t targetWorldGeneration = 0,
        bool continueOperation = false);
    bool Activate(native::IPursuit* pursuit, native::ISimable* targetSimable, std::uint32_t targetWorldGeneration = 0);
    void FailJoin();
    void SetCooldown(bool cooldown);
    void Finish();

    bool IsJoining() const;
    bool HasJoinFailed() const;
    bool IsActive() const;
    bool OwnsPursuit(native::IPursuit* pursuit) const;

    PolicePursuitStatus ReadStatus() const
    {
        return m_status;
    }

private:
    PolicePursuitStatus m_status;
    std::uint64_t m_lastOperation = 0;
};
} // namespace cpa
