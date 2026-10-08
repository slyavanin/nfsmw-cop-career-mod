#pragma once

#include "ui/controls/icon_option.hpp"
#include "ui/controls/grid_menu.hpp"
#include "ui/controls/menu_toggle.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/quick_race_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <list>

namespace cpa::runtime
{
// Owns stable callback bindings; native screens own the created options.
class CMenuControls final
{
public:
    CMenuControls() = default;
    CMenuControls(const CMenuControls&) = delete;
    CMenuControls& operator=(const CMenuControls&) = delete;

    // Call from live menu callbacks after their native contracts are validated.
    // AddOption transfers the allocated options to the native menu.
    nfs::IconOptionView CreateMenuIconOption(std::uint32_t icon, std::uint32_t label, std::uint32_t auxiliary);
    nfs::GridMenuOptionView CreateGridMenuOption(std::uint32_t icon, std::uint32_t language);
    bool InitializeMenuToggles();
    // Native toggle-list screens only, during their build callback. Descriptors
    // are copied; repeated IDs share a binding. The screen owns the widget.
    bool AddMenuToggle(void* screen, const MenuToggle& toggle);

private:
    struct MenuToggleBinding
    {
        MenuToggle descriptor;
        std::array<std::uintptr_t, nfs::mw05::quick_race_options::VirtualCount> vtable{};
    };
    static void CPA_FASTCALL OnMenuToggleReact(void* option, void*, const char*, std::uint32_t message);
    static void CPA_FASTCALL OnMenuToggleRefresh(void* option, void*);
    MenuToggleBinding* FindMenuToggle(void* option);
    // Stable storage outlives all native options; no screen/widget pointers retained.
    std::list<MenuToggleBinding> m_menuToggles;
    std::array<std::uintptr_t, nfs::mw05::quick_race_options::VirtualCount> m_menuToggleVtable{};
    bool m_menuTogglesReady = false;
};
} // namespace cpa::runtime
