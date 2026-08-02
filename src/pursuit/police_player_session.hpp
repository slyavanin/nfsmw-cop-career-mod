#pragma once

#include <cstdint>

namespace cpa {

enum class PolicePursuitPhase : std::uint8_t {
    Patrol,
    Candidate,
    JoinPending,
    JoinFailed,
    Active,
    Cooldown,
    Finished,
};

class PolicePlayerPursuitSession {
public:
    void Reset();
    void SelectCandidate(
        void* targetSimable,
        std::uint32_t targetWorldGeneration = 0);
    void BeginJoin(
        void* playerVehicle, void* targetSimable,
        std::uint32_t timestamp,
        std::uint32_t targetWorldGeneration = 0);
    bool Activate(
        void* pursuit, void* targetSimable,
        std::uint32_t targetWorldGeneration = 0);
    void FailJoin();
    void SetCooldown(bool cooldown);
    void Finish();

    bool IsJoining() const;
    bool HasJoinFailed() const;
    bool IsActive() const;
    bool OwnsPursuit(void* pursuit) const;

    PolicePursuitPhase phase = PolicePursuitPhase::Patrol;
    void* playerVehicle = nullptr;
    void* candidateTarget = nullptr;
    void* activeTarget = nullptr;
    void* activePursuit = nullptr;
    std::uint32_t candidateWorldGeneration = 0;
    std::uint32_t activeWorldGeneration = 0;
    std::uint32_t joinStartedAt = 0;
};

}  // namespace cpa
