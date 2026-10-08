#include "hud/hud_system.hpp"
#include "hud/action_settings_menu.hpp"

namespace cpa::runtime
{
bool CHudSystem::AppendActionSettingsRow(void* screen, std::uint32_t labelHash, int channel)
{
    return nfs::ActionSettingsMenuView(screen).AppendRow(labelHash, channel);
}

void CHudSystem::UpdateActionSettingsRows(void* screen, std::size_t count)
{
    nfs::ActionSettingsMenuView(screen).UpdateRows(count);
}

void CHudSystem::RedrawActionSettings(void* screen)
{
    nfs::ActionSettingsMenuView(screen).Redraw();
}
} // namespace cpa::runtime
