#pragma once

#include "nfs/mw05/types.hpp"

#include "hooks/ability_key_patcher.hpp"
#include "hud/police_hud.hpp"
#include "hud/types/hud_state.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/mw05/native.hpp"
#include "pursuit/types/pursuit_target.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
struct SPoliceConfiguration;
struct SPoliceHookState;
} // namespace cpa

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::CHudMinimap;
using nfs::CHudWidgetArray;

class AudioComponent;
class BackupComponent;
class CareerComponent;
class PursuitComponent;
class RaceComponent;
class TargetingComponent;

// Owns police HUD presentation, pending package activation and ability key patches.
class HudComponent final
{
public:
    HudComponent(
        void (*log)(const char*),
        SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        BackupComponent& backup,
        CareerComponent& career,
        PursuitComponent& pursuit,
        RaceComponent& race,
        TargetingComponent& targeting
    );
    HudComponent(const HudComponent&) = delete;
    HudComponent& operator=(const HudComponent&) = delete;

    CPoliceHUD& Hud()
    {
        return m_hud;
    }

    const CPoliceHUD& Hud() const
    {
        return m_hud;
    }

    HudState& State()
    {
        return m_hudState;
    }

    const HudState& State() const
    {
        return m_hudState;
    }

    void SetPolicePlayerMinimapClassification(bool enabled);
    void OnHudTick(void* self, std::uint32_t argument1, std::uint32_t argument2);
    void* OnHudPackageLoad(void* manager, const char* packageName, std::uint32_t category);
    bool AnyPoliceHasDirectViewOf(native::IVehicle* vehicle);
    void OnMinimapTick(void* self, void* player);

private:
    void InstallAbilityKeyPatches();
    void ApplyPolicePlayerMinimapStyle(CHudMinimap& minimap);
    void LogFocusedTarget(const PursuitTargetContext* target);
    bool BuildPoliceHudPanelText(char* text, int textCapacity, PursuitTargetContext** displayedTarget);
    void UpdatePoliceHudPanel(CHudWidgetArray& hud);
    void UpdateNativePolicePursuitBoardModel(CHudWidgetArray& hud);
    void ApplyPursuitHud(CHudWidgetArray& hud);
    bool ActivatePoliceHudPackage(void* manager, std::uint32_t category);
    void TryActivatePendingPoliceHud();

    void (*m_log)(const char*);
    SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    AudioComponent& m_audioComponent;
    BackupComponent& m_backupComponent;
    CareerComponent& m_careerComponent;
    PursuitComponent& m_pursuitComponent;
    RaceComponent& m_raceComponent;
    TargetingComponent& m_targetingComponent;

    hooks::AbilityKeyPatcher m_abilityKeyPatcher;
    CPoliceHUD m_hud;
    void* m_pendingPoliceHudManager = nullptr;
    std::uint32_t m_pendingPoliceHudCategory = game::hud::ResourceCategory;
    bool m_policeHudDeferredLogged = false;
    HudState m_hudState;
};
} // namespace cpa::runtime
