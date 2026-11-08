#include "pursuit/roadblock_request.hpp"
#include <NFSMODSDK/Game.MW05/Audio/NativeSpeech.h>
#include <NFSMODSDK/Game.MW05/Pursuit/AICopManager.h>
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/CopManager.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/PursuitAbi.h>
#include "platform/logger.hpp"

#include <cstdio>
#include <cmath>
#include <windows.h>

namespace cpa
{
namespace
{
constexpr std::uint32_t kPlacementTimeoutMs = 10000;
constexpr std::uint32_t kPreviousFreeRoamBlockLifetimeMs = 60000;

bool HasExpired(std::uint32_t now, std::uint32_t deadline)
{
    return deadline && static_cast<std::int32_t>(now - deadline) >= 0;
}

struct RoadblockCars final
{
    int assigned = 0;
    int active = 0;
    float nearestTargetMeters = -1.0f;
    float nearestForwardMeters = 0.0f;
};

RoadblockCars ReadRoadblockCars(native::IPursuit* pursuit, const nfs::IVehicle& target)
{
    RoadblockCars result;
    const auto roster = nfs::CAICopManager::Get().GetPoliceVehicleRoster();
    const auto* targetPosition = target.GetPosition();
    Vector3 targetHeading{};
    const bool hasHeading = target.ComputeHeading(targetHeading);
    if (!roster.IsValid()) return result;
    for (int index = 0; index < roster.GetCount(); ++index)
    {
        const nfs::IVehicle vehicle(roster.GetVehicle(index));
        if (!vehicle.IsValid()) continue;
        const auto ai = vehicle.GetAIVehiclePtr();
        if (!ai.HasGoal(nfs::AIGoal::StaticRoadBlock) &&
            !ai.HasAction(nfs::AIAction::StaticRoadBlock)) continue;
        const auto owner = ai.GetPursuit().GetNativeObject();
        if (owner && owner != pursuit) continue;
        ++result.assigned;
        const auto* position = vehicle.GetPosition();
        if (GameMemory::IsReadable(targetPosition, sizeof(Vector3)) &&
            GameMemory::IsReadable(position, sizeof(Vector3)))
        {
            const float dx = position->x - targetPosition->x;
            const float dy = position->y - targetPosition->y;
            const float dz = position->z - targetPosition->z;
            const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (std::isfinite(distance) && (result.nearestTargetMeters < 0 || distance < result.nearestTargetMeters))
            {
                result.nearestTargetMeters = distance;
                result.nearestForwardMeters = hasHeading
                    ? dx * targetHeading.x + dy * targetHeading.y + dz * targetHeading.z : 0.0f;
            }
        }
        if (vehicle.IsActive() && !vehicle.IsDestroyed()) ++result.active;
    }
    return result;
}
}

bool RoadblockRequest::IsContextValid() const
{
    if (!m_target.handle || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive()) return false;
    const auto status = g_pGame->pPursuit->ReadStatus();
    if (!status.IsActive() || status.operationId != m_operation ||
        reinterpret_cast<std::uintptr_t>(status.activePursuit) != m_pursuitIdentity) return false;
    const auto source = g_pGame->pWorld->ResolveVehicle(m_source);
    const auto target = g_pGame->pWorld->ResolveVehicle(m_target);
    const auto pursuit = g_pGame->pPursuit->GetActivePursuit();
    return source.IsValid() && source.IsActive() && !source.IsDestroyed() &&
        source.GetNativeObject() == g_pGame->pPlayer->GetSimable().GetVehicle().GetNativeObject() &&
        target.IsValid() && target.GetSimable().GetNativeObject() == status.activeTarget &&
        pursuit.IsValid() && !pursuit.ShouldEnd() && !pursuit.IsPerpBusted() && !pursuit.IsInCooldown();
}

bool RoadblockRequest::IsProtectedRoadblockActive() const
{
    if (!m_protectedVehicleCount || !g_pGame->pPursuit->ArePoliceRuntimeHooksActive() ||
        m_protectedWorldGeneration != g_pGame->pWorld->GetGeneration()) return false;
    // A race continues after an individual racer is arrested. The player
    // leaves that racer's pursuit, but its placed roadblock cars remain until
    // the race interval ends.
    if (m_protectedRaceEvent)
        return g_pGame->pRace->IsRaceActive() &&
            g_pGame->pRace->GetRaceParameters() == m_protectedRaceEvent;
    const auto status = g_pGame->pPursuit->ReadStatus();
    if (!status.IsActive() || status.operationId != m_protectedOperation ||
        reinterpret_cast<std::uintptr_t>(status.activePursuit) != m_protectedPursuitIdentity) return false;
    const auto pursuit = g_pGame->pPursuit->GetActivePursuit();
    return pursuit.IsValid() &&
        reinterpret_cast<std::uintptr_t>(pursuit.GetNativeObject()) == m_protectedPursuitIdentity;
}

bool RoadblockRequest::CanReplaceCurrentBlock(native::IPursuit* pursuit) const
{
    if (!pursuit || !m_ownedCurrentBlock || !m_protectedVehicleCount ||
        m_ownedCurrentPursuit != reinterpret_cast<std::uintptr_t>(pursuit) ||
        !IsProtectedRoadblockActive()) return false;
    if (m_countedRaceEvent &&
        (!g_pGame->pRace->IsRaceActive() ||
         g_pGame->pRace->GetRaceParameters() != m_countedRaceEvent ||
         m_countedWorldGeneration != g_pGame->pWorld->GetGeneration())) return false;
    return mw05::GetField<native::IRoadBlock*>(pursuit, mw05::layout::PursuitCurrentRoadBlock) ==
        m_ownedCurrentBlock;
}

void RoadblockRequest::RestoreDisplacedBlock()
{
    if (!m_displacedBlock) return;
    if (IsContextValid())
    {
        auto* pursuit = g_pGame->pPursuit->GetActivePursuit().GetNativeObject();
        if (pursuit && reinterpret_cast<std::uintptr_t>(pursuit) == m_ownedCurrentPursuit &&
            !mw05::GetField<native::IRoadBlock*>(pursuit, mw05::layout::PursuitCurrentRoadBlock))
        {
            mw05::GetField<native::IRoadBlock*>(pursuit, mw05::layout::PursuitCurrentRoadBlock) =
                m_displacedBlock;
            NFSLog("equipment roadblock: previous current block restored after failed placement");
        }
    }
    m_displacedBlock = nullptr;
}

RoadblockRequestResult RoadblockRequest::Begin(WorldVehicleRef source, std::uint32_t maximumRaceBlocks)
{
    if (m_target.handle)
    {
        NFSLog("equipment roadblock: request busy (previous player request pending)");
        return RoadblockRequestResult::Busy;
    }
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    const auto status = g_pGame->pPursuit->ReadStatus();
    const auto pursuit = g_pGame->pPursuit->GetActivePursuit();
    if (!g_pGame->pPursuit->ArePoliceRuntimeHooksActive() || !vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() ||
        vehicle.GetNativeObject() != g_pGame->pPlayer->GetSimable().GetVehicle().GetNativeObject() ||
        !status.IsActive() || !pursuit.IsValid() || pursuit.ShouldEnd() || pursuit.IsPerpBusted() || pursuit.IsInCooldown())
        return RoadblockRequestResult::NoTarget;
    const auto& hooks = g_pGame->pPlatform->GetHooks();
    if (!hooks.m_bCopManagerUpdateInstalled || !hooks.m_bPursuitSupportRequestInstalled ||
        !hooks.m_bRoadblockPlacementInstalled ||
        !nfs::IPursuit::CanRequestEquipmentRoadblocks()) return RoadblockRequestResult::Denied;
    const auto target = g_pGame->pWorld->TrackVehicle(nfs::ISimable(status.activeTarget).GetVehicle());
    const auto manager = nfs::CAICopManager::Get();
    bool active = false, pending = false;
    int deployed = 0;
    if (!target.handle || !manager.IsValid() || !pursuit.ReadRoadblockState(active, pending, deployed))
        return RoadblockRequestResult::Denied;
    const auto raceEvent = g_pGame->pRace->IsRaceActive()
        ? g_pGame->pRace->GetRaceParameters() : nullptr;
    if (raceEvent != m_countedRaceEvent || m_countedWorldGeneration != g_pGame->pWorld->GetGeneration())
    {
        m_countedRaceEvent = raceEvent;
        m_countedWorldGeneration = g_pGame->pWorld->GetGeneration();
        m_placedRaceBlocks = 0;
        m_ownedCurrentBlock = nullptr;
        m_ownedCurrentPursuit = 0;
    }
    if (!maximumRaceBlocks ||
        (raceEvent && m_placedRaceBlocks >= maximumRaceBlocks))
        return RoadblockRequestResult::AlreadyActive;
    if (active && !CanReplaceCurrentBlock(pursuit.GetNativeObject()))
    {
        NFSLog("equipment roadblock: request rejected (current block is not owned by this equipment)");
        return RoadblockRequestResult::AlreadyActive;
    }
    if (pending || manager.GetSupportRequestPursuit())
    {
        NFSLog("equipment roadblock: request busy (native request or manager support pending)");
        return RoadblockRequestResult::Busy;
    }
    // Keep the explicit command in the mod. Native +190 belongs to the
    // automatic Heat/timer/probability policy and is not armed here.
    m_source = source;
    m_target = target;
    m_operation = status.operationId;
    m_pursuitIdentity = reinterpret_cast<std::uintptr_t>(pursuit.GetNativeObject());
    m_maximumRaceBlocks = maximumRaceBlocks;
    m_age = 0;
    m_phase = RoadblockRequestPhase::Preparing;
    m_result = RoadblockRequestResult::Pending;
    g_pGame->pSound->GetRadio().QueueRoadblockRequest(
        pursuit.GetNativeObject(), target, m_operation, deployed, GetTickCount());
    NFSLogAlways("equipment roadblock: preparing explicit player request");
    return m_result;
}

void RoadblockRequest::BeginManagerUpdate()
{
    m_inManagerUpdate = true;
    if (m_protectedVehicleCount && !IsProtectedRoadblockActive())
    {
        m_protectedVehicleCount = 0;
        m_protectedPursuitIdentity = 0;
        m_protectedRaceEvent = nullptr;
        m_protectedOperation = 0;
        m_protectedRemovals = 0;
    }
    else if (m_protectedVehicleCount && !m_protectedRaceEvent)
    {
        // A retired free-roam block gets the normal manager cleanup after its
        // grace period. Compact only tracked entries; never free native objects.
        const auto now = GetTickCount();
        const auto roster = nfs::CAICopManager::Get().GetPoliceVehicleRoster();
        std::uint32_t retained = 0;
        std::uint32_t expired = 0;
        for (std::uint32_t index = 0; index < m_protectedVehicleCount; ++index)
        {
            if (HasExpired(now, m_protectedVehicleExpiry[index]))
            {
                ++expired;
                continue;
            }
            if (!roster.Contains(m_protectedVehicles[index])) continue;
            const nfs::IVehicle vehicle(m_protectedVehicles[index]);
            if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() ||
                vehicle.GetSimable().GetHandle() != m_protectedReferences[index].handle) continue;
            m_protectedVehicles[retained] = m_protectedVehicles[index];
            m_protectedReferences[retained] = m_protectedReferences[index];
            m_protectedVehicleBlocks[retained] = m_protectedVehicleBlocks[index];
            m_protectedVehicleExpiry[retained] = m_protectedVehicleExpiry[index];
            ++retained;
        }
        m_protectedVehicleCount = retained;
        if (expired)
            NFSLogAlways("equipment roadblock: previous free-roam cars released to native cleanup");
    }
    if (m_countedRaceEvent &&
        (!g_pGame->pRace->IsRaceActive() ||
         g_pGame->pRace->GetRaceParameters() != m_countedRaceEvent ||
         m_countedWorldGeneration != g_pGame->pWorld->GetGeneration()))
    {
        m_countedRaceEvent = nullptr;
        m_placedRaceBlocks = 0;
        m_ownedCurrentBlock = nullptr;
        m_ownedCurrentPursuit = 0;
    }
    if (m_result == RoadblockRequestResult::Pending && !IsContextValid())
        Finish(RoadblockRequestResult::Cancelled);
    else if (m_result == RoadblockRequestResult::Pending && m_age >= kPlacementTimeoutMs)
        Finish(RoadblockRequestResult::Denied);
}

