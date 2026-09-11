#include "pursuit/police_pursuit.hpp"

namespace cpa
{
CPolicePursuit::CPolicePursuit() = default;

void CPolicePursuit::Reset()
{
    ResetNativeRegistration();
    ResetTargets();
    m_detection = {};
    m_diagnostics = {};
    m_diagnostics.m_nLastCopCount = -1;
    m_diagnostics.m_nLastTargetCount = -1;
    m_arrest = {};
    m_radio.Clear();
    m_bullhorn.Clear();
    m_suspectObservations.Reset();
    m_music.Reset();
    m_targetSelector.Reset();
}

void CPolicePursuit::ResetNativeRegistration()
{
    m_session.Reset();
    m_requestTarget.Reset();
    m_pPlayerTarget = nullptr;
    m_pNativePursuit = nullptr;
    m_pRegisteredVehicle = nullptr;
    m_pLastRegisteredTask = nullptr;
    InterlockedExchangePointer(&m_pPendingVehicle, nullptr);
    m_pRequestInFlightVehicle = nullptr;
    m_bNativeJoinFailed = false;
    m_dwJoinFailureUntil = 0;
    m_targetSelector.Reset();
}

void CPolicePursuit::ResetTargets()
{
    for (auto& target : m_targets)
    {
        target = {};
    }
    m_nTargetCount = 0;
    m_pFocusTarget = nullptr;
    m_dwNextRetargetTime = 0;
}

PolicePlayerPursuitSession& CPolicePursuit::GetSession()
{
    return m_session;
}

PolicePursuitRequestTarget& CPolicePursuit::GetRequestTarget()
{
    return m_requestTarget;
}

PoliceRadioController& CPolicePursuit::GetRadio()
{
    return m_radio;
}

PoliceBullhornController& CPolicePursuit::GetBullhorn()
{
    return m_bullhorn;
}

CPoliceSuspectObservationController& CPolicePursuit::GetSuspectObservations()
{
    return m_suspectObservations;
}

CPolicePursuitMusic& CPolicePursuit::GetMusic()
{
    return m_music;
}

PoliceTargetSelector& CPolicePursuit::GetTargetSelector()
{
    return m_targetSelector;
}

PursuitTarget* CPolicePursuit::GetTargets()
{
    return m_targets;
}

int CPolicePursuit::GetTargetCount() const
{
    return m_nTargetCount;
}

int& CPolicePursuit::TargetCount()
{
    return m_nTargetCount;
}

PursuitTarget* CPolicePursuit::FindTarget(void* pSimable)
{
    if (!pSimable)
    {
        return nullptr;
    }
    for (int i = 0; i < m_nTargetCount; ++i)
    {
        if (m_targets[i].simable == pSimable)
        {
            return &m_targets[i];
        }
    }
    return nullptr;
}

void*& CPolicePursuit::FocusTarget()
{
    return m_pFocusTarget;
}

void*& CPolicePursuit::PlayerTarget()
{
    return m_pPlayerTarget;
}

void*& CPolicePursuit::NativePursuit()
{
    return m_pNativePursuit;
}

void*& CPolicePursuit::RegisteredVehicle()
{
    return m_pRegisteredVehicle;
}

void*& CPolicePursuit::LastRegisteredTask()
{
    return m_pLastRegisteredTask;
}

void* volatile& CPolicePursuit::PendingVehicle()
{
    return m_pPendingVehicle;
}

void*& CPolicePursuit::RequestInFlightVehicle()
{
    return m_pRequestInFlightVehicle;
}

DWORD& CPolicePursuit::NextRetargetTime()
{
    return m_dwNextRetargetTime;
}

bool& CPolicePursuit::NativeJoinFailed()
{
    return m_bNativeJoinFailed;
}

DWORD& CPolicePursuit::JoinFailureUntil()
{
    return m_dwJoinFailureUntil;
}

SPolicePursuitDetection& CPolicePursuit::GetDetection()
{
    return m_detection;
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
