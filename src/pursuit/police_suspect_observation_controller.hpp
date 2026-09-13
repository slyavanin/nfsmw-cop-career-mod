#pragma once

#include "nfs/mw05/types.hpp"

#include <windows.h>

#include "nfs/sound_ai.hpp"
#include "core/vector3.hpp"

namespace cpa
{
struct SPoliceSuspectObservationUpdate
{
    bool m_bTargetChanged = false;
    bool m_bSampled = false;
    bool m_bManeuverDetected = false;
    float m_fSpeedMetersPerSecond = 0.0f;
    float m_fDeceleration = 0.0f;
    float m_fHeadingDot = 1.0f;
    nfs::EPoliceSuspectManeuver m_maneuver = nfs::EPoliceSuspectManeuver::Behaviour;
    nfs::SoundAiSuspectManeuverUpdate m_speech{};
};

// Supplies the observation producer normally owned by AICopCar. PlayerCar's
// EAXCop remains a stock voice actor, but its manually driven police unit has
// no AI task watching suspect velocity and heading. This controller samples
// only the selected offender and forwards recognized maneuvers to EAXCop's
// original SuspectBrake, SuspectBehaviour and SuspectUTurn virtuals.
class CPoliceSuspectObservationController final
{
public:
    void Reset();

    SPoliceSuspectObservationUpdate Synchronize(
        native::IActivity* pSoundAiActivity,
        void* pVoiceActor,
        native::IPursuit* pPursuit,
        native::IVehicle* pTargetVehicle,
        bool bPursuitActive,
        DWORD dwNow
    );

private:
    static bool DeadlineReached(DWORD dwDeadline, DWORD dwNow);
    static float HeadingDot(const Vector3& lhs, const Vector3& rhs);

    nfs::SoundAiFacade m_soundAi;
    native::IVehicle* m_pTargetVehicle = nullptr;
    DWORD m_dwLastSample = 0;
    DWORD m_dwObservationReadyAt = 0;
    DWORD m_dwHeadingAnchorAt = 0;
    DWORD m_dwSharpTurnWindowAt = 0;
    DWORD m_dwNextObservation = 0;
    DWORD m_dwNextBrake = 0;
    DWORD m_dwNextBehaviour = 0;
    DWORD m_dwNextUTurn = 0;
    float m_fLastSpeed = 0.0f;
    Vector3 m_lastHeading{};
    Vector3 m_headingAnchor{};
    int m_nSharpTurnSamples = 0;
    bool m_bHasSample = false;
};
} // namespace cpa
