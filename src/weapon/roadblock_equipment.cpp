#include "weapon/roadblock_equipment.hpp"
#include "game/game.hpp"

namespace cpa
{
namespace
{
WeaponUseResult Translate(RoadblockRequestResult result)
{
    switch (result)
    {
    case RoadblockRequestResult::Pending: return WeaponUseResult::Pending;
    case RoadblockRequestResult::Deployed: return WeaponUseResult::Deployed;
    case RoadblockRequestResult::NoTarget: return WeaponUseResult::NoTarget;
    case RoadblockRequestResult::Busy: return WeaponUseResult::DeploymentLimit;
    default: return WeaponUseResult::PlacementFailed;
    }
}
}
RoadblockEquipment::RoadblockEquipment()
    : Equipment(Id, {"Roadblock request", L"Запрос заграждения"}, {"BLOCK", L"ЗАСЛОН"},
        {"REQUEST", L"ВЫЗВАТЬ"},
        {{{0, 0, 0}, {5000, 1, 90000}, {10000, 2, 75000}, {20000, 3, 60000}}}, 0x6E0CA66C,
        {"BARRIER", "BARRIER_LEFT", "BARRIER_RIGHT"}) {}

bool RoadblockEquipment::IsAvailable() const
{
    return nfs::IPursuitView::CanRequestEquipmentRoadblocks();
}

WeaponUseResult RoadblockEquipment::Deploy(WorldVehicleRef source, WeaponTier)
{
    return Translate(m_request.Begin(source));
}

WeaponUseResult RoadblockEquipment::PollDeployment(WorldVehicleRef, std::uint32_t elapsedMs)
{
    return Translate(m_request.Poll(elapsedMs));
}
}
