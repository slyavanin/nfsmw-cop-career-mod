#include "audio/sound_system.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include "core/code_patch.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_system.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::IVehicleView;

using namespace cpa::hooks;

nfs::ActiveVehicleAudioList CSoundSystem::GetVehicleAudio() const
{
    return g_pGame->pPlatform->pMemory->ImageBase()
               ? nfs::ActiveVehicleAudioList::Get()
               : nfs::ActiveVehicleAudioList{};
}

void CSoundSystem::UpdatePlayerPoliceLights(native::IVehicle* playerVehicle, bool active)
{
    if (g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle != playerVehicle)
    {
        if (g_pGame->pPlatform->pMemory->IsReadable(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle))
        {
            g_pGame->pVehicles->GetVehicle(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle).SetPoliceLights(
                false
            );
        }
        g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle = g_pGame->pPlatform->pMemory->IsReadable(playerVehicle)
                                                                      ? playerVehicle
                                                                      : nullptr;
        g_pGame->pPlayer->PolicePlayer().GetLights().m_nActiveChannels = 0u;
    }
    const std::uint32_t desiredChannels = active ? game::vehicle_light::PoliceAll : 0u;
    if (!g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle || g_pGame->pPlayer->PolicePlayer().GetLights().
                                                                             m_nActiveChannels == desiredChannels)
    {
        return;
    }
    auto vehicle = g_pGame->pVehicles->GetVehicle(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle);
    const std::uint32_t disabledChannels = g_pGame->pPlayer->PolicePlayer().GetLights().m_nActiveChannels & ~
                                           desiredChannels;
    const std::uint32_t enabledChannels = desiredChannels & ~g_pGame->pPlayer->PolicePlayer().GetLights().
                                                                      m_nActiveChannels;
    bool updated = true;
    if (disabledChannels != 0u)
    {
        updated = vehicle.SetPoliceLightChannels(disabledChannels, false) && updated;
    }
    if (enabledChannels != 0u)
    {
        updated = vehicle.SetPoliceLightChannels(enabledChannels, true) && updated;
    }
    if (!updated)
    {
        return;
    }
    g_pGame->pPlayer->PolicePlayer().GetLights().m_nActiveChannels = desiredChannels;
    g_pGame->pPlatform->LogMessage(
        active ? "native PlayerCar police-light channels enabled" : "native PlayerCar police-light channels disabled"
    );
}

bool CSoundSystem::PolicePlayerEmergencyEquipmentActive()
{
    return g_pGame->pPursuit->PlayerPursuitPresentationActive() || g_pGame->pPursuit->PursuitContinuation().
                                                                            IsJoinPending() || (
               g_pGame->pPursuit->Pursuit().GetTargetSelector().IsInProgress() && g_pGame->pPlayer->Session().
               IsJoining());
}
} // namespace cpa::runtime
