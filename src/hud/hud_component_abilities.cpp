#include "hud/hud_component.hpp"

#include "audio/audio_component.hpp"
#include "backup/backup_component.hpp"
#include "career/career_component.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_component.hpp"
#include "runtime/types/police_configuration.hpp"

namespace cpa::runtime
{
using namespace cpa::hooks;

void HudComponent::InstallAbilityKeyPatches()
{
    m_abilityKeyPatcher.Update(
        m_config.m_abilityKeys,
        sizeof(m_config.m_abilityKeys) / sizeof(m_config.m_abilityKeys[0]),
        m_log
    );
}
} // namespace cpa::runtime
