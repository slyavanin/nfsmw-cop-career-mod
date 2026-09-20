#pragma once

#include "platform/mw05/types.hpp"

namespace cpa::contracts
{
// Desired score state. Produced by police policy; consumed by native audio.
struct PursuitMusicRequest
{
    native::IPursuit* m_pPursuit = nullptr;
    native::ISimable* m_pTarget = nullptr;
    bool m_bAcquire = false;
    bool m_bRebind = false;
    bool m_bMaintain = false;
    bool m_bPublish = false;
    bool m_bRelease = false;
    bool m_bRaceOperation = false;
    bool m_bRaceWorld = false;
    bool m_bControlValid = false;
    bool m_bPursuitInCooldown = false;
    bool m_bTargetInSight = false;
    bool m_bTargetBusted = false;
    bool m_bReacquired = false;
    int m_nControl = 0;
};
} // namespace cpa::contracts
