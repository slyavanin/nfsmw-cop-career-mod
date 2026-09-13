#include "player/police_player_session.hpp"

namespace cpa
{
void PolicePlayerPursuitSession::Reset()
{
    phase = PolicePursuitPhase::Patrol;
    playerVehicle = nullptr;
    candidateTarget = nullptr;
    activeTarget = nullptr;
    activePursuit = nullptr;
    candidateWorldGeneration = 0;
    activeWorldGeneration = 0;
    joinStartedAt = 0;
}

void PolicePlayerPursuitSession::SelectCandidate(native::ISimable* targetSimable, std::uint32_t targetWorldGeneration)
{
    if (IsActive() || IsJoining() || HasJoinFailed())
    {
        return;
    }
    candidateTarget = targetSimable;
    candidateWorldGeneration = targetSimable ? targetWorldGeneration : 0;
    phase = targetSimable ? PolicePursuitPhase::Candidate : PolicePursuitPhase::Patrol;
}

void PolicePlayerPursuitSession::BeginJoin(
    native::IVehicle* vehicle,
    native::ISimable* targetSimable,
    std::uint32_t timestamp,
    std::uint32_t targetWorldGeneration
)
{
    playerVehicle = vehicle;
    candidateTarget = targetSimable;
    candidateWorldGeneration = targetWorldGeneration;
    activeTarget = nullptr;
    activePursuit = nullptr;
    activeWorldGeneration = 0;
    joinStartedAt = timestamp;
    phase = PolicePursuitPhase::JoinPending;
}

bool PolicePlayerPursuitSession::Activate(
    native::IPursuit* pursuit,
    native::ISimable* targetSimable,
    std::uint32_t targetWorldGeneration
)
{
    if (!pursuit || !targetSimable)
    {
        return false;
    }
    if (candidateTarget && candidateTarget != targetSimable)
    {
        return false;
    }
    if (candidateWorldGeneration && candidateWorldGeneration != targetWorldGeneration)
    {
        return false;
    }
    activePursuit = pursuit;
    activeTarget = targetSimable;
    candidateTarget = targetSimable;
    candidateWorldGeneration = targetWorldGeneration;
    activeWorldGeneration = targetWorldGeneration;
    phase = PolicePursuitPhase::Active;
    return true;
}

void PolicePlayerPursuitSession::FailJoin()
{
    phase = PolicePursuitPhase::JoinFailed;
    activeTarget = nullptr;
    activePursuit = nullptr;
    activeWorldGeneration = 0;
}

void PolicePlayerPursuitSession::SetCooldown(bool cooldown)
{
    if (!activePursuit)
    {
        return;
    }
    phase = cooldown ? PolicePursuitPhase::Cooldown : PolicePursuitPhase::Active;
}

void PolicePlayerPursuitSession::Finish()
{
    phase = PolicePursuitPhase::Finished;
    activePursuit = nullptr;
    activeTarget = nullptr;
    activeWorldGeneration = 0;
}

bool PolicePlayerPursuitSession::IsJoining() const
{
    return phase == PolicePursuitPhase::JoinPending;
}

bool PolicePlayerPursuitSession::HasJoinFailed() const
{
    return phase == PolicePursuitPhase::JoinFailed;
}

bool PolicePlayerPursuitSession::IsActive() const
{
    return phase == PolicePursuitPhase::Active || phase == PolicePursuitPhase::Cooldown;
}

bool PolicePlayerPursuitSession::OwnsPursuit(native::IPursuit* pursuit) const
{
    return IsActive() && activePursuit == pursuit;
}
} // namespace cpa
