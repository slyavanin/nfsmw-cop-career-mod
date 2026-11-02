#pragma once

#include <NFSMWSDK/Core/NativeFunction.h>
#include <NFSMWSDK/Core/CallingConventions.h>
#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Addresses.h>
#include <NFSMWSDK/Game.MW05/Abi/MilestoneMenu.h>
#include <NFSMWSDK/Game.MW05/Abi/QuickRaceOptions.h>

namespace NFSMWSDK::MW05::abi::menu_functions
{
// Existing supported-build contracts; callers retain their installation checks.
inline constexpr NativeFunction<void*(NFSMW_CDECL*)(std::size_t)> AllocateIconOption{
    MW05::address::function::GameAllocate
};
inline constexpr NativeFunction<MW05::IconOption*(NFSMW_THISCALL*)(
    MW05::IconOption*, std::uint32_t, std::uint32_t, std::uint32_t)> ConstructIconOption{
    MW05::address::function::ConstructIconOption
};
inline constexpr NativeFunction<void*(NFSMW_CDECL*)(std::size_t)> AllocateGridOption{
    MW05::abi::MilestoneMenu::AllocateOption
};
inline constexpr NativeFunction<MW05::GridMenuOption*(NFSMW_THISCALL*)(
    MW05::GridMenuOption*, std::uint32_t, std::uint32_t)> ConstructGridOption{
    MW05::abi::MilestoneMenu::ConstructOption
};
inline constexpr NativeFunction<void*(NFSMW_CDECL*)(std::size_t)> AllocateQuickRaceToggle{
    quick_race_options::Allocate
};
inline constexpr NativeFunction<void*(NFSMW_THISCALL*)(void*, bool)> ConstructQuickRaceToggle{
    quick_race_options::ConstructToggle
};
inline constexpr NativeFunction<int(NFSMW_THISCALL*)(void*, void*, int)> AddQuickRaceToggle{
    quick_race_options::AddToggle
};
inline constexpr NativeFunction<void*(NFSMW_CDECL*)(std::size_t)> AllocateCarSelectNode{
    MW05::address::function::AllocateCarSelectNode
};
// Varargs and the fixed argument lists match the native dialog wrappers.
inline constexpr NativeFunction<std::uint32_t(NFSMW_CDECL*)(
    const char*, const char*, std::uint32_t, std::uint32_t, std::uint32_t,
    std::uint32_t, const char*, ...)> CreateOkDialog{
    MW05::address::function::CreateDirectGenericDialog
};
inline constexpr NativeFunction<std::uint32_t(NFSMW_CDECL*)(
    const char*, const char*, std::uint32_t, std::uint32_t, std::uint32_t,
    std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
    const char*, ...)> CreateYesNoDialog{
    MW05::address::function::CreateYesNoDialog
};
} // namespace NFSMWSDK::MW05::abi::menu_functions
