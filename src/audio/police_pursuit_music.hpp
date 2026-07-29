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
    void* m_pOperation = nullptr;
    void* m_pPursuit = nullptr;
    void* m_pTarget = nullptr;
    bool m_bAcquired = false;
};

} // namespace cpa
