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
    void SelectCandidate(void* targetSimable);
    void BeginJoin(
        void* playerVehicle, void* targetSimable,
        std::uint32_t timestamp);
    bool Activate(void* pursuit, void* targetSimable);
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
    std::uint32_t joinStartedAt = 0;
};

}  // namespace cpa
