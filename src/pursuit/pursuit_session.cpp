#include "platform/sdk.hpp"
#include "pursuit/pursuit_session.hpp"

namespace cpa
{
void PursuitSession::Reset(
    bool preserveOperation)
{
    if (!preserveOperation)
        m_status.operationId = 0;
    m_status.phase = PolicePursuitPhase::Patrol;
    m_status.playerVehicle = nullptr;
    m_status.candidateTarget = nullptr;
    m_status.activeTarget = nullptr;
    m_status.activePursuit = nullptr;
    m_status.candidateWorldGeneration = 0;
    m_status.activeWorldGeneration = 0;
    m_status.joinStartedAt = 0;
}

void PursuitSession::SelectCandidate(
    native::ISimable* targetSimable, std::uint32_t targetWorldGeneration)
{
    if (IsActive() || IsJoining() || HasJoinFailed())
    {
        return;
    }
    m_status.candidateTarget = targetSimable;
    m_status.candidateWorldGeneration = targetSimable ? targetWorldGeneration : 0;
    m_status.phase = targetSimable ? PolicePursuitPhase::Candidate : PolicePursuitPhase::Patrol;
}

void PursuitSession::BeginJoin(
    native::IVehicle* vehicle,
    native::ISimable* targetSimable,
    std::uint32_t timestamp,
    std::uint32_t targetWorldGeneration,
    bool continueOperation)
{
    if (!continueOperation || !m_lastOperation)
        ++m_lastOperation;
    m_status.operationId = m_lastOperation;
    m_status.playerVehicle = vehicle;
    m_status.candidateTarget = targetSimable;
    m_status.candidateWorldGeneration = targetWorldGeneration;
    m_status.activeTarget = nullptr;
    m_status.activePursuit = nullptr;
    m_status.activeWorldGeneration = 0;
    m_status.joinStartedAt = timestamp;
    m_status.phase = PolicePursuitPhase::JoinPending;
}

bool PursuitSession::Activate(
    native::IPursuit* pursuit, native::ISimable* targetSimable, std::uint32_t targetWorldGeneration)
{
    if (!pursuit || !targetSimable)
    {
        return false;
    }
    if (m_status.candidateTarget && m_status.candidateTarget != targetSimable)
    {
        return false;
    }
    if (m_status.candidateWorldGeneration && m_status.candidateWorldGeneration != targetWorldGeneration)
    {
        return false;
    }
    m_status.activePursuit = pursuit;
    m_status.activeTarget = targetSimable;
    m_status.candidateTarget = targetSimable;
    m_status.candidateWorldGeneration = targetWorldGeneration;
    m_status.activeWorldGeneration = targetWorldGeneration;
    m_status.phase = PolicePursuitPhase::Active;
    return true;
}

void PursuitSession::FailJoin()
{
    m_status.phase = PolicePursuitPhase::JoinFailed;
    m_status.activeTarget = nullptr;
    m_status.activePursuit = nullptr;
    m_status.activeWorldGeneration = 0;
}

void PursuitSession::SetCooldown(
    bool cooldown)
{
    if (!m_status.activePursuit)
    {
        return;
    }
    m_status.phase = cooldown ? PolicePursuitPhase::Cooldown : PolicePursuitPhase::Active;
}

void PursuitSession::Finish()
{
    m_status.phase = PolicePursuitPhase::Finished;
    m_status.activePursuit = nullptr;
    m_status.activeTarget = nullptr;
    m_status.activeWorldGeneration = 0;
}

bool PursuitSession::IsJoining() const
{
    return m_status.IsJoining();
}
bool PursuitSession::HasJoinFailed() const
{
    return m_status.HasJoinFailed();
}
bool PursuitSession::IsActive() const
{
    return m_status.IsActive();
}
bool PursuitSession::OwnsPursuit(
    native::IPursuit* pursuit) const
{
    return m_status.OwnsPursuit(pursuit);
}

bool PolicePursuitStatus::IsJoining() const
{
    return phase == PolicePursuitPhase::JoinPending;
}

bool PolicePursuitStatus::HasJoinFailed() const
{
    return phase == PolicePursuitPhase::JoinFailed;
}

bool PolicePursuitStatus::IsActive() const
{
    return phase == PolicePursuitPhase::Active || phase == PolicePursuitPhase::Cooldown;
}

bool PolicePursuitStatus::OwnsPursuit(
    native::IPursuit* pursuit) const
{
    return IsActive() && activePursuit == pursuit;
}
} // namespace cpa