bool RoadblockRequest::TryConsume(native::IPursuit* pursuit, int& request)
{
    if (!m_target.handle || m_result != RoadblockRequestResult::Pending ||
        reinterpret_cast<std::uintptr_t>(pursuit) != m_pursuitIdentity) return false;
    request = 0;
    // Never publish a token outside its native consumer. While owned, the
    // same pursuit cannot produce a competing automatic request.
    if (!m_inManagerUpdate || m_phase != RoadblockRequestPhase::Preparing ||
        g_pGame->pSound->IsGameAudioPaused()) return true;
    if (!IsContextValid())
    {
        Finish(RoadblockRequestResult::Cancelled);
        return true;
    }
    const auto manager = nfs::CAICopManager::Get();
    bool active = false, pending = false;
    int deployed = 0;
    if (!manager.IsValid() || manager.GetSupportRequestPursuit()) return true;
    if (m_countedRaceEvent && m_placedRaceBlocks >= m_maximumRaceBlocks)
    {
        Finish(RoadblockRequestResult::AlreadyActive);
        return true;
    }
    if (!nfs::IPursuit(pursuit).ReadRoadblockState(active, pending, deployed)) return true;
    if (pending || (active && !CanReplaceCurrentBlock(pursuit)))
    {
        NFSLog(active ? "equipment roadblock: native roadblock became active before placement"
                      : "equipment roadblock: native request became pending before placement");
        Finish(active ? RoadblockRequestResult::AlreadyActive : RoadblockRequestResult::Busy);
        return true;
    }
    if (active)
    {
        // The old AIRoadBlock stays registered with AICopManager and remains
        // attached to its cars. Only AIPursuit's single current pointer is
        // released so both native request gates can admit another placement.
        m_displacedBlock = mw05::GetField<native::IRoadBlock*>(
            pursuit, mw05::layout::PursuitCurrentRoadBlock);
        mw05::GetField<native::IRoadBlock*>(pursuit, mw05::layout::PursuitCurrentRoadBlock) = nullptr;
        NFSLogAlways("equipment roadblock: previous block retained; current slot released");
    }
    request = mw05::abi::Pursuit::EquipmentRoadblockRequest;
    m_phase = RoadblockRequestPhase::Placing;
    NFSLogAlways("equipment roadblock: admitted by native manager; placing");
    return true;
}

