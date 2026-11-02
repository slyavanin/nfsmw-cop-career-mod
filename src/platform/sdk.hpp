#pragma once

// Binds the separate NFSMODSDK to the mod's namespaces; the SDK itself never includes this header.
#include <NFSMODSDK/Core/CallingConventions.h>
#include <NFSMODSDK/Core/CodePatch.h>
#include <NFSMODSDK/Core/FunctionDetour.h>
#include <NFSMODSDK/Core/GameMemory.h>
#include <NFSMODSDK/Core/Memory.h>
#include <NFSMODSDK/Core/NativeFunction.h>
#include <NFSMODSDK/Core/Vector3.h>
#include <NFSMODSDK/Core/X86.h>
#include <NFSMODSDK/Game.MW05/Forward.h>

namespace mw05 = NFSMODSDK::MW05;

namespace cpa
{
namespace native = NFSMODSDK::MW05::native;
namespace x86 = NFSMODSDK::x86;
using NFSMODSDK::CodePatcher;
using NFSMODSDK::FunctionDetour;
using NFSMODSDK::GameMemory;
using NFSMODSDK::CalculateDistanceSquared;
using NFSMODSDK::NativeFunction;
using NFSMODSDK::Vector3;
// Native objects stay reachable under the names the mod has always used.
using namespace NFSMODSDK::MW05;
} // namespace cpa

namespace cpa::nfs
{
using namespace NFSMODSDK::MW05;
} // namespace cpa::nfs
