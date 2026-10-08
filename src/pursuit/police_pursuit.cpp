#include "pursuit/police_pursuit.hpp"
#include "platform/mw05/types.hpp"

namespace cpa
{
CPolicePursuit::CPolicePursuit() = default;

void CPolicePursuit::Reset()
{
    ResetNativeRegistration();
    m_diagnostics = {};
    m_arrest = {};
    m_targetSelector.Reset();
}

void CPolicePursuit::ResetNativeRegistration()
{
    m_session.Reset(m_continuation.IsPending() || m_targetSelector.IsInProgress());
    m_requestTarget.Reset();
    m_pPlayerTarget = nullptr;
    m_pNativePursuit = nullptr;
    m_pRegisteredVehicle = nullptr;
    m_pLastRegisteredTask = nullptr;
    m_pPendingVehicle.Exchange(nullptr);
    m_pRequestInFlightVehicle = nullptr;
    m_bNativeJoinFailed = false;
    m_dwJoinFailureUntil = 0;
    m_targetSelector.Reset();
}

nfs::CAITarget& CPolicePursuit::GetRequestTarget()
{
    return m_requestTarget;
}

PoliceTargetSelector& CPolicePursuit::GetTargetSelector()
{
    return m_targetSelector;
}

native::AITarget*& CPolicePursuit::GetPlayerTarget()
{
    return m_pPlayerTarget;
}

void CPolicePursuit::SetRegistration(
    native::IPursuit* pursuit, native::IVehicle* vehicle)
{
    m_pNativePursuit = pursuit;
    m_pRegisteredVehicle = vehicle;
}

native::IPursuit* CPolicePursuit::GetNativePursuit() const
{
    return m_pNativePursuit;
}

native::IVehicle* CPolicePursuit::GetRegisteredVehicle() const
{
    return m_pRegisteredVehicle;
}

native::IPursuit*& CPolicePursuit::GetLastRegisteredTask()
{
    return m_pLastRegisteredTask;
}

AtomicPointer<native::IVehicle>& CPolicePursuit::GetPendingVehicle()
{
    return m_pPendingVehicle;
}

native::IVehicle*& CPolicePursuit::RequestInFlightVehicle()
{
    return m_pRequestInFlightVehicle;
}

bool& CPolicePursuit::HasNativeJoinFailed()
{
    return m_bNativeJoinFailed;
}

DWORD& CPolicePursuit::GetJoinFailureUntil()
{
    return m_dwJoinFailureUntil;
}

SPolicePursuitDiagnostics& CPolicePursuit::GetDiagnostics()
{
    return m_diagnostics;
}

SPolicePursuitArrest& CPolicePursuit::GetArrest()
{
    return m_arrest;
}
} // namespace cpa
