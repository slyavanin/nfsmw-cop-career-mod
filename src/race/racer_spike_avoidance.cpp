#include "race/racer_spike_avoidance.hpp"
#include <NFSMODSDK/Game.MW05/Abi/RacerSpikeAvoidance.h>
#include "platform/sdk.hpp"
#include "game/game.hpp"
#include "weapon/spike_strip_equipment.hpp"

#include <cmath>
#include <cstring>

namespace cpa::nfs
{
namespace
{
namespace Native = mw05::abi::racer_spike_avoidance;

void NFSMOD_THISCALL SteerAroundSpikes(void* primary, float delta)
{
    if (!g_pGame->pWorld->IsAvailable() || g_pGame->pSound->IsGameAudioPaused()
        || !GameMemory::IsReadable(primary, Native::DestinationOffset + sizeof(Vector3)))
    {
        Native::Steer(primary, delta);
        return;
    }
    auto* ai = reinterpret_cast<native::IVehicleAI*>(static_cast<std::uint8_t*>(primary)
        + Native::VehicleInterfaceOffset);
    const auto vehicle = IVehicleAIView(ai).GetVehicle();
    const auto* position = vehicle.GetPosition();
    Vector3 heading{}, target{};
    Vector3 saved{};
    auto* destination = static_cast<std::uint8_t*>(primary) + Native::DestinationOffset;
    std::memcpy(&saved, destination, sizeof(saved));
    const auto* equipment = static_cast<const SpikeStripEquipment*>(FindEquipment(SpikeStripEquipment::Id));
    const bool avoid = equipment && vehicle.IsActive() && vehicle.IsRacer() && !vehicle.IsDestroyed()
        && position && std::isfinite(position->x) && std::isfinite(position->y) && std::isfinite(position->z)
        && std::isfinite(saved.x) && std::isfinite(saved.y) && std::isfinite(saved.z)
        && vehicle.ComputeHeading(heading)
        && equipment->FindAvoidanceTarget(*position, heading, vehicle.GetAbsoluteSpeed(), saved, target);
    if (avoid) std::memcpy(destination, &target, sizeof(target));
    Native::Steer(primary, delta);
    if (avoid) std::memcpy(destination, &saved, sizeof(saved));
}
}

bool RacerSpikeAvoidance::Install()
{
    static bool installed = false;
    if (installed) return true;
    if (!GameMemory::MatchesCode(Native::SteeringAddress, Native::SteeringSignature)
        || !GameMemory::MatchesCode(Native::SetDestinationAddress, Native::SetDestinationSignature)) return false;
    const auto original = GameMemory::Rebase(Native::SteeringAddress);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&SteerAroundSpikes);
    for (const auto slot : Native::SteeringSlots)
    {
        const auto* entry = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(slot));
        if (!GameMemory::IsReadable(entry, sizeof(*entry)) || *entry != original) return false;
    }
    for (const auto slot : Native::SteeringSlots)
    {
        if (!CodePatcher::Patch(slot, reinterpret_cast<const std::uint8_t*>(&original),
            reinterpret_cast<const std::uint8_t*>(&replacement), sizeof(replacement), false)) return false;
    }
    installed = true;
    return true;
}
}
