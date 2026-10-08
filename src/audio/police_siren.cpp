#include "audio/police_siren.hpp"

#include "platform/game_memory.hpp"

namespace cpa
{
CPoliceSiren::CPoliceSiren() = default;

void CPoliceSiren::Reset()
{
    m_containerWriteIndex = 0;
    for (auto& container : m_recentContainers)
    {
        container = nullptr;
    }
    m_state = {};
    m_state.m_bMixerMuted = true;
    m_state.m_nLiveState = -1;
    m_state.m_dwModeChangedAt = 0;
    m_diagnostics = {};
}

void CPoliceSiren::ResetController()
{
    m_state.m_pController = nullptr;
    m_state.m_pPendingInitialization = nullptr;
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

void CPoliceSiren::RecordContainer(game::CARSFX_Container* container)
{
    if (!container)
    {
        return;
    }
    const LONG index = InterlockedIncrement(&m_containerWriteIndex) - 1;
    m_recentContainers[static_cast<unsigned>(index) % MaximumRecentContainers] = container;
}

game::CARSFX_Container* CPoliceSiren::FindContainer(const game::VehicleAudioState* state) const
{
    if (!state)
    {
        return nullptr;
    }
    for (auto* container : m_recentContainers)
    {
        if (GameMemory::IsReadable(container, game::CARSFX_Container::MinimumReadableSize) && container->GetState() ==
            state)
        {
            return container;
        }
    }
    return nullptr;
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
