#pragma once

#include "nfs/ai_system.hpp"
#include "nfs/collision_filters.hpp"
#include "nfs/interactive_music.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle_audio.hpp"

namespace cpa
{
// Process-lifetime entry point to the native game services. Systems own their
// adapter state; gameplay rules remain in the police components.
class CGame final
{
private:
    nfs::CAISystem m_ai;
    nfs::CInteractiveMusicFlow m_music;
    nfs::CPlayerBarrierFilter m_playerBarrierFilter;

public:
    CGame() = default;
    CGame(const CGame&) = delete;
    CGame& operator=(const CGame&) = delete;

    // Stable service addresses, not cached pointers into a loaded world.
    nfs::CAISystem* const pAI = &m_ai;
    nfs::CInteractiveMusicFlow* const pMusic = &m_music;
    nfs::CPlayerBarrierFilter* const pPlayerBarrierFilter = &m_playerBarrierFilter;

    // Resolve world-owned objects on each access. Returned views are borrowed
    // for this operation and must not survive loading or a race transition.
    nfs::ISimableView GetPlayer() const;
    nfs::GRaceStatusView GetRaceStatus() const;
    nfs::ActiveVehicleAudioList GetVehicleAudio() const;
};

extern CGame* const g_pGame;
} // namespace cpa