bool RoadblockRequest::BeginPlacement(native::AICopManager* manager, native::IPursuit* pursuit, int request)
{
    if (m_placementService || !m_inManagerUpdate || m_result != RoadblockRequestResult::Pending ||
        m_phase != RoadblockRequestPhase::Placing || request != mw05::abi::Pursuit::EquipmentRoadblockRequest ||
        reinterpret_cast<std::uintptr_t>(pursuit) != m_pursuitIdentity || !IsContextValid()) return false;
    const auto currentManager = nfs::CAICopManager::Get();
    if (currentManager.GetNativeObject() != manager || currentManager.GetSupportRequestPursuit() != pursuit ||
        currentManager.GetSupportRequestCount() != request) return false;
    m_placementService = reinterpret_cast<std::uint8_t*>(manager) + offsetof(native::AICopManager, mCopInterface);
    m_placementThread = GetCurrentThreadId();
    m_placementGateCalls = 0;
    m_placementGateOverrides = 0;
    m_despawnGateCalls = 0;
    m_despawnGateDenied = 0;
    m_activeBeforeCount = 0;
    m_placementVehicleCount = 0;
    m_beforeSnapshotComplete = true;
    const auto roster = currentManager.GetPoliceVehicleRoster();
    if (roster.IsValid())
        for (int index = 0; index < roster.GetCount(); ++index)
        {
            const nfs::IVehicle vehicle(roster.GetVehicle(index));
            if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) continue;
            if (m_activeBeforeCount == sizeof(m_activeBefore) / sizeof(m_activeBefore[0]))
            {
                m_beforeSnapshotComplete = false;
                break;
            }
            m_activeBefore[m_activeBeforeCount++] = vehicle.GetNativeObject();
        }
    else m_beforeSnapshotComplete = false;
    ++m_placementAttempts;
    return true;
}

