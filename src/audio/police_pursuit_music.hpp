#pragma once

#include <cstdint>

namespace cpa
{

struct SPolicePursuitMusicContext
{
    void* m_pOperation = nullptr;
    void* m_pPursuit = nullptr;
    void* m_pTarget = nullptr;
    bool m_bRuntimeActive = false;
    bool m_bPursuitConfirmed = false;
    bool m_bJoinPending = false;
    bool m_bKeepBetweenTargets = false;
    bool m_bRaceOperation = false;
    bool m_bTargetInSight = false;
    bool m_bTargetBusted = false;
    float m_fDistanceToTargetSquared = 0.0f;
    float m_fArrestProgress = 0.0f;
    float m_fPoliceSpeed = 0.0f;
    float m_fTargetSpeed = 0.0f;
};

struct SPolicePursuitMusicUpdate
{
    void* m_pPursuit = nullptr;
    void* m_pTarget = nullptr;
    bool m_bAcquire = false;
    bool m_bRebind = false;
    bool m_bMaintain = false;
    bool m_bPublish = false;
    bool m_bRelease = false;
    bool m_bRaceOperation = false;
    bool m_bControlValid = false;
    int m_nControl = 0;
};

// Owns the police-side lifetime of the interactive pursuit score. It never
// dereferences game objects: native publication is isolated in
// CInteractiveMusicFlow and this policy remains covered by the core test.
class CPolicePursuitMusic final
{
public:
    SPolicePursuitMusicUpdate Synchronize(
        const SPolicePursuitMusicContext& context);
    SPolicePursuitMusicUpdate Stop();
    void Reset();

    bool IsAcquired() const;
    void* GetPursuit() const;
    void* GetTarget() const;

private:
    int CalculateControl(
        const SPolicePursuitMusicContext& context,
        bool bResetSmoothing);

    void* m_pOperation = nullptr;
    void* m_pPursuit = nullptr;
    void* m_pTarget = nullptr;
    bool m_bAcquired = false;
    float m_fPreviousDistance = -1.0f;
    float m_fSmoothedControl = 0.0f;
};

} // namespace cpa
