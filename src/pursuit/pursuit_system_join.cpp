#include "pursuit/pursuit_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::CAICopManager;

bool CPursuitSystem::RequestJoin(
    native::IVehicle* playerVehicle, native::ISimable* playerSimable, const PursuitTargetContext& selected)
{
    auto* tracked = m_targeting.FindMutableTarget(selected.vehicle.NativeSimable());
    if (!tracked || tracked->worldGeneration != selected.worldGeneration)
        return false;
    auto& offender = *tracked;
    if (!m_targeting.IsCurrentWorldTarget(offender))
    {
        g_pGame->pPlatform->LogMessage("pursuit dispatch cancelled: target invalidated before request");
        return false;
    }
    if (!PreparePolicePlayerRequest(playerVehicle, playerSimable))
    {
        return false;
    }

    native::IVehicleAI* playerAi = g_pGame->pVehicles->GetVehicle(playerVehicle).GetAIVehiclePtr().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerAi))
    {
        return false;
    }
    if (ReadStatus().IsJoining() || ReadStatus().IsActive() || RegisteredPursuit().IsValid()
        || !ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        return false;
    }

    // Existing tasks (including one left empty by a previous target switch)
    // must use their native AddVehicle path, not the new-pursuit request slot.
    if (m_targeting.ResolveExistingPursuitForTarget(offender))
    {
        return JoinExistingPursuitTarget(playerVehicle, playerSimable, offender, GetTickCount());
    }

    const CAICopManager copManager = g_pGame->pAI->GetCopManager();
    if (!copManager.AllowsNewPursuits())
    {
        return false;
    }
    native::IVehicle* nativeRequest = copManager.GetPursuitRequestVehicle();
    if (nativeRequest && nativeRequest != playerVehicle)
    {
        // Another native unit owns this one-frame request slot. Keep the
        // accepted offender queued and try again after the stock manager has
        // consumed it instead of overwriting another police request.
        return false;
    }

    native::AITarget* nativeTarget = m_pursuit.GetRequestTarget().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(nativeTarget))
    {
        return false;
    }
    const auto requestTarget = g_pGame->pAI->GetTarget(nativeTarget);
    auto& playerInterface = g_pGame->pPlayer->PolicePlayer().GetPursuitAI();
    playerInterface.PrepareJoin(nativeTarget, offender.vehicle);
    requestTarget.Acquire(offender.vehicle.NativeSimable());
    if (!requestTarget.IsActive() || requestTarget.GetSimable() != offender.vehicle.NativeSimable())
    {
        return false;
    }

    // AICopManager's request contract is intentionally two-stage:
    // IPursuitAI::PursuitRequest returns the active personal target only while
    // the unit is still idle. SetAICopPursuitGoal cannot be used here because
    // it sets inPursuit=true before the manager reads the request, causing the
    // manager to consume the slot without creating AIPursuit. Arm the native
    // AITarget and let the stock manager call StartPursuit while adding this
    // request-side PlayerCar police unit to the pursuit.
    m_pursuit.PlayerTarget() = nativeTarget;
    BeginJoin(playerVehicle, offender.vehicle.NativeSimable(), GetTickCount(), offender.worldGeneration);
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
    m_pursuit.GetDiagnostics().m_bBrokerRearmed = false;
    m_pursuit.GetDiagnostics().m_bBrokerDeferred = false;
    m_pursuit.PendingVehicle().Exchange(playerVehicle);
    if (!copManager.SetPursuitRequestVehicle(playerVehicle))
    {
        requestTarget.Clear();
        m_pursuit.PlayerTarget() = nullptr;
        FailJoin();
        m_pursuit.PendingVehicle().Exchange(nullptr);
        return false;
    }
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar target armed for native pursuit request: "
        "vehicle=%p target=%p active=1",
        playerVehicle,
        offender.vehicle.NativeSimable());
    g_pGame->pPlatform->LogMessage(line);
    return true;
}

bool CPursuitSystem::JoinExistingPursuitTarget(
    native::IVehicle* playerVehicle, native::ISimable* playerSimable, PursuitTargetContext& offender, DWORD now)
{
    native::IPursuit* pursuit = m_targeting.ResolveExistingPursuitForTarget(offender);
    if (!pursuit || !PreparePolicePlayerRequest(playerVehicle, playerSimable) || ReadStatus().IsJoining()
        || ReadStatus().IsActive() || RegisteredPursuit().IsValid()
        || !ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        return false;
    }

    const auto pursuitView = GetPursuit(pursuit);
    native::AITarget* pursuitTarget = pursuitView.GetTarget().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(pursuitTarget)
        || g_pGame->pAI->GetTarget(pursuitTarget).GetSimable() != offender.vehicle.NativeSimable())
    {
        return false;
    }

    auto& pursuitAi = g_pGame->pPlayer->PolicePlayer().GetPursuitAI();
    pursuitAi.PrepareJoin(pursuitTarget, offender.vehicle);
    BeginJoin(playerVehicle, offender.vehicle.NativeSimable(), now, offender.worldGeneration);
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
    m_pursuit.PendingVehicle().Exchange(nullptr);

    const bool added = pursuitView.AddVehicle(playerVehicle);
    AcceptNativePolicePlayerRegistration(pursuit, playerVehicle, added);
    const bool registered = added && m_pursuit.NativePursuit() == pursuit
        && m_pursuit.RegisteredVehicle() == playerVehicle && pursuitAi.inPursuit;
    if (!registered)
    {
        return false;
    }

    // Complete the hand-off on this gameplay frame. Radio promotion and
    // MusicFlow run later in the same tick, so neither subsystem observes
    // the detached gap or remains bound to the previous racer.
    SynchronizePolicePlayerPursuit(playerVehicle, now);
    if (!ReadStatus().OwnsPursuit(pursuit))
    {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 224;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar directly joined selected existing pursuit: "
        "pursuit=%p target=%p cops=%ld",
        pursuit,
        offender.vehicle.NativeSimable(),
        GetPursuit(pursuit).GetNumCops());
    g_pGame->pPlatform->LogMessage(line);
    return true;
}

} // namespace cpa::runtime
