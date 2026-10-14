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
    case RoadblockRequestResult::AlreadyActive: return WeaponUseResult::AlreadyActive;
    case RoadblockRequestResult::Cancelled: return WeaponUseResult::Cancelled;
    case RoadblockRequestResult::NoResources: return WeaponUseResult::NoResources;
    default: return WeaponUseResult::PlacementFailed;
    }
}
}
RoadblockEquipment::RoadblockEquipment()
    : Equipment(Id, {"Roadblock request", L"Запрос заграждения"}, {"BLOCK", L"ЗАСЛОН"},
        {"REQUEST", L"ВЫЗВАТЬ"},
        {{{0, 0, 0}, {5000, 1, 90000}, {10000, 2, 75000}, {20000, 3, 60000}}}, 0x6E0CA66C,
        {"ROADBLOCK_ICON"}) {}

bool RoadblockEquipment::IsAvailable() const
{
    const auto& hooks = g_pGame->pPlatform->GetHooks();
    return hooks.m_bCopManagerUpdateInstalled && hooks.m_bPursuitSupportRequestInstalled
        && hooks.m_bRoadblockPlacementInstalled
        && nfs::IPursuitView::CanRequestEquipmentRoadblocks();
}

WeaponUseResult RoadblockEquipment::Deploy(WorldVehicleRef source, WeaponTier tier)
{
    return Translate(g_pGame->pPursuit->pRoadblocks->Begin(source, GetTier(tier).uses));
}

WeaponUseResult RoadblockEquipment::PollDeployment(WorldVehicleRef, std::uint32_t elapsedMs)
{
    return Translate(g_pGame->pPursuit->pRoadblocks->Poll(elapsedMs));
}

EquipmentDeploymentStatus RoadblockEquipment::ReadDeploymentStatus() const
{
    const auto& request = *g_pGame->pPursuit->pRoadblocks;
    EquipmentDeploymentPhase phase = EquipmentDeploymentPhase::None;
    if (request.GetPhase() == RoadblockRequestPhase::Preparing) phase = EquipmentDeploymentPhase::Preparing;
    if (request.GetPhase() == RoadblockRequestPhase::Placing) phase = EquipmentDeploymentPhase::Placing;
    return {phase, request.GetRemainingMs()};
}

void RoadblockEquipment::ResetWorld()
{
    // World listeners run after native storage may already have disappeared.
    g_pGame->pPursuit->pRoadblocks->ResetWorld();
}
}
