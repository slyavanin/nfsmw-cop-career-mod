#include "audio/audio_component.hpp"
#include "nfs/mw05/types.hpp"

#include "core/code_patch.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_component.hpp"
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

AudioComponent::AudioComponent(
    void (*log)(const char*),
    const SPoliceConfiguration& config,
    const SPoliceHookState& hooks,
    HudComponent& hud,
    PursuitComponent& pursuit,
    RaceComponent& race,
    TargetingComponent& targeting
) :
    m_log(log),
    m_config(config),
    m_hooks(hooks),
    m_hudComponent(hud),
    m_pursuitComponent(pursuit),
    m_raceComponent(race),
    m_targetingComponent(targeting)
{
}

void AudioComponent::UpdatePlayerPoliceLights(native::IVehicle* playerVehicle, bool active)
{
    if (m_pursuitComponent.Player().GetLights().m_pVehicle != playerVehicle)
    {
        if (GameMemory::IsReadable(m_pursuitComponent.Player().GetLights().m_pVehicle))
        {
            IVehicleView(m_pursuitComponent.Player().GetLights().m_pVehicle).SetPoliceLights(false);
        }
        m_pursuitComponent.Player().GetLights().m_pVehicle = GameMemory::IsReadable(playerVehicle)
                                                                 ? playerVehicle
                                                                 : nullptr;
        m_pursuitComponent.Player().GetLights().m_nActiveChannels = 0u;
    }
    const std::uint32_t desiredChannels = active ? game::vehicle_light::PoliceAll : 0u;
    if (!m_pursuitComponent.Player().GetLights().m_pVehicle || m_pursuitComponent.Player().GetLights().m_nActiveChannels
        == desiredChannels)
    {
        return;
    }
    auto vehicle = IVehicleView(m_pursuitComponent.Player().GetLights().m_pVehicle);
    const std::uint32_t disabledChannels = m_pursuitComponent.Player().GetLights().m_nActiveChannels & ~desiredChannels;
    const std::uint32_t enabledChannels = desiredChannels & ~m_pursuitComponent.Player().GetLights().m_nActiveChannels;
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
    m_pursuitComponent.Player().GetLights().m_nActiveChannels = desiredChannels;
    m_log(
        active ? "native PlayerCar police-light channels enabled" : "native PlayerCar police-light channels disabled"
    );
}

bool AudioComponent::PolicePlayerEmergencyEquipmentActive()
{
    return m_pursuitComponent.PlayerPursuitPresentationActive() || m_pursuitComponent.PursuitContinuation().
           IsJoinPending() || (m_pursuitComponent.Pursuit().GetTargetSelector().IsInProgress() && m_pursuitComponent.
                               Pursuit().GetSession().IsJoining());
}
} // namespace cpa::runtime
