#include "platform/sdk.hpp"
#include "audio/speech/police_radio_controller.hpp"
#include "audio/sound_system.hpp"
#include "game/game.hpp"
#include "platform/logger.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include <cstdio>
#include <cmath>
#include <windows.h>

namespace cpa
{
using nfs::PoliceSpeechEvent;
using nfs::SpeechDelivery;

void PoliceRadioController::QueueVehicleReport(native::IActivity* activity, std::uint32_t now)
{
    if (!BindReportIdentity(activity) || startReportPending_ || outcomePursuit_ || descriptionUnavailable_ ||
        describedVehicleHandle_ == reportTarget_.handle)
    {
        return;
    }
    QueueReport(PoliceSpeechEvent::VehicleDescription, GetContextPursuit(), now);
}

void PoliceRadioController::QueueReport(
    PoliceSpeechEvent event,
    native::IPursuit* pursuit,
    std::uint32_t now,
    std::uint32_t argument,
    std::uint32_t secondArgument
)
{
    if (event >= PoliceSpeechEvent::Count || pursuit != GetContextPursuit() || !IsActive())
    {
        return;
    }
    auto* activity = g_pGame->pSound->GetPlayerVoice().GetActivity();
    if (!BindReportIdentity(activity))
    {
        return;
    }
    const auto& spec = nfs::GetPoliceSpeechSpec(event);
    const unsigned lifetime = event == PoliceSpeechEvent::VehicleDescription
                                  ? 0u
                                  : spec.priority == 0
                                  ? 12000u
                                  : spec.priority == 1
                                  ? 8000u
                                  : 5000u;
    if (!reports_.Push(event, argument, secondArgument, now, lifetime))
    {
        NFSLogAlways("police radio event dropped: pending queue at capacity");
    }
}

void PoliceRadioController::ObserveNativeReport(
    PoliceSpeechEvent event,
    native::EAXCop* actor,
    std::uint32_t argument,
    std::uint32_t secondArgument
)
{
    if (event == PoliceSpeechEvent::RoadblockRequest || event == PoliceSpeechEvent::RoadblockReminder)
    {
        // This exchange has its own identity and lifetime. Do not also retry
        // its native request through the general observation queue.
        if (IsCurrentRoadblockRequest()
            && actor == g_pGame->pSound->GetPlayerVoice().GetVoiceActor()
            && m_speech.HasPoliceReport(actor, event))
        {
            const auto context = m_speech.ReadRuntimeState(g_pGame->pSound->GetPlayerVoice().GetActivity());
            if (context.readable && context.pursuit == GetContextPursuit() && context.aiPursuit == GetContextPursuit())
            {
                if (!roadblock_.requestAccepted)
                    NFSLogAlways("roadblock conversation: native police request accepted by speech queue");
                roadblock_.requestAccepted = true;
            }
        }
        return;
    }
    if (actor != g_pGame->pSound->GetPlayerVoice().GetVoiceActor() || !IsActive() || !BindReportIdentity(
            g_pGame->pSound->GetPlayerVoice().GetActivity()
        ))
    {
        return;
    }
    const auto context = m_speech.ReadRuntimeState(reportActivity_);
    if (!context.readable || context.pursuit != GetContextPursuit() || context.aiPursuit != GetContextPursuit())
    {
        return;
    }
    if (m_speech.HasPoliceReport(actor, event))
    {
        reports_.Cancel(event);
        char line[192]{};
        std::snprintf(
            line,
            sizeof(line),
            "police radio native event: event=%s target=%u generation=%u result=accepted",
            nfs::GetPoliceSpeechSpec(event).name,
            reportTarget_.handle,
            reportTarget_.generation
        );
        NFSLogAlways(line);
        return;
    }
    QueueReport(event, GetContextPursuit(), GetTickCount(), argument, secondArgument);
}

void PoliceRadioController::SynchronizeReports(
    native::IActivity* activity,
    native::EAXCop* actor,
    std::uint32_t now,
    bool hasSight
)
{
    if (!BindReportIdentity(activity))
    {
        return;
    }
    const nfs::IPursuit pursuit(GetContextPursuit());
    const auto player = nfs::IVehicle(g_pGame->pPlayer->GetPolicePlayer().GetVehicle());
    if (player.IsValid())
    {
        const bool destroyed = player.IsDestroyed();
        if (destroyed && !playerWasDestroyed_)
        {
            QueueReport(PoliceSpeechEvent::UnitDisabled, GetContextPursuit(), now, 1);
        }
        playerWasDestroyed_ = destroyed;
    }
    const auto target = nfs::ISimable(pursuit.GetTargetSimable()).GetVehicle();
    Vector3 heading{};
    if (hasSight && !pursuit.IsInCooldown() && target.IsValid() && target.GetAbsoluteSpeed() >= 7.0f && target.
        ComputeHeading(heading) && std::isfinite(heading.x) && std::isfinite(heading.z))
    {
        // Same cardinal encoding as SoundAI::UpdatePerpVehicle. Require a
        // sustained change, so a bend near a quadrant boundary is not chatter.
        const int direction = std::fabs(heading.x) > std::fabs(heading.z)
                                  ? (heading.x > 0.0f ? 4 : 8)
                                  : (heading.z > 0.0f ? 1 : 2);
        if (!reportDirection_)
        {
            reportDirection_ = direction;
        }
        if (candidateDirection_ != direction)
        {
            candidateDirection_ = direction;
            directionChangedAt_ = now;
        }
        if (direction != reportDirection_ && now - directionChangedAt_ >= 1500u && (
                !nextDirectionAt_ || PoliceReportQueue::IsDue(now, nextDirectionAt_)))
        {
            QueueReport(PoliceSpeechEvent::Direction, GetContextPursuit(), now);
            reportDirection_ = direction;
            nextDirectionAt_ = now + 15000u;
        }
    }
    else
    {
        reportDirection_ = candidateDirection_ = 0;
        reports_.Cancel(PoliceSpeechEvent::Direction);
    }
    auto* entry = reports_.GetNext(now, pursuit.IsInCooldown());
    if (!entry || startReportPending_ || outcomePursuit_)
    {
        return;
    }
    const auto& spec = nfs::GetPoliceSpeechSpec(entry->event);
    // Let an admitted player exchange finish before routine observations can
    // refill the cop queue. Urgent events keep their existing priority.
    if (spec.priority > 0 && roadblock_.pursuit && !roadblock_.finished) return;
    if (spec.priority > 0 && entry->event != PoliceSpeechEvent::VehicleDescription && nextReportAt_ && !
        PoliceReportQueue::IsDue(now, nextReportAt_))
    {
        return;
    }
    const auto result = m_speech.DispatchPoliceReport(
        activity, actor, GetContextPursuit(), entry->event, entry->argument, entry->secondArgument);
    if (!entry->reported || entry->lastResult != result)
    {
        char line[256]{};
        std::snprintf(
            line,
            sizeof(line),
            "police radio delivery: event=%s descriptor=%08X target=%u generation=%u result=%s",
            spec.name,
            static_cast<unsigned>(spec.descriptor),
            reportTarget_.handle,
            reportTarget_.generation,
            nfs::GetSpeechDeliveryName(result)
        );
        NFSLogAlways(line);
        entry->reported = true;
        entry->lastResult = result;
    }
    entry->retryAt = now + 1000u;
    if (result == SpeechDelivery::Accepted)
    {
        if (entry->event == PoliceSpeechEvent::VehicleDescription)
        {
            describedVehicleHandle_ = reportTarget_.handle;
        }
        entry->pending = false;
        nextReportAt_ = now + 2500u;
        observationSpeechAfter_ = now + 5000u;
    }
    else if (result == SpeechDelivery::Unsupported || result == SpeechDelivery::MissingSpeechData)
    {
        if (entry->event == PoliceSpeechEvent::VehicleDescription)
        {
            descriptionUnavailable_ = true;
        }
        entry->pending = false;
    }
}

void PoliceRadioController::ResetReports()
{
    reports_.Clear();
    reportTarget_ = {};
    reportPursuit_ = nullptr;
    reportActivity_ = nullptr;
    nextReportAt_ = 0;
    descriptionUnavailable_ = false;
    playerWasDestroyed_ = false;
    reportFormation_ = -1;
    reportDirection_ = candidateDirection_ = 0;
    directionChangedAt_ = nextDirectionAt_ = 0;
}

bool PoliceRadioController::BindReportIdentity(native::IActivity* activity)
{
    const nfs::IPursuit pursuit(GetContextPursuit());
    if (!IsActive() || targetSwitchPending_ || !g_pGame->pWorld->IsAvailable() || !pursuit.IsValid() || pursuit.
        IsPerpBusted())
    {
        ResetReports();
        return false;
    }
    const auto target = g_pGame->pWorld->TrackVehicle(nfs::ISimable(pursuit.GetTargetSimable()).GetVehicle());
    if (!target.handle)
    {
        ResetReports();
        return false;
    }
    if (reportPursuit_ != GetContextPursuit() || reportTarget_.handle != target.handle
        || reportTarget_.generation != target.generation || reportActivity_ != activity)
    {
        ResetReports();
        reportPursuit_ = GetContextPursuit();
        reportTarget_ = target;
        reportActivity_ = activity;
        describedVehicleHandle_ = 0;
    }
    const int formation = static_cast<int>(pursuit.GetFormationType());
    if (formation != reportFormation_)
    {
        // Retrying an outcome against a different formation would manufacture
        // a result for the new maneuver; native methods read live formation data.
        for (auto event : {
                 PoliceSpeechEvent::TakePosition,
                 PoliceSpeechEvent::PositionReminder,
                 PoliceSpeechEvent::AnticipateSuccess,
                 PoliceSpeechEvent::AnticipateFailure,
                 PoliceSpeechEvent::StrategyFailed,
                 PoliceSpeechEvent::StrategyReset,
                 PoliceSpeechEvent::IntentToRam
             })
        {
            reports_.Cancel(event);
        }
        reportFormation_ = formation;
    }
    return true;
}
}
