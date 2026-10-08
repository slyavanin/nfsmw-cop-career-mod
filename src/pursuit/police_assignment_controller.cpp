#include "pursuit/police_assignment_controller.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "race/race_system.hpp"
#include "game/platform_system.hpp"
#include "world/world_system.hpp"
#include "vehicle/vehicle_system.hpp"
#include "ai/ai_system.hpp"
#include "player/player_system.hpp"

#include <algorithm>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::PursuitStatus;

void PoliceAssignmentController::RetargetAllCops(
    const PoliceAssignmentContext& context,
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    native::ISimable* racer
)
{
    (void)playerVehicle;
    native::IPursuit* pursuit = context.pursuit.GetPursuit(context.pursuit.Pursuit().NativePursuit()).IsValid()
                                    ? context.pursuit.Pursuit().NativePursuit()
                                    : nullptr;
    native::AITarget* globalTarget = pursuit ? context.pursuit.GetPursuit(pursuit).GetTarget().GetNativeObject() : nullptr;
    if (racer)
    {
        context.ai.GetTarget(globalTarget).Acquire(racer);
    }
    else if (context.ai.GetTarget(globalTarget).GetSimable() == playerSimable)
    {
        context.ai.GetTarget(globalTarget).Clear();
    }
    RepairCopTargets(context, playerSimable);
}

void PoliceAssignmentController::ObserveRaceCopAssignments(const PoliceAssignmentContext& context)
{
    const auto race = context.race.GetStatus();
    if (!context.pursuit.PoliceRuntimeHooksActive() || !race.IsActivelyRacing() || !race.GetParameters())
    {
        ResetRaceCopAssignments();
        return;
    }
    const auto generation = context.world.GetGeneration();
    if (m_event != race.GetParameters() || m_generation != generation)
    {
        ResetRaceCopAssignments();
        m_event = race.GetParameters();
        m_generation = generation;
    }
    const auto roster = context.ai.GetCopManager().GetPoliceVehicleRoster();
    m_assignments.erase(
        std::remove_if(
            m_assignments.begin(),
            m_assignments.end(),
            [&](const RaceCopAssignment& entry)
            {
                const auto cop = context.world.ResolveVehicle(entry.cop);
                return !cop.IsValid() || !cop.IsActive() || cop.IsDestroyed() || !roster.
                       Contains(cop.GetNativeObject());
            }
        ),
        m_assignments.end()
    );

    for (int i = 0; i < roster.GetCount(); ++i)
    {
        const auto cop = context.vehicles.GetVehicle(roster.GetVehicle(i));
        const auto ai = cop.GetAIVehiclePtr();
        if (!cop.IsValid() || !cop.IsActive() || cop.IsDestroyed() || cop.GetNativeObject() == context.player.
            PolicePlayer().GetVehicle() || !ai.IsPoliceCar())
        {
            continue;
        }
        const auto reference = context.world.TrackVehicle(cop);
        if (!reference.handle)
        {
            continue;
        }
        auto entry = std::find_if(
            m_assignments.begin(),
            m_assignments.end(),
            [&](const RaceCopAssignment& value)
            {
                return value.cop.handle == reference.handle && value.cop.generation == reference.generation;
            }
        );
        const auto pursuit = ai.GetPursuit();
        auto* offender = pursuit.IsValid() ? pursuit.GetTargetSimable() : ai.GetTarget().GetSimable();
        if (entry == m_assignments.end())
        {
            if (!race.ContainsRacer(offender))
            {
                continue;
            }
            m_assignments.push_back({reference, {}, false});
            entry = m_assignments.end() - 1;
        }
        if (race.ContainsRacer(offender) && !entry->awaitingReplacement)
        {
            entry->target = context.world.TrackVehicle(context.vehicles.GetSimable(offender).GetVehicle());
        }
        const auto previous = context.world.ResolveVehicle(entry->target).GetSimable().GetNativeObject();
        const auto* tracked = context.targeting.FindPursuitTarget(previous);
        const bool arrested = previous && (race.FindRacer(previous).IsBusted() || context.race.Race().
                                           IsArrestedOpponent(race.GetParameters(), previous) || (
                                               tracked && tracked->arrestedInFreeRoam) || (
                                               pursuit.IsValid() && offender == previous && (
                                                   pursuit.IsPerpBusted() || pursuit.GetPursuitStatus() ==
                                                   PursuitStatus::Busted)));
        entry->awaitingReplacement = entry->awaitingReplacement || arrested;
        // Only actual membership completes an asynchronous manager request.
        if (entry->awaitingReplacement && pursuit.IsValid() && offender != previous && race.ContainsRacer(offender) &&
            context.race.RacerInfoAllowsTarget(offender) && !cpa::nfs::IsCompletedPursuit(
                pursuit.GetPursuitStatus(),
                pursuit.IsPerpBusted()
            ))
        {
            entry->target = context.world.TrackVehicle(context.vehicles.GetSimable(offender).GetVehicle());
            entry->awaitingReplacement = false;
            context.platform.LogMessage("race AI cop joined replacement pursuit after arrest");
        }
    }
}

