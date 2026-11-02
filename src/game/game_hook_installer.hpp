#pragma once

#include "game/game_hook_callbacks.hpp"
#include "platform/logger.hpp"
#include "career/frontend/garage_hooks.hpp"
#include "game/police_hook_state.hpp"

namespace cpa::hooks
{
// Supported-build signatures, patches and trampoline publication live here.
// Callbacks and original-function storage must outlive the installed hooks.
class GameHookInstaller final
{
public:
    GarageHooks& GetGarage()
    {
        return m_garage;
    }

    using LogSink = void (*)(const char*);

    GameHookInstaller(SPoliceHookState& originals, const GameHookCallbacks& callbacks, LogSink log) :
        m_hooks(originals),
        m_callbacks(callbacks),
        m_log(log)
    {
    }

    bool InstallOffRoadPerpetratorGuard();
    bool InstallHelicopterTargetGuards();
    bool InstallHelicopterPerpetratorGuard();
    bool InstallHelicopterPursuitProfileGuard();
    bool InstallRacerDriveTaskArrestHook();
    bool InstallVehicleForceStopOffHook();
    bool InstallArrestedRacerMinimapHook();
    bool InstallPoliceMinimapVisibilityHook();
    bool InstallKnockoutRacerDetour();
    bool InstallNotifyRaceFinishedDetour();
    bool InstallScriptSpawnCopDetour();
    bool InstallMusicFlowSetControlDetour();
    bool InstallMusicFlowStopInteractiveDetour();
    bool InstallMusicFlowStartLicensedDetour();
    bool InstallEaxCopLostVisualHook();
    bool InstallStartCopPursuitDetour();
    bool InstallPoliceTakedownNotificationHook();
    bool InstallHudTickHook();
    bool InstallFEPackageStartupHook();
    bool InstallCarSelectRefreshHook();
    bool InstallCarSelectNotifyHook();
    bool InstallHudPackageLoadHook();
    bool InstallMinimapTickHook();
    bool InstallFindInterfaceHook();
    bool InstallCopManagerAddVehicleHook();
    bool InstallCopManagerUpdateHook();
    bool InstallPursuitContingentPolicy();
    bool InstallReinforcementObservation();
    bool InstallPursuitSupportRequestHook();
    bool InstallRoadblockPlacementHooks();
    bool InstallSoundAiSyncPursuitHook();
    bool InstallSoundAiUpdateVoiceActorsHook();
    bool InstallSoundAiUpdatePoliceVehiclesHook();
    bool InstallRacerBustedUpdateRanksHook();
    bool InstallFinalAudioSnapshotHook();
    bool InstallSoundControlFlagHook();
    bool InstallCarSfxSirenBindHook();
    bool InstallCarSfxContainerRecorderHook();

private:
    GarageHooks m_garage;

    void NFSLogDebug(const char* message) const
    {
        if (m_log)
        {
            m_log(message);
        }
    }

    SPoliceHookState& m_hooks;
    GameHookCallbacks m_callbacks;
    LogSink m_log;
};
} // namespace cpa::hooks
