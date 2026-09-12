#include "audio/police_siren.hpp"

namespace cpa
{
CPoliceSiren::CPoliceSiren() = default;

void CPoliceSiren::Reset()
{
    m_state = {};
    m_state.m_bMixerMuted = true;
    m_state.m_nLiveState = -1;
    m_state.m_dwModeChangedAt = 0;
    m_diagnostics = {};
}

void CPoliceSiren::ResetController()
{
    m_state.m_pController = nullptr;
    m_state.m_pOwner = nullptr;
    m_state.m_pPlayerSimable = nullptr;
    m_state.m_primaryMixer = {};
    m_state.m_activeMixer = {};
    m_state.m_bMixerMuted = true;
    m_state.m_nLiveState = -1;
    m_state.m_dwModeChangedAt = 0;
    m_state.m_nBasePitchCents = 0;
    m_state.m_nPitchCents = 0;
}

void CPoliceSiren::RecordContainer(void* pContainer)
{
    if (!pContainer)
    {
        return;
    }
    const LONG index = InterlockedIncrement(&m_state.m_nContainerWriteIndex) - 1;
    m_state.m_pRecentContainers[static_cast<unsigned>(index) % SPoliceSirenState::MAX_RECENT_CONTAINERS] = pContainer;
}

bool CPoliceSiren::HasRecordedContainer(void* pContainer) const
{
    if (!pContainer)
    {
        return false;
    }
    for (void* pRecorded : m_state.m_pRecentContainers)
    {
        if (pRecorded == pContainer)
        {
            return true;
        }
    }
    return false;
}

SPoliceSirenState& CPoliceSiren::GetState()
{
    return m_state;
}

SPoliceSirenDiagnostics& CPoliceSiren::GetDiagnostics()
{
    return m_diagnostics;
}
} // namespace cpa
