#include "hud/hud_system.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/action_registry.hpp"
#include "platform/mw05/action_settings.hpp"

namespace cpa::runtime
{
namespace
{
using namespace nfs::action_settings;

template<class T> T& Field(void* p, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p) + offset);
}
template<class F> F Native(std::uintptr_t address) { return GameMemory::RebasedFunction<F>(address); }
} // namespace

bool CHudSystem::AppendActionSettingsRow(void* screen, std::uint32_t labelHash, int channel)
{
    auto* list = static_cast<std::uint8_t*>(screen) + kMenuList;
    // Native rows are allocated/constructed exactly as in 52AD4C..52AE06.
    for (int column = 0; column < 2; ++column)
    {
        auto* row = Native<void*(CPA_CDECL*)(std::size_t)>(kAllocate)(kRowSize);
        if (!row) return false;
        Native<void*(CPA_THISCALL*)(void*, std::uint32_t)>(kRowConstruct)(row, labelHash);
        Native<void(CPA_CDECL*)(char*, int, int, bool)>(kFormatBinding)(
            static_cast<char*>(row) + kRowText, 1, channel, column == 0);
        Native<void(CPA_THISCALL*)(void*, void*)>(kAppendRow)(list, row);
    }
    return true;
}

void CHudSystem::UpdateActionSettingsRows(void* screen, std::size_t count)
{
    auto* list = static_cast<std::uint8_t*>(screen) + kMenuList;
    const auto columns = Field<int>(screen, kMenuColumns);
    for (std::size_t i = 0; i < count; ++i)
        for (int column = 0; column < 2; ++column)
        {
            auto* row = Native<void*(CPA_THISCALL*)(void*, int)>(kRowAt)(
                list, static_cast<int>(kStockKeyboardRows + i) * columns + column);
            if (!row) continue;
            Native<void(CPA_CDECL*)(char*, int, int, bool)>(kFormatBinding)(
                static_cast<char*>(row) + kRowText, 1, nfs::action_registry::kStockChannels + i, column == 0);
        }
    RedrawActionSettings(screen);
}

void CHudSystem::RedrawActionSettings(void* screen)
{
    auto* list = static_cast<std::uint8_t*>(screen) + kMenuList;
    auto** vtable = Field<void**>(list, 0);
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(vtable[2])(list);
}
} // namespace cpa::runtime
