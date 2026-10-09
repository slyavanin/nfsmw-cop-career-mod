#include "vehicle/spikeable.hpp"
#include "race/racer_tire_damage.hpp"
#include "platform/mw05/racer_tire_damage.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game.hpp"
#include "vehicle/vehicle.hpp"
#include "vehicle/vehicle_suspension.hpp"
#include "world/world_vehicle_ref.hpp"

#include <cstdint>
#include <algorithm>
#include <vector>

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

struct DamagedRacer
{
    WorldVehicleRef vehicle;
    TireSuspensionOverride suspension;
    bool failureLogged = false;
    bool appliedLogged = false;
};
std::vector<DamagedRacer> damagedRacers;

bool IsEligible(const IVehicleView& vehicle)
{
    return g_pGame->pWorld->IsAvailable() && g_pGame->pPursuit->ArePoliceRuntimeHooksActive() &&
        vehicle.IsActive() && !vehicle.IsDestroyed() && vehicle.IsRacer();
}

bool ShouldUseFullPhysics(const IVehicleView& vehicle)
{
    if (!IsEligible(vehicle))
        return false;
    unsigned mask = 0;
    if (ISpikeableView::Find(vehicle).ReadDamageMask(mask))
        return mask != 0;
    // An unavailable interface during component replacement is not a repair.
    const auto reference = g_pGame->pWorld->TrackVehicle(vehicle);
    return std::any_of(damagedRacers.begin(), damagedRacers.end(), [&](const DamagedRacer& racer)
    {
        return racer.vehicle.handle == reference.handle && racer.vehicle.generation == reference.generation;
    });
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

    if (!VehicleSuspension::IsAvailable() ||
        !GameMemory::MatchesCode(Profile::EnableSimplePhysics, Profile::EnableSimplePhysicsSignature) || !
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
    if (!installed)
    {
        return;
    }
    auto& world = *g_pGame->pWorld;
    // Resolve serial + generation; native addresses may already be reused.
    damagedRacers.erase(std::remove_if(damagedRacers.begin(), damagedRacers.end(), [&](const DamagedRacer& racer)
    {
        return !world.ResolveVehicle(racer.vehicle).IsValid();
    }), damagedRacers.end());
    if (!world.IsAvailable() || !vehicle.IsActive() || vehicle.IsDestroyed())
        return;
    const auto reference = world.TrackVehicle(vehicle);
    if (!reference.handle)
        return;
    auto found = std::find_if(damagedRacers.begin(), damagedRacers.end(), [&](const DamagedRacer& racer)
    {
        return racer.vehicle.handle == reference.handle && racer.vehicle.generation == reference.generation;
    });
    unsigned mask = 0;
    if (!ISpikeableView::Find(vehicle).ReadDamageMask(mask))
        return;
    if (!IsEligible(vehicle) || mask == 0)
    {
        if (found != damagedRacers.end() && VehicleSuspension::Restore(vehicle, found->suspension))
            damagedRacers.erase(found);
        return;
    }
    if (found == damagedRacers.end())
    {
        damagedRacers.push_back({reference, {}, false, false});
        found = damagedRacers.end() - 1;
    }
    if (!vehicle.GetAIVehiclePtr().DisableSimplePhysics())
        return;
    const bool applied = VehicleSuspension::EnableTireDamage(vehicle, found->suspension);
    if (applied && !found->appliedLogged)
    {
        g_pGame->pPlatform->LogMessage("Damaged racer: native SuspensionRacer confirmed after driving task");
        found->appliedLogged = true;
    }
    else if (!applied && !found->failureLogged)
    {
        g_pGame->pPlatform->LogMessage("Damaged racer: SuspensionRacer not confirmed; preserving override restoration state");
        found->failureLogged = true;
    }
}
} // namespace cpa::nfs
