#include "pursuit/targeting_component.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "core/constants/core_constants.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_system.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/race_system.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::CAICopManager;
using nfs::IPursuitView;
using nfs::IVehicleAIView;
using nfs::IVehicleView;

using namespace cpa::hooks;

bool TargetingComponent::DispatchNativeCopToSpeedingRacer(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    PursuitTargetContext& offender
)
{
    if (!IsCurrentWorldTarget(offender))
    {
        g_pGame->pPlatform->LogMessage("pursuit dispatch cancelled: target invalidated before request");
        return false;
    }
    if (!g_pGame->pPursuit->PreparePolicePlayerRequest(playerVehicle, playerSimable))
    {
        return false;
    }

    native::IVehicleAI* playerAi = g_pGame->pVehicles->GetVehicle(playerVehicle).GetAIVehiclePtr().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerAi))
    {
        return false;
    }
    if (g_pGame->pPlayer->Session().IsJoining() || g_pGame->pPlayer->Session().IsActive() || g_pGame->pAI->GetPursuit(
            g_pGame->pPursuit->Pursuit().NativePursuit()
        ).IsValid() || !g_pGame->pPursuit->ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        return false;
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

    native::AITarget* nativeTarget = g_pGame->pPursuit->Pursuit().GetRequestTarget().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(nativeTarget))
    {
        return false;
    }
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().pursuitTarget = nativeTarget;
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().targetSimable = offender.simable;
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().targetVehicle = offender.vehicle;
    g_pGame->pAI->GetTarget(nativeTarget).Acquire(offender.simable);
    if (!g_pGame->pAI->GetTarget(nativeTarget).IsActive() || g_pGame->pAI->GetTarget(nativeTarget).GetSimable() !=
        offender.simable)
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
    g_pGame->pPursuit->Pursuit().PlayerTarget() = nativeTarget;
    g_pGame->pPlayer->Session().BeginJoin(playerVehicle, offender.simable, GetTickCount(), offender.worldGeneration);
    g_pGame->pPursuit->Pursuit().NativeJoinFailed() = false;
    g_pGame->pPursuit->Pursuit().JoinFailureUntil() = 0;
    g_pGame->pPursuit->Pursuit().GetDiagnostics().m_bBrokerRearmed = false;
    g_pGame->pPursuit->Pursuit().GetDiagnostics().m_bBrokerDeferred = false;
    g_pGame->pPursuit->Pursuit().PendingVehicle().Exchange(playerVehicle);
    if (!copManager.SetPursuitRequestVehicle(playerVehicle))
    {
        g_pGame->pAI->GetTarget(nativeTarget).Clear();
        g_pGame->pPursuit->Pursuit().PlayerTarget() = nullptr;
        g_pGame->pPlayer->Session().FailJoin();
        g_pGame->pPursuit->Pursuit().PendingVehicle().Exchange(nullptr);
        return false;
    }
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar target armed for native pursuit request: " "vehicle=%p target=%p active=1",
        playerVehicle,
        offender.simable
    );
    g_pGame->pPlatform->LogMessage(line);
    return true;
}

