#include "ui/hud/hud_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"

#include "audio/sound_system.hpp"
#include "pursuit/backup/backup_component.hpp"
#include "career/career_system.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

namespace cpa::runtime
{
using namespace cpa::hooks;

void CHudSystem::InstallAbilityKeyPatches()
{
    m_abilityKeyPatcher.Update(
        g_pGame->pPlatform->GetConfiguration().m_abilityKeys,
        sizeof(g_pGame->pPlatform->GetConfiguration().m_abilityKeys) / sizeof(g_pGame->pPlatform->GetConfiguration().
            m_abilityKeys[0]),
        NFSLog
    );
}
} // namespace cpa::runtime
