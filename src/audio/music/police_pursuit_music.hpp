#pragma once

#include "platform/mw05/types.hpp"

#include <cstdint>

#include "audio/music/pursuit_music_request.hpp"

namespace cpa
{
struct SPolicePursuitMusicContext
{
    void* m_pOperation = nullptr;
    native::IPursuit* m_pPursuit = nullptr;
    native::ISimable* m_pTarget = nullptr;
    bool m_bRuntimeActive = false;
    bool m_bPursuitConfirmed = false;
    bool m_bJoinPending = false;
    bool m_bKeepBetweenTargets = false;
    bool m_bRaceOperation = false;
    bool m_bRaceWorld = false;
    bool m_bPursuitInCooldown = false;
    bool m_bTargetInSight = false;
    bool m_bTargetBusted = false;
    float m_fDistanceToTargetSquared = 0.0f;
    float m_fArrestProgress = 0.0f;
    float m_fPoliceSpeed = 0.0f;
    float m_fTargetSpeed = 0.0f;
};

// Owns the police-side lifetime of the interactive pursuit score. It never
// dereferences game objects: native publication is isolated in
// CInteractiveMusicFlow and this policy remains covered by the core test.
class CPolicePursuitMusic final
{
public:
    contracts::PursuitMusicRequest Synchronize(const SPolicePursuitMusicContext& context);
    contracts::PursuitMusicRequest Stop();
    void Reset();

    bool IsAcquired() const;
    native::IPursuit* GetPursuit() const;
    native::ISimable* GetTarget() const;

private:
    int CalculateControl(const SPolicePursuitMusicContext& context, bool bResetSmoothing, bool bReacquired);

    void* m_pOperation = nullptr;
    native::IPursuit* m_pPursuit = nullptr;
    native::ISimable* m_pTarget = nullptr;
    bool m_bAcquired = false;
    bool m_bObservationInitialized = false;
    bool m_bPreviousPursuitInCooldown = false;
    bool m_bPreviousTargetInSight = false;
    float m_fPreviousDistance = -1.0f;
    float m_fSmoothedControl = 0.0f;
};
} // namespace cpa
