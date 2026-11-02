#pragma once

// Binds the separate NFSMWSDK to the mod's namespaces; the SDK itself never includes this header.
#include <NFSMWSDK/Core/CallingConventions.h>
#include <NFSMWSDK/Core/CodePatch.h>
#include <NFSMWSDK/Core/FunctionDetour.h>
#include <NFSMWSDK/Core/GameMemory.h>
#include <NFSMWSDK/Core/Memory.h>
#include <NFSMWSDK/Core/NativeFunction.h>
#include <NFSMWSDK/Core/X86.h>
#include <NFSMWSDK/Game.MW05/Types.h>

namespace mw05 = NFSMWSDK::MW05;

namespace cpa
{
namespace native = NFSMWSDK::MW05;
namespace x86 = NFSMWSDK::x86;
using NFSMWSDK::CodePatcher;
using NFSMWSDK::FunctionDetour;
using NFSMWSDK::GameMemory;
using NFSMWSDK::NativeFunction;
} // namespace cpa