bool RoadblockRequest::AllowVehicleSpawning(void* service, bool isDespawn, bool nativeResult)
{
    if (isDespawn && m_nativePlaced && m_result == RoadblockRequestResult::Pending &&
        m_phase == RoadblockRequestPhase::Placing)
    {
        ++m_despawnGateCalls;
        if (!nativeResult) ++m_despawnGateDenied;
    }
    if (!isDespawn && m_placementService == service && m_placementThread == GetCurrentThreadId())
    {
        ++m_placementGateCalls;
        if (!nativeResult) ++m_placementGateOverrides;
        return true;
    }
    return nativeResult;
}

bool RoadblockRequest::ProtectRoadblockVehicle(native::AICopManager* manager, native::IVehicle* vehicle)
{
    const auto currentManager = nfs::CAICopManager::Get();
    // The manager can reach this cleanup branch without the despawn gate.
    // Keep exact tracked cars until their race ends or their free-roam grace
    // period expires, regardless of the branch that selected them.
    if (!vehicle || !IsProtectedRoadblockActive() ||
        currentManager.GetNativeObject() != manager) return false;
    if (!currentManager.GetPoliceVehicleRoster().Contains(vehicle)) return false;
    for (std::uint32_t index = 0; index < m_protectedVehicleCount; ++index)
        if (m_protectedVehicles[index] == vehicle)
        {
            if (HasExpired(GetTickCount(), m_protectedVehicleExpiry[index])) return false;
            const nfs::IVehicle view(vehicle);
            if (!view.IsValid() || !view.IsActive() || view.IsDestroyed()) return false;
            if (view.GetSimable().GetHandle() != m_protectedReferences[index].handle) return false;
            ++m_protectedRemovals;
            if (m_protectedRemovals == 1 || m_protectedRemovals % 300 == 0)
            {
                char message[120];
                std::snprintf(message, sizeof(message),
                    "equipment roadblock: skipped native cleanup of roadblock car (%u calls)",
                    m_protectedRemovals);
                NFSLogAlways(message);
            }
            return true;
        }
    return false;
}

