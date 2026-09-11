#include "pursuit/police_suspect_observation_controller.hpp"
#include "core/constants/numeric_constants.hpp"

#include <cstdint>

#include "nfs/vehicle.hpp"

namespace cpa
{

namespace {
constexpr int kMinimumSharpTurnSamples = 2;

constexpr DWORD kMinimumSampleIntervalMs = 100;
constexpr DWORD kObservationWarmupMs = 2500;
constexpr DWORD kFailedDispatchRetryMs = 1000;
constexpr DWORD kSpeechSeparationMs = 3500;
constexpr DWORD kBrakeCooldownMs = 7000;
constexpr DWORD kBehaviourCooldownMs = 9000;
constexpr DWORD kUTurnCooldownMs = 12000;
constexpr DWORD kHeadingAnchorLifetimeMs = 3500;
constexpr DWORD kSharpTurnWindowMs = 1800;

constexpr float kMinimumBrakeStartSpeed = 13.0f;
constexpr float kMinimumMovingSpeed = 7.0f;
constexpr float kHardDeceleration = 7.0f;
constexpr float kUTurnHeadingDot = -0.20f;
constexpr float kSharpSampleHeadingDot = 0.965f;

} // namespace

void CPoliceSuspectObservationController::Reset()
{
    m_pTargetVehicle = nullptr;
    m_dwLastSample = 0;
    m_dwObservationReadyAt = 0;
    m_dwHeadingAnchorAt = 0;
    m_dwSharpTurnWindowAt = 0;
    m_dwNextObservation = 0;
    m_dwNextBrake = 0;
    m_dwNextBehaviour = 0;
    m_dwNextUTurn = 0;
    m_fLastSpeed = 0.0f;
    m_lastHeading = {};
    m_headingAnchor = {};
    m_nSharpTurnSamples = 0;
    m_bHasSample = false;
}

bool CPoliceSuspectObservationController::DeadlineReached(
    DWORD dwDeadline,
    DWORD dwNow)
{
    return static_cast<std::int32_t>(
               dwNow - dwDeadline) >= 0;
}

float CPoliceSuspectObservationController::HeadingDot(
    const Vector3& lhs,
    const Vector3& rhs)
{
    return lhs.x * rhs.x + lhs.z * rhs.z;
}

SPoliceSuspectObservationUpdate
CPoliceSuspectObservationController::Synchronize(
    void* pSoundAiActivity,
    void* pVoiceActor,
    void* pPursuit,
    void* pTargetVehicle,
    bool bPursuitActive,
    DWORD dwNow)
{
    SPoliceSuspectObservationUpdate update{};
    if (!bPursuitActive ||
        !pPursuit ||
        !pTargetVehicle ||
        !nfs::IVehicleView(pTargetVehicle).IsValid())
    {
        Reset();
        return update;
    }

    if (m_pTargetVehicle != pTargetVehicle)
    {
        Reset();
        m_pTargetVehicle = pTargetVehicle;
        m_dwObservationReadyAt =
            dwNow + kObservationWarmupMs;
        update.m_bTargetChanged = true;
    }

    if (m_bHasSample &&
        !DeadlineReached(
            m_dwLastSample +
                kMinimumSampleIntervalMs,
            dwNow))
    {
        return update;
    }

    nfs::IVehicleView target(pTargetVehicle);
    if (!target.IsActive() || target.IsDestroyed())
    {
        Reset();
        return update;
    }

    Vector3 heading{};
    if (!target.ComputeHeading(heading))
    {
        return update;
    }

    const float speed = target.GetAbsoluteSpeed();
    update.m_bSampled = true;
    update.m_fSpeedMetersPerSecond = speed;
    if (!m_bHasSample)
    {
        m_bHasSample = true;
        m_dwLastSample = dwNow;
        m_dwHeadingAnchorAt = dwNow;
        m_dwSharpTurnWindowAt = dwNow;
        m_fLastSpeed = speed;
        m_lastHeading = heading;
        m_headingAnchor = heading;
        return update;
    }

    const DWORD elapsedMs = dwNow - m_dwLastSample;
    const float elapsedSeconds =
        static_cast<float>(elapsedMs) * cpa::numeric::SecondsPerMillisecond;
    const float sampleHeadingDot =
        HeadingDot(m_lastHeading, heading);
    float anchorHeadingDot =
        HeadingDot(m_headingAnchor, heading);
    update.m_fHeadingDot = anchorHeadingDot;
    if (elapsedSeconds > 0.0f)
    {
        update.m_fDeceleration =
            (m_fLastSpeed - speed) /
            elapsedSeconds;
    }

    if (dwNow - m_dwHeadingAnchorAt >
        kHeadingAnchorLifetimeMs)
    {
        m_dwHeadingAnchorAt = dwNow;
        m_headingAnchor = heading;
        anchorHeadingDot = 1.0f;
        update.m_fHeadingDot = anchorHeadingDot;
    }

    if (sampleHeadingDot <
        kSharpSampleHeadingDot)
    {
        if (dwNow - m_dwSharpTurnWindowAt >
            kSharpTurnWindowMs)
        {
            m_dwSharpTurnWindowAt = dwNow;
            m_nSharpTurnSamples = 0;
        }
        ++m_nSharpTurnSamples;
    }
    else if (dwNow - m_dwSharpTurnWindowAt >
             kSharpTurnWindowMs)
    {
        m_dwSharpTurnWindowAt = dwNow;
        m_nSharpTurnSamples = 0;
    }

    const bool canSpeak =
        DeadlineReached(
            m_dwObservationReadyAt, dwNow) &&
        DeadlineReached(
            m_dwNextObservation, dwNow);
    if (canSpeak &&
        speed >= kMinimumMovingSpeed &&
        anchorHeadingDot <= kUTurnHeadingDot &&
        DeadlineReached(m_dwNextUTurn, dwNow))
    {
        update.m_bManeuverDetected = true;
        update.m_maneuver =
            nfs::EPoliceSuspectManeuver::UTurn;
    }
    else if (
        canSpeak &&
        m_fLastSpeed >= kMinimumBrakeStartSpeed &&
        update.m_fDeceleration >=
            kHardDeceleration &&
        DeadlineReached(m_dwNextBrake, dwNow))
    {
        update.m_bManeuverDetected = true;
        update.m_maneuver =
            nfs::EPoliceSuspectManeuver::Brake;
    }
    else if (
        canSpeak &&
        speed >= kMinimumMovingSpeed &&
        m_nSharpTurnSamples >= kMinimumSharpTurnSamples &&
        DeadlineReached(
            m_dwNextBehaviour, dwNow))
    {
        update.m_bManeuverDetected = true;
        update.m_maneuver =
            nfs::EPoliceSuspectManeuver::Behaviour;
    }

    if (update.m_bManeuverDetected)
    {
        update.m_speech =
            m_soundAi.DispatchSuspectManeuver(
                pSoundAiActivity,
                pVoiceActor,
                pPursuit,
                update.m_maneuver);
        if (update.m_speech.invoked)
        {
            m_dwNextObservation =
                dwNow + kSpeechSeparationMs;
            switch (update.m_maneuver)
            {
            case nfs::EPoliceSuspectManeuver::Brake:
                m_dwNextBrake =
                    dwNow + kBrakeCooldownMs;
                break;
            case nfs::EPoliceSuspectManeuver::UTurn:
                m_dwNextUTurn =
                    dwNow + kUTurnCooldownMs;
                break;
            case nfs::EPoliceSuspectManeuver::Behaviour:
                m_dwNextBehaviour =
                    dwNow + kBehaviourCooldownMs;
                break;
            }
        }
        else
        {
            m_dwNextObservation =
                dwNow + kFailedDispatchRetryMs;
        }

        m_headingAnchor = heading;
        m_dwHeadingAnchorAt = dwNow;
        m_nSharpTurnSamples = 0;
        m_dwSharpTurnWindowAt = dwNow;
    }

    m_dwLastSample = dwNow;
    m_fLastSpeed = speed;
    m_lastHeading = heading;
    return update;
}

} // namespace cpa
