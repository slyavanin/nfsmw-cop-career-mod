#include "pursuit/backup/backup_component.hpp"
#include "platform/mw05/types.hpp"

#include "platform/game_memory.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "pursuit/cop_manager.hpp"
#include "game/game.hpp"
#include "pursuit/pursuit.hpp"
#include "audio/sound_system.hpp"
#include "vehicle/vehicle.hpp"
#include "pursuit/pursuit_system.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::CAICopManager;
using nfs::IPursuitView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

using namespace cpa::hooks;

void BackupComponent::ResetPoliceBackupObservation()
{
    m_backupState = {};
}

float BackupComponent::BackupCountdownSeconds(native::IPursuit* pursuit) const
{
    const IPursuitView view(pursuit);
    if (!view.IsValid() || view.IsPerpBusted() || view.GetPursuitStatus() != PursuitStatus::BackupRequested)
    {
        return 0.0f;
    }
    const float remaining = view.GetTimeToBackupSpawned();
    return std::isfinite(remaining) && remaining > 0.0f ? remaining : 0.0f;
}

void BackupComponent::AppendBackupCountdownToHudText(char* text, int textCapacity, native::IPursuit* pursuit) const
{
    if (!text || textCapacity <= 1)
    {
        return;
    }
    const float remaining = BackupCountdownSeconds(pursuit);
    if (!std::isfinite(remaining) || remaining <= 0.0f)
    {
        return;
    }

    static constexpr std::size_t kSuffixCapacity = 24;
    char suffix[kSuffixCapacity]{};
    wsprintfA(suffix, " - BACKUP %lds", static_cast<LONG>(std::ceil(remaining)));
    const int length = lstrlenA(text);
    if (length >= textCapacity - 1)
    {
        return;
    }
    lstrcpynA(text + length, suffix, textCapacity - length);
}

BackupComponent::ObservationContext BackupComponent::RefreshObservationContext()
{
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive())
    {
        ResetPoliceBackupObservation();
        return {};
    }
    const IPursuitView pursuit(g_pGame->pPursuit->Pursuit().NativePursuit());
    if (!pursuit.IsValid())
    {
        ResetPoliceBackupObservation();
        return {};
    }
    const auto target = g_pGame->pWorld->TrackVehicle(
        g_pGame->pVehicles->GetSimable(pursuit.GetTargetSimable()).GetVehicle()
    );
    if (!target.handle)
    {
        ResetPoliceBackupObservation();
        return {};
    }
    const bool baseline = m_backupState.m_pBackupPursuit != pursuit.GetNativeObject() || target.handle != m_backupState.
                          target.handle || target.generation != m_backupState.target.generation;
    if (baseline)
    {
        ResetPoliceBackupObservation();
        m_backupState.m_pBackupPursuit = pursuit.GetNativeObject();
        m_backupState.target = target;
        ObserveParticipants(pursuit, true);
    }
    return {pursuit.GetNativeObject(), baseline};
}

void BackupComponent::BeginManagerObservation()
{
    const auto context = RefreshObservationContext();
    if (!context.pursuit)
    {
        return;
    }

    m_backupState.observingManagerUpdate = true;
    m_backupState.requestObserved = false;
    m_backupState.modelReturned = false;
    m_backupState.placementObserved = false;
    m_backupState.placementSucceeded = false;
    m_backupState.requestStateValid = false;
    m_backupState.requestedModel[0] = '\0';
}

void BackupComponent::CompleteManagerObservation(
    native::AICopManager* nativeManager)
{
    const auto context = RefreshObservationContext();
    if (!context.pursuit)
    {
        return;
    }
    const IPursuitView pursuit(context.pursuit);
    const bool baseline = context.baseline;

    ObserveParticipants(pursuit, baseline);
    const auto status = pursuit.GetPursuitStatus();
    if (!baseline && status == PursuitStatus::BackupRequested && m_backupState.speechStatus !=
        PursuitStatus::BackupRequested)
    {
        g_pGame->pSound->Radio().QueueReport(
            nfs::PoliceSpeechEvent::InitialBackup,
            pursuit.GetNativeObject(),
            GetTickCount()
        );
    }
    m_backupState.speechStatus = status;
    if (m_backupState.observingManagerUpdate)
    {
        LogNativeSpawnResult(CAICopManager(nativeManager), pursuit);
    }
    m_backupState.observingManagerUpdate = false;
}

