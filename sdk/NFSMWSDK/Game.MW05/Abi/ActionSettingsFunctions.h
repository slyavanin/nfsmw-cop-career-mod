#pragma once

#include <NFSMWSDK/Core/NativeFunction.h>
#include <NFSMWSDK/Core/CallingConventions.h>
#include <NFSMWSDK/Game.MW05/Abi/ActionSettings.h>

namespace NFSMWSDK::MW05::abi::action_settings::functions
{
// Existing supported-build signatures; installation validates their entrypoints.
inline constexpr NativeFunction<std::uint32_t(NFSMW_CDECL*)(const char*)> HashName{kHashName};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(void*)> Defaults{kDefaults};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(void*, int, int, bool)> BeginCapture{kBeginCapture};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(void*, int, int, bool)> ClearBinding{kClearBinding};
inline constexpr NativeFunction<std::uint32_t(NFSMW_CDECL*)(int)> ActionLabelHash{kActionLabelHash};
inline constexpr NativeFunction<std::uint8_t*(NFSMW_CDECL*)(std::uint8_t*, std::uint8_t*)> WriteBindings{kWriteBindings};
inline constexpr NativeFunction<std::uint8_t*(NFSMW_CDECL*)(std::uint8_t*, std::uint8_t*)> ReadBindings{kReadBindings};
inline constexpr NativeFunction<std::uint32_t(NFSMW_CDECL*)(std::uint32_t, int, int)> ReadSizeValue{kReadSizeValue};
inline constexpr NativeFunction<void(NFSMW_CDECL*)(char*, int, int, bool)> FormatBinding{kFormatBinding};
inline constexpr NativeFunction<void*(NFSMW_CDECL*)(std::size_t)> Allocate{kAllocate};
inline constexpr NativeFunction<void*(NFSMW_THISCALL*)(void*, std::uint32_t)> RowConstruct{kRowConstruct};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(void*, void*)> AppendRow{kAppendRow};
inline constexpr NativeFunction<void*(NFSMW_THISCALL*)(void*, int)> RowAt{kRowAt};
} // namespace NFSMWSDK::MW05::abi::action_settings::functions
