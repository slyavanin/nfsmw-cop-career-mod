#pragma once

#include "platform/mw05/types.hpp"

#include <windows.h>

#include "platform/mw05/native.hpp"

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
    bool m_bMixerMuted = true;
    volatile LONG m_nBindCount = 0;
    game::CARSFX_Siren* m_pController = nullptr;
    // Attached through our creation path, but mixer setup/Initialize is pending.
    game::CARSFX_Siren* m_pPendingInitialization = nullptr;
    game::CARSFX_Container* m_pOwner = nullptr;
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
    void RecordContainer(game::CARSFX_Container* container);
    game::CARSFX_Container* FindContainer(const game::VehicleAudioState* state) const;

    SPoliceSirenState& GetState();
    SPoliceSirenDiagnostics& GetDiagnostics();

private:
    // Observed addresses only: recording does not extend native lifetime.
    // FindContainer rechecks readability and the current audio-state identity.
    static constexpr unsigned MaximumRecentContainers = 256;
    volatile LONG m_containerWriteIndex = 0;
    game::CARSFX_Container* m_recentContainers[MaximumRecentContainers]{};

    SPoliceSirenState m_state;
    SPoliceSirenDiagnostics m_diagnostics;
};
} // namespace cpa
