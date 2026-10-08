#include "vehicle/spikeable.hpp"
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
bool installed = false;

bool ShouldUseFullPhysics(const IVehicleView& vehicle)
{
    return g_pGame->pWorld->IsAvailable() && g_pGame->pPursuit->ArePoliceRuntimeHooksActive() && vehicle.IsActive() && !
           vehicle.IsDestroyed() && !vehicle.IsPoliceVehicle() && ISpikeableView::Find(vehicle).HasDamagedTires();
}

void CPA_THISCALL EnableSimplePhysics(void* nativeAI)
{
    const IVehicleAIView ai(static_cast<native::IVehicleAI*>(nativeAI));
    if (ShouldUseFullPhysics(ai.GetVehicle()))
    {
        ai.DisableSimplePhysics();
    }
    else
    {
        ai.EnableSimplePhysics();
    }
}
} // namespace

bool RacerTireDamage::Install()
{
    if (installed)
    {
        return true;
    }

    if (!GameMemory::MatchesCode(Profile::EnableSimplePhysics, Profile::EnableSimplePhysicsSignature) || !
        GameMemory::MatchesCode(Profile::DisableSimplePhysics, Profile::DisableSimplePhysicsSignature) || !
        GameMemory::MatchesCode(Profile::GetTireDamage, Profile::GetTireDamageSignature) || !GameMemory::MatchesCode(
            Profile::SpikeableHandle,
            Profile::SpikeableHandleSignature
        ))
    {
        return false;
    }

    const auto original = GameMemory::Rebase(Profile::EnableSimplePhysics);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&EnableSimplePhysics);
    for (const auto slot : Profile::EnableSlots)
    {
        const auto* entry = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(slot));
        if (!GameMemory::IsReadable(entry, sizeof(*entry)) || *entry != original)
        {
            return false;
        }
    }
    for (const auto slot : Profile::EnableSlots)
    {
        if (!CodePatcher::Patch(
            slot,
            reinterpret_cast<const std::uint8_t*>(&original),
            reinterpret_cast<const std::uint8_t*>(&replacement),
            sizeof(replacement),
            false
        ))
        {
            return false;
        }
    }
    installed = true;
    return true;
}

void RacerTireDamage::Update(const IVehicleView& vehicle)
{
    if (!installed || !ShouldUseFullPhysics(vehicle))
    {
        return;
    }
    vehicle.GetAIVehiclePtr().DisableSimplePhysics();
}
} // namespace cpa::nfs