void TargetingComponent::UpdateSpeedingRacerDetection(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    DWORD now
)
{
    const bool pursuitKeyDown = (GetAsyncKeyState(g_pGame->pPlatform->Configuration().m_nPursuitKey) &
                                 platform::KeyDownMask) != 0;
    const bool pursuitKeyPressed = pursuitKeyDown && !g_pGame->pPursuit->Pursuit().GetDetection().m_bPursuitKeyWasDown;
    g_pGame->pPursuit->Pursuit().GetDetection().m_bPursuitKeyWasDown = pursuitKeyDown;

    if (g_pGame->pSound->IsGameAudioPaused())
    {
        g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
        g_pGame->pPursuit->Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince = 0;
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateLastSeen = 0;
        g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
        g_pGame->pPursuit->Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
        g_pGame->pPlayer->Session().SelectCandidate(nullptr);
        return;
    }

    if (g_pGame->pPlayer->Session().HasJoinFailed())
    {
        if (static_cast<LONG>(g_pGame->pPursuit->Pursuit().JoinFailureUntil() - now) > 0)
        {
            return;
        }
        g_pGame->pPlayer->Session().Reset();
        g_pGame->pPursuit->Pursuit().JoinFailureUntil() = 0;
    }

    if (g_pGame->pPlayer->Session().IsJoining() || g_pGame->pPlayer->Session().IsActive() || g_pGame->pAI->GetPursuit(
            g_pGame->pPursuit->Pursuit().NativePursuit()
        ).IsValid())
    {
        g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
        g_pGame->pPursuit->Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince = 0;
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateLastSeen = 0;
        g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
        g_pGame->pPursuit->Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
        return;
    }

    if (g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender)
    {
        auto* accepted = FindPursuitTarget(g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender);
        if (!accepted || accepted->worldGeneration != g_pGame->pPursuit->Pursuit().GetDetection().
                                                               m_nAcceptedWorldGeneration || accepted->
            arrestedInFreeRoam || !IsCurrentWorldTarget(*accepted) || g_pGame->pVehicles->GetVehicle(accepted->vehicle).
                                                                               GetAbsoluteSpeed() < g_pGame->pPlatform->
            Configuration().m_fSpeedLimit)
        {
            g_pGame->pPlatform->LogMessage("accepted speeding offender is no longer eligible");
            g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
            g_pGame->pPursuit->Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
        }
        else if (static_cast<LONG>(g_pGame->pPursuit->Pursuit().GetDetection().m_dwNextRequest - now) <= 0 &&
                 DispatchNativeCopToSpeedingRacer(playerVehicle, playerSimable, *accepted))
        {
            g_pGame->pPursuit->Pursuit().FocusTarget() = accepted->simable;
            g_pGame->pPlayer->PolicePlayer().GetPursuitAI().canSeeTarget = true;
            g_pGame->pPlayer->PolicePlayer().GetPursuitAI().targetSeenAt = now;
            g_pGame->pPursuit->Pursuit().GetDetection().m_dwNextRequest =
            now + g_pGame->pPlatform->Configuration().m_dwPursuitRequestCooldown;
            g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
            g_pGame->pPursuit->Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
            g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
            g_pGame->pPursuit->Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
            g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince = 0;
            g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateLastSeen = 0;

            const int speedKph = static_cast<int>(
                g_pGame->pVehicles->GetVehicle(accepted->vehicle).GetAbsoluteSpeed() *
                kKilometersPerHourPerMeterPerSecond + numeric::PositiveIntegerRoundingBias);
            const int distanceMeters = static_cast<int>(
                std::sqrt(accepted->distanceToPlayerSquared) + numeric::PositiveIntegerRoundingBias);
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "H accepted; native police pursuit dispatched: " "target=%p race=%ld speed=%ld km/h distance=%ld m "
                "unit=%p",
                accepted->simable,
                accepted->raceIndex + 1,
                speedKph,
                distanceMeters,
                playerVehicle
            );
            g_pGame->pPlatform->LogMessage(line);
        }
        return;
    }

    PursuitTargetContext* best = nullptr;
    bool bestIsCurrentlyVisible = false;
    auto* tracked = FindPursuitTarget(g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate);
    if (tracked && tracked->worldGeneration == g_pGame->pPursuit->Pursuit().GetDetection().m_nCandidateWorldGeneration
        && !tracked->arrestedInFreeRoam && IsCurrentWorldTarget(*tracked) && g_pGame->pVehicles->
        GetVehicle(tracked->vehicle).GetAbsoluteSpeed() >= g_pGame->pPlatform->Configuration().m_fSpeedLimit &&
        IsRacerDetected(playerVehicle, *tracked))
    {
        // Do not switch between two nearby racers every refresh. Once a
        // violation is confirmed, retain that offender while it remains
        // observable; another racer is selected only after this one is lost.
        best = tracked;
        bestIsCurrentlyVisible = true;
    }
    else
    {
        float bestDistanceSquared = std::numeric_limits<float>::max();
        for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
        {
            auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[i];
            // The player may join an already active native pursuit. Only
            // reject the exact target already owned by this PlayerCar
            // session.
            const bool alreadyRegisteredTarget =
            g_pGame->pAI->GetPursuit(g_pGame->pPursuit->Pursuit().NativePursuit()).IsValid() && g_pGame->pAI->GetTarget(
                g_pGame->pAI->GetPursuit(g_pGame->pPursuit->Pursuit().NativePursuit()).GetTarget().GetNativeObject()
            ).GetSimable() == target.simable;
            if (alreadyRegisteredTarget || target.arrestedInFreeRoam || g_pGame->pVehicles->GetVehicle(target.vehicle).
                GetAbsoluteSpeed() < g_pGame->pPlatform->Configuration().m_fSpeedLimit || !IsRacerDetected(
                    playerVehicle,
                    target
                ))
            {
                continue;
            }
            if (target.distanceToPlayerSquared < bestDistanceSquared)
            {
                best = &target;
                bestIsCurrentlyVisible = true;
                bestDistanceSquared = target.distanceToPlayerSquared;
            }
        }
    }

    if (!best)
    {
        if (g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate && now - g_pGame->pPursuit->Pursuit().
            GetDetection().m_dwCandidateLastSeen < kSpeedingTargetLostGraceMs && tracked && !tracked->arrestedInFreeRoam
            && g_pGame->pVehicles->GetVehicle(tracked->vehicle).GetAbsoluteSpeed() >= g_pGame->pPlatform->
            Configuration().m_fSpeedLimit)
        {
            // A brief FOV/range miss must not make the action prompt and
            // target label alternate. Keep the confirmed offender actionable
            // long enough for a human pursuit-key press.
            best = tracked;
        }
        else
        {
            g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
            g_pGame->pPursuit->Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
            g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince = 0;
            g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateLastSeen = 0;
            g_pGame->pPlayer->Session().SelectCandidate(nullptr);
            return;
        }
    }
    if (g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate != best->simable)
    {
        g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate = best->simable;
        g_pGame->pPursuit->Pursuit().GetDetection().m_nCandidateWorldGeneration = best->worldGeneration;
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince = now;
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateLastSeen = now;
        g_pGame->pPlayer->Session().SelectCandidate(best->simable, best->worldGeneration);
        return;
    }
    if (bestIsCurrentlyVisible)
    {
        g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateLastSeen = now;
    }
    if (now - g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince < g_pGame->pPlatform->Configuration().
        m_dwDetectionConfirmation)
    {
        return;
    }

    // Keep the action target stable while the prompt is visible. This also
    // makes multiple racers deterministic: H always selects the nearest
    // confirmed violation currently in the player's field of view.
    g_pGame->pPursuit->Pursuit().FocusTarget() = best->simable;
    if (pursuitKeyPressed && static_cast<LONG>(g_pGame->pPursuit->Pursuit().GetDetection().m_dwNextRequest - now) <= 0)
    {
        g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender = best->simable;
        g_pGame->pPursuit->Pursuit().GetDetection().m_nAcceptedWorldGeneration = best->worldGeneration;
        g_pGame->pPlatform->LogMessage("H pressed for speeding offender");
    }
}

