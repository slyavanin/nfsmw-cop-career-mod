#pragma once

#include "platform/native_function.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/action_settings.hpp"

namespace cpa::nfs::action_settings::functions
{
// Existing supported-build signatures; installation validates their entrypoints.
inline constexpr NativeFunction<std::uint32_t(CPA_CDECL*)(const char*)> HashName{kHashName};
inline constexpr NativeFunction<void(CPA_THISCALL*)(void*)> Defaults{kDefaults};
inline constexpr NativeFunction<void(CPA_THISCALL*)(void*, int, int, bool)> BeginCapture{kBeginCapture};
inline constexpr NativeFunction<void(CPA_THISCALL*)(void*, int, int, bool)> ClearBinding{kClearBinding};
inline constexpr NativeFunction<std::uint32_t(CPA_CDECL*)(int)> ActionLabelHash{kActionLabelHash};
inline constexpr NativeFunction<std::uint8_t*(CPA_CDECL*)(std::uint8_t*, std::uint8_t*)> WriteBindings{kWriteBindings};
inline constexpr NativeFunction<std::uint8_t*(CPA_CDECL*)(std::uint8_t*, std::uint8_t*)> ReadBindings{kReadBindings};
inline constexpr NativeFunction<std::uint32_t(CPA_CDECL*)(std::uint32_t, int, int)> ReadSizeValue{kReadSizeValue};
inline constexpr NativeFunction<void(CPA_CDECL*)(char*, int, int, bool)> FormatBinding{kFormatBinding};
inline constexpr NativeFunction<void*(CPA_CDECL*)(std::size_t)> Allocate{kAllocate};
inline constexpr NativeFunction<void*(CPA_THISCALL*)(void*, std::uint32_t)> RowConstruct{kRowConstruct};
inline constexpr NativeFunction<void(CPA_THISCALL*)(void*, void*)> AppendRow{kAppendRow};
inline constexpr NativeFunction<void*(CPA_THISCALL*)(void*, int)> RowAt{kRowAt};
} // namespace cpa::nfs::action_settings::functions
