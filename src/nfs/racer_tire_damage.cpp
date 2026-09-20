#include "nfs/racer_tire_damage.hpp"

#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "game/game.hpp"
#include "nfs/vehicle.hpp"

#include <cstdint>

namespace cpa::nfs
{
namespace
{
// Installed PE32: 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// AIPerpVehicle IVehicleAI tables 8922B8/892640, slots 38/39.
// 415E50 selects physics mode 2; 415E80 changes 2 to 1 and transfers
// velocity to the complex body. Do not replace that transition with a field write.
constexpr std::uintptr_t kEnableSimplePhysics = 0x00415E50u;
constexpr std::uintptr_t kDisableSimplePhysics = 0x00415E80u;
constexpr std::uintptr_t kSpikeableHandle = 0x0068CC70u;
constexpr std::uintptr_t kGetTireDamage = 0x0068CC80u;
constexpr std::uintptr_t kEnableSlots[] = {0x00892350u, 0x008926D8u};
using PhysicsFn = void(CPA_THISCALL*)(void*);
bool installed = false;

bool HasDamagedTires(const IVehicleView& vehicle)
{
    // Query a borrowed interface afresh. Native Puncture (69C730) records
    // state 1; DamageRacer::OnTaskSimulate (69C7D0) advances it to state 2.
    // Full suspension consumes state 2 at 69D8B6. Keep full physics during
    // both states so the puncture timer and wheel simulation can run.
    void* spikeable = vehicle.FindInterface(kSpikeableHandle);
    using GetDamage = unsigned char(CPA_THISCALL*)(void*, unsigned);
    const auto getDamage = GameMemory::VirtualFunction<GetDamage>(spikeable, 1);
    if (reinterpret_cast<std::uintptr_t>(getDamage) != GameMemory::Rebase(kGetTireDamage)) return false;
    for (unsigned wheel = 0; wheel < 4; ++wheel)
    {
        if (getDamage(spikeable, wheel) != 0) return true;
    }
    return false;
}

bool ShouldUseFullPhysics(const IVehicleView& vehicle)
{
    return g_pGame->pWorld->IsAvailable() && g_pGame->pPursuit->PoliceRuntimeHooksActive() &&
        vehicle.IsActive() && !vehicle.IsDestroyed() && !vehicle.IsPoliceVehicle() &&
        HasDamagedTires(vehicle);
}

void CPA_THISCALL EnableSimplePhysics(void* nativeAI)
{
    const IVehicleAIView ai(static_cast<native::IVehicleAI*>(nativeAI));
    const auto address = ShouldUseFullPhysics(ai.GetVehicle())
        ? kDisableSimplePhysics : kEnableSimplePhysics;
    reinterpret_cast<PhysicsFn>(GameMemory::Rebase(address))(nativeAI);
}
}

void RacerTireDamage::Update(const IVehicleView& vehicle)
{
    if (!installed || !ShouldUseFullPhysics(vehicle)) return;
    auto* ai = vehicle.GetAIVehiclePtr().GetNativeObject();
    const auto disable = GameMemory::VirtualFunction<PhysicsFn>(ai, 39);
    if (reinterpret_cast<std::uintptr_t>(disable) == GameMemory::Rebase(kDisableSimplePhysics))
    {
        // Native method is a no-op when already using full physics. In
        // particular, this never repairs tires or keeps a pointer across ticks.
        disable(ai);
    }
}

bool RacerTireDamage::Install()
{
    if (installed) return true;
    constexpr std::uint8_t enable[] = {0x8B, 0x01, 0x56, 0x8B, 0xF1, 0xFF, 0x50, 0x08};
    constexpr std::uint8_t disable[] = {0x8B, 0x01, 0x83, 0xEC, 0x1C, 0x53, 0x8B, 0xD9};
    constexpr std::uint8_t damage[] = {0x8B, 0x44, 0x24, 0x04, 0x83, 0xF8, 0x04};
    constexpr std::uint8_t handle[] = {0xB8, 0x70, 0xCC, 0x68, 0x00, 0xC3};
    if (!GameMemory::MatchesCode(kEnableSimplePhysics, enable) ||
        !GameMemory::MatchesCode(kDisableSimplePhysics, disable) ||
        !GameMemory::MatchesCode(kGetTireDamage, damage) ||
        !GameMemory::MatchesCode(kSpikeableHandle, handle)) return false;

    const auto original = GameMemory::Rebase(kEnableSimplePhysics);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&EnableSimplePhysics);
    for (const auto slot : kEnableSlots)
    {
        const auto* entry = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(slot));
        if (!GameMemory::IsReadable(entry, sizeof(*entry)) || *entry != original) return false;
    }
    for (const auto slot : kEnableSlots)
    {
        if (!CodePatcher::Patch(slot, reinterpret_cast<const std::uint8_t*>(&original),
                reinterpret_cast<const std::uint8_t*>(&replacement), sizeof(replacement), false)) return false;
    }
    installed = true;
    return true;
}
}
