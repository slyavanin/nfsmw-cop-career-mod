#include "ui/controls/action_settings_menu.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Action/ActionRegistryAbi.h>
#include "action/action_hooks.hpp"
#include <NFSMODSDK/Game.MW05/Action/ActionSettingsFunctionsAbi.h>

namespace cpa::nfs
{
namespace
{
namespace settings = mw05::abi::action_settings::functions;

using namespace mw05::abi::action_settings;

template <class T>
T& GetField(
    void* p, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p) + offset);
}
} // namespace

bool ActionSettingsMenu::AppendRow(
    std::uint32_t labelHash, int channel) const
{
    auto* list = static_cast<std::uint8_t*>(m_screen) + kMenuList;
    // Native rows are allocated/constructed exactly as in 52AD4C..52AE06.
    for (int column = 0; column < 2; ++column)
    {
        auto* row = settings::Allocate(kRowSize);
        if (!row)
            return false;
        settings::RowConstruct(row, labelHash);
        settings::FormatBinding(static_cast<char*>(row) + kRowText, 1, channel, column == 0);
        settings::AppendRow(list, row);
    }
    return true;
}

void ActionSettingsMenu::UpdateRows(
    std::size_t count) const
{
    auto* list = static_cast<std::uint8_t*>(m_screen) + kMenuList;
    const auto columns = GetField<int>(m_screen, kMenuColumns);
    for (std::size_t i = 0; i < count; ++i)
        for (int column = 0; column < 2; ++column)
        {
            auto* row = settings::RowAt(list, static_cast<int>(kStockKeyboardRows + i) * columns + column);
            if (!row)
                continue;
            settings::FormatBinding(
                static_cast<char*>(row) + kRowText, 1, mw05::abi::action_registry::kStockChannels + i, column == 0);
        }
    Redraw();
}

void ActionSettingsMenu::Redraw() const
{
    auto* list = static_cast<std::uint8_t*>(m_screen) + kMenuList;
    auto** vtable = GetField<void**>(list, 0);
    reinterpret_cast<void(NFSMOD_THISCALL*)(void*)>(vtable[kMenuRedrawSlot])(list);
}
} // namespace cpa::nfs
