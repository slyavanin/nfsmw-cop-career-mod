#pragma once

#include "platform/native_function.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/types.hpp"
#include "platform/mw05/addresses.hpp"
#include "platform/mw05/milestone_menu.hpp"
#include "platform/mw05/quick_race_options.hpp"

namespace cpa::nfs::mw05::menu_functions
{
// Existing supported-build contracts; callers retain their installation checks.
inline constexpr NativeFunction<void*(CPA_CDECL*)(std::size_t)> AllocateIconOption{
    game::address::function::GameAllocate
};
inline constexpr NativeFunction<native::IconOption*(CPA_THISCALL*)(
    native::IconOption*, std::uint32_t, std::uint32_t, std::uint32_t)> ConstructIconOption{
    game::address::function::ConstructIconOption
};
inline constexpr NativeFunction<void*(CPA_CDECL*)(std::size_t)> AllocateGridOption{
    game::mw05::MilestoneMenu::AllocateOption
};
inline constexpr NativeFunction<native::GridMenuOption*(CPA_THISCALL*)(
    native::GridMenuOption*, std::uint32_t, std::uint32_t)> ConstructGridOption{
    game::mw05::MilestoneMenu::ConstructOption
};
inline constexpr NativeFunction<void*(CPA_CDECL*)(std::size_t)> AllocateQuickRaceToggle{
    quick_race_options::Allocate
};
inline constexpr NativeFunction<void*(CPA_THISCALL*)(void*, bool)> ConstructQuickRaceToggle{
    quick_race_options::ConstructToggle
};
inline constexpr NativeFunction<int(CPA_THISCALL*)(void*, void*, int)> AddQuickRaceToggle{
    quick_race_options::AddToggle
};
inline constexpr NativeFunction<void*(CPA_CDECL*)(std::size_t)> AllocateCarSelectNode{
    game::address::function::AllocateCarSelectNode
};
// Varargs and the fixed argument lists match the native dialog wrappers.
inline constexpr NativeFunction<std::uint32_t(CPA_CDECL*)(
    const char*, const char*, std::uint32_t, std::uint32_t, std::uint32_t,
    std::uint32_t, const char*, ...)> CreateOkDialog{
    game::address::function::CreateDirectGenericDialog
};
inline constexpr NativeFunction<std::uint32_t(CPA_CDECL*)(
    const char*, const char*, std::uint32_t, std::uint32_t, std::uint32_t,
    std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
    const char*, ...)> CreateYesNoDialog{
    game::address::function::CreateYesNoDialog
};
} // namespace cpa::nfs::mw05::menu_functions