int BackupComponent::OnPursuitSupportRequest(native::IPursuit* pursuit)
{
    // This hook is IPursuit::RequestRoadBlock, not the mobile support queue.
    // Never synthesize a roadblock to seed the first reinforcement.
    const int result = g_pGame->pPlatform->Hooks().m_pPursuitSupportRequest
                           ? g_pGame->pPlatform->Hooks().m_pPursuitSupportRequest(pursuit)
                           : 0;
    if (result)
    {
        g_pGame->pSound->Radio().QueueReport(nfs::PoliceSpeechEvent::RoadblockRequest, pursuit, GetTickCount());
    }
    return result;
}

native::Attrib::Gen::pursuitlevels* BackupComponent::GetContingentProfile(native::IPursuit* pursuit) const
{
    const IPursuitView view(pursuit);
    if (g_pGame->pPursuit->PoliceRuntimeHooksActive() && view.IsValid() && !view.IsPlayerPursuit())
    {
        // A missing target profile must not borrow another racer's Heat.
        return view.GetPursuitLevelAttrib();
    }
    using Function = native::Attrib::Gen::pursuitlevels*(CPA_CDECL*)();
    return reinterpret_cast<Function>(GameMemory::Rebase(game::address::function::SelectGlobalPursuitLevelAttrib))();
}

bool BackupComponent::ContingentUsesHeatBudget(native::IPursuit* pursuit) const
{
    const IPursuitView view(pursuit);
    // Only this contingent callsite uses the extended budget. The native
    // IsPlayerPursuit vtable and all offender/control paths remain intact.
    return view.IsPlayerPursuit() || (g_pGame->pPursuit->PoliceRuntimeHooksActive() && view.IsValid() && view.
                                      GetPursuitLevelAttrib());
}

void BackupComponent::ObserveCopRequest(native::IPursuit* pursuit, const char* model)
{
    if (!m_backupState.observingManagerUpdate || m_backupState.m_pBackupPursuit != pursuit)
    {
        return;
    }
    m_backupState.requestObserved = true;
    m_backupState.modelReturned = model != nullptr;
    m_backupState.requestStateValid = IPursuitView(pursuit).ReadRuntimeState(m_backupState.requestState);
    lstrcpynA(m_backupState.requestedModel, model ? model : "", sizeof(m_backupState.requestedModel));
}

void BackupComponent::ObserveCopPlacement(native::IPursuit* pursuit, bool placed)
{
    if (m_backupState.observingManagerUpdate && m_backupState.m_pBackupPursuit == pursuit)
    {
        m_backupState.placementObserved = true;
        m_backupState.placementSucceeded = placed;
    }
}

void BackupComponent::ObserveParticipants(const IPursuitView& pursuit, bool baseline)
{
    std::array<WorldVehicleRef, 20> current{};
    int count = 0;
    const int nativeCount = pursuit.GetNumCops();
    if (nativeCount < 0 || nativeCount > static_cast<int>(current.size()))
    {
        return;
    }
    for (int i = 0; i < nativeCount; ++i)
    {
        const IVehicleView vehicle(pursuit.GetCopVehicle(i));
        if (!vehicle.IsValid() || vehicle.GetNativeObject() == g_pGame->pPlayer->PolicePlayer().GetVehicle() || !vehicle
            .IsPoliceVehicle() || !vehicle.IsActive() || vehicle.IsDestroyed())
        {
            continue;
        }
        const auto reference = g_pGame->pWorld->TrackVehicle(vehicle);
        if (!reference.handle)
        {
            continue;
        }
        current[count++] = reference;
        bool previouslyAttached = false;
        for (int previous = 0; previous < m_backupState.participantCount; ++previous)
        {
            const auto old = m_backupState.participants[previous];
            if (old.handle == reference.handle && old.generation == reference.generation)
            {
                previouslyAttached = true;
                break;
            }
        }
        if (!baseline && !previouslyAttached)
        {
            if (vehicle.GetAIVehiclePtr().IsPoliceCar())
            {
                g_pGame->pSound->Radio().QueueReport(
                    nfs::PoliceSpeechEvent::BackupArrived,
                    pursuit.GetNativeObject(),
                    GetTickCount()
                );
            }
            char line[224]{};
            std::snprintf(
                line,
                sizeof(line),
                "native police participant joined: pursuit=%p vehicle=%p serial=%u generation=%u",
                static_cast<void*>(pursuit.GetNativeObject()),
                static_cast<void*>(vehicle.GetNativeObject()),
                reference.handle,
                reference.generation
            );
            g_pGame->pPlatform->LogMessage(line);
        }
    }
    m_backupState.participants = current;
    m_backupState.participantCount = count;
}