void PoliceAssignmentController::ResetRaceCopAssignments()
{
    m_assignments.clear();
    m_event = nullptr;
    m_generation = 0;
}

bool PoliceAssignmentController::DispatchCopToTarget(
    const PoliceAssignmentContext& context,
    native::IVehicle* vehicle,
    PursuitTargetContext& target
)
{
    const auto cop = context.vehicles.GetVehicle(vehicle);
    const auto ai = cop.GetAIVehiclePtr();
    const auto manager = context.ai.GetCopManager();
    if (!ai.IsPoliceCar() || !context.targeting.IsCurrentWorldTarget(target) || target.arrestedInFreeRoam || (
            target.source == EPursuitTargetSource::Race && !context.race.RacerInfoAllowsTarget(target.simable)))
    {
        return false;
    }
    const auto next = context.pursuit.GetPursuit(context.targeting.ResolveExistingPursuitForTarget(target));
    // Leave another unit's one-frame request intact, including PlayerCar's.
    if (!next.IsValid() && (!manager.AllowsNewPursuits() || (
                                manager.GetPursuitRequestVehicle() && manager.GetPursuitRequestVehicle() != vehicle)))
    {
        return false;
    }
    const auto previous = ai.GetPursuit();
    if (next.IsValid() && previous.GetNativeObject() == next.GetNativeObject())
    {
        return true; // Already counted by RepairCopTargets; do not add twice.
    }
    if (previous.IsValid() && previous.GetNativeObject() != next.GetNativeObject() && !previous.RemoveVehicle(vehicle))
    {
        return false;
    }
    if (next.IsValid())
    {
        if (next.AddVehicle(vehicle))
        {
            manager.ClearPursuitRequestVehicleIf(vehicle);
            ++target.assignedCops;
            return true;
        }
        return false;
    }
    // StartPursuit sets inPursuit too early for PursuitRequest. Arm the
    // personal AITarget while idle; native AddVehicle will start the chase.
    if (!ai.StartPatrol())
    {
        return false;
    }
    ai.GetTarget().Acquire(target.simable);
    if (ai.GetTarget().IsActive() && ai.GetTarget().GetSimable() == target.simable && manager.SetPursuitRequestVehicle(
            vehicle
        ))
    {
        ++target.assignedCops;
    }
    return false; // queued is not joined; retain the hand-off until confirmed
}

