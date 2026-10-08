#include "player/police_player_lifecycle.hpp"
#include "platform/mw05/types.hpp"

namespace cpa
{
bool SPolicePlayerCoreCapabilities::IsReady() const
{
    return m_bFindInterface && m_bCopManagerUpdate && m_bCopManagerAddVehicle && m_bHudTick;
}

void CPolicePlayerLifecycle::SetCoreCapabilities(const SPolicePlayerCoreCapabilities& capabilities)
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

bool CPolicePlayerLifecycle::ShouldRun(const SPolicePlayerFrameContext& frame) const
{
    return IsCoreReady() && frame.m_bPoliceRole && frame.m_bDrivingSessionActive && !frame.m_bLoading &&
           frame.m_vehicle.IsValid();
}

bool CPolicePlayerLifecycle::BeginBinding(const CVehicle& vehicle)
{
    if (!IsCoreReady() || !vehicle.IsValid())
    {
        return false;
    }

    const bool newBinding = m_phase == EPolicePlayerLifecyclePhase::Detached || m_phase ==
                            EPolicePlayerLifecyclePhase::Suspended || !IsBoundTo(vehicle);
    if (newBinding)
    {
        m_vehicle = vehicle;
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
    m_vehicle = {};
    m_bRaceActive = false;
}

bool CPolicePlayerLifecycle::HoldsPoliceRole() const
{
    return m_phase != EPolicePlayerLifecyclePhase::Detached;
}

bool CPolicePlayerLifecycle::IsRuntimeActive() const
{
    return m_phase == EPolicePlayerLifecyclePhase::Patrol || m_phase == EPolicePlayerLifecyclePhase::Pursuit;
}

bool CPolicePlayerLifecycle::WasRaceActive() const
{
    return m_bRaceActive;
}

void CPolicePlayerLifecycle::SetRaceActive(bool bActive)
{
    m_bRaceActive = bActive;
}

bool CPolicePlayerLifecycle::IsBoundTo(const CVehicle& vehicle) const
{
    return m_vehicle.IsSame(vehicle);
}

EPolicePlayerLifecyclePhase CPolicePlayerLifecycle::GetPhase() const
{
    return m_phase;
}
} // namespace cpa