void RoadblockRequest::CompletePlacement(bool placed)
{
    if (!m_placementService) return;
    m_placementService = nullptr;
    m_placementThread = 0;
    if (placed)
    {
        m_nativePlaced = true;
        const auto roster = nfs::CAICopManager::Get().GetPoliceVehicleRoster();
        if (m_beforeSnapshotComplete && roster.IsValid())
            for (int index = 0; index < roster.GetCount(); ++index)
            {
                const nfs::IVehicle vehicle(roster.GetVehicle(index));
                if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) continue;
                bool activeBefore = false;
                for (std::uint32_t previous = 0; previous < m_activeBeforeCount; ++previous)
                    if (m_activeBefore[previous] == vehicle.GetNativeObject()) activeBefore = true;
                if (activeBefore) continue;
                if (m_placementVehicleCount == sizeof(m_placementVehicles) / sizeof(m_placementVehicles[0])) break;
                m_placementVehicles[m_placementVehicleCount++] = vehicle.GetNativeObject();
            }
        const auto raceEvent = g_pGame->pRace->IsRaceActive()
            ? g_pGame->pRace->GetRaceParameters() : nullptr;
        if (raceEvent != m_protectedRaceEvent ||
            m_protectedWorldGeneration != g_pGame->pWorld->GetGeneration() ||
            (!raceEvent && (m_protectedPursuitIdentity != m_pursuitIdentity ||
                            m_protectedOperation != m_operation)))
            m_protectedVehicleCount = 0;
        auto* placedBlock = mw05::GetField<native::IRoadBlock*>(
            reinterpret_cast<native::IPursuit*>(m_pursuitIdentity),
            mw05::layout::PursuitCurrentRoadBlock);
        for (std::uint32_t index = 0; index < m_placementVehicleCount; ++index)
        {
            if (m_protectedVehicleCount == sizeof(m_protectedVehicles) / sizeof(m_protectedVehicles[0])) break;
            const auto handle = nfs::IVehicle(m_placementVehicles[index]).GetSimable().GetHandle();
            if (!handle) continue;
            m_protectedVehicles[m_protectedVehicleCount] = m_placementVehicles[index];
            m_protectedReferences[m_protectedVehicleCount] = {handle, g_pGame->pWorld->GetGeneration()};
            m_protectedVehicleBlocks[m_protectedVehicleCount] = placedBlock;
            m_protectedVehicleExpiry[m_protectedVehicleCount++] = 0;
        }
        m_protectedPursuitIdentity = m_pursuitIdentity;
        m_protectedRaceEvent = raceEvent;
        m_protectedOperation = m_operation;
        m_protectedWorldGeneration = g_pGame->pWorld->GetGeneration();
        m_protectedRemovals = 0;
    }
    const std::uint32_t now = GetTickCount();
    if (placed || m_placementAttempts == 1 || now - m_lastPlacementLog >= 1000)
    {
        char message[180];
        std::snprintf(message, sizeof(message),
            "equipment roadblock: native placement attempt=%u placed=%u spawn-checks=%u overrides=%u",
            m_placementAttempts, placed ? 1u : 0u, m_placementGateCalls, m_placementGateOverrides);
        NFSLogAlways(message);
        m_lastPlacementLog = now;
    }
}

