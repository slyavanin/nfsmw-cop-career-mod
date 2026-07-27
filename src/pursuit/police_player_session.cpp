#include "pursuit/police_player_session.hpp"

namespace cpa {

void PolicePlayerPursuitSession::Reset() {
    phase = PolicePursuitPhase::Patrol;
    playerVehicle = nullptr;
    candidateTarget = nullptr;
    activeTarget = nullptr;
    activePursuit = nullptr;
    joinStartedAt = 0;
}

void PolicePlayerPursuitSession::SelectCandidate(
    void* targetSimable) {
    if (IsActive() || IsJoining() || HasJoinFailed()) return;
    candidateTarget = targetSimable;
    phase = targetSimable
        ? PolicePursuitPhase::Candidate
        : PolicePursuitPhase::Patrol;
}

void PolicePlayerPursuitSession::BeginJoin(
    void* vehicle, void* targetSimable,
    std::uint32_t timestamp) {
    playerVehicle = vehicle;
    candidateTarget = targetSimable;
    activeTarget = nullptr;
    activePursuit = nullptr;
    joinStartedAt = timestamp;
    phase = PolicePursuitPhase::JoinPending;
}

bool PolicePlayerPursuitSession::Activate(
    void* pursuit, void* targetSimable) {
    if (!pursuit || !targetSimable) return false;
    if (candidateTarget && candidateTarget != targetSimable) {
        return false;
    }
    activePursuit = pursuit;
    activeTarget = targetSimable;
    candidateTarget = targetSimable;
    phase = PolicePursuitPhase::Active;
    return true;
}

void PolicePlayerPursuitSession::FailJoin() {
    phase = PolicePursuitPhase::JoinFailed;
    activeTarget = nullptr;
    activePursuit = nullptr;
}

void PolicePlayerPursuitSession::SetCooldown(bool cooldown) {
    if (!activePursuit) return;
    phase = cooldown
        ? PolicePursuitPhase::Cooldown
        : PolicePursuitPhase::Active;
}

void PolicePlayerPursuitSession::Finish() {
    phase = PolicePursuitPhase::Finished;
    activePursuit = nullptr;
    activeTarget = nullptr;
}

bool PolicePlayerPursuitSession::IsJoining() const {
    return phase == PolicePursuitPhase::JoinPending;
}

bool PolicePlayerPursuitSession::HasJoinFailed() const {
    return phase == PolicePursuitPhase::JoinFailed;
}

bool PolicePlayerPursuitSession::IsActive() const {
    return phase == PolicePursuitPhase::Active ||
        phase == PolicePursuitPhase::Cooldown;
}

bool PolicePlayerPursuitSession::OwnsPursuit(
    void* pursuit) const {
    return IsActive() && activePursuit == pursuit;
}

}  // namespace cpa
