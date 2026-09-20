#include "race/racer_tire_damage.hpp"
#include "platform/mw05/racer_tire_damage.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game.hpp"
#include "vehicle/vehicle.hpp"

#include <cstdint>

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::RacerTireDamage;
// Installed PE32: 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// AIPerpVehicle IVehicleAI tables 8922B8/892640, slots 38/39.
// 415E50 selects physics mode 2; 415E80 changes 2 to 1 and transfers
// velocity to the complex body. Do not replace that transition with a field write.
using PhysicsFn = void(CPA_THISCALL*)(void*);
bool installed = false;

bool HasDamagedTires(const IVehicleView& vehicle)
{
    // Query a borrowed interface afresh. Native Puncture (69C730) records
    // state 1; DamageRacer::OnTaskSimulate (69C7D0) advances it to state 2.
    // Full suspension consumes state 2 at 69D8B6. Keep full physics during
    // both states so the puncture timer and wheel simulation can run.
    void* spikeable = vehicle.FindInterface(Profile::SpikeableHandle);
    using GetDamage = unsigned char(CPA_THISCALL*)(void*, unsigned);
    const auto getDamage = GameMemory::VirtualFunction<GetDamage>(spikeable, Profile::DamageSlot);
    if (reinterpret_cast<std::uintptr_t>(getDamage) != GameMemory::Rebase(Profile::GetTireDamage))
        return false;
    for (unsigned wheel = 0; wheel < Profile::WheelCount; ++wheel)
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
    const auto address =
    ShouldUseFullPhysics(ai.GetVehicle()) ? Profile::DisableSimplePhysics : Profile::EnableSimplePhysics;
    reinterpret_cast<PhysicsFn>(GameMemory::Rebase(address))(nativeAI);
}
}

void RacerTireDamage::Update(const IVehicleView& vehicle)
{
    if (!installed || !ShouldUseFullPhysics(vehicle)) return;
    auto* ai = vehicle.GetAIVehiclePtr().GetNativeObject();
    const auto disable = GameMemory::VirtualFunction<PhysicsFn>(ai, Profile::DisableSimplePhysicsSlot);
    if (reinterpret_cast<std::uintptr_t>(disable) == GameMemory::Rebase(Profile::DisableSimplePhysics))
    {
        // Native method is a no-op when already using full physics. In
        // particular, this never repairs tires or keeps a pointer across ticks.
        disable(ai);
    }
}

bool RacerTireDamage::Install()
{
    if (installed) return true;

    if (
    !GameMemory::MatchesCode(Profile::EnableSimplePhysics, Profile::EnableSimplePhysicsSignature) ||
    !GameMemory::MatchesCode(Profile::DisableSimplePhysics, Profile::DisableSimplePhysicsSignature) ||
    !GameMemory::MatchesCode(Profile::GetTireDamage, Profile::GetTireDamageSignature) ||
    !GameMemory::MatchesCode(Profile::SpikeableHandle, Profile::SpikeableHandleSignature))
        return false;

    const auto original = GameMemory::Rebase(Profile::EnableSimplePhysics);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&EnableSimplePhysics);
    for (const auto slot : Profile::EnableSlots)
    {
        const auto* entry = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(slot));
        if (!GameMemory::IsReadable(entry, sizeof(*entry)) || *entry != original) return false;
    }
    for (const auto slot : Profile::EnableSlots)
    {
        if (!CodePatcher::Patch(slot, reinterpret_cast<const std::uint8_t*>(&original),
                reinterpret_cast<const std::uint8_t*>(&replacement), sizeof(replacement), false)) return false;
    }
    installed = true;
    return true;
}
}