void RoadblockRequest::CompleteManagerUpdate()
{
    m_inManagerUpdate = false;
    if (m_result != RoadblockRequestResult::Pending || m_phase != RoadblockRequestPhase::Placing) return;
    if (!IsContextValid())
    {
        Finish(RoadblockRequestResult::Cancelled);
        return;
    }
    const auto pursuit = g_pGame->pPursuit->GetActivePursuit();
    bool active = false, pending = false;
    int deployed = 0;
    if (!pursuit.ReadRoadblockState(active, pending, deployed)) return;
    if (m_nativePlaced)
    {
        // The native placement call creates a roadblock object before its cars
        // have survived another world update. Its true return is not proof of
        // an observable deployment in a race.
        ++m_postPlacementUpdates;
        const auto target = g_pGame->pWorld->ResolveVehicle(m_target);
        const auto cars = ReadRoadblockCars(pursuit.GetNativeObject(), target);
        const auto roster = nfs::CAICopManager::Get().GetPoliceVehicleRoster();
        std::uint32_t trackedActive = 0;
        for (std::uint32_t index = 0; roster.IsValid() && index < m_placementVehicleCount; ++index)
        {
            if (!roster.Contains(m_placementVehicles[index])) continue;
            const nfs::IVehicle vehicle(m_placementVehicles[index]);
            if (vehicle.IsActive() && !vehicle.IsDestroyed()) ++trackedActive;
        }
        const std::uint32_t now = GetTickCount();
        if (m_postPlacementUpdates <= 2 || now - m_lastAppearanceLog >= 1000)
        {
            char message[270];
            std::snprintf(message, sizeof(message),
                "equipment roadblock: appearance update=%u block=%u tracked=%u/%u assigned=%d active=%d nearest=%.0fm forward=%.0fm despawn-gate=%u denied=%u",
                m_postPlacementUpdates, active ? 1u : 0u, trackedActive, m_placementVehicleCount, cars.assigned, cars.active,
                cars.nearestTargetMeters, cars.nearestForwardMeters, m_despawnGateCalls, m_despawnGateDenied);
            NFSLogAlways(message);
            m_lastAppearanceLog = now;
        }
        auto* currentBlock = mw05::GetField<native::IRoadBlock*>(
            pursuit.GetNativeObject(), mw05::layout::PursuitCurrentRoadBlock);
        if (m_postPlacementUpdates > 1 && active && currentBlock != m_displacedBlock && trackedActive > 0)
        {
            if (!m_protectedRaceEvent && m_displacedBlock)
            {
                const auto expiresAt = now + kPreviousFreeRoamBlockLifetimeMs;
                for (std::uint32_t index = 0; index < m_protectedVehicleCount; ++index)
                    if (m_protectedVehicleBlocks[index] == m_displacedBlock &&
                        !m_protectedVehicleExpiry[index])
                        m_protectedVehicleExpiry[index] = expiresAt;
                NFSLogAlways("equipment roadblock: previous free-roam car protection expires in 60 seconds");
            }
            m_ownedCurrentBlock = currentBlock;
            m_ownedCurrentPursuit = m_pursuitIdentity;
            if (m_countedRaceEvent && m_countedRaceEvent == g_pGame->pRace->GetRaceParameters() &&
                m_countedWorldGeneration == g_pGame->pWorld->GetGeneration())
                ++m_placedRaceBlocks;
            g_pGame->pSound->GetRadio().QueueRoadblockReport(pursuit.GetNativeObject(), now);
            Finish(RoadblockRequestResult::Deployed);
            NFSLogAlways("equipment roadblock: active roadblock cars confirmed after world update");
        }
        else if (m_postPlacementUpdates > 1 && !active)
            Finish(RoadblockRequestResult::Denied);
    }
    else
    {
        const auto manager = nfs::CAICopManager::Get();
        if (manager.IsValid() && manager.GetSupportRequestPursuit() != pursuit.GetNativeObject())
            Finish(RoadblockRequestResult::Denied);
    }
}