PursuitTargetContext* TargetingComponent::FindPursuitTarget(native::ISimable* simable)
{
    return g_pGame->pPursuit->Pursuit().FindTarget(simable);
}

native::IPursuit* TargetingComponent::ResolveExistingPursuitForTarget(PursuitTargetContext& offender)
{
    native::IPursuit* livePursuit = g_pGame->pPlatform->pMemory->IsReadable(offender.vehicleAi)
                                        ? g_pGame->pAI->GetVehicleAI(offender.vehicleAi).GetPursuit().GetNativeObject()
                                        : nullptr;
    native::IPursuit* candidates[]{livePursuit, offender.pursuit};
    for (native::IPursuit* pursuit : candidates)
    {
        if (!g_pGame->pAI->GetPursuit(pursuit).IsValid() || g_pGame->pAI->GetTarget(
                g_pGame->pAI->GetPursuit(pursuit).GetTarget().GetNativeObject()
            ).GetSimable() != offender.simable || cpa::nfs::IsCompletedPursuit(
                g_pGame->pAI->GetPursuit(pursuit).GetPursuitStatus(),
                g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted()
            ))
        {
            continue;
        }
        offender.pursuit = pursuit;
        return pursuit;
    }
    return nullptr;
}

bool TargetingComponent::JoinExistingPursuitTarget(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    PursuitTargetContext& offender,
    DWORD now
)
{
    native::IPursuit* pursuit = ResolveExistingPursuitForTarget(offender);
    if (!pursuit || !g_pGame->pPursuit->PreparePolicePlayerRequest(playerVehicle, playerSimable) || g_pGame->pPlayer->
        Session().IsJoining() || g_pGame->pPlayer->Session().IsActive() || g_pGame->pAI->GetPursuit(
            g_pGame->pPursuit->Pursuit().NativePursuit()
        ).IsValid() || !g_pGame->pPursuit->ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        return false;
    }

    native::AITarget* pursuitTarget = g_pGame->pAI->GetPursuit(pursuit).GetTarget().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(pursuitTarget) || g_pGame->pAI->GetTarget(pursuitTarget).GetSimable()
        != offender.simable)
    {
        return false;
    }

    auto& pursuitAi = g_pGame->pPlayer->PolicePlayer().GetPursuitAI();
    pursuitAi.StartPatrol();
    pursuitAi.pursuitTarget = pursuitTarget;
    pursuitAi.targetSimable = offender.simable;
    pursuitAi.targetVehicle = offender.vehicle;
    g_pGame->pPlayer->Session().BeginJoin(playerVehicle, offender.simable, now, offender.worldGeneration);
    g_pGame->pPursuit->Pursuit().NativeJoinFailed() = false;
    g_pGame->pPursuit->Pursuit().JoinFailureUntil() = 0;
    g_pGame->pPursuit->Pursuit().PendingVehicle().Exchange(nullptr);

    const bool added = g_pGame->pAI->GetPursuit(pursuit).AddVehicle(playerVehicle);
    g_pGame->pPursuit->AcceptNativePolicePlayerRegistration(pursuit, playerVehicle, added);
    const bool registered = added && g_pGame->pPursuit->Pursuit().NativePursuit() == pursuit && g_pGame->pPursuit->
                            Pursuit().RegisteredVehicle() == playerVehicle && pursuitAi.inPursuit;
    if (!registered)
    {
        return false;
    }

    // Complete the hand-off on this gameplay frame. Radio promotion and
    // MusicFlow run later in the same tick, so neither subsystem observes
    // the detached gap or remains bound to the previous racer.
    g_pGame->pPursuit->SynchronizePolicePlayerPursuit(playerVehicle, now);
    if (!g_pGame->pPlayer->Session().OwnsPursuit(pursuit))
    {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 224;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar directly joined selected existing pursuit: " "pursuit=%p target=%p cops=%ld",
        pursuit,
        offender.simable,
        g_pGame->pAI->GetPursuit(pursuit).GetNumCops()
    );
    g_pGame->pPlatform->LogMessage(line);
    return true;
}
} // namespace cpa::runtime
