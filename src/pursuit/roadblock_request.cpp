#include "pursuit/roadblock_request.hpp"
#include "game/game.hpp"
#include "pursuit/cop_manager.hpp"

namespace cpa
{
RoadblockRequestResult RoadblockRequest::Begin(WorldVehicleRef source)
{
    if (m_target.handle) return RoadblockRequestResult::Busy;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    const auto status = g_pGame->pPursuit->ReadStatus();
    const auto pursuit = g_pGame->pPursuit->GetActivePursuit();
    if (!g_pGame->pPursuit->ArePoliceRuntimeHooksActive() || !vehicle.IsValid() || vehicle.GetNativeObject() != g_pGame->pPlayer->GetSimable().GetVehicle().GetNativeObject() ||
        !status.IsActive() || !pursuit.IsValid() || pursuit.ShouldEnd() || pursuit.IsPerpBusted() || pursuit.IsInCooldown())
        return RoadblockRequestResult::NoTarget;
    const auto target = g_pGame->pWorld->TrackVehicle(nfs::ISimableView(status.activeTarget).GetVehicle());
    bool active = false, pending = false;
    int deployed = 0;
    if (!target.handle || !pursuit.ReadRoadblockState(active, pending, deployed)) return RoadblockRequestResult::Denied;
    if (active || pending || nfs::CAICopManager::Get().GetSupportRequestPursuit()) return RoadblockRequestResult::Busy;
    if (!pursuit.BeginEquipmentRoadblockRequest()) return RoadblockRequestResult::Denied;
    m_source = source;
    m_target = target;
    m_operation = status.operationId;
    m_pursuitIdentity = reinterpret_cast<std::uintptr_t>(pursuit.GetNativeObject());
    m_deployed = deployed;
    m_age = 0;
    // The manager's existing RequestRoadBlock hook handles radio when it
    // consumes this request; do not play a duplicate report here.
    return RoadblockRequestResult::Pending;
}

RoadblockRequestResult RoadblockRequest::Poll(std::uint32_t elapsedMs)
{
    if (!m_target.handle) return RoadblockRequestResult::Denied;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(m_target);
    if (!vehicle.IsValid())
    {
        ResetWorld();
        return RoadblockRequestResult::Denied;
    }
    const auto pursuit = vehicle.GetAIVehiclePtr().GetPursuit();
    if (!vehicle.IsValid() || !pursuit.IsValid() ||
        reinterpret_cast<std::uintptr_t>(pursuit.GetNativeObject()) != m_pursuitIdentity)
    {
        ResetWorld();
        return RoadblockRequestResult::Denied;
    }
    bool active = false, pending = false;
    int deployed = 0;
    if (!pursuit.ReadRoadblockState(active, pending, deployed)) return RoadblockRequestResult::Pending;
    if (deployed > m_deployed || active)
    {
        g_pGame->pSound->GetRadio().QueueRoadblockReport(pursuit.GetNativeObject(), GetTickCount());
        ResetWorld();
        return RoadblockRequestResult::Deployed;
    }
    const auto manager = nfs::CAICopManager::Get();
    if (!manager.IsValid()) return RoadblockRequestResult::Pending;
    const bool queued = manager.GetSupportRequestPursuit() == pursuit.GetNativeObject();
    if (!pending && !queued)
    {
        ResetWorld();
        return RoadblockRequestResult::Denied;
    }
    m_age += elapsedMs;
    const auto status = g_pGame->pPursuit->ReadStatus();
    const auto source = g_pGame->pWorld->ResolveVehicle(m_source);
    if (m_age >= 30000 || !source.IsValid() || !source.IsActive() || source.IsDestroyed() ||
        !status.IsActive() || status.operationId != m_operation ||
        status.activePursuit != pursuit.GetNativeObject() || !g_pGame->pPlayer->HasPoliceRole() ||
        pursuit.ShouldEnd() || pursuit.IsPerpBusted() || pursuit.IsInCooldown())
    {
        // A timeout alone does not complete the request: cancel both native
        // pending stages before allowing another use without consuming a charge.
        if (!pursuit.CancelEquipmentRoadblockRequest()) return RoadblockRequestResult::Pending;
        ResetWorld();
        return RoadblockRequestResult::Denied;
    }
    return RoadblockRequestResult::Pending;
}
}
