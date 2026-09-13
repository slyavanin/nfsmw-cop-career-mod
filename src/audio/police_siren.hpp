#pragma once

#include "nfs/mw05/types.hpp"

#include <windows.h>

#include "nfs/mw05/native.hpp"

namespace cpa
{
struct SPoliceSirenDiagnostics
{
    bool m_bSnapshotHookHit = false;
    bool m_bStateApplied = false;
    bool m_bConfiguredStateLogged = false;
    bool m_bAudioComponentLogged = false;
    bool m_bPlayerBodyLogged = false;
    bool m_bCopBodyLogged = false;
    bool m_bAIBodyLogged = false;
    bool m_bPlayerAudioDumped = false;
    bool m_bCopAudioDumped = false;
    bool m_bControllerDumped = false;
    bool m_bNativeBindLogged = false;
    bool m_bDeferredCreatedLogged = false;
};

struct SPoliceSirenState
{
    static constexpr int MAX_RECENT_CONTAINERS = 256;

    bool m_bMixerMuted = true;
    volatile LONG m_nBindCount = 0;
    volatile LONG m_nContainerWriteIndex = 0;
    void* m_pRecentContainers[MAX_RECENT_CONTAINERS]{};
    game::CarSfxSiren* m_pController = nullptr;
    game::CarSfxContainer* m_pOwner = nullptr;
    native::ISimable* m_pPlayerSimable = nullptr;
    game::SirenMixerControls m_primaryMixer{};
    game::SirenMixerControls m_activeMixer{};
    int m_nLiveState = -1;
    DWORD m_dwModeChangedAt = 0;
    int m_nBasePitchCents = 0;
    int m_nPitchCents = 0;
};

// Owns all mod-side siren state. Native CARSFX objects remain borrowed and are
// invalidated together whenever PlayerCar changes or leaves the world.
class CPoliceSiren final
{
public:
    CPoliceSiren();

    void Reset();
    void ResetController();
    void RecordContainer(void* pContainer);
    bool HasRecordedContainer(void* pContainer) const;

    SPoliceSirenState& GetState();
    SPoliceSirenDiagnostics& GetDiagnostics();

private:
    SPoliceSirenState m_state;
    SPoliceSirenDiagnostics m_diagnostics;
};
} // namespace cpa