void RoadblockRequest::Finish(RoadblockRequestResult result)
{
    m_placementService = nullptr;
    m_placementThread = 0;
    if (result != RoadblockRequestResult::Deployed)
    {
        RestoreDisplacedBlock();
        // Compare queue identity only; the pursuit may already have ended.
        // Only the Placing phase owns a native queue. No native +190 was set.
        if (m_phase == RoadblockRequestPhase::Placing)
            nfs::CAICopManager::Get().ClearSupportRequestIf(reinterpret_cast<native::IPursuit*>(m_pursuitIdentity));
        g_pGame->pSound->GetRadio().CancelRoadblockRequest(
            reinterpret_cast<native::IPursuit*>(m_pursuitIdentity), m_target, m_operation);
        NFSLogAlways(result == RoadblockRequestResult::Cancelled
            ? "equipment roadblock: cancelled with pursuit context"
            : m_nativePlaced
                ? "equipment roadblock: native block accepted but no active cars appeared; charge retained"
                : "equipment roadblock: placement failed; charge retained");
    }
    else m_displacedBlock = nullptr;
    m_phase = RoadblockRequestPhase::None;
    m_result = result;
}

void RoadblockRequest::ClearRequest()
{
    native::IVehicle* protectedVehicles[32]{};
    WorldVehicleRef protectedReferences[32]{};
    native::IRoadBlock* protectedBlocks[32]{};
    std::uint32_t protectedExpiry[32]{};
    const auto count = m_protectedVehicleCount;
    for (std::uint32_t index = 0; index < count; ++index)
    {
        protectedVehicles[index] = m_protectedVehicles[index];
        protectedReferences[index] = m_protectedReferences[index];
        protectedBlocks[index] = m_protectedVehicleBlocks[index];
        protectedExpiry[index] = m_protectedVehicleExpiry[index];
    }
    const auto pursuit = m_protectedPursuitIdentity;
    const auto raceEvent = m_protectedRaceEvent;
    const auto operation = m_protectedOperation;
    const auto generation = m_protectedWorldGeneration;
    const auto removals = m_protectedRemovals;
    const auto ownedBlock = m_ownedCurrentBlock;
    const auto ownedPursuit = m_ownedCurrentPursuit;
    const auto countedRace = m_countedRaceEvent;
    const auto countedGeneration = m_countedWorldGeneration;
    const auto placedBlocks = m_placedRaceBlocks;
    *this = {};
    m_protectedVehicleCount = count;
    m_protectedPursuitIdentity = pursuit;
    m_protectedRaceEvent = raceEvent;
    m_protectedOperation = operation;
    m_protectedWorldGeneration = generation;
    m_protectedRemovals = removals;
    m_ownedCurrentBlock = ownedBlock;
    m_ownedCurrentPursuit = ownedPursuit;
    m_countedRaceEvent = countedRace;
    m_countedWorldGeneration = countedGeneration;
    m_placedRaceBlocks = placedBlocks;
    for (std::uint32_t index = 0; index < count; ++index)
    {
        m_protectedVehicles[index] = protectedVehicles[index];
        m_protectedReferences[index] = protectedReferences[index];
        m_protectedVehicleBlocks[index] = protectedBlocks[index];
        m_protectedVehicleExpiry[index] = protectedExpiry[index];
    }
}

void RoadblockRequest::Cancel()
{
    if (m_target.handle && m_result == RoadblockRequestResult::Pending)
        Finish(RoadblockRequestResult::Cancelled);
}

std::uint32_t RoadblockRequest::GetRemainingMs() const
{
    return m_result == RoadblockRequestResult::Pending && m_age < kPlacementTimeoutMs
        ? kPlacementTimeoutMs - m_age : 0;
}

RoadblockRequestResult RoadblockRequest::Poll(std::uint32_t elapsedMs)
{
    if (!m_target.handle) return RoadblockRequestResult::Denied;
    if (m_result == RoadblockRequestResult::Pending)
    {
        m_age += elapsedMs;
        if (!IsContextValid()) Finish(RoadblockRequestResult::Cancelled);
        else if (m_age >= kPlacementTimeoutMs) Finish(RoadblockRequestResult::Denied);
    }
    const auto result = m_result;
    // A rejected follow-up request must not discard cars already protected
    // for the current race.
    if (result != RoadblockRequestResult::Pending) ClearRequest();
    return result;
}
}