void BackupComponent::LogNativeSpawnResult(const CAICopManager& manager, const IPursuitView& pursuit)
{
    nfs::PursuitRuntimeState state;
    if (!pursuit.ReadRuntimeState(state))
    {
        return;
    }
    const auto& hooks = g_pGame->pPlatform->Hooks();
    const auto& request = m_backupState.requestState;
    const char* reason = "request-not-observed";
    if (!hooks.m_pPursuitCopRequest || !hooks.m_pPlacePursuitCop)
    {
        reason = "observation-unavailable";
    }
    else if (m_backupState.placementObserved)
    {
        reason = m_backupState.placementSucceeded ? "placement-succeeded" : "placement-rejected";
    }
    else if (m_backupState.requestObserved && m_backupState.modelReturned)
    {
        // The supported manager calls placement immediately after obtaining a
        // ground vehicle. No placement call means allocation/reuse failed.
        reason = std::strcmp(m_backupState.requestedModel, "copheli") == 0
                     ? "helicopter-requested"
                     : "vehicle-unavailable";
        if (std::strcmp(reason, "vehicle-unavailable") == 0 && !manager.VehicleSpawningEnabled())
        {
            reason = "spawning-disabled";
        }
    }
    else if (m_backupState.requestObserved && m_backupState.requestStateValid)
    {
        if (request.perpBusted || request.bailed)
        {
            reason = "pursuit-stopped";
        }
        else if (request.spawnCopTimer >= 0.0f)
        {
            reason = "spawn-delay";
        }
        else if (!pursuit.GetPursuitLevelAttrib())
        {
            reason = "target-profile-unavailable";
        }
        else
        {
            reason = request.copsNeeded == 0 ? "no-deficit" : "no-eligible-model";
        }
    }
    else if (manager.GetActivePoliceCount() >= 0 && manager.GetMaximumPoliceCount() >= 0 && manager.
             GetActivePoliceCount() >= manager.GetMaximumPoliceCount())
    {
        reason = "manager-capacity";
    }
    else if (manager.GetSupportRequestPursuit())
    {
        reason = "roadblock-pending";
    }

    // Do not log every decrement of either timer. Emit when the reason,
    // composition, selected model, profile or pursuit state changes.
    char signature[512]{};
    std::snprintf(
        signature,
        sizeof(signature),
        "native reinforcement: pursuit=%p target=%u reason=%s state=%d profile=%p model=%s "
        "needed=%d required=%d evaded=%d threshold=%d cops=%d active=%d maximum=%d roadblock=%p",
        static_cast<void*>(pursuit.GetNativeObject()),
        m_backupState.target.handle,
        reason,
        static_cast<int>(state.status),
        static_cast<void*>(pursuit.GetPursuitLevelAttrib()),
        m_backupState.requestedModel,
        state.copsNeeded,
        state.copsRequiredToEvade,
        state.fullyEngagedCopsEvaded,
        state.copsToTriggerBackup,
        state.copCount,
        manager.GetActivePoliceCount(),
        manager.GetMaximumPoliceCount(),
        static_cast<void*>(manager.GetSupportRequestPursuit())
    );
    if (std::strcmp(signature, m_backupState.lastDiagnostic) != 0)
    {
        char line[640]{};
        std::snprintf(
            line,
            sizeof(line),
            "%s spawnDelay=%.3f waveCountdown=%.3f",
            signature,
            state.spawnCopTimer,
            BackupCountdownSeconds(pursuit.GetNativeObject())
        );
        g_pGame->pPlatform->LogMessage(line);
        lstrcpynA(m_backupState.lastDiagnostic, signature, sizeof(m_backupState.lastDiagnostic));
    }
}
} // namespace cpa::runtime