void PoliceAssignmentController::RepairCopTargets(
    const PoliceAssignmentContext& context,
    native::ISimable* playerSimable
)
{
    ObserveRaceCopAssignments(context);
    for (int i = 0; i < context.pursuit.Pursuit().TargetCount(); ++i)
    {
        context.pursuit.Pursuit().GetTargets()[i].assignedCops = 0;
    }

    const auto vehicles = context.world.GetVehicles();
    // Count valid native assignments first. This makes new/incorrect cops
    // choose the least-covered racer instead of all selecting racer zero.
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto liveVehicle = vehicles.GetVehicle(i);
        if (!liveVehicle.IsValid() || !liveVehicle.IsActive() || liveVehicle.IsDestroyed())
        {
            continue;
        }
        native::ISimable* simable = liveVehicle.GetSimable().GetNativeObject();
        native::IVehicle* vehicle = liveVehicle.GetNativeObject();
        native::IVehicleAI* ai = vehicle
                                     ? context.vehicles.GetVehicle(vehicle).GetAIVehiclePtr().GetNativeObject()
                                     : nullptr;
        if (simable == playerSimable || !context.targeting.IsPoliceVehicle(vehicle, ai))
        {
            continue;
        }
        const auto pursuit = context.ai.GetVehicleAI(ai).GetPursuit();
        // A personal AITarget (and flashing lights) does not prove membership.
        native::ISimable* assignedSimable = pursuit.IsValid() ? pursuit.GetTargetSimable() : nullptr;
        auto* assigned = context.targeting.FindPursuitTarget(assignedSimable);
        if (assigned)
        {
            ++assigned->assignedCops;
        }
    }

    int policeCount = 0;
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto liveVehicle = vehicles.GetVehicle(i);
        if (!liveVehicle.IsValid() || !liveVehicle.IsActive() || liveVehicle.IsDestroyed())
        {
            continue;
        }
        native::ISimable* simable = liveVehicle.GetSimable().GetNativeObject();
        native::IVehicle* vehicle = liveVehicle.GetNativeObject();
        native::IVehicleAI* ai = vehicle
                                     ? context.vehicles.GetVehicle(vehicle).GetAIVehiclePtr().GetNativeObject()
                                     : nullptr;
        if (simable == playerSimable || !context.targeting.IsPoliceVehicle(vehicle, ai))
        {
            continue;
        }
        ++policeCount;
        const auto copAi = context.ai.GetVehicleAI(ai);
        // Helicopters remain native pursuit participants, but their goals and
        // lifecycle must not pass through AICopCar patrol/target repair.
        if (!copAi.IsPoliceCar())
        {
            continue;
        }
        if (copAi.HasGoal("AIGoalStaticRoadBlock") || copAi.HasGoal("AIGoalHeliRoadBlock"))
        {
            // Native roadblock AI owns formation, release and chase hand-off.
            continue;
        }
        const auto reference = context.world.TrackVehicle(liveVehicle);
        auto handoff = std::find_if(
            m_assignments.begin(),
            m_assignments.end(),
            [&](const RaceCopAssignment& entry)
            {
                return entry.cop.handle == reference.handle && entry.cop.generation == reference.generation;
            }
        );
        if (handoff != m_assignments.end() && handoff->awaitingReplacement)
        {
            // Radio assignment within this race does not require the next
            // racer to pass through this cop's local detection radius again.
            auto* replacement = context.targeting.SelectBalancedTarget(vehicle, false, true);
            if (replacement && replacement->source == EPursuitTargetSource::Race && context.race.RacerInfoAllowsTarget(
                    replacement->simable
                ))
            {
                if (DispatchCopToTarget(context, vehicle, *replacement))
                {
                    handoff->target = replacement->worldVehicle;
                    handoff->awaitingReplacement = false;
                    context.platform.LogMessage("race AI cop transferred to replacement pursuit after arrest");
                }
            }
            else
            {
                const auto previous = copAi.GetPursuit();
                if (!previous.IsValid() || previous.RemoveVehicle(vehicle))
                {
                    context.ai.GetCopManager().ClearPursuitRequestVehicleIf(vehicle);
                    if (copAi.StartPatrol())
                    {
                        liveVehicle.SetPoliceLights(false);
                    }
                }
            }
            continue;
        }

        const auto currentPursuit = copAi.GetPursuit();
        if (!context.race.GetStatus().IsActivelyRacing() && currentPursuit.IsValid() && cpa::nfs::IsCompletedPursuit(
                currentPursuit.GetPursuitStatus(),
                currentPursuit.IsPerpBusted()
            ))
        {
            // A completed free-roam pursuit must release its AI units back to
            // traffic. Do not immediately transfer them to another registered
            // racer: the native patrol goal owns their next encounter.
            currentPursuit.RemoveVehicle(vehicle);
            context.ai.GetCopManager().ClearPursuitRequestVehicleIf(vehicle);
            if (copAi.StartPatrol())
            {
                liveVehicle.SetPoliceLights(false);
            }
            continue;
        }

        if (!currentPursuit.IsValid())
        {
            // Traffic-created police cars can arrive with a stale personal
            // target or emergency equipment state. Establish the stock patrol
            // goal before considering a new, locally observed violation.
            if (copAi.HasGoal("AIGoalPatrol") || copAi.StartPatrol())
            {
                liveVehicle.SetPoliceLights(false);
            }
        }
        else if (copAi.HasGoal("AIGoalPatrol"))
        {
            liveVehicle.SetPoliceLights(false);
        }


        native::AITarget* personalTarget = context.ai.GetVehicleAI(ai).GetTarget().GetNativeObject();
        native::ISimable* assignedSimable = context.ai.GetTarget(personalTarget).GetSimable();
        if (!assignedSimable)
        {
            // A collision reaction may have enabled emergency equipment
            // without creating a pursuit target. Restore patrol after the
            // native reaction has returned; StartPatrol alone leaves glare on.
            if (!currentPursuit.IsValid())
            {
                if (copAi.HasGoal("AIGoalPatrol") || copAi.StartPatrol())
                {
                    liveVehicle.SetPoliceLights(false);
                }
            }
            // Join a nearby active chase, or start enforcement for a
            // confirmed violation. Ordinary traffic does not start a pursuit.
            auto* offender = context.targeting.SelectBalancedTarget(vehicle, true);
            if (offender)
            {
                DispatchCopToTarget(context, vehicle, *offender);
            }
            continue;
        }
        auto* assignedTarget = context.targeting.FindPursuitTarget(assignedSimable);
        if (assignedTarget && !assignedTarget->arrestedInFreeRoam)
        {
            const auto pursuit = copAi.GetPursuit();
            if (!pursuit.IsValid() || pursuit.GetTargetSimable() != assignedSimable)
            {
                // Retry goal-only assignments until the native manager has
                // actually registered this unit in the offender's pursuit.
                DispatchCopToTarget(context, vehicle, *assignedTarget);
            }
            continue;
        }
        if (!assignedTarget && assignedSimable != playerSimable && context.targeting.IsUsableRacer(assignedSimable))
        {
            continue;
        }

        auto* replacement = context.targeting.SelectBalancedTarget(vehicle);
        if (replacement)
        {
            DispatchCopToTarget(context, vehicle, *replacement);
        }
        else
        {
            // Retire the old pursuit driving goal as well as its target.
            if (copAi.StartPatrol())
            {
                liveVehicle.SetPoliceLights(false);
            }
        }
    }

    if (context.platform.Configuration().m_bDebugLog && (
            policeCount != context.pursuit.Pursuit().GetDiagnostics().m_nLastCopCount || context.pursuit.Pursuit().
            TargetCount() != context.pursuit.Pursuit().GetDiagnostics().m_nLastTargetCount))
    {
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "pursuit registry: racers=%ld police=%ld",
            context.pursuit.Pursuit().TargetCount(),
            policeCount
        );
        context.platform.LogMessage(line);
        context.pursuit.Pursuit().GetDiagnostics().m_nLastCopCount = policeCount;
        context.pursuit.Pursuit().GetDiagnostics().m_nLastTargetCount = context.pursuit.Pursuit().TargetCount();
    }
    context.targeting.RefreshNativePursuitState();
}
} // namespace cpa::runtime
