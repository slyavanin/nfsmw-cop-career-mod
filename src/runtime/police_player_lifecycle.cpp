#include "runtime/police_player_lifecycle.hpp"

namespace cpa
{

bool SPolicePlayerCoreCapabilities::IsReady() const
{
    return m_bFindInterface &&
        m_bCopManagerUpdate &&
        m_bCopManagerAddVehicle &&
        m_bHudTick;
}

void CPolicePlayerLifecycle::SetCoreCapabilities(
    const SPolicePlayerCoreCapabilities& capabilities)
{
    m_capabilities = capabilities;
    if (!m_capabilities.IsReady())
    {
        Detach();
    }
}

bool CPolicePlayerLifecycle::IsCoreReady() const
{
    return m_capabilities.IsReady();
}

bool CPolicePlayerLifecycle::ShouldRun(
    const SPolicePlayerFrameContext& frame) const
{
    return IsCoreReady() &&
        frame.m_bPoliceVehicle &&
        frame.m_bDrivingSessionActive &&
        !frame.m_bLoading &&
        frame.m_pSimable &&
        frame.m_pVehicle;
}

bool CPolicePlayerLifecycle::BeginBinding(
    void* pSimable,
    void* pVehicle)
{
    if (!IsCoreReady() || !pSimable || !pVehicle)
    {
        return false;
    }

    const bool newBinding =
        m_phase == EPolicePlayerLifecyclePhase::Detached ||
        m_phase == EPolicePlayerLifecyclePhase::Suspended ||
        !IsBoundTo(pSimable, pVehicle);
    if (newBinding)
    {
        AdvanceGeneration();
        m_pSimable = pSimable;
        m_pVehicle = pVehicle;
        m_phase = EPolicePlayerLifecyclePhase::Binding;
    }
    return newBinding;
}

void CPolicePlayerLifecycle::EnterPatrol()
{
    if (m_phase != EPolicePlayerLifecyclePhase::Detached)
    {
        m_phase = EPolicePlayerLifecyclePhase::Patrol;
    }
}

void CPolicePlayerLifecycle::EnterPursuit()
{
    if (m_phase != EPolicePlayerLifecyclePhase::Detached)
    {
        m_phase = EPolicePlayerLifecyclePhase::Pursuit;
    }
}

void CPolicePlayerLifecycle::Suspend()
{
    if (m_phase != EPolicePlayerLifecyclePhase::Detached)
    {
        m_phase = EPolicePlayerLifecyclePhase::Suspended;
    }
    m_bRaceActive = false;
}

void CPolicePlayerLifecycle::Detach()
{
    m_phase = EPolicePlayerLifecyclePhase::Detached;
    m_pSimable = nullptr;
    m_pVehicle = nullptr;
    m_bRaceActive = false;
}

bool CPolicePlayerLifecycle::HoldsPoliceRole() const
{
    return m_phase != EPolicePlayerLifecyclePhase::Detached;
}

bool CPolicePlayerLifecycle::IsRuntimeActive() const
{
    return m_phase == EPolicePlayerLifecyclePhase::Patrol ||
        m_phase == EPolicePlayerLifecyclePhase::Pursuit;
}

bool CPolicePlayerLifecycle::WasRaceActive() const
{
    return m_bRaceActive;
}

void CPolicePlayerLifecycle::SetRaceActive(bool bActive)
{
    m_bRaceActive = bActive;
}

bool CPolicePlayerLifecycle::IsBoundTo(
    void* pSimable,
    void* pVehicle) const
{
    return m_pSimable == pSimable &&
        m_pVehicle == pVehicle;
}

EPolicePlayerLifecyclePhase
CPolicePlayerLifecycle::GetPhase() const
{
    return m_phase;
}

std::uint32_t
CPolicePlayerLifecycle::GetWorldGeneration() const
{
    return m_nWorldGeneration;
}

void CPolicePlayerLifecycle::AdvanceGeneration()
{
    ++m_nWorldGeneration;
    if (m_nWorldGeneration == 0)
    {
        ++m_nWorldGeneration;
    }
}

} // namespace cpa
